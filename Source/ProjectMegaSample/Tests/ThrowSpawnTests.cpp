#if WITH_DEV_AUTOMATION_TESTS
#include "../ThrowSpawnLibrary.h"
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Actor.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThrowSpawnTest, "ProjectMegaSample.Combat.SafeThrowSpawn",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FThrowSpawnTest::RunTest(const FString&)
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
    FVector Result;
    TArray<AActor*> Ignore;
    auto Query = [&](FVector Origin, FVector Direction, AActor* Thrower = nullptr)
    {
        return UThrowSpawnLibrary::FindSafeThrowSpawn(World, Thrower, Origin, Direction,
            200.f, 20.f, ECC_Visibility, Ignore, Result, 3.f);
    };
    TestTrue(TEXT("Empty space"), Query(FVector::ZeroVector, FVector(10, 0, 0)));
    TestTrue(TEXT("Normalizes direction"), Result.Equals(FVector(200, 0, 0), .1f));
    TestFalse(TEXT("Rejects zero direction"), Query(FVector::ZeroVector, FVector::ZeroVector));
    TestTrue(TEXT("Failure clears output"), Result.IsZero());
    AActor* Wall = MakeBox(FVector(120, 0, 0), FVector(10, 200, 200));
    TestTrue(TEXT("Stops before wall"), Query(FVector::ZeroVector, FVector::ForwardVector));
    TestTrue(TEXT("Keeps whole sphere before wall"), Result.X > 0 && Result.X + 23.f < 110.f);
    TestFalse(TEXT("Rejects origin inside wall"), Query(FVector(120, 0, 0), FVector::ForwardVector));
    Wall->Destroy();
    AActor* Floor = MakeBox(FVector(0, 0, -20), FVector(500, 500, 20));
    TestTrue(TEXT("Downward throw above platform"), Query(FVector(0, 0, 100), FVector(1, 0, -1)));
    TestTrue(TEXT("Sphere remains above platform"), Result.Z > 23.f);
    Floor->Destroy();
    AActor* Thrower = MakeBox(FVector::ZeroVector, FVector(300, 300, 300));
    TestFalse(TEXT("Destination cannot overlap thrower"), Query(FVector::ZeroVector, FVector::ForwardVector, Thrower));
    Ignore.Add(Thrower);
    TestFalse(TEXT("Ignore list cannot bypass thrower safety"), Query(FVector::ZeroVector, FVector::ForwardVector, Thrower));
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}
#endif
