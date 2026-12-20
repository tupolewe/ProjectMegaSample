#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "AdrenalineCameraModifier.generated.h"

class APawn;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/** One reusable, local post-process layer for the moment healing takes effect. */
UCLASS(NotBlueprintable)
class PROJECTMEGASAMPLE_API UAdrenalineCameraModifier : public UCameraModifier
{
    GENERATED_BODY()

public:
    UAdrenalineCameraModifier();

    /** Trigger after applying health. Duration is in seconds. Set Blur to zero for a colour-only pulse. */
    UFUNCTION(BlueprintCallable, Category="VFX|Healing", meta=(DefaultToSelf="Player",
        DisplayName="Play Adrenaline Pulse", AdvancedDisplay="Tint,LightBoost"))
    static void PlayAdrenalinePulse(APawn* Player, float Intensity = 1.f, float Duration = 1.15f,
        float Blur = 1.f, FLinearColor Tint = FLinearColor(0.23f, 1.f, 0.75f, 1.f), float LightBoost = 1.f);

protected:
    virtual void ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight,
        FPostProcessSettings& PostProcessSettings) override;

private:
    UPROPERTY()
    TObjectPtr<UMaterialInterface> PulseMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> PulseInstance;

    TWeakObjectPtr<APawn> SourcePlayer;
    double StartTime = 0.;
    float PulseDuration = 1.f;
    float Strength = 0.f;
};
