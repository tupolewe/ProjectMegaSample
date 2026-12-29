#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagAssetInterface.h"
#include "CyberwareData.h"
#include "CyberwareComponent.generated.h"

UENUM(BlueprintType)
enum class ECyberwareSlot : uint8
{
    Slot1 UMETA(DisplayName="Slot 1"),
    Slot2 UMETA(DisplayName="Slot 2")
};

UENUM(BlueprintType)
enum class ECyberwareResult : uint8
{
    Success, InvalidSlot, InvalidDefinition, DuplicateImplant, MissingWeapon, EmptySlot,
    NotEquipped, WrongActiveWeapon, MissingState, BlockedState, InvalidLoadout,
    InvalidWeaponTag, WeaponNotRegistered
};

USTRUCT(BlueprintType)
struct PROJECTMEGASAMPLE_API FCyberwareLoadout
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cyberware")
    TObjectPtr<UCyberwareData> Slot1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cyberware")
    TObjectPtr<UCyberwareData> Slot2;

    /** Tags of weapons in both weapon slots, not the current weapon only. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cyberware", meta=(Categories="Weapon"))
    FGameplayTagContainer WeaponTags;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCyberwareChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCyberwareWeaponChanged, FGameplayTag, WeaponTag);

UCLASS(ClassGroup=(RPG), meta=(BlueprintSpawnableComponent, DisplayName="Cyberware"))
class PROJECTMEGASAMPLE_API UCyberwareComponent : public UActorComponent, public IGameplayTagAssetInterface
{
    GENERATED_BODY()
public:
    UCyberwareComponent();

    /** Applied once at game startup. Empty slots are allowed while building a character. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="RPG|Cyberware")
    FCyberwareLoadout InitialLoadout;

    UFUNCTION(BlueprintPure, Category="RPG|Cyberware")
    FCyberwareLoadout GetCyberwareLoadout() const { return Loadout; }

    UFUNCTION(BlueprintPure, Category="RPG|Cyberware")
    UCyberwareData* GetEquippedCyberware(ECyberwareSlot Slot) const;

    UFUNCTION(BlueprintPure, Category="RPG|Cyberware", meta=(GameplayTagFilter="Cyberware"))
    bool HasCyberware(FGameplayTag CyberwareID) const;

    UFUNCTION(BlueprintPure, Category="RPG|Cyberware")
    FGameplayTagContainer GetCyberwareTags() const;

    virtual void GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const override;

    /** Use Require Both Slots when confirming a complete build in the UI. */
    UFUNCTION(BlueprintPure, Category="RPG|Cyberware")
    static bool ValidateCyberwareLoadout(const FCyberwareLoadout& Candidate, ECyberwareResult& Result,
        bool bRequireBothSlots = true);

    /** Replaces both slots and available weapon tags in a single transaction. */
    UFUNCTION(BlueprintCallable, Category="RPG|Cyberware")
    bool TryApplyCyberwareLoadout(const FCyberwareLoadout& Candidate, ECyberwareResult& Result,
        bool bRequireBothSlots = false);

    UFUNCTION(BlueprintPure, Category="RPG|Cyberware")
    bool CanEquipCyberware(ECyberwareSlot Slot, UCyberwareData* Implant, ECyberwareResult& Result) const;

    UFUNCTION(BlueprintCallable, Category="RPG|Cyberware")
    bool TryEquipCyberware(ECyberwareSlot Slot, UCyberwareData* Implant, ECyberwareResult& Result);

    UFUNCTION(BlueprintCallable, Category="RPG|Cyberware")
    bool UnequipCyberware(ECyberwareSlot Slot, ECyberwareResult& Result);

    /** Adds a weapon to the inventory. Repeated calls with the same tag are safe. */
    UFUNCTION(BlueprintCallable, Category="RPG|Cyberware|Weapons")
    bool RegisterWeaponTag(UPARAM(meta=(Categories="Weapon")) FGameplayTag WeaponTag, ECyberwareResult& Result);

    /** Fails without changing anything if an installed implant still requires this weapon. */
    UFUNCTION(BlueprintCallable, Category="RPG|Cyberware|Weapons")
    bool UnregisterWeaponTag(UPARAM(meta=(Categories="Weapon")) FGameplayTag WeaponTag, ECyberwareResult& Result);

    /** Call on equip after registration. An invalid or unowned weapon leaves the previous selection intact. */
    UFUNCTION(BlueprintCallable, Category="RPG|Cyberware|Weapons")
    bool SetActiveWeaponTag(UPARAM(meta=(Categories="Weapon")) FGameplayTag WeaponTag, ECyberwareResult& Result);

    UFUNCTION(BlueprintCallable, Category="RPG|Cyberware|Weapons")
    void ClearActiveWeaponTag();

    /** Includes parent categories, e.g. Weapon.Ranged. */
    UFUNCTION(BlueprintPure, Category="RPG|Cyberware|Weapons")
    bool HasWeaponTag(UPARAM(meta=(Categories="Weapon")) FGameplayTag WeaponTag) const;

    UFUNCTION(BlueprintPure, Category="RPG|Cyberware|Weapons")
    FGameplayTag GetActiveWeaponTag() const { return CurrentWeaponTag; }

    /** Uses the weapon last selected with Set Active Weapon Tag. State tags describe the current action. */
    UFUNCTION(BlueprintPure, Category="RPG|Cyberware", meta=(AutoCreateRefTerm="StateTags"))
    bool CanUseCyberware(UPARAM(meta=(Categories="Cyberware")) FGameplayTag CyberwareID,
        UPARAM(meta=(Categories="State")) const FGameplayTagContainer& StateTags, ECyberwareResult& Result) const;

    UPROPERTY(BlueprintAssignable, Category="RPG|Cyberware")
    FCyberwareChanged OnCyberwareChanged;

    UPROPERTY(BlueprintAssignable, Category="RPG|Cyberware|Weapons")
    FCyberwareWeaponChanged OnActiveWeaponChanged;

    void AppendStatModifiers(TArray<FRPGStatModifier>& Out) const;

protected:
    virtual void OnRegister() override;

private:
    UPROPERTY(Transient)
    FCyberwareLoadout Loadout;

    UPROPERTY(Transient)
    FGameplayTag CurrentWeaponTag;

    bool CommitLoadout(const FCyberwareLoadout& Candidate, ECyberwareResult& Result,
        bool bRequireBothSlots, bool bKeepPending);
    bool bWaitingSlot1 = false;
    bool bWaitingSlot2 = false;
    bool bInitializedLoadout = false;
    UCyberwareData* FindByID(FGameplayTag ID) const;
};
