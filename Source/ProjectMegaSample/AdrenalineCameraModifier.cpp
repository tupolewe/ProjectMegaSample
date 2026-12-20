#include "AdrenalineCameraModifier.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

UAdrenalineCameraModifier::UAdrenalineCameraModifier()
{
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
        TEXT("/Game/VFXy_Klaudii/Adrenaline/M_PP_Adrenaline.M_PP_Adrenaline"));
    PulseMaterial = Material.Object;
}

void UAdrenalineCameraModifier::PlayAdrenalinePulse(APawn* Player, float Intensity, float Duration,
    float Blur, FLinearColor Tint, float LightBoost)
{
    if (!IsValid(Player) || !FMath::IsFinite(Intensity) || !FMath::IsFinite(Duration) ||
        !FMath::IsFinite(Blur) || !FMath::IsFinite(LightBoost) || Intensity <= 0.f || Duration <= 0.f)
    {
        return;
    }
    APlayerController* PC = Cast<APlayerController>(Player->GetController());
    if (!PC || !PC->IsLocalController() || !PC->PlayerCameraManager || PC->GetViewTarget() != Player) return;

    APlayerCameraManager* Camera = PC->PlayerCameraManager;
    auto* Modifier = Cast<UAdrenalineCameraModifier>(Camera->FindCameraModifierByClass(StaticClass()));
    if (!Modifier)
    {
        Modifier = Cast<UAdrenalineCameraModifier>(Camera->AddNewCameraModifier(StaticClass()));
    }
    if (!Modifier) return;
    if (!Modifier->PulseInstance && Modifier->PulseMaterial)
    {
        Modifier->PulseInstance = UMaterialInstanceDynamic::Create(Modifier->PulseMaterial, Modifier);
    }
    if (!Modifier->PulseInstance)
    {
        Modifier->DisableModifier(true);
        return;
    }

    Modifier->SourcePlayer = Player;
    Modifier->PulseDuration = FMath::Clamp(Duration, .15f, 5.f);
    Modifier->Strength = FMath::Min(Intensity, 1.f);
    Modifier->StartTime = Player->GetWorld()->GetTimeSeconds();
    Modifier->PulseInstance->SetScalarParameterValue(TEXT("Blur"), FMath::Clamp(Blur, 0.f, 2.f));
    Modifier->PulseInstance->SetScalarParameterValue(TEXT("LightBoost"), FMath::Clamp(LightBoost, 0.f, 2.f));
    Modifier->PulseInstance->SetVectorParameterValue(TEXT("Tint"), Tint.GetClamped());
    Modifier->EnableModifier();
}

void UAdrenalineCameraModifier::ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight,
    FPostProcessSettings& PostProcessSettings)
{
    PostProcessBlendWeight = 0.f;
    if (!SourcePlayer.IsValid() || !PulseInstance || !CameraOwner ||
        CameraOwner->GetViewTarget() != SourcePlayer.Get())
    {
        DisableModifier(true);
        return;
    }

    const float T = (CameraOwner->GetWorld()->GetTimeSeconds() - StartTime) / PulseDuration;
    if (T >= 1.f || T < 0.f)
    {
        DisableModifier(true);
        return;
    }
    // Fast onset, then a short drop in brightness and a softer colour tail.
    const float Attack = FMath::SmoothStep(0.f, .075f, T);
    const float Flash = 1.f - FMath::SmoothStep(.075f, .34f, T);
    const float Tail = 1.f - FMath::SmoothStep(.12f, 1.f, T);
    PulseInstance->SetScalarParameterValue(TEXT("Pulse"), Strength * Attack * (.53f * Flash + .47f * Tail));
    PostProcessSettings.WeightedBlendables.Array.Emplace(1.f, PulseInstance.Get());
    PostProcessBlendWeight = 1.f;
}
