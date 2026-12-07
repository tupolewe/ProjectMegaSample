#if WITH_DEV_AUTOMATION_TESTS
#include "../GroundDetectionLibrary.h"
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGroundDetectionTest, "ProjectMegaSample.Combat.GroundDetection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGroundDetectionTest::RunTest(const FString&)
{
    const UWorld::InitializationValues Settings = UWorld::InitializationValues().AllowAudioPlayback(false)
        .CreateNavigation(false).CreateAISystem(false).CreateFXSystem(false).EnableTraceCollision(true);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
        ERHIFeatureLevel::Num, &Settings);
    if (!TestNotNull(TEXT("World"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto MakeFloor = [World](float Top)
    {
        AActor* Actor = World->SpawnActor<AActor>();
        UBoxComponent* Box = NewObject<UBoxComponent>(Actor);
        Actor->SetRootComponent(Box);
        Box->SetBoxExtent(FVector(300, 300, 10));
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->RegisterComponent();
        Actor->SetActorLocation(FVector(0, 0, Top - 10));
        return Actor;
    };
    ACharacter* Target = World->SpawnActor<ACharacter>();
    Target->GetCapsuleComponent()->SetCapsuleSize(30, 90);
    Target->SetActorLocation(FVector(0, 0, 95));
    FGroundDetectionResult Result;
    TArray<AActor*> Ignore;
    auto Query = [&]()
    {
        return UGroundDetectionLibrary::FindGroundUnderTarget(World, Target, Result,
            Ignore, TEXT("ObjectThrow"), 50.f, 20.f, ECC_Visibility);
    };
    TestFalse(TEXT("No ground"), Query());
    AActor* Floor = MakeFloor(0);
    TestFalse(TEXT("Untagged ground rejected"), Query());
    Floor->Tags.Add(TEXT("ObjectThrow"));
    TestTrue(TEXT("Tagged ground under capsule feet"), Query());
    TestTrue(TEXT("Correct floor and foot-relative distance"), Result.GroundActor == Floor
        && FMath::IsNearlyEqual(Result.DistanceBelowFeet, 5.f, .1f));
    Target->GetCapsuleComponent()->SetCapsuleHalfHeight(45);
    Target->SetActorLocation(FVector(0, 0, 50));
    TestTrue(TEXT("Shortened capsule keeps correct foot origin"), Query());
    TestTrue(TEXT("Short capsule distance"), FMath::IsNearlyEqual(Result.DistanceBelowFeet, 5.f, .1f));
    AActor* Blocker = MakeFloor(10);
    TestFalse(TEXT("Does not see tagged floor through untagged platform"), Query());
    TestTrue(TEXT("Failure clears previous result"), Result.GroundActor == nullptr);
    Ignore.Add(Blocker);
    TestTrue(TEXT("Explicit ignore list"), Query());
    Target->SetActorLocation(FVector(0, 0, 200));
    TestFalse(TEXT("Ground beyond foot-relative range"), Query());
    TestFalse(TEXT("Invalid target"), UGroundDetectionLibrary::FindGroundUnderTarget(
        World, nullptr, Result, Ignore));
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}
#endif
