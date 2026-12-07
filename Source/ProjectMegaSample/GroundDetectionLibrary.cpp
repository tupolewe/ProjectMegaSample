#include "GroundDetectionLibrary.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

bool UGroundDetectionLibrary::FindGroundUnderTarget(const UObject* WorldContextObject,
    AActor* Target, FGroundDetectionResult& Result, const TArray<AActor*>& ActorsToIgnore,
    FName RequiredGroundTag, float MaxDistanceBelowFeet, float TraceStartHeight,
    TEnumAsByte<ECollisionChannel> TraceChannel, float MinGroundNormalZ,
    bool bTraceComplex, bool bDrawDebug)
{
    Result = FGroundDetectionResult();
    UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject,
        EGetWorldErrorMode::ReturnNull) : nullptr;
    if (!World || !IsValid(Target) || Target->GetWorld() != World
        || !FMath::IsFinite(MaxDistanceBelowFeet) || MaxDistanceBelowFeet <= 0.f
        || !FMath::IsFinite(TraceStartHeight) || TraceStartHeight < 0.f
        || !FMath::IsFinite(MinGroundNormalZ) || MinGroundNormalZ < 0.f || MinGroundNormalZ > 1.f
        || TraceChannel.GetValue() >= ECC_MAX)
    {
        return false;
    }

    FVector Feet;
    if (const ACharacter* Character = Cast<ACharacter>(Target))
    {
        const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
        // Vertical extent also accounts for a tilted capsule, although the trace stays world-down.
        const float Radius = Capsule->GetScaledCapsuleRadius();
        const float Height = Radius + (Capsule->GetScaledCapsuleHalfHeight() - Radius)
            * FMath::Abs(Capsule->GetUpVector().Z);
        Feet = Capsule->GetComponentLocation() - FVector(0, 0, Height);
    }
    else
    {
        FVector Origin, Extent;
        Target->GetActorBounds(true, Origin, Extent);
        Feet = Origin - FVector(0, 0, Extent.Z);
    }
    if (Feet.ContainsNaN()) return false;
    const FVector Start = Feet + FVector(0, 0, TraceStartHeight);
    const FVector End = Feet - FVector(0, 0, MaxDistanceBelowFeet);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(GroundUnderTarget), bTraceComplex);
    Params.AddIgnoredActor(Target);
    for (AActor* Ignored : ActorsToIgnore)
    {
        if (IsValid(Ignored)) Params.AddIgnoredActor(Ignored);
    }
    FHitResult Hit;
    const bool bHit = World->LineTraceSingleByChannel(Hit, Start, End, TraceChannel, Params);
    const bool bAccepted = bHit && !Hit.bStartPenetrating && IsValid(Hit.GetActor())
        && Hit.ImpactNormal.Z >= MinGroundNormalZ
        && (RequiredGroundTag.IsNone() || Hit.GetActor()->ActorHasTag(RequiredGroundTag));
    if (bDrawDebug)
    {
        DrawDebugDirectionalArrow(World, Start, End, 15.f,
            bAccepted ? FColor::Green : FColor::Red, false, 1.f);
        if (bHit) DrawDebugPoint(World, Hit.ImpactPoint, 12.f, FColor::Yellow, false, 1.f);
    }
    if (!bAccepted) return false;
    Result.GroundActor = Hit.GetActor();
    Result.GroundLocation = Hit.ImpactPoint;
    Result.GroundNormal = Hit.ImpactNormal;
    Result.DistanceBelowFeet = FMath::Max(0.f, static_cast<float>(Feet.Z - Hit.ImpactPoint.Z));
    return true;
}
