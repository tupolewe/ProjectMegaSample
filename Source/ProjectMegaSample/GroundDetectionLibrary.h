#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GroundDetectionLibrary.generated.h"

USTRUCT(BlueprintType)
struct PROJECTMEGASAMPLE_API FGroundDetectionResult
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Ground Detection")
    TObjectPtr<AActor> GroundActor = nullptr;

    UPROPERTY(BlueprintReadOnly, Category="Ground Detection")
    FVector GroundLocation = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category="Ground Detection")
    FVector GroundNormal = FVector::ZeroVector;

    /** Vertical distance below feet in cm; zero for contacts slightly above feet. */
    UPROPERTY(BlueprintReadOnly, Category="Ground Detection")
    float DistanceBelowFeet = 0.f;
};

UCLASS()
class PROJECTMEGASAMPLE_API UGroundDetectionLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    /** Traces vertically down from above the feet. Characters use the bottom of their
     * capsule (including crouch/scale); other actors use their colliding bounds bottom.
     * Only the first blocking surface is checked. RequiredGroundTag is an Actor Tag,
     * not a component tag or Gameplay Tag. NAME_None accepts any qualifying floor.
     * Result is cleared on failure. Assumes world-Z gravity. Does not require grounded state.
     */
    UFUNCTION(BlueprintCallable, Category="Combat|Ground Detection", meta=(WorldContext="WorldContextObject",
        AutoCreateRefTerm="ActorsToIgnore", DisplayName="Find Ground Under Target",
        AdvancedDisplay="MinGroundNormalZ,bTraceComplex,bDrawDebug"))
    static bool FindGroundUnderTarget(const UObject* WorldContextObject, AActor* Target,
        FGroundDetectionResult& Result, const TArray<AActor*>& ActorsToIgnore,
        FName RequiredGroundTag = NAME_None, float MaxDistanceBelowFeet = 100.f,
        float TraceStartHeight = 20.f, TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility,
        float MinGroundNormalZ = 0.5f, bool bTraceComplex = false, bool bDrawDebug = false);
};
