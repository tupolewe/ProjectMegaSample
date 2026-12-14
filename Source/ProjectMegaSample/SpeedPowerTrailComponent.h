#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "SpeedPowerTrailComponent.generated.h"

class UMaterialInstanceDynamic;

USTRUCT(BlueprintType)
struct PROJECTMEGASAMPLE_API FSpeedPowerTrailSettings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trail")
    bool bEnabled = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trail", meta=(ClampMin="50", ClampMax="1500", Units="cm"))
    float Length = 520.f;

    /** Relative to the owner's capsule. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trail", meta=(ClampMin="0.2", ClampMax="3"))
    float WidthScale = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trail")
    FLinearColor CoreColor = FLinearColor(1.f, .51f, .115f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trail")
    FLinearColor TailColor = FLinearColor(1.f, .072f, .009f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trail", meta=(ClampMin="0", UIMax="12"))
    float Intensity = 3.2f;

    /** Set to zero to skip the refraction layer entirely. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trail", meta=(ClampMin="0", ClampMax="3"))
    float HeatDistortion = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trail", meta=(ClampMin="0", ClampMax="128"))
    int32 SparkCount = 64;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trail", meta=(ClampMin="0", ClampMax="1", Units="s"))
    float FadeTime = .22f;
};

/** One local, world-space wake. Samples after movement, then fades in place. */
UCLASS(Transient)
class USpeedPowerTrailComponent : public UProceduralMeshComponent
{
    GENERATED_BODY()

public:
    explicit USpeedPowerTrailComponent(const FObjectInitializer& ObjectInitializer);
    void StartTrail(const FSpeedPowerTrailSettings& Settings);
    void StopTrail();

protected:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
    void RecordPath();
    void RenderTrail(float Alpha);
    void BuildLayer(int32 Layer, float Alpha);

    UPROPERTY()
    TObjectPtr<UMaterialInterface> FireMaterial;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> HeatMaterial;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Fire;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Heat;

    struct FSample
    {
        FVector Point;
        FVector Forward;
        double Distance;
    };
    TArray<FSample> Path;
    TArray<FVector> Positions;
    TArray<FVector2D> UVs;
    TArray<int32> Indices;
    FSpeedPowerTrailSettings Style;
    float Radius = 0.f;
    float Height = 0.f;
    float Age = 0.f;
    float FadeElapsed = 0.f;
    bool bFading = false;
};
