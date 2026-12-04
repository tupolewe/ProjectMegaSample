#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "ChargeRunComponent.h"
#include "BTTask_ChargeRun.generated.h"

/** Requires ChargeRunComponent on the controlled character. Cancels its own run on abort. */
UCLASS(meta=(DisplayName="Charge Run"))
class PROJECTMEGASAMPLE_API UBTTask_ChargeRun : public UBTTaskNode
{
    GENERATED_BODY()
public:
    UBTTask_ChargeRun();
    UPROPERTY(EditAnywhere, Category="Charge")
    FBlackboardKeySelector TargetKey;
    UPROPERTY(EditAnywhere, Category="Charge")
    FChargeRunSettings Settings;
    /** Collision ends the movement successfully, so the following BT task can handle recovery. */
    UPROPERTY(EditAnywhere, Category="Charge")
    bool bCollisionCountsAsSuccess = true;
protected:
    virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
    virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult) override;
private:
    friend class FChargeRunTest;
    TWeakObjectPtr<UChargeRunComponent> ActiveCharge;
    uint64 ActiveRunId = 0;
    void CancelOwnedRun();
};
