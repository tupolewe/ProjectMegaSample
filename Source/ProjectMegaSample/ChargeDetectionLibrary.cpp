#include "ChargeDetectionLibrary.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "DrawDebugHelpers.h"

bool UChargeDetectionLibrary::FindObstacleBehindChargeTarget(const UObject* WorldContextObject,
    AActor* Attacker, AActor* Target, FChargeObstacleResult& Result,
    const TArray<AActor*>& ActorsToIgnore, float MaxDistanceBehindTarget, float TraceRadius,
    float TraceHeightOffset, TEnumAsByte<ECollisionChannel> TraceChannel,
    FName RequiredObstacleTag, float MinFacingDot, float MaxWallNormalZ, bool bDrawDebug)
{
    Result = FChargeObstacleResult();
    UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject,
        EGetWorldErrorMode::ReturnNull) : nullptr;
    if (!World || !IsValid(Attacker) || !IsValid(Target) || Attacker == Target
        || Attacker->GetWorld() != World || Target->GetWorld() != World
        || !FMath::IsFinite(MaxDistanceBehindTarget) || MaxDistanceBehindTarget <= 0.f
        || !FMath::IsFinite(TraceRadius) || TraceRadius <= 0.f
        || !FMath::IsFinite(TraceHeightOffset) || !FMath::IsFinite(MinFacingDot)
        || MinFacingDot < 0.f || MinFacingDot > 1.f || !FMath::IsFinite(MaxWallNormalZ)
        || MaxWallNormalZ < 0.f || MaxWallNormalZ > 1.f || TraceChannel.GetValue() >= ECC_MAX)
    {
        return false;
    }
    const FVector TargetLocation = Target->GetActorLocation();
    const FVector AttackerLocation = Attacker->GetActorLocation();
    if (TargetLocation.ContainsNaN() || AttackerLocation.ContainsNaN()) return false;
    const FVector Direction = (TargetLocation - AttackerLocation).GetSafeNormal2D();
    if (Direction.IsNearlyZero()) return false;
    const FVector Start = TargetLocation + FVector(0, 0, TraceHeightOffset);
    const FVector End = Start + Direction * MaxDistanceBehindTarget;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ChargeObstacle), false);
    Params.AddIgnoredActor(Attacker);
    Params.AddIgnoredActor(Target);
    for (AActor* Ignored : ActorsToIgnore)
    {
        if (IsValid(Ignored)) Params.AddIgnoredActor(Ignored);
    }
    const FCollisionShape Shape = FCollisionShape::MakeSphere(TraceRadius);
    const ECollisionChannel Channel = TraceChannel.GetValue();
    if (World->OverlapBlockingTestByChannel(Start, FQuat::Identity, Channel, Shape, Params))
    {
        if (bDrawDebug) DrawDebugSphere(World, Start, TraceRadius, 24, FColor::Red, false, 1.f);
        return false;
    }
    FHitResult Hit;
    const bool bHit = World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, Channel, Shape, Params);
    const float Distance = bHit ? FVector::DotProduct(Hit.ImpactPoint - Start, Direction) : 0.f;
    const bool bAccepted = bHit && !Hit.bStartPenetrating && IsValid(Hit.GetActor())
        && Distance > 0.f && Distance <= MaxDistanceBehindTarget
        && FMath::Abs(Hit.ImpactNormal.Z) <= MaxWallNormalZ
        && FVector::DotProduct(Hit.ImpactNormal, -Direction) >= MinFacingDot
        && (RequiredObstacleTag.IsNone() || Hit.GetActor()->ActorHasTag(RequiredObstacleTag));
    if (bDrawDebug)
    {
        DrawDebugDirectionalArrow(World, Start, End, 25.f, bAccepted ? FColor::Green : FColor::Red, false, 1.f);
        DrawDebugSphere(World, bHit ? Hit.Location : End, TraceRadius, 24,
            bAccepted ? FColor::Green : FColor::Red, false, 1.f);
        if (bHit) DrawDebugPoint(World, Hit.ImpactPoint, 12.f, FColor::Yellow, false, 1.f);
    }
    if (!bAccepted) return false;
    Result.ObstacleActor = Hit.GetActor();
    Result.ObstacleLocation = Hit.ImpactPoint;
    Result.ObstacleNormal = Hit.ImpactNormal;
    Result.ChargeDirection = Direction;
    Result.DistanceToObstacle = Distance;
    return true;
}
