#include "ComboNotifyStates.h"
#include "ComboComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

namespace
{
    UComboComponent* FindCombo(const FBranchingPointNotifyPayload& Payload)
    {
        AActor* Owner = IsValid(Payload.SkelMeshComponent) ? Payload.SkelMeshComponent->GetOwner() : nullptr;
        return IsValid(Owner) ? Owner->FindComponentByClass<UComboComponent>() : nullptr;
    }
}

UANS_ComboWindow::UANS_ComboWindow()
{
    bIsNativeBranchingPoint = true;
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(48, 203, 125);
    bShouldFireInEditor = false;
#endif
}

UANS_ComboInputBuffer::UANS_ComboInputBuffer()
{
    bIsNativeBranchingPoint = true;
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(66, 161, 255);
    bShouldFireInEditor = false;
#endif
}

#if WITH_EDITOR
bool UANS_ComboWindow::CanBePlaced(UAnimSequenceBase* Animation) const
{
    return IsValid(Animation) && Animation->IsA<UAnimMontage>();
}

bool UANS_ComboInputBuffer::CanBePlaced(UAnimSequenceBase* Animation) const
{
    return IsValid(Animation) && Animation->IsA<UAnimMontage>();
}
#endif

void UANS_ComboWindow::BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload)
{
    if (UComboComponent* Combo = FindCombo(Payload)) Combo->HandleWindow(Payload, false, true);
}

void UANS_ComboWindow::BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload)
{
    if (UComboComponent* Combo = FindCombo(Payload)) Combo->HandleWindow(Payload, false, false);
}

void UANS_ComboInputBuffer::BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload)
{
    if (UComboComponent* Combo = FindCombo(Payload)) Combo->HandleWindow(Payload, true, true);
}

void UANS_ComboInputBuffer::BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload)
{
    if (UComboComponent* Combo = FindCombo(Payload)) Combo->HandleWindow(Payload, true, false);
}
