#if WITH_DEV_AUTOMATION_TESTS
#include "../ChargeRunComponent.h"
#include "../BTTask_ChargeRun.h"
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChargeRunTest, "ProjectMegaSample.Combat.ChargeRun",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FChargeRunTest::RunTest(const FString&)
{
    const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false)
        .CreateNavigation(false).CreateAISystem(false).CreateFXSystem(false).EnableTraceCollision(true);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
    if (!TestNotNull(TEXT("World"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto BoxActor = [World](FVector Position, FVector Extent, bool bCollision)
    {
        AActor* A = World->SpawnActor<AActor>();
        UBoxComponent* Box = NewObject<UBoxComponent>(A);
        A->SetRootComponent(Box);
        Box->SetBoxExtent(Extent);
        Box->SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
        Box->RegisterComponent();
        A->SetActorLocation(Position);
        return A;
    };
    for (int32 Case = 0; Case < 10; ++Case)
    {
        const float Y = Case * 2000.f;
        AActor* Floor = BoxActor(FVector(0, Y, -20), FVector(6000, 800, 20), true);
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        ACharacter* C = World->SpawnActor<ACharacter>(FVector(0, Y, 90), FRotator::ZeroRotator, Spawn);
        AAIController* AI = World->SpawnActor<AAIController>();
        AI->Possess(C);
        C->DispatchBeginPlay();
        UCharacterMovementComponent* Move = C->GetCharacterMovement();
        if (!Move->HasBeenInitialized()) Move->InitializeComponent();
        Move->SetUpdatedComponent(C->GetCapsuleComponent());
        Move->SetMovementMode(MOVE_Walking);
        Move->Activate();
        Move->bOrientRotationToMovement = true;
        UChargeRunComponent* Charge = NewObject<UChargeRunComponent>(C);
        Charge->RegisterComponent();
        if (!Charge->HasBegunPlay()) Charge->BeginPlay();
        AActor* Target = BoxActor(FVector(1000, Y, 90), FVector(20), Case == 7);
        AActor* Wall = Case == 3 ? BoxActor(FVector(1150, Y, 150), FVector(20, 400, 150), true) : nullptr;
        FChargeRunSettings Settings;
        if (Case == 5) Settings.MaxDuration = 0.1f;
        TestFalse(TEXT("Reject invalid target"), Charge->TryStartCharge(nullptr, Settings));
        TestTrue(TEXT("Start charge"), Charge->TryStartCharge(Target, Settings));
        TestFalse(TEXT("Reject overlapping run"), Charge->TryStartCharge(Target, Settings));
        const float Dt = Case == 0 ? 1.f / 30.f : Case == 2 ? 1.f / 120.f : 1.f / 60.f;
        bool bDodged = false;
        FVector FrozenEnd;
        for (int32 Frame = 0; Frame < 900 && Charge->IsCharging(); ++Frame)
        {
            Charge->TickComponent(Dt, LEVELTICK_All, nullptr);
            if (Case == 8 && Frame == 5) Target->SetActorLocation(FVector(1000, Y + 250, 90));
            if (Case == 9 && Charge->IsDirectionLocked() && IsValid(Target)) Target->Destroy();
            if (Case <= 3 && Charge->IsDirectionLocked() && !bDodged)
            {
                FrozenEnd = Charge->LockedEndLocation;
                Target->SetActorLocation(FVector(1000, Y + 500, 90));
                bDodged = true;
            }
            if (Case == 4 && Frame == 5)
            {
                UBTTask_ChargeRun* Task = NewObject<UBTTask_ChargeRun>();
                Task->ActiveCharge = Charge;
                Task->ActiveRunId = Charge->GetRunId();
                UBehaviorTreeComponent* BT = NewObject<UBehaviorTreeComponent>(AI);
                TestEqual(TEXT("Task abort completes"), Task->AbortTask(*BT, nullptr), EBTNodeResult::Aborted);
            }
            if (Case == 6 && Frame == 5) Target->Destroy();
            Move->TickComponent(Dt, LEVELTICK_All, nullptr);
        }
        TestFalse(TEXT("Run terminates"), Charge->IsCharging());
        TestTrue(TEXT("Rotation settings restored"), Move->bOrientRotationToMovement);
        TestTrue(TEXT("Horizontal exit velocity stopped"), Move->Velocity.Size2D() < 1.f);
        if (Case <= 2)
        {
            TestTrue(TEXT("Dodge window reached"), bDodged);
            TestTrue(TEXT("Locked destination stays unchanged"), Charge->LockedEndLocation.Equals(FrozenEnd));
            TestTrue(TEXT("Does not follow dodge sideways"), FMath::Abs(C->GetActorLocation().Y - Y) < 1.f);
            TestTrue(FString::Printf(TEXT("Fixed endpoint at rate case %d (%.2f)"), Case, C->GetActorLocation().X),
                FMath::IsNearlyEqual(C->GetActorLocation().X, 1300.f, 3.f));
            TestEqual(TEXT("Completed"), Charge->LastEndReason, EChargeRunEndReason::Completed);
        }
        if (Case == 3) TestEqual(TEXT("Wall collision"), Charge->LastEndReason, EChargeRunEndReason::HitObstacle);
        if (Case == 4) TestEqual(TEXT("Abort cancels run"), Charge->LastEndReason, EChargeRunEndReason::Cancelled);
        if (Case == 5) TestEqual(TEXT("Timeout"), Charge->LastEndReason, EChargeRunEndReason::TimedOut);
        if (Case == 6) TestEqual(TEXT("Target lost before lock"), Charge->LastEndReason, EChargeRunEndReason::TargetLost);
        if (Case == 7) TestEqual(TEXT("Blocking target collision"), Charge->LastEndReason, EChargeRunEndReason::HitTarget);
        if (Case == 8)
        {
            TestEqual(TEXT("Tracks moving target before lock"), Charge->LastEndReason, EChargeRunEndReason::Completed);
            TestTrue(TEXT("Updates target snapshot before lock"), FMath::IsNearlyEqual(Charge->LockedTargetLocation.Y, Y + 250.f, 1.f));
            TestTrue(TEXT("Turns while tracking"), C->GetActorLocation().Y > Y + 100.f);
        }
        if (Case == 9) TestEqual(TEXT("Target loss after lock does not cancel"), Charge->LastEndReason, EChargeRunEndReason::Completed);
        C->Destroy(); AI->Destroy();
        if (IsValid(Target)) Target->Destroy();
        if (Wall) Wall->Destroy();
        Floor->Destroy();
    }
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}
#endif
