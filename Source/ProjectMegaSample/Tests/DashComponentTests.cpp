#if WITH_DEV_AUTOMATION_TESTS
#include "../DashComponent.h"
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AIController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDashMovementTest, "ProjectMegaSample.Movement.Dash",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDashMovementTest::RunTest(const FString&)
{
    const UWorld::InitializationValues Settings = UWorld::InitializationValues().AllowAudioPlayback(false)
        .CreateNavigation(false).CreateAISystem(false).CreateFXSystem(false).EnableTraceCollision(true);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
    if (!TestNotNull(TEXT("Test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    for (int32 Case = 0; Case < 7; ++Case)
    {
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        ACharacter* C = World->SpawnActor<ACharacter>(FVector(0, Case * 1000, 100), FRotator::ZeroRotator, Spawn);
        AAIController* Controller = World->SpawnActor<AAIController>();
        Controller->Possess(C);
        C->DispatchBeginPlay();
        UDashComponent* Dash = NewObject<UDashComponent>(C);
        Dash->RegisterComponent();
        if (!Dash->HasBegunPlay()) Dash->BeginPlay();
        UCharacterMovementComponent* Move = C->GetCharacterMovement();
        if (!Move->HasBeenInitialized()) Move->InitializeComponent();
        Move->SetUpdatedComponent(C->GetCapsuleComponent());
        Move->SetMovementMode(MOVE_Falling);
        Move->GravityScale = 0.f;
        Move->Activate();
        AddInfo(FString::Printf(TEXT("Setup owner=%d move=%d active=%d falling=%d root=%d cooldown=%f"),
            Dash->Character.IsValid(), Dash->Movement.IsValid(), Move->IsActive(), Move->IsFalling(),
            Move->HasRootMotionSources(), Dash->GetCooldownRemaining()));
        Move->Velocity = FVector(Case % 2 ? 600 : 0, 0, 0);
        TestFalse(TEXT("Air dash disabled by default"), Dash->TryStartDash(FVector::ForwardVector));
        Dash->bAllowAirDash = true;
        AActor* Floor = nullptr;
        if (Case >= 4)
        {
            Floor = World->SpawnActor<AActor>();
            UBoxComponent* Box = NewObject<UBoxComponent>(Floor);
            Floor->SetRootComponent(Box);
            Box->SetBoxExtent(FVector(2000, 300, 20));
            Box->SetCollisionProfileName(TEXT("BlockAll"));
            Box->RegisterComponent();
            Floor->SetActorLocation(FVector(0, Case * 1000, -20));
            Move->SetMovementMode(MOVE_Walking);
        }
        AActor* Wall = nullptr;
        if (Case == 3)
        {
            Wall = World->SpawnActor<AActor>();
            UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
            Wall->SetRootComponent(Box);
            Box->SetBoxExtent(FVector(20, 200, 200));
            Box->SetCollisionProfileName(TEXT("BlockAll"));
            Box->RegisterComponent();
            Wall->SetActorLocation(FVector(300, Case * 1000, 100));
        }
        TestTrue(TEXT("Start valid dash"), Dash->TryStartDash(FVector(10, 0, 0)));
        TestFalse(TEXT("Reject simultaneous dash"), Dash->TryStartDash(FVector::ForwardVector));
        const int32 Rate = Case >= 4 ? Case - 4 : Case;
        const float Dt = Rate == 0 ? 1.f / 30.f : Rate == 1 ? 1.f / 60.f : 1.f / 120.f;
        for (int32 Frame = 0; Frame < 120 && Dash->IsDashing(); ++Frame)
        {
            Move->TickComponent(Dt, LEVELTICK_All, nullptr);
            Dash->TickComponent(Dt, LEVELTICK_All, nullptr);
        }
        TestFalse(TEXT("Dash terminates"), Dash->IsDashing());
        if (Case != 3)
            TestTrue(FString::Printf(TEXT("Fixed distance at case %d (actual %.2f)"), Case, C->GetActorLocation().X),
                FMath::IsNearlyEqual(C->GetActorLocation().X, 600.0, 2.0));
        else
            TestTrue(TEXT("Stops before wall"), C->GetActorLocation().X > 100 && C->GetActorLocation().X < 280);
        TestTrue(TEXT("No excessive exit speed"), Move->Velocity.Size2D() <= Move->GetMaxSpeed() + 1.f);
        TestTrue(TEXT("Cooldown active"), Dash->GetCooldownRemaining() > 0);
        TestFalse(TEXT("Cooldown prevents restart"), Dash->TryStartDash(FVector::ForwardVector));
        if (Wall) Wall->Destroy();
        if (Floor) Floor->Destroy();
        C->Destroy();
        Controller->Destroy();
    }
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}
#endif
