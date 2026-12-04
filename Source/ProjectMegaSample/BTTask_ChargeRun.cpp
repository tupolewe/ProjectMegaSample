#include "BTTask_ChargeRun.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "GameFramework/Pawn.h"

UBTTask_ChargeRun::UBTTask_ChargeRun()
{
    NodeName = TEXT("Charge Run");
    bCreateNodeInstance = true;
    bNotifyTick = true;
    bNotifyTaskFinished = true;
    TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_ChargeRun, TargetKey), AActor::StaticClass());
    TargetKey.SelectedKeyName = TEXT("AttackTarget");
}

void UBTTask_ChargeRun::InitializeFromAsset(UBehaviorTree& Asset)
{
    Super::InitializeFromAsset(Asset);
    if (UBlackboardData* BB = GetBlackboardAsset()) TargetKey.ResolveSelectedKey(*BB);
}

EBTNodeResult::Type UBTTask_ChargeRun::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8*)
{
    ActiveCharge.Reset();
    AAIController* AI = OwnerComp.GetAIOwner();
    UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
    APawn* Pawn = AI ? AI->GetPawn() : nullptr;
    UChargeRunComponent* Charge = Pawn ? Pawn->FindComponentByClass<UChargeRunComponent>() : nullptr;
    AActor* Target = BB ? Cast<AActor>(BB->GetValueAsObject(TargetKey.SelectedKeyName)) : nullptr;
    if (!Charge || !Charge->TryStartCharge(Target, Settings)) return EBTNodeResult::Failed;
    ActiveCharge = Charge;
    ActiveRunId = Charge->GetRunId();
    return EBTNodeResult::InProgress;
}

void UBTTask_ChargeRun::TickTask(UBehaviorTreeComponent& OwnerComp, uint8*, float)
{
    UChargeRunComponent* Charge = ActiveCharge.Get();
    if (!Charge || Charge->GetRunId() != ActiveRunId)
    { FinishLatentTask(OwnerComp, EBTNodeResult::Failed); return; }
    if (Charge->IsCharging()) return;
    const bool bSuccess = Charge->LastEndReason == EChargeRunEndReason::Completed
        || (bCollisionCountsAsSuccess && (Charge->LastEndReason == EChargeRunEndReason::HitObstacle
            || Charge->LastEndReason == EChargeRunEndReason::HitTarget));
    FinishLatentTask(OwnerComp, bSuccess ? EBTNodeResult::Succeeded : EBTNodeResult::Failed);
}

void UBTTask_ChargeRun::CancelOwnedRun()
{
    if (ActiveCharge.IsValid() && ActiveCharge->GetRunId() == ActiveRunId) ActiveCharge->CancelCharge();
    ActiveCharge.Reset();
}

EBTNodeResult::Type UBTTask_ChargeRun::AbortTask(UBehaviorTreeComponent&, uint8*)
{
    CancelOwnedRun();
    return EBTNodeResult::Aborted;
}

void UBTTask_ChargeRun::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
    CancelOwnedRun();
    Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}
