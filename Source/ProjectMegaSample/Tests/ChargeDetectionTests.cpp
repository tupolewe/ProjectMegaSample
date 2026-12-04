#if WITH_DEV_AUTOMATION_TESTS
#include "../ChargeDetectionLibrary.h"
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Actor.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChargeDetectionTest, "ProjectMegaSample.Combat.ChargeObstacle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FChargeDetectionTest::RunTest(const FString&)
{
    const UWorld::InitializationValues Settings = UWorld::InitializationValues().AllowAudioPlayback(false)
        .CreateNavigation(false).CreateAISystem(false).CreateFXSystem(false).EnableTraceCollision(true);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
        ERHIFeatureLevel::Num, &Settings);
    if (!TestNotNull(TEXT("World"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto MakeBox = [World](FVector Position, FVector Extent)
    {
        AActor* Actor = World->SpawnActor<AActor>();
        UBoxComponent* Box = NewObject<UBoxComponent>(Actor);
        Actor->SetRootComponent(Box);
        Box->SetBoxExtent(Extent);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->RegisterComponent();
        Actor->SetActorLocation(Position);
        return Actor;
    };
    AActor* Attacker = MakeBox(FVector(-500, 0, 100), FVector(30));
    AActor* Target = MakeBox(FVector(0, 0, 100), FVector(30));
    FChargeObstacleResult Result;
    TArray<AActor*> Ignore;
    auto Query = [&](FName Tag = NAME_None)
    {
        return UChargeDetectionLibrary::FindObstacleBehindChargeTarget(World, Attacker, Target,
            Result, Ignore, 400.f, 40.f, 0.f, ECC_Visibility, Tag);
    };
    TestFalse(TEXT("No obstacle; ignores attacker and target"), Query());
    AActor* Wall = MakeBox(FVector(250, 0, 100), FVector(10, 200, 200));
    TestTrue(TEXT("Wall behind target"), Query());
    TestTrue(TEXT("Correct obstacle"), Result.ObstacleActor == Wall);
    TestTrue(TEXT("Horizontal direction"), Result.ChargeDirection.Equals(FVector::ForwardVector));
    TestTrue(TEXT("Distance to surface, not sphere centre"), FMath::IsNearlyEqual(Result.DistanceToObstacle, 240.f, .1f));
    TestFalse(TEXT("Required actor tag"), Query(TEXT("ChargeBreakable")));
    TestTrue(TEXT("Failure clears previous result"), Result.ObstacleActor == nullptr && Result.ChargeDirection.IsZero());
    Wall->Tags.Add(TEXT("ChargeBreakable"));
    TestTrue(TEXT("Accept tagged wall"), Query(TEXT("ChargeBreakable")));
    Wall->SetActorLocation(FVector(-250, 0, 100));
    TestFalse(TEXT("Wall between attacker and player is not behind target"), Query());
    Wall->SetActorLocation(FVector(250, 300, 100));
    TestFalse(TEXT("Wall off the charge line"), Query());
    Wall->SetActorLocation(FVector(430, 0, 100));
    TestFalse(TEXT("Sphere radius cannot extend configured distance"), Query());
    Wall->SetActorLocation(FVector(0, 0, 100));
    TestFalse(TEXT("Initial penetration rejected"), Query());
    Wall->Destroy();
    AActor* Step = MakeBox(FVector(250, 0, 10), FVector(20, 200, 10));
    TestFalse(TEXT("Low step below torso ignored"), Query());
    Step->Destroy();
    Wall = MakeBox(FVector(250, 0, 100), FVector(10, 200, 200));
    AActor* Blocker = MakeBox(FVector(120, 0, 100), FVector(10, 200, 200));
    Wall->Tags.Add(TEXT("ChargeBreakable"));
    TestFalse(TEXT("Does not look through untagged blocker"), Query(TEXT("ChargeBreakable")));
    Ignore.Add(Blocker);
    TestTrue(TEXT("Explicit ignore list"), Query(TEXT("ChargeBreakable")));
    Target->SetActorLocation(Attacker->GetActorLocation());
    TestFalse(TEXT("Zero horizontal direction"), Query());
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}
#endif
