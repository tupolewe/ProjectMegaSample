#include "ComboComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

namespace
{
    const FName HeavyStart(TEXT("Start"));
    const FName HeavyHold(TEXT("Hold"));
    const FName HeavyRelease(TEXT("Release"));
}

UComboComponent::UComboComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

bool UComboComponent::RequestComboAttack(float PlayRate)
{
    if (bChangingStep || !FMath::IsFinite(PlayRate) || PlayRate <= 0.f) return false;
    if (!IsAttacking()) return PlayStep(0, PlayRate);
    if (IsHeavyAttacking()) return false;

    if (!ActiveMesh.IsValid() || !ActiveAnim.IsValid() || ActiveMesh->GetAnimInstance() != ActiveAnim.Get())
    {
        Finish(true, false);
        return false;
    }

    const int32 Next = ComboIndex + 1;
    if (!AttackMontages.IsValidIndex(Next) || !IsValid(AttackMontages[Next])) return false;
    if (bCanContinueCombo) return PlayStep(Next, PlayRate);
    if (!bCanBufferInput || bAttackBuffered) return false;

    bAttackBuffered = true;
    BufferedRate = PlayRate;
    return true;
}

bool UComboComponent::StartHeavyAttack(float PlayRate)
{
    if (bChangingStep || IsAttacking() || !FMath::IsFinite(PlayRate) || PlayRate <= 0.f) return false;
    if (!IsValid(HeavyAttackMontage) || !HeavyAttackMontage->IsValidSectionName(HeavyStart) ||
        !HeavyAttackMontage->IsValidSectionName(HeavyHold) || !HeavyAttackMontage->IsValidSectionName(HeavyRelease))
        return false;
    return PlayStep(INDEX_NONE, PlayRate);
}

bool UComboComponent::ReleaseHeavyAttack()
{
    if (bChangingStep || !IsChargingHeavy()) return false;
    FAnimMontageInstance* Instance = ActiveAnim.IsValid() && ActiveMontage.IsValid()
        ? ActiveAnim->GetActiveInstanceForMontage(ActiveMontage.Get()) : nullptr;
    if (!Instance || Instance->GetInstanceID() != ActiveId || !ActiveMesh.IsValid() ||
        ActiveMesh->GetAnimInstance() != ActiveAnim.Get())
    {
        Finish(true, false);
        return false;
    }

    const FName Section = Instance->GetCurrentSection();
    bHeavyReleaseRequested = true;
    const bool bAccepted = Section == HeavyStart
        ? Instance->SetNextSectionName(HeavyStart, HeavyRelease)
        : Section == HeavyHold && Instance->JumpToSectionName(HeavyRelease);
    if (!bAccepted) Finish(true, true, 0.1f);
    return bAccepted;
}

bool UComboComponent::PlayStep(int32 Index, float PlayRate)
{
    AActor* Owner = GetOwner();
    const bool bHeavy = Index == INDEX_NONE;
    if (!IsValid(Owner) || (!bHeavy && !AttackMontages.IsValidIndex(Index))) return false;
    UAnimMontage* Montage = bHeavy ? HeavyAttackMontage.Get() : AttackMontages[Index].Get();
    if (!IsValid(Montage) || Montage->RateScale <= 0.f) return false;

    USkeletalMeshComponent* Mesh = IsAttacking() ? ActiveMesh.Get() : MeshOverride.Get();
    if (!Mesh)
    {
        if (ACharacter* Character = Cast<ACharacter>(Owner)) Mesh = Character->GetMesh();
        if (!Mesh) Mesh = Owner->FindComponentByClass<USkeletalMeshComponent>();
    }
    if (!IsValid(Mesh) || Mesh->GetOwner() != Owner) return false;
    UAnimInstance* Anim = Mesh->GetAnimInstance();
    if (!IsValid(Anim)) return false;

    if (IsAttacking())
    {
        if (ActiveAnim.Get() != Anim || !ActiveMontage.IsValid() ||
            ActiveMontage->GetGroupName() != Montage->GetGroupName()) return false;
        const FAnimMontageInstance* Current = Anim->GetActiveInstanceForMontage(ActiveMontage.Get());
        if (!Current || Current->GetInstanceID() != ActiveId) return false;
    }

    {
        // Montage_Play can synchronously interrupt the previous step. Later queued
        // callbacks are filtered by instance ID, even when reusing the same asset.
        TGuardValue<bool> Guard(bChangingStep, true);
        float StartAt = 0.f;
        if (bHeavy)
        {
            float SectionEnd;
            Montage->GetSectionStartAndEndTime(Montage->GetSectionIndex(HeavyStart), StartAt, SectionEnd);
        }
        if (Anim->Montage_Play(Montage, PlayRate, EMontagePlayReturnType::MontageLength, StartAt, true) <= 0.f)
            return false;

        FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Montage);
        if (!Instance) return false;
        if (bHeavy)
        {
            // Routing belongs to this play only. Do not edit the shared montage asset.
            Instance->SetNextSectionName(HeavyStart, HeavyHold);
            Instance->SetNextSectionName(HeavyHold, HeavyHold);
            Instance->SetNextSectionName(HeavyRelease, NAME_None);
            Instance->bEnableAutoBlendOut = true;
            Instance->OnMontageSectionChanged.BindUObject(this, &UComboComponent::HandleHeavySectionChanged,
                Instance->GetInstanceID());
        }
        ActiveId = Instance->GetInstanceID();
        ActiveAnim = Anim;
        ActiveMesh = Mesh;
        ActiveMontage = Montage;
        ComboIndex = Index;
        ClearWindows();

        Mesh->OnAnimInitialized.AddUniqueDynamic(this, &UComboComponent::HandleAnimInitialized);
        Instance->OnMontageBlendingOutStarted.BindUObject(this, &UComboComponent::HandleBlendOut, ActiveId);
        Instance->OnMontageEnded.BindUObject(this, &UComboComponent::HandleEnded, ActiveId);
    }
    if (bHeavy) OnHeavyAttackStarted.Broadcast();
    else OnComboStepStarted.Broadcast(Index, Montage);
    return true;
}

bool UComboComponent::MatchesActiveMontage(const FBranchingPointNotifyPayload& Payload) const
{
    if (bChangingStep || !IsAttacking() || Payload.MontageInstanceID != ActiveId ||
        Payload.SkelMeshComponent != ActiveMesh.Get() || Payload.SequenceAsset != ActiveMontage.Get() ||
        !ActiveAnim.IsValid() || !ActiveMesh.IsValid() || ActiveMesh->GetAnimInstance() != ActiveAnim.Get())
        return false;

    const FAnimMontageInstance* Instance = ActiveAnim->GetActiveInstanceForMontage(ActiveMontage.Get());
    return Instance && Instance->GetInstanceID() == ActiveId;
}

bool UComboComponent::AllowsContactWindow(const FBranchingPointNotifyPayload& Payload) const
{
    if (!MatchesActiveMontage(Payload)) return false;
    if (!IsHeavyAttacking()) return true;
    return bHeavyReleaseRequested && ActiveAnim->Montage_GetCurrentSection(ActiveMontage.Get()) == HeavyRelease;
}

void UComboComponent::HandleWindow(const FBranchingPointNotifyPayload& Payload, bool bBuffer, bool bOpening)
{
    if (IsHeavyAttacking() || !MatchesActiveMontage(Payload)) return;

    const int32 Next = ComboIndex + 1;
    const bool bOpen = bOpening && AttackMontages.IsValidIndex(Next) && IsValid(AttackMontages[Next]);
    if (bBuffer)
    {
        // Closing the input window only stops accepting new presses.
        bCanBufferInput = bOpen;
        return;
    }

    bCanContinueCombo = bOpen;
    if (bOpen && bAttackBuffered)
    {
        bAttackBuffered = false;
        PlayStep(Next, BufferedRate);
    }
}

void UComboComponent::ClearWindows()
{
    ClearContacts();
    bCanBufferInput = false;
    bCanContinueCombo = false;
    bAttackBuffered = false;
    BufferedRate = 1.f;
}

void UComboComponent::HandleHeavySectionChanged(UAnimMontage* Montage, FName Section, bool, int32 InstanceId)
{
    if (InstanceId != ActiveId || Montage != ActiveMontage.Get() || Section != HeavyRelease ||
        !IsHeavyAttacking() || !bHeavyReleaseRequested || bHeavySwingStarted) return;

    bHeavySwingStarted = true;
    OnHeavySwingStarted.Broadcast();
}

void UComboComponent::HandleBlendOut(UAnimMontage* Montage, bool bInterrupted, int32 InstanceId)
{
    if (bChangingStep || InstanceId != ActiveId) return;
    if (bInterrupted) Finish(true, false);
    else ClearWindows();
}

void UComboComponent::HandleEnded(UAnimMontage* Montage, bool bInterrupted, int32 InstanceId)
{
    if (!bChangingStep && InstanceId == ActiveId) Finish(bInterrupted, false);
}

void UComboComponent::HandleAnimInitialized()
{
    if (!bChangingStep) Finish(true, false);
}

void UComboComponent::CancelCombo(float BlendOutTime)
{
    if (!bChangingStep) Finish(true, true, FMath::Max(0.f, BlendOutTime));
}

void UComboComponent::Finish(bool bInterrupted, bool bStop, float BlendOutTime, bool bBroadcast)
{
    if (!IsAttacking()) return;
    const bool bWasHeavy = IsHeavyAttacking();
    UAnimInstance* Anim = ActiveAnim.Get();
    UAnimMontage* Montage = ActiveMontage.Get();
    const int32 PreviousId = ActiveId;
    if (USkeletalMeshComponent* Mesh = ActiveMesh.Get())
        Mesh->OnAnimInitialized.RemoveDynamic(this, &UComboComponent::HandleAnimInitialized);

    ActiveId = INDEX_NONE;
    ComboIndex = INDEX_NONE;
    bHeavyReleaseRequested = false;
    bHeavySwingStarted = false;
    ClearWindows();
    ActiveMesh.Reset();
    ActiveAnim.Reset();
    ActiveMontage.Reset();

    if (bStop && Anim && Montage)
    {
        const FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Montage);
        if (Instance && Instance->GetInstanceID() == PreviousId) Anim->Montage_Stop(BlendOutTime, Montage);
    }
    if (!bBroadcast) return;
    if (bWasHeavy) OnHeavyAttackFinished.Broadcast(bInterrupted);
    else OnComboFinished.Broadcast(bInterrupted);
}

void UComboComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Finish(true, true, 0.f, false);
    Super::EndPlay(EndPlayReason);
}
