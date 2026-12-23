#include "ParryComponent.h"
#include "ANS_MeleeParryWindow.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UObject/UnrealType.h"

namespace
{
    // Account for float settings promoted to a double world clock.
    constexpr double ParryTimeTolerance = 1.e-6;

    // User-defined fields have generated GUID suffixes. Resolve by authored name
    // on the supplied type rather than keeping stale fields across BP recompiles.
    struct FParryDamageFields
    {
        FNumericProperty* Amount = nullptr;
        FBoolProperty* Block = nullptr;
        FBoolProperty* Parry = nullptr;

        explicit FParryDamageFields(const UScriptStruct* Type)
        {
            for (TFieldIterator<FProperty> It(Type); It; ++It)
            {
                const FString Name = Type->GetAuthoredNameForField(*It);
                if (Name == TEXT("Amount")) Amount = CastField<FNumericProperty>(*It);
                else if (Name == TEXT("CanBeBlocked")) Block = CastField<FBoolProperty>(*It);
                else if (Name == TEXT("CanBeParried")) Parry = CastField<FBoolProperty>(*It);
                if (Amount && Block && Parry) break;
            }
        }

        bool IsValid() const
        {
            return Amount && (Amount->IsFloatingPoint() || Amount->IsA<FIntProperty>()) && Block && Parry;
        }

        float ReadAmount(const uint8* Data) const
        {
            const void* Value = Amount->ContainerPtrToValuePtr<void>(Data);
            return Amount->IsFloatingPoint() ? static_cast<float>(Amount->GetFloatingPointPropertyValue(Value))
                : static_cast<float>(Amount->GetSignedIntPropertyValue(Value));
        }

        void WriteResolved(uint8* Data, float Value) const
        {
            void* Dest = Amount->ContainerPtrToValuePtr<void>(Data);
            if (Amount->IsFloatingPoint()) Amount->SetFloatingPointPropertyValue(Dest, Value);
            else Amount->SetIntPropertyValue(Dest, static_cast<int64>(FMath::RoundToInt64(
                FMath::Clamp<double>(Value, 0.0, MAX_int32))));
            Block->SetPropertyValue_InContainer(Data, false);
            Parry->SetPropertyValue_InContainer(Data, false);
        }
    };

    void FillParryPayload(FParryResolution& Result, FInstancedStruct&& Info)
    {
        if (!Info.IsValid()) return;
        Result.DamageInfo = MoveTemp(Info);
        const FParryDamageFields Fields(Result.DamageInfo.GetScriptStruct());
        if (!Fields.IsValid()) return;
        Result.ResolvedDamageInfo = Result.DamageInfo;
        Fields.WriteResolved(Result.ResolvedDamageInfo.GetMutableMemory(),
            Result.Outcome == EParryOutcome::PerfectParry ? Result.ReflectedAmount : Result.IncomingAmount);
    }
}

float UParryComponent::CalculateProjectileHitDelay(float Distance, float ProjectileSpeed)
{
    if (!FMath::IsFinite(Distance) || Distance < 0.f ||
        !FMath::IsFinite(ProjectileSpeed) || ProjectileSpeed <= 0.f)
    {
        return -1.f;
    }

    const float Seconds = Distance / ProjectileSpeed;
    return FMath::IsFinite(Seconds) ? Seconds : -1.f;
}

UParryComponent::UParryComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

bool UParryComponent::StartBlock()
{
    if (bHeld || !GetWorld()) return false;
    const double Now = GetWorld()->GetTimeSeconds();
    // A long frame must not let new input change a contact already due.
    ResolveDue(Now, false);
    if (bHeld || !IsRegistered()) return false;
    bHeld = true;
    bParriedThisHold = false;
    PressTime = Now;
    bFreshPress = Now + ParryTimeTolerance >= NextPressTime;
    return true;
}

void UParryComponent::StopBlock()
{
    if (!bHeld) return;
    if (GetWorld()) ResolveDue(GetWorld()->GetTimeSeconds(), false);
    bHeld = false;
    bFreshPress = false;
}

int32 UParryComponent::RegisterIncomingAttack(AActor* Source, float BaseAmount, bool bCanBeBlocked,
    bool bCanBeParried, float DelayOverride, float ParryStartDelayOverride, float PerfectParryWindowOverride)
{
    return QueueContact(Source, BaseAmount, bCanBeBlocked, bCanBeParried, DelayOverride,
        ParryStartDelayOverride, PerfectParryWindowOverride, FInstancedStruct());
}

int32 UParryComponent::RegisterIncomingAttackFromDamageInfo(AActor* Source, const FInstancedStruct& DamageInfo,
    float DelayOverride, float ParryStartDelayOverride, float PerfectParryWindowOverride)
{
    if (!DamageInfo.IsValid()) return INDEX_NONE;
    const FParryDamageFields Fields(DamageInfo.GetScriptStruct());
    if (!Fields.IsValid()) return INDEX_NONE;
    const uint8* Data = DamageInfo.GetMemory();
    return QueueContact(Source, Fields.ReadAmount(Data), Fields.Block->GetPropertyValue_InContainer(Data),
        Fields.Parry->GetPropertyValue_InContainer(Data), DelayOverride,
        ParryStartDelayOverride, PerfectParryWindowOverride, DamageInfo);
}

int32 UParryComponent::QueueContact(AActor* Source, float BaseAmount, bool bCanBeBlocked,
    bool bCanBeParried, float DelayOverride, float ParryStartDelayOverride,
    float PerfectParryWindowOverride, const FInstancedStruct& DamageInfo)
{
    if (!GetWorld() || !IsRegistered() || !FMath::IsFinite(BaseAmount) || BaseAmount < 0.f ||
        !FMath::IsFinite(DelayOverride) || !FMath::IsFinite(ParryStartDelayOverride) ||
        !FMath::IsFinite(PerfectParryWindowOverride) || LastId == MAX_int32) return INDEX_NONE;

    // Snapshot the deadlines once. Concurrent attacks never change each other's timing.
    const double Now = GetWorld()->GetTimeSeconds();
    const float Delay = DelayOverride < 0.f ? FMath::Max(0.f, HitDelay) : DelayOverride;
    const float StartDelay = ParryStartDelayOverride < 0.f ? FMath::Max(0.f, ParryStartDelay) : ParryStartDelayOverride;
    const float Window = PerfectParryWindowOverride < 0.f ? PerfectParryWindow : PerfectParryWindowOverride;
    const double Due = Now + Delay;
    const double Opens = FMath::Max(Now + StartDelay, Due - Window);
    const bool bEligible = bCanBeParried && Window > 0.f && Opens <= Due;
    const int32 Id = ++LastId;
    // Keep equal deadlines in registration order. A later registration may be due sooner.
    int32 Index = Pending.Num();
    while (Index > 0 && Pending[Index - 1].Due > Due) --Index;
    Pending.Insert(FPendingContact{Id, Source, BaseAmount, Opens, Due, bCanBeBlocked, bEligible, DamageInfo}, Index);
    SetComponentTickEnabled(true);
    return Id;
}

bool UParryComponent::FMeleeWindup::GetTimeToImpact(double& Remaining) const
{
    USkeletalMeshComponent* AttackerMesh = Mesh.Get();
    UAnimInstance* Playback = Anim.Get();
    if (!AttackerMesh || !AttackerMesh->IsRegistered() || !Playback || !Source.IsValid() ||
        AttackerMesh->GetOwner() != Source.Get() || AttackerMesh->GetAnimInstance() != Playback) return false;
    const FAnimMontageInstance* Instance = Playback->GetMontageInstanceForID(InstanceId);
    if (!Instance || !Instance->IsActive() || !Instance->IsPlaying()) return false;
    const float Position = Instance->GetPosition();
    const float Rate = Instance->GetPlayRate() * Instance->Montage->RateScale *
        AttackerMesh->GlobalAnimRateScale * Source->CustomTimeDilation;
    if (Position < BeginPosition - KINDA_SMALL_NUMBER || Position > ExpirePosition ||
        Rate <= 0.f || !FMath::IsFinite(Rate)) return false;
    Remaining = FMath::Max(0.f, ImpactPosition - Position) / Rate;
    return true;
}

void UParryComponent::FMeleeWindup::SetTiming(FPendingContact& Contact, double Due) const
{
    Contact.Id = Id;
    Contact.Source = Source;
    Contact.Due = Due;
    Contact.Opens = FMath::Max(EarliestPress, Due - Window);
    Contact.bBlockable = bBlockable;
    Contact.bParryable = Window > 0.f && Contact.Opens <= Due + ParryTimeTolerance;
}

void UParryComponent::BeginMeleeAttack(USkeletalMeshComponent* Mesh, int32 InstanceId,
    const FAnimNotifyEvent& Event, const UANS_MeleeParryWindow& Window)
{
    if (!IsRegistered() || !GetWorld() || LastId == MAX_int32 || !IsValid(Mesh) ||
        Mesh->GetWorld() != GetWorld() || Mesh->GetOwner() == GetOwner()) return;

    FMeleeWindup Strike;
    Strike.Mesh = Mesh;
    Strike.Anim = Mesh->GetAnimInstance();
    Strike.Source = Mesh->GetOwner();
    Strike.InstanceId = InstanceId;
    Strike.StrikeKey = Window.StrikeKey;
    Strike.BeginPosition = Event.GetTriggerTime();
    Strike.ImpactPosition = Event.GetEndTriggerTime();
    Strike.ExpirePosition = Strike.ImpactPosition + FMath::Max(0.f, Window.ConfirmationDuration);
    const float Start = Window.ParryStartDelay < 0.f ? ParryStartDelay : Window.ParryStartDelay;
    Strike.EarliestPress = GetWorld()->GetTimeSeconds() + FMath::Max(0.f, Start);
    Strike.Window = Window.bCanBeParried ?
        (Window.PerfectParryWindow < 0.f ? PerfectParryWindow : Window.PerfectParryWindow) : 0.f;
    Strike.ReflectMultiplier = Window.ReflectDamageMultiplier < 0.f ? ReflectDamageMultiplier : Window.ReflectDamageMultiplier;
    Strike.bBlockable = Window.bCanBeBlocked;
    Strike.bDrawDebug = Window.bDrawDebug;
    double Remaining;
    if (!Strike.GetTimeToImpact(Remaining)) return;

    // A new swing replaces only the previous swing on the same attacker's channel.
    MeleeWindups.RemoveAllSwap([&](const FMeleeWindup& Other)
    {
        return Other.Mesh == Strike.Mesh && Other.StrikeKey == Strike.StrikeKey;
    });
    Strike.Id = ++LastId;
    MeleeWindups.Add(Strike);
    UpdateTickState();
    if (Strike.bDrawDebug)
        UE_LOG(LogTemp, Display, TEXT("Melee parry #%d: %s -> %s, key %s, expected impact in %.3f s"),
            Strike.Id, *GetNameSafe(Strike.Source.Get()), *GetNameSafe(GetOwner()), *Strike.StrikeKey.ToString(), Remaining);
}

int32 UParryComponent::GetPendingMeleeAttackId(USkeletalMeshComponent* AttackerMesh, FName StrikeKey) const
{
    if (!IsValid(AttackerMesh)) return INDEX_NONE;
    double Remaining;
    for (const FMeleeWindup& Strike : MeleeWindups)
        if (Strike.Mesh.Get() == AttackerMesh && Strike.StrikeKey == StrikeKey && Strike.GetTimeToImpact(Remaining))
            return Strike.Id;
    return INDEX_NONE;
}

bool UParryComponent::ConfirmIncomingAttack(int32 AttackId, const FInstancedStruct& DamageInfo, const FHitResult& HitResult)
{
    if (!IsRegistered() || !GetWorld() || AttackId <= 0 || !DamageInfo.IsValid() ||
        !IsValid(GetOwner()) || HitResult.GetActor() != GetOwner()) return false;
    const FParryDamageFields Fields(DamageInfo.GetScriptStruct());
    if (!Fields.IsValid()) return false;
    const uint8* Data = DamageInfo.GetMemory();
    const float Amount = Fields.ReadAmount(Data);
    if (!FMath::IsFinite(Amount) || Amount < 0.f) return false;

    // Respect older ranged deadlines. Listeners can cancel an attack, so look up the ID afterwards.
    const double Now = GetWorld()->GetTimeSeconds();
    ResolveDue(Now, true);
    if (!IsValid(this) || !IsRegistered()) return false;
    const int32 Index = MeleeWindups.IndexOfByPredicate([AttackId](const FMeleeWindup& S) { return S.Id == AttackId; });
    if (Index == INDEX_NONE) return false;
    const FMeleeWindup Strike = MeleeWindups[Index];
    MeleeWindups.RemoveAtSwap(Index);
    UpdateTickState();
    double Remaining;
    if (!Strike.GetTimeToImpact(Remaining)) return false;

    FPendingContact Contact;
    Strike.SetTiming(Contact, Now);
    Contact.Amount = Amount;
    Contact.bBlockable &= Fields.Block->GetPropertyValue_InContainer(Data);
    Contact.bParryable &= Fields.Parry->GetPropertyValue_InContainer(Data);
    Contact.DamageInfo = DamageInfo;
    for (TFieldIterator<FStructProperty> It(DamageInfo.GetScriptStruct()); It; ++It)
    {
        if (It->Struct == FHitResult::StaticStruct() && DamageInfo.GetScriptStruct()->GetAuthoredNameForField(*It) == TEXT("HitResult"))
        {
            *It->ContainerPtrToValuePtr<FHitResult>(Contact.DamageInfo.GetMutableMemory()) = HitResult;
            break;
        }
    }
#if ENABLE_DRAW_DEBUG
    if (Strike.bDrawDebug) DrawDebugPoint(GetWorld(), HitResult.ImpactPoint, 15.f, FColor::Green, false, 0.5f);
#endif
    ResolveContact(MoveTemp(Contact), Strike.ReflectMultiplier);
    return true;
}

void UParryComponent::UpdateTickState()
{
    SetComponentTickEnabled(!Pending.IsEmpty() || !MeleeWindups.IsEmpty());
}

bool UParryComponent::CancelIncomingAttack(int32 AttackId)
{
    int32 Removed = Pending.RemoveAll([AttackId](const FPendingContact& C) { return C.Id == AttackId; });
    Removed += MeleeWindups.RemoveAllSwap([AttackId](const FMeleeWindup& S) { return S.Id == AttackId; });
    UpdateTickState();
    return Removed != 0;
}

void UParryComponent::ResetParry()
{
    Pending.Reset();
    MeleeWindups.Reset();
    bParriedThisHold = false;
    SetComponentTickEnabled(false);
    bHeld = false;
    bFreshPress = false;
    PressTime = NextPressTime = 0.0;
}

const UParryComponent::FPendingContact* UParryComponent::FindContact(int32 Id, FPendingContact& MeleePreview) const
{
    for (const FMeleeWindup& Strike : MeleeWindups)
    {
        if (Strike.Id != Id) continue;
        double Remaining;
        if (!GetWorld() || !Strike.GetTimeToImpact(Remaining)) return nullptr;
        Strike.SetTiming(MeleePreview, GetWorld()->GetTimeSeconds() + Remaining);
        return &MeleePreview;
    }
    return Pending.FindByPredicate([Id](const FPendingContact& C) { return C.Id == Id; });
}

EParryOutcome UParryComponent::Predict(const FPendingContact& C) const
{
    if (!bHeld || PressTime > C.Due + ParryTimeTolerance) return EParryOutcome::BlockFailed;
    if (C.bParryable && bFreshPress && PressTime + ParryTimeTolerance >= C.Opens)
        return EParryOutcome::PerfectParry;
    if (C.bBlockable && (bParriedThisHold || C.Due + ParryTimeTolerance >= PressTime + BlockStartupTime))
        return EParryOutcome::NormalBlock;
    return EParryOutcome::BlockFailed;
}

bool UParryComponent::EvaluateBlock(int32 AttackId, EParryOutcome& PredictedOutcome) const
{
    FPendingContact Preview;
    const FPendingContact* C = FindContact(AttackId, Preview);
    PredictedOutcome = C ? Predict(*C) : EParryOutcome::BlockFailed;
    return C != nullptr;
}

float UParryComponent::GetParryRemainingTime(int32 AttackId) const
{
    FPendingContact Preview;
    const FPendingContact* C = FindContact(AttackId, Preview);
    return C && C->bParryable && GetWorld()
        ? static_cast<float>(FMath::Max(0.0, C->Due - GetWorld()->GetTimeSeconds())) : 0.f;
}

bool UParryComponent::IsParryWindowOpen(int32 AttackId) const
{
    FPendingContact Preview;
    const FPendingContact* C = FindContact(AttackId, Preview);
    if (!C || !C->bParryable || !GetWorld()) return false;
    const double Now = GetWorld()->GetTimeSeconds();
    return Now + ParryTimeTolerance >= C->Opens && Now <= C->Due + ParryTimeTolerance;
}

void UParryComponent::ResolveContact(FPendingContact&& C, float ReflectMultiplier)
{
    FParryResolution Result;
    Result.AttackId = C.Id;
    Result.Source = C.Source.Get();
    Result.Outcome = Predict(C);
    switch (Result.Outcome)
    {
    case EParryOutcome::PerfectParry:
        bFreshPress = false;
        bParriedThisHold = true;
        NextPressTime = C.Due + FMath::Max(0.f, ParryCooldown);
        Result.ReflectedAmount = C.Amount * FMath::Max(0.f, ReflectMultiplier);
        break;
    case EParryOutcome::NormalBlock:
        Result.IncomingAmount = C.Amount * FMath::Clamp(BlockDamageMultiplier, 0.f, 1.f);
        break;
    case EParryOutcome::BlockFailed:
        Result.IncomingAmount = C.Amount;
        break;
    }
    FillParryPayload(Result, MoveTemp(C.DamageInfo));
    if (Result.Outcome == EParryOutcome::PerfectParry) OnPerfectParry.Broadcast(Result);
    else if (Result.Outcome == EParryOutcome::NormalBlock) OnNormalBlock.Broadcast(Result);
    else OnBlockFailed.Broadcast(Result);
    if (!IsValid(this) || !IsRegistered()) return;
    OnResolvedNative.Broadcast(Result);
}

void UParryComponent::ResolveDue(double Now, bool bIncludeNow)
{
    if (bResolving || Pending.IsEmpty()) return;
    TGuardValue<bool> Guard(bResolving, true);
    // A listener can cancel contacts or enqueue new ones. Never retain a reference across dispatch.
    const int32 Cutoff = LastId;
    const double Limit = Now + (bIncludeNow ? ParryTimeTolerance : -ParryTimeTolerance);
    while (!Pending.IsEmpty() && Pending[0].Due <= Limit && Pending[0].Id <= Cutoff)
    {
        FPendingContact C = MoveTemp(Pending[0]);
        Pending.RemoveAt(0, 1, EAllowShrinking::No);
        ResolveContact(MoveTemp(C), ReflectDamageMultiplier);
        if (!IsValid(this) || !IsRegistered()) return;
    }
    UpdateTickState();
}

void UParryComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
    Super::TickComponent(DeltaTime, TickType, Tick);
    if (!GetWorld()) return;
    if (!MeleeWindups.IsEmpty())
    {
        MeleeWindups.RemoveAllSwap([](const FMeleeWindup& Strike)
        {
            double Remaining;
            if (Strike.GetTimeToImpact(Remaining)) return false;
            if (Strike.bDrawDebug)
                UE_LOG(LogTemp, Display, TEXT("Melee parry #%d expired without contact"), Strike.Id);
            return true;
        });
        if (MeleeWindups.IsEmpty()) UpdateTickState();
    }
    ResolveDue(GetWorld()->GetTimeSeconds(), true);
}

void UParryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ResetParry();
    Super::EndPlay(EndPlayReason);
}
