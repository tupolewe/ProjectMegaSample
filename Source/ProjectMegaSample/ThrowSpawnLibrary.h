#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ThrowSpawnLibrary.generated.h"

/** Collision queries only; never spawns, destroys or changes actors. */
UCLASS()
class PROJECTMEGASAMPLE_API UThrowSpawnLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    /** Finds a sphere centre along the release direction without crossing a blocking obstacle.
     * Radius must enclose the projectile's FINAL scaled collision, including any pivot offset.
     * Start must be clear of world geometry. Thrower is ignored along the path but checked at
     * the destination. ActorsToIgnore is intended for the held visual, not world obstacles.
     * The channel must block everything that blocks the projectile (including the thrower).
     * Returns false with a zero location if no safe point exists. Does not validate the flight arc.
     */
    UFUNCTION(BlueprintCallable, Category="Combat|Throw", meta=(WorldContext="WorldContextObject",
        AutoCreateRefTerm="ActorsToIgnore", DisplayName="Find Safe Throw Spawn",
        AdvancedDisplay="SafetyMargin,bDrawDebug"))
    static bool FindSafeThrowSpawn(const UObject* WorldContextObject, AActor* Thrower,
        FVector ThrowOrigin, FVector ThrowDirection, float SpawnDistance, float ProjectileRadius,
        TEnumAsByte<ECollisionChannel> TraceChannel, const TArray<AActor*>& ActorsToIgnore,
        FVector& SpawnLocation, float SafetyMargin = 3.f, bool bDrawDebug = false);
};
