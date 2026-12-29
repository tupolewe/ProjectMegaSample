#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "RPGStatTypes.h"
#include "CyberwareData.generated.h"

class UTexture2D;

/** One immutable implant definition shared by all characters. */
UCLASS(BlueprintType, meta=(DisplayName="DA_Cyberware"))
class PROJECTMEGASAMPLE_API UCyberwareData : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    /** Stable gameplay ID. Two assets with the same ID cannot be equipped together. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cyberware", meta=(Categories="Cyberware"))
    FGameplayTag CyberwareID;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cyberware")
    FText DisplayName;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cyberware", meta=(MultiLine=true))
    FText Description;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cyberware")
    TSoftObjectPtr<UTexture2D> Icon;

    /** Capabilities granted while installed. These tags do not by themselves run effects. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cyberware", meta=(Categories="Ability"))
    FGameplayTagContainer GrantedTags;

    /** Every tag must be represented in the entire weapon loadout. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Requirements", meta=(Categories="Weapon"))
    FGameplayTagContainer RequiredWeaponTags;

    /** Any matching weapon in hand permits use. Empty means unrestricted. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Requirements", meta=(Categories="Weapon"))
    FGameplayTagContainer AllowedActiveWeaponTags;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Requirements", meta=(Categories="State"))
    FGameplayTagContainer RequiredStateTags;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Requirements", meta=(Categories="State"))
    FGameplayTagContainer BlockedStateTags;

    /** Optional passive bonuses independent of the currently held weapon. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Cyberware")
    TArray<FRPGStatModifier> StatModifiers;
};
