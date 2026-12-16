#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "ComboNotifyStates.generated.h"

/** Opens an immediate transition, consuming the pending press if present. */
UCLASS(meta=(DisplayName="ANS_ComboWindow"))
class PROJECTMEGASAMPLE_API UANS_ComboWindow : public UAnimNotifyState
{
    GENERATED_BODY()
public:
    UANS_ComboWindow();
    virtual FString GetNotifyName_Implementation() const override { return TEXT("Combo Window"); }
    virtual void BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload) override;
    virtual void BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload) override;
#if WITH_EDITOR
    virtual bool CanBePlaced(UAnimSequenceBase* Animation) const override;
#endif
};

/** Accepts one early press, retained until the next transition window or reset. */
UCLASS(meta=(DisplayName="ANS_ComboInputBuffer"))
class PROJECTMEGASAMPLE_API UANS_ComboInputBuffer : public UAnimNotifyState
{
    GENERATED_BODY()
public:
    UANS_ComboInputBuffer();
    virtual FString GetNotifyName_Implementation() const override { return TEXT("Combo Input Buffer"); }
    virtual void BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload) override;
    virtual void BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload) override;
#if WITH_EDITOR
    virtual bool CanBePlaced(UAnimSequenceBase* Animation) const override;
#endif
};
