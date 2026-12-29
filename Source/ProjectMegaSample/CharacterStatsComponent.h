#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RPGStatTypes.h"
#include "CharacterStatsComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRPGStatsChanged, const FRPGCharacterStats&, Stats);

UCLASS(ClassGroup=(RPG), meta=(BlueprintSpawnableComponent, DisplayName="Character Stats"))
class PROJECTMEGASAMPLE_API UCharacterStatsComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UCharacterStatsComponent();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG|Balance")
    TSoftObjectPtr<UCharacterBaseStats> BaseStatsAsset;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG|Balance", meta=(RowType="/Script/ProjectMegaSample.AttributeScalingRow"))
    TSoftObjectPtr<UDataTable> AttributeScaling;

    /** Refresh from the owner's RPG Attributes component and the configured balance assets. */
    UFUNCTION(BlueprintCallable, Category="RPG|Stats")
    bool RecalculateStats();

    UFUNCTION(BlueprintPure, Category="RPG|Stats")
    FRPGCharacterStats GetFinalStats() const { return FinalStats; }

    UFUNCTION(BlueprintPure, Category="RPG|Stats")
    bool HasValidStats() const { return bValid; }

    /** Preview a build without changing the owner or spending points. */
    UFUNCTION(BlueprintCallable, Category="RPG|Stats")
    bool PreviewStats(const FRPGAttributes& Build, FRPGCharacterStats& OutStats) const;

    UPROPERTY(BlueprintAssignable, Category="RPG|Stats")
    FRPGStatsChanged OnStatsChanged;

    static bool Calculate(const FRPGAttributes& Build, const FRPGCharacterStats& Base,
        const UDataTable* Scaling, FRPGCharacterStats& OutStats, TConstArrayView<FRPGStatModifier> Modifiers = {});

protected:
    virtual void InitializeComponent() override;
    virtual void UninitializeComponent() override;

private:
    UFUNCTION()
    void HandleAttributesChanged(const FRPGAttributes& Attributes);

    UPROPERTY(Transient)
    TObjectPtr<URPGAttributesComponent> SourceAttributes;

    UPROPERTY(Transient)
    TObjectPtr<UCharacterBaseStats> LoadedBase;

    UPROPERTY(Transient)
    TObjectPtr<UDataTable> LoadedScaling;

    FRPGCharacterStats FinalStats;
    bool bValid = false;
};
