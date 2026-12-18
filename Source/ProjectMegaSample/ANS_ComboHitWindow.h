#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "ANS_ComboHitWindow.generated.h"

/** Timed contacts for a rigid attachment on the combo mesh. Keep one window active at a time. */
UCLASS(meta=(DisplayName="ANS_ComboHitWindow"))
class PROJECTMEGASAMPLE_API UANS_ComboHitWindow : public UAnimNotifyState
{
    GENERATED_BODY()
public:
    UANS_ComboHitWindow();

    /** Visible skeletal mesh directly attached to this socket on the character. */
    UPROPERTY(EditAnywhere, Category="Contact")
    FName AttachmentSocket = TEXT("KatanaSocket");

    /** Use the longest axis of the attachment's local reference bounds. */
    UPROPERTY(EditAnywhere, Category="Contact")
    bool bUseMeshBounds = true;

    UPROPERTY(EditAnywhere, Category="Contact", meta=(EditCondition="!bUseMeshBounds", Units="cm"))
    FVector StartLocal = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, Category="Contact", meta=(EditCondition="!bUseMeshBounds", Units="cm"))
    FVector EndLocal = FVector(100, 0, 0);

    /** Extra distance beyond the blade tip in world centimetres. Manual segments extend past End Local. */
    UPROPERTY(EditAnywhere, Category="Contact", meta=(ClampMin="0", Units="cm"))
    float ExtraReach = 0.f;

    /** The katana points toward the negative end of the longest local axis. Disable for a positive-facing blade. */
    UPROPERTY(EditAnywhere, AdvancedDisplay, Category="Contact", meta=(EditCondition="bUseMeshBounds"))
    bool bTipAtBoundsMin = true;

    UPROPERTY(EditAnywhere, Category="Contact", meta=(ClampMin="1", Units="cm"))
    float Radius = 9.f;

    /** Passed through to OnComboHit. This notify does not apply damage. */
    UPROPERTY(EditAnywhere, Category="Contact", meta=(ClampMin="0"))
    float DamageMultiplier = 1.f;

    UPROPERTY(EditAnywhere, Category="Contact")
    bool bCheckVisibility = true;

    UPROPERTY(EditAnywhere, Category="Contact")
    bool bDrawDebug = false;

    virtual FString GetNotifyName_Implementation() const override { return TEXT("Combo Hit Window"); }
    virtual void BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload) override;
    virtual void BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload) override;
#if WITH_EDITOR
    virtual bool CanBePlaced(UAnimSequenceBase* Animation) const override;
#endif
};
