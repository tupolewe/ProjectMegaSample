#if WITH_DEV_AUTOMATION_TESTS
#include "../RangedAccuracyLibrary.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRangedAccuracyTest, "ProjectMegaSample.Combat.RangedAccuracy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRangedAccuracyTest::RunTest(const FString&)
{
    const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false)
        .CreateNavigation(false).CreateAISystem(false).CreateFXSystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
        ERHIFeatureLevel::Num, &Settings);
    if (!TestNotNull(TEXT("World"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    AActor* Shooter = World->SpawnActor<AActor>();
    AActor* Target = World->SpawnActor<AActor>();
    USceneComponent* Root = NewObject<USceneComponent>(Target);
    Target->SetRootComponent(Root);
    Root->RegisterComponent();
    Target->SetActorLocation(FVector(1500, 0, 0));
    float Speed, Lateral;
    auto Shot = [&](FVector Velocity, float Direction = .8f, float Range = .3f)
    {
        Root->ComponentVelocity = Velocity;
        return URangedAccuracyLibrary::CalculateRangedAccuracy(Shooter, Target, Speed, Lateral,
            .95f, .15f, 1200.f, Direction, Range);
    };
    TestEqual(TEXT("Stationary at half range"), Shot(FVector::ZeroVector), .83f, .0001f);
    TestEqual(TEXT("Jump alone"), Shot(FVector(0,0,800)), .83f, .0001f);
    TestEqual(TEXT("Approach"), Shot(FVector(-600,0,0)), .762f, .0001f);
    TestEqual(TEXT("Strafe"), Shot(FVector(0,600,0)), .49f, .0001f);
    Shot(FVector(300,-400,600));
    TestEqual(TEXT("Horizontal speed"), Speed, 500.f);
    TestEqual(TEXT("Lateral speed"), Lateral, 400.f);
    TestEqual(TEXT("Pure lateral mode"), Shot(FVector(600,0,0), 1.f, 0.f), .95f, .0001f);
    TestEqual(TEXT("Full speed mode"), Shot(FVector(600,0,0), 0.f, 0.f), .55f, .0001f);
    TestEqual(TEXT("Dash floor"), Shot(FVector(0,3000,0)), .15f, .0001f);
    Target->SetActorLocation(FVector(0,6000,0));
    TestEqual(TEXT("Range saturates"), Shot(FVector::ZeroVector), .71f, .0001f);
    TestEqual(TEXT("Crossing Y axis"), Shot(FVector(1200,0,0)), .15f, .0001f);
    TestEqual(TEXT("Invalid target"), URangedAccuracyLibrary::CalculateRangedAccuracy(
        Shooter, nullptr, Speed, Lateral), 0.f);
    TestEqual(TEXT("Cleared outputs"), Speed + Lateral, 0.f);
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
