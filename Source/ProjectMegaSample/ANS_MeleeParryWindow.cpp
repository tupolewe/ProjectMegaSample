#include "ANS_MeleeParryWindow.h"
#include "ParryComponent.h"
#include "AIController.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Pawn.h"

UANS_MeleeParryWindow::UANS_MeleeParryWindow()
{
    bIsNativeBranchingPoint = true;
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(85, 195, 245);
    bShouldFireInEditor = false;
#endif
}

#if WITH_EDITOR
bool UANS_MeleeParryWindow::CanBePlaced(UAnimSequenceBase* Animation) const
{
    return IsValid(Animation) && Animation->IsA<UAnimMontage>();
}
#endif

FString UANS_MeleeParryWindow::GetNotifyName_Implementation() const
{
    return StrikeKey.IsNone() ? TEXT("Melee Parry Window") :
        FString::Printf(TEXT("Melee Parry Window (%s)"), *StrikeKey.ToString());
}

void UANS_MeleeParryWindow::BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload)
{
    USkeletalMeshComponent* Mesh = Payload.SkelMeshComponent;
    const APawn* Attacker = IsValid(Mesh) ? Cast<APawn>(Mesh->GetOwner()) : nullptr;
    const AAIController* AI = IsValid(Attacker) ? Cast<AAIController>(Attacker->GetController()) : nullptr;
    const UBlackboardComponent* BB = IsValid(AI) ? AI->GetBlackboardComponent() : nullptr;
    AActor* Target = IsValid(BB) ? Cast<AActor>(BB->GetValueAsObject(TargetKey)) : nullptr;
    UParryComponent* Defender = IsValid(Target) ? Target->FindComponentByClass<UParryComponent>() : nullptr;
    if (!IsValid(Defender) || !Payload.NotifyEvent)
    {
        if (bDrawDebug)
            UE_LOG(LogTemp, Warning, TEXT("Melee parry: %s has no defender with ParryComponent at %s"),
                *GetNameSafe(Attacker), *TargetKey.ToString());
        return;
    }

    // Nothing mutable lives on the notify. The defender tracks this specific playback through
    // the end marker and the subsequent hitbox, even if the AI switches targets meanwhile.
    Defender->BeginMeleeAttack(Mesh, Payload.MontageInstanceID, *Payload.NotifyEvent, *this);
}
