#include "ThrowSpawnLibrary.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "DrawDebugHelpers.h"

bool UThrowSpawnLibrary::FindSafeThrowSpawn(const UObject* WorldContextObject, AActor* Thrower,
    FVector ThrowOrigin, FVector ThrowDirection, float SpawnDistance, float ProjectileRadius,
    TEnumAsByte<ECollisionChannel> TraceChannel, const TArray<AActor*>& ActorsToIgnore,
    FVector& SpawnLocation, float SafetyMargin, bool bDrawDebug)
{
    SpawnLocation = FVector::ZeroVector;
    UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject,
        EGetWorldErrorMode::ReturnNull) : nullptr;
    if (!World || ThrowOrigin.ContainsNaN() || ThrowDirection.ContainsNaN()
        || !FMath::IsFinite(SpawnDistance) || SpawnDistance <= 0.f
        || !FMath::IsFinite(ProjectileRadius) || ProjectileRadius <= 0.f
        || !FMath::IsFinite(SafetyMargin) || SafetyMargin < 0.f
        || TraceChannel.GetValue() >= ECC_MAX)
    {
        return false;
    }
    const FVector Direction = ThrowDirection.GetSafeNormal();
    const float Radius = ProjectileRadius + SafetyMargin;
    if (Direction.IsNearlyZero() || !FMath::IsFinite(Radius)) return false;

    FCollisionQueryParams DestinationParams(SCENE_QUERY_STAT(FindSafeThrowSpawn), false);
    for (AActor* Ignored : ActorsToIgnore)
    {
        // Never allow the caller to accidentally exclude the thrower from the final check.
        if (IsValid(Ignored) && Ignored != Thrower) DestinationParams.AddIgnoredActor(Ignored);
    }
    FCollisionQueryParams PathParams = DestinationParams;
    if (IsValid(Thrower)) PathParams.AddIgnoredActor(Thrower);
    const FCollisionShape Shape = FCollisionShape::MakeSphere(Radius);
    const ECollisionChannel Channel = TraceChannel.GetValue();
    if (World->OverlapBlockingTestByChannel(ThrowOrigin, FQuat::Identity, Channel, Shape, PathParams))
    {
        if (bDrawDebug) DrawDebugSphere(World, ThrowOrigin, Radius, 24, FColor::Red, false, 2.f);
        return false;
    }

    const FVector End = ThrowOrigin + Direction * SpawnDistance;
    FHitResult Hit;
    const bool bHit = World->SweepSingleByChannel(Hit, ThrowOrigin, End, FQuat::Identity,
        Channel, Shape, PathParams);
    if (bHit && Hit.bStartPenetrating) return false;
    // Hit.Location already includes the swept radius; ImpactPoint is on the obstacle.
    const float Distance = bHit ? FMath::Max(0.f, Hit.Distance - 1.f) : SpawnDistance;
    const FVector Candidate = ThrowOrigin + Direction * Distance;
    const bool bSafe = Distance > KINDA_SMALL_NUMBER && !World->OverlapBlockingTestByChannel(
        Candidate, FQuat::Identity, Channel, Shape, DestinationParams);
    if (bDrawDebug)
    {
        DrawDebugLine(World, ThrowOrigin, End, FColor::Yellow, false, 2.f);
        DrawDebugSphere(World, Candidate, Radius, 24, bSafe ? FColor::Green : FColor::Red, false, 2.f);
    }
    if (bSafe) SpawnLocation = Candidate;
    return bSafe;
}
