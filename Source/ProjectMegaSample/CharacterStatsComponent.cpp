#include "CharacterStatsComponent.h"
#include "GameFramework/Actor.h"
#include "CyberwareComponent.h"

namespace
{
    // Same order as ERPGStat. Data table rows address fields without string lookups.
    constexpr float FRPGCharacterStats::* StatFields[] = {
        &FRPGCharacterStats::MaxHealth,
        &FRPGCharacterStats::MaxStamina,
        &FRPGCharacterStats::StaminaRegenAmount,
        &FRPGCharacterStats::StaminaRegenInterval,
        &FRPGCharacterStats::BulletTimeRegenDelay,
        &FRPGCharacterStats::SprintDrainAmount,
        &FRPGCharacterStats::DashCost,
        &FRPGCharacterStats::GrapplingHookCost,
        &FRPGCharacterStats::BarrelPullCost,
        &FRPGCharacterStats::BarrelThrowCost,
        &FRPGCharacterStats::AirMeleeAttackCost,
        &FRPGCharacterStats::HealAmount,
        &FRPGCharacterStats::OverclockConversionRate,
        &FRPGCharacterStats::MeleeDamageMultiplier,
        &FRPGCharacterStats::ReloadSpeedMultiplier,
        &FRPGCharacterStats::RecoilMultiplier,
        &FRPGCharacterStats::HackingSpeedMultiplier,
        &FRPGCharacterStats::HackingCostMultiplier,
        &FRPGCharacterStats::DetectionRateMultiplier,
        &FRPGCharacterStats::NoiseRadiusMultiplier,
        &FRPGCharacterStats::StealthHeadshotMultiplier,
    };
    static_assert(UE_ARRAY_COUNT(StatFields) == static_cast<int32>(ERPGStat::Count));

    TArray<FRPGStatModifier> GetEquipmentModifiers(const AActor* Owner)
    {
        TArray<FRPGStatModifier> Result;
        const auto* Cyberware = Owner ? Owner->FindComponentByClass<UCyberwareComponent>() : nullptr;
        if (Cyberware) Cyberware->AppendStatModifiers(Result);
        return Result;
    }

    struct FScalingSum
    {
        double Flat = 0.0;
        double Percent = 0.0;
    };

    double RoundCostUp(double Cost)
    {
        // Do not charge a whole extra point for floating point noise.
        const double Nearest = FMath::RoundToDouble(Cost);
        return FMath::IsNearlyEqual(Cost, Nearest, 0.00001) ? Nearest : FMath::CeilToDouble(Cost);
    }
}

UCharacterStatsComponent::UCharacterStatsComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    bWantsInitializeComponent = true;
    BaseStatsAsset = TSoftObjectPtr<UCharacterBaseStats>(FSoftObjectPath(TEXT("/Game/RPG/Data/DA_CharacterBaseStats.DA_CharacterBaseStats")));
    AttributeScaling = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/RPG/Data/DT_AttributeScaling.DT_AttributeScaling")));
}

void UCharacterStatsComponent::InitializeComponent()
{
    Super::InitializeComponent();
    if (!RecalculateStats())
    {
        UE_LOG(LogTemp, Warning, TEXT("%s: check RPG Attributes, Base Stats Asset and Attribute Scaling."), *GetPathName());
    }
}

void UCharacterStatsComponent::UninitializeComponent()
{
    if (IsValid(SourceAttributes))
    {
        SourceAttributes->OnAttributesChanged.RemoveDynamic(this, &UCharacterStatsComponent::HandleAttributesChanged);
    }
    SourceAttributes = nullptr;
    LoadedBase = nullptr;
    LoadedScaling = nullptr;
    bValid = false;
    Super::UninitializeComponent();
}

void UCharacterStatsComponent::HandleAttributesChanged(const FRPGAttributes&)
{
    RecalculateStats();
}

bool UCharacterStatsComponent::RecalculateStats()
{
    auto* Found = GetOwner() ? GetOwner()->FindComponentByClass<URPGAttributesComponent>() : nullptr;
    if (Found != SourceAttributes)
    {
        if (IsValid(SourceAttributes))
        {
            SourceAttributes->OnAttributesChanged.RemoveDynamic(this, &UCharacterStatsComponent::HandleAttributesChanged);
        }
        SourceAttributes = Found;
        if (Found)
        {
            Found->OnAttributesChanged.AddUniqueDynamic(this, &UCharacterStatsComponent::HandleAttributesChanged);
        }
    }

    LoadedBase = BaseStatsAsset.LoadSynchronous();
    LoadedScaling = AttributeScaling.LoadSynchronous();
    bValid = IsValid(Found) && LoadedBase && Found->ValidateBuild(Found->GetAttributes(), false)
        && Calculate(Found->GetAttributes(), LoadedBase->BaseStats, LoadedScaling, FinalStats, GetEquipmentModifiers(GetOwner()));
    if (bValid) OnStatsChanged.Broadcast(FinalStats);
    return bValid;
}

bool UCharacterStatsComponent::PreviewStats(const FRPGAttributes& Build, FRPGCharacterStats& OutStats) const
{
    const auto* Attributes = GetOwner() ? GetOwner()->FindComponentByClass<URPGAttributesComponent>() : nullptr;
    if (!Attributes || !Attributes->ValidateBuild(Build, false)) return false;
    const auto* Base = BaseStatsAsset.LoadSynchronous();
    return Base && Calculate(Build, Base->BaseStats, AttributeScaling.LoadSynchronous(), OutStats, GetEquipmentModifiers(GetOwner()));
}

bool UCharacterStatsComponent::Calculate(const FRPGAttributes& Build, const FRPGCharacterStats& Base,
    const UDataTable* Scaling, FRPGCharacterStats& OutStats, TConstArrayView<FRPGStatModifier> Modifiers)
{
    if (!Build.IsValidAllocation(16) || !IsValid(Scaling) ||
        Scaling->GetRowStruct() != FAttributeScalingRow::StaticStruct()) return false;

    FScalingSum Sums[UE_ARRAY_COUNT(StatFields)]{};
    for (const auto& Pair : Scaling->GetRowMap())
    {
        const auto* Row = reinterpret_cast<const FAttributeScalingRow*>(Pair.Value);
        if (!Row || !FMath::IsFinite(Row->ValuePerLevel)) return false;
        const int32 Index = static_cast<int32>(Row->Stat);
        const int32 Level = Build.GetLevel(Row->Attribute);
        if (Index >= int32(UE_ARRAY_COUNT(StatFields)) || Level < 1) return false;
        const double Change = double(Row->ValuePerLevel) * (Level - 1);
        switch (Row->Operation)
        {
        case ERPGScalingOperation::Add: Sums[Index].Flat += Change; break;
        case ERPGScalingOperation::AddPercent: Sums[Index].Percent += Change; break;
        default: return false;
        }
    }

    for (const FRPGStatModifier& Modifier : Modifiers)
    {
        const int32 Index = static_cast<int32>(Modifier.Stat);
        if (Index >= int32(UE_ARRAY_COUNT(StatFields)) || !FMath::IsFinite(Modifier.Value)) return false;
        switch (Modifier.Operation)
        {
        case ERPGScalingOperation::Add: Sums[Index].Flat += Modifier.Value; break;
        case ERPGScalingOperation::AddPercent: Sums[Index].Percent += Modifier.Value; break;
        default: return false;
        }
    }

    FRPGCharacterStats Result = Base;
    for (int32 Index = 0; Index < int32(UE_ARRAY_COUNT(StatFields)); ++Index)
    {
        const auto& Sum = Sums[Index];
        const double Value = (Base.*StatFields[Index] + Sum.Flat) * (1.0 + Sum.Percent);
        if (!FMath::IsFinite(Value) || Value > MAX_flt || Value < 0.0) return false;
        Result.*StatFields[Index] = static_cast<float>(Value);
    }
    if (Result.MaxHealth <= 0.f || Result.MaxStamina <= 0.f || Result.StaminaRegenInterval <= 0.f ||
        Result.ReloadSpeedMultiplier <= 0.f || Result.HackingSpeedMultiplier <= 0.f) return false;

    // Round the combined price once. The second stage pays the remainder.
    const double Total = RoundCostUp(double(Result.BarrelPullCost) + Result.BarrelThrowCost);
    if (Total > MAX_flt) return false;
    Result.BarrelPullCost = static_cast<float>(RoundCostUp(Result.BarrelPullCost));
    Result.BarrelThrowCost = static_cast<float>(Total - Result.BarrelPullCost);
    OutStats = Result;
    return true;
}
