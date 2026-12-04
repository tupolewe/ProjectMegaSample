#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ChargeDetectionLibrary.generated.h"

USTRUCT(BlueprintType)
struct PROJECTMEGASAMPLE_API FChargeObstacleResult
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Charge")
    TObjectPtr<AActor> ObstacleActor = nullptr;

    UPROPERTY(BlueprintReadOnly, Category="Charge")
    FVector ObstacleLocation = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category="Charge")
    FVector ObstacleNormal = FVector::ZeroVector;

    /** Horizontal direction from attacker to target. */
    UPROPERTY(BlueprintReadOnly, Category="Charge")
    FVector ChargeDirection = FVector::ZeroVector;

    /** Distance along ChargeDirection from target centre to obstacle contact, in cm. */
    UPROPERTY(BlueprintReadOnly, Category="Charge")
    float DistanceToObstacle = 0.f;
};

UCLASS()
class PROJECTMEGASAMPLE_API UChargeDetectionLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    /** Detects the first blocking wall-like surface BEHIND the target relative to the attacker.
     * Does NOT check attacker distance, navigation, height difference, or the approach corridor.
     * TraceHeightOffset is relative to Target actor origin (character origin is capsule centre).
     * TraceRadius is a torso-level probe, not the full character capsule; low steps are excluded
     * by placing the probe above them. RequiredObstacleTag checks Actor Tags, not Gameplay Tags.
     * An initial penetration is rejected. Unqualified blockers are never traced through.
     * Result is cleared on failure. No actors or Blackboard values are modified.
     */
    UFUNCTION(BlueprintCallable, Category="Combat|Charge", meta=(WorldContext="WorldContextObject",
        AutoCreateRefTerm="ActorsToIgnore", DisplayName="Find Obstacle Behind Charge Target",
        AdvancedDisplay="RequiredObstacleTag,MinFacingDot,MaxWallNormalZ,bDrawDebug"))
    static bool FindObstacleBehindChargeTarget(const UObject* WorldContextObject,
        AActor* Attacker, AActor* Target, FChargeObstacleResult& Result,
        const TArray<AActor*>& ActorsToIgnore, float MaxDistanceBehindTarget = 400.f,
        float TraceRadius = 40.f, float TraceHeightOffset = 0.f,
        TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility,
        FName RequiredObstacleTag = NAME_None, float MinFacingDot = 0.5f,
        float MaxWallNormalZ = 0.5f, bool bDrawDebug = false);
};
