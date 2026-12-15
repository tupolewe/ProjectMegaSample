#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/HitResult.h"
#include "BloodImpactSubsystem.generated.h"

class UDecalComponent;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/** Per-world budget for cosmetic blood bursts and temporary surface stains. */
UCLASS()
class PROJECTMEGASAMPLE_API UBloodImpactSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    UBloodImpactSubsystem();
    virtual void Deinitialize() override;

    /** Call once on a confirmed character hit. Amount 0 disables the effect, 1 is normal, 2 is maximum.
     * StainDiameter is in cm. Set it or StainLifetime to 0 for spray only.
     * Direction is world space. If zero, use the trace direction or the inverse impact normal. */
    UFUNCTION(BlueprintCallable, Category="VFX|Blood", meta=(WorldContext="WorldContextObject",
        DisplayName="Spawn Blood Impact", AdvancedDisplay="StainLifetime,Direction"))
    static void SpawnBloodImpact(const UObject* WorldContextObject, const FHitResult& Hit,
        float BloodAmount = 1.f, float StainDiameter = 55.f, float StainLifetime = 15.f,
        FVector Direction = FVector::ZeroVector);

private:
    void Spray(const FVector& Point, const FVector& Direction, int32 Count);
    void Stain(const FHitResult& Hit, float Diameter, float Lifetime);

    UPROPERTY()
    TObjectPtr<UStaticMesh> SprayMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> StainMaterial;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Sprays;

    TArray<FTimerHandle> HideTimers;
    TArray<TWeakObjectPtr<UDecalComponent>> Stains;
    TArray<uint8> WallStainTiles;
    TArray<uint8> FloorStainTiles;
    int32 LastStainTile = INDEX_NONE;
    int32 NextSpray = 0;
    int32 NextStain = 0;
};

