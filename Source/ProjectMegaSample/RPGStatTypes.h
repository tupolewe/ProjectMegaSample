#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "RPGAttributesComponent.h"
#include "RPGStatTypes.generated.h"

UENUM(BlueprintType)
enum class ERPGStat : uint8
{
    MaxHealth,
    MaxStamina,
    StaminaRegenAmount,
    StaminaRegenInterval,
    BulletTimeRegenDelay,
    SprintDrainAmount,
    DashCost,
    GrapplingHookCost,
    BarrelPullCost,
    BarrelThrowCost,
    AirMeleeAttackCost,
    HealAmount,
    OverclockConversionRate,
    MeleeDamageMultiplier,
    ReloadSpeedMultiplier,
    RecoilMultiplier,
    HackingSpeedMultiplier,
    HackingCostMultiplier,
    DetectionRateMultiplier,
    NoiseRadiusMultiplier,
    StealthHeadshotMultiplier,
    Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class ERPGScalingOperation : uint8
{
    Add,
    /** 0.1 adds ten percent of the adjusted base for each level above one. */
    AddPercent
};

USTRUCT(BlueprintType)
struct PROJECTMEGASAMPLE_API FAttributeScalingRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG")
    ERPGAttribute Attribute = ERPGAttribute::Body;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG")
    ERPGStat Stat = ERPGStat::MaxHealth;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG")
    ERPGScalingOperation Operation = ERPGScalingOperation::Add;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG")
    float ValuePerLevel = 0.f;
};

/** Passive equipment bonus, independent of attribute level. */
USTRUCT(BlueprintType)
struct PROJECTMEGASAMPLE_API FRPGStatModifier
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RPG")
    ERPGStat Stat = ERPGStat::MaxHealth;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RPG")
    ERPGScalingOperation Operation = ERPGScalingOperation::Add;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RPG")
    float Value = 0.f;
};

/** Multipliers use 1 = neutral. Intervals are in seconds. Resource balances live in gameplay components. */
USTRUCT(BlueprintType)
struct PROJECTMEGASAMPLE_API FRPGCharacterStats
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float MaxHealth = 100.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float MaxStamina = 100.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float StaminaRegenAmount = 4.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float StaminaRegenInterval = 0.1f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float BulletTimeRegenDelay = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float SprintDrainAmount = 0.4f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float DashCost = 45.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float GrapplingHookCost = 50.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float BarrelPullCost = 50.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float BarrelThrowCost = 80.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float AirMeleeAttackCost = 70.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float HealAmount = 40.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float OverclockConversionRate = 0.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float MeleeDamageMultiplier = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float ReloadSpeedMultiplier = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float RecoilMultiplier = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float HackingSpeedMultiplier = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float HackingCostMultiplier = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float DetectionRateMultiplier = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float NoiseRadiusMultiplier = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG", meta=(ClampMin="0"))
    float StealthHeadshotMultiplier = 1.0f;
};

UCLASS(BlueprintType)
class PROJECTMEGASAMPLE_API UCharacterBaseStats : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG")
    FRPGCharacterStats BaseStats;
};
