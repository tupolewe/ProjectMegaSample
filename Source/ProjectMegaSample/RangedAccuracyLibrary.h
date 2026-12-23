#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RangedAccuracyLibrary.generated.h"

UCLASS()
class PROJECTMEGASAMPLE_API URangedAccuracyLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    /** Hit probability at shot time, without rolling a random number. Invalid actors return zero.
     * @param TargetSpeed Horizontal speed in cm/s.
     * @param LateralSpeed Horizontal speed across the attacker's line of sight in cm/s.
     * @param BaseAccuracy Point-blank probability against a stationary target (0 to 1).
     * @param MinAccuracy Lower limit for valid shots, capped at Base Accuracy.
     * @param MaxTargetSpeed Effective speed in cm/s at which accuracy reaches its minimum.
     * @param DirectionInfluence 0 uses full horizontal speed, 1 uses only lateral speed.
     * @param DistanceInfluence Fraction of remaining accuracy above minimum lost at maximum distance.
     * @param MaxAccuracyDistance 3D distance in cm where the distance penalty saturates. Zero disables it.
     */
    UFUNCTION(BlueprintPure, Category="Combat|Ranged", meta=(ReturnDisplayName="Final Accuracy"))
    static float CalculateRangedAccuracy(const AActor* Attacker, const AActor* Target,
        float& TargetSpeed, float& LateralSpeed, float BaseAccuracy = 0.95f, float MinAccuracy = 0.15f,
        float MaxTargetSpeed = 1200.f, float DirectionInfluence = 0.8f,
        float DistanceInfluence = 0.3f, float MaxAccuracyDistance = 3000.f);
};
