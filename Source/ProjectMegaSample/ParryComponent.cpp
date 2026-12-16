#include "ParryComponent.h"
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
    bool bCanBeParried, float DelayOverride)
{
    return QueueContact(Source, BaseAmount, bCanBeBlocked, bCanBeParried, DelayOverride, FInstancedStruct());
}

int32 UParryComponent::RegisterIncomingAttackFromDamageInfo(AActor* Source, const FInstancedStruct& DamageInfo,
    float DelayOverride)
{
    if (!DamageInfo.IsValid()) return INDEX_NONE;
    const FParryDamageFields Fields(DamageInfo.GetScriptStruct());
    if (!Fields.IsValid()) return INDEX_NONE;
    const uint8* Data = DamageInfo.GetMemory();
    return QueueContact(Source, Fields.ReadAmount(Data), Fields.Block->GetPropertyValue_InContainer(Data),
        Fields.Parry->GetPropertyValue_InContainer(Data), DelayOverride, DamageInfo);
}

int32 UParryComponent::QueueContact(AActor* Source, float BaseAmount, bool bCanBeBlocked,
    bool bCanBeParried, float DelayOverride, const FInstancedStruct& DamageInfo)
{
    if (!GetWorld() || !IsRegistered() || !FMath::IsFinite(BaseAmount) || BaseAmount < 0.f ||
        !FMath::IsFinite(DelayOverride) || LastId == MAX_int32) return INDEX_NONE;

    const double Now = GetWorld()->GetTimeSeconds();
    const float Delay = DelayOverride < 0.f ? FMath::Max(0.f, HitDelay) : DelayOverride;
    const double Due = Now + Delay;
    const double Opens = FMath::Max(Now + FMath::Max(0.f, ParryStartDelay), Due - PerfectParryWindow);
    const bool bEligible = bCanBeParried && PerfectParryWindow > 0.f && Opens <= Due;
    const int32 Id = ++LastId;
    // Keep equal deadlines in registration order. A later registration may be due sooner.
    int32 Index = Pending.Num();
    while (Index > 0 && Pending[Index - 1].Due > Due) --Index;
    Pending.Insert(FPendingContact{Id, Source, BaseAmount, Opens, Due, bCanBeBlocked, bEligible, DamageInfo}, Index);
    SetComponentTickEnabled(true);
    return Id;
}

bool UParryComponent::CancelIncomingAttack(int32 AttackId)
{
    const int32 Removed = Pending.RemoveAll([AttackId](const FPendingContact& C) { return C.Id == AttackId; });
    if (Pending.IsEmpty()) SetComponentTickEnabled(false);
    return Removed != 0;
}

void UParryComponent::ResetParry()
{
    Pending.Reset();
    bParriedThisHold = false;
    SetComponentTickEnabled(false);
    bHeld = false;
    bFreshPress = false;
    PressTime = NextPressTime = 0.0;
}

const UParryComponent::FPendingContact* UParryComponent::FindContact(int32 Id) const
{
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
    const FPendingContact* C = FindContact(AttackId);
    PredictedOutcome = C ? Predict(*C) : EParryOutcome::BlockFailed;
    return C != nullptr;
}

float UParryComponent::GetParryRemainingTime(int32 AttackId) const
{
    const FPendingContact* C = FindContact(AttackId);
    return C && C->bParryable && GetWorld()
        ? static_cast<float>(FMath::Max(0.0, C->Due - GetWorld()->GetTimeSeconds())) : 0.f;
}

bool UParryComponent::IsParryWindowOpen(int32 AttackId) const
{
    const FPendingContact* C = FindContact(AttackId);
    if (!C || !C->bParryable || !GetWorld()) return false;
    const double Now = GetWorld()->GetTimeSeconds();
    return Now + ParryTimeTolerance >= C->Opens && Now <= C->Due + ParryTimeTolerance;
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
            Result.ReflectedAmount = C.Amount * FMath::Max(0.f, ReflectDamageMultiplier);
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
        if (!IsValid(this) || !IsRegistered()) return;
    }
    if (Pending.IsEmpty()) SetComponentTickEnabled(false);
}

void UParryComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
    Super::TickComponent(DeltaTime, TickType, Tick);
    if (GetWorld()) ResolveDue(GetWorld()->GetTimeSeconds(), true);
}

void UParryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ResetParry();
    Super::EndPlay(EndPlayReason);
}
