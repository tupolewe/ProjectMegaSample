#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "ANS_MeleeParryWindow.generated.h"

/** Place over the windup, ending at the expected impact. A hitbox must confirm the actual hit. */
UCLASS(meta=(DisplayName="ANS_MeleeParryWindow"))
class PROJECTMEGASAMPLE_API UANS_MeleeParryWindow : public UAnimNotifyState
{
    GENERATED_BODY()
public:
    UANS_MeleeParryWindow();

    /** Actor key on the attacking AI controller. */
    UPROPERTY(EditAnywhere, Category="Melee")
    FName TargetKey = TEXT("AttackTarget");

    /** Match this name in the hitbox. Use distinct keys for overlapping strikes on one mesh. */
    UPROPERTY(EditAnywhere, Category="Melee")
    FName StrikeKey;

    /** Extra montage time allowed for a late physical contact after the end marker. */
    UPROPERTY(EditAnywhere, Category="Melee", meta=(ClampMin="0", Units="s"))
    float ConfirmationDuration = 0.25f;

    /** The corresponding S_DamageInfo flag must also be enabled. */
    UPROPERTY(EditAnywhere, Category="Parry")
    bool bCanBeBlocked = true;

    /** The corresponding S_DamageInfo flag must also be enabled. */
    UPROPERTY(EditAnywhere, Category="Parry")
    bool bCanBeParried = true;

    /** Earliest eligible press after windup begins, in game seconds. -1 uses the defender's setting. */
    UPROPERTY(EditAnywhere, Category="Parry", meta=(ClampMin="-1", Units="s"))
    float ParryStartDelay = 0.f;

    /** Maximum press age at contact, in game seconds. -1 uses the defender's setting. */
    UPROPERTY(EditAnywhere, Category="Parry", meta=(ClampMin="-1", Units="s"))
    float PerfectParryWindow = 0.15f;

    /** -1 uses the defender's multiplier. */
    UPROPERTY(EditAnywhere, Category="Parry", meta=(ClampMin="-1"))
    float ReflectDamageMultiplier = -1.f;

    UPROPERTY(EditAnywhere, Category="Debug")
    bool bDrawDebug = false;

    virtual FString GetNotifyName_Implementation() const override;
    virtual void BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload) override;
#if WITH_EDITOR
    virtual bool CanBePlaced(UAnimSequenceBase* Animation) const override;
#endif
};
