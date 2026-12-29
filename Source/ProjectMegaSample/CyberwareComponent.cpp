#include "CyberwareComponent.h"
#include "CharacterStatsComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace
{
    bool Reject(ECyberwareResult& Out, ECyberwareResult Reason)
    {
        Out = Reason;
        return false;
    }

    bool IsSlot(ECyberwareSlot Slot)
    {
        return Slot == ECyberwareSlot::Slot1 || Slot == ECyberwareSlot::Slot2;
    }

    bool Under(FGameplayTag Tag, const FGameplayTag& Root)
    {
        return Tag != Root && Tag.MatchesTag(Root);
    }

    bool InCategory(const FGameplayTagContainer& Tags, const FGameplayTag& Root)
    {
        for (const FGameplayTag& Tag : Tags)
        {
            if (!Under(Tag, Root)) return false;
        }
        return true;
    }

    bool IsDefinitionValid(const UCyberwareData* Data)
    {
        if (!IsValid(Data) || !Under(Data->CyberwareID, FGameplayTag::RequestGameplayTag(TEXT("Cyberware")))) return false;
        const FGameplayTag Weapon = FGameplayTag::RequestGameplayTag(TEXT("Weapon"));
        const FGameplayTag State = FGameplayTag::RequestGameplayTag(TEXT("State"));
        for (const FRPGStatModifier& M : Data->StatModifiers)
        {
            if (M.Stat >= ERPGStat::Count || !FMath::IsFinite(M.Value) ||
                (M.Operation != ERPGScalingOperation::Add && M.Operation != ERPGScalingOperation::AddPercent)) return false;
        }
        return InCategory(Data->GrantedTags, FGameplayTag::RequestGameplayTag(TEXT("Ability")))
            && InCategory(Data->RequiredWeaponTags, Weapon) && InCategory(Data->AllowedActiveWeaponTags, Weapon)
            && InCategory(Data->RequiredStateTags, State) && InCategory(Data->BlockedStateTags, State)
            && !Data->RequiredStateTags.HasAny(Data->BlockedStateTags);
    }
}

UCyberwareComponent::UCyberwareComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UCyberwareComponent::OnRegister()
{
    Super::OnRegister();
    if (bInitializedLoadout || !GetWorld() || !GetWorld()->IsGameWorld()) return;
    bInitializedLoadout = true;
    ECyberwareResult Result;
    FCyberwareLoadout Ready = InitialLoadout;
    // Only defer missing weapons. Invalid definitions and duplicate IDs remain errors.
    FCyberwareLoadout Check = InitialLoadout;
    for (const auto* Item : {Check.Slot1.Get(), Check.Slot2.Get()})
    {
        if (IsValid(Item)) Check.WeaponTags.AppendTags(Item->RequiredWeaponTags);
    }
    if (ValidateCyberwareLoadout(Check, Result, false))
    {
        bWaitingSlot1 = Ready.Slot1 && !Ready.WeaponTags.HasAll(Ready.Slot1->RequiredWeaponTags);
        bWaitingSlot2 = Ready.Slot2 && !Ready.WeaponTags.HasAll(Ready.Slot2->RequiredWeaponTags);
        if (bWaitingSlot1) Ready.Slot1 = nullptr;
        if (bWaitingSlot2) Ready.Slot2 = nullptr;
        Loadout = Ready;
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("%s: invalid Initial Loadout (%s). No implants installed."),
            *GetPathName(), *UEnum::GetValueAsString(Result));
        if (InCategory(InitialLoadout.WeaponTags, FGameplayTag::RequestGameplayTag(TEXT("Weapon"))))
            Loadout.WeaponTags = InitialLoadout.WeaponTags;
    }
}

UCyberwareData* UCyberwareComponent::GetEquippedCyberware(ECyberwareSlot Slot) const
{
    if (!IsSlot(Slot)) return nullptr;
    return Slot == ECyberwareSlot::Slot1 ? Loadout.Slot1.Get() : Loadout.Slot2.Get();
}

UCyberwareData* UCyberwareComponent::FindByID(FGameplayTag ID) const
{
    for (auto* Item : {Loadout.Slot1.Get(), Loadout.Slot2.Get()})
    {
        if (IsValid(Item) && Item->CyberwareID == ID) return Item;
    }
    return nullptr;
}

bool UCyberwareComponent::HasCyberware(FGameplayTag CyberwareID) const
{
    return FindByID(CyberwareID) != nullptr;
}

void UCyberwareComponent::GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const
{
    for (const auto* Item : {Loadout.Slot1.Get(), Loadout.Slot2.Get()})
    {
        if (!IsValid(Item)) continue;
        TagContainer.AddTag(Item->CyberwareID);
        TagContainer.AppendTags(Item->GrantedTags);
    }
}

FGameplayTagContainer UCyberwareComponent::GetCyberwareTags() const
{
    FGameplayTagContainer Tags;
    GetOwnedGameplayTags(Tags);
    return Tags;
}

bool UCyberwareComponent::ValidateCyberwareLoadout(const FCyberwareLoadout& Candidate,
    ECyberwareResult& Result, bool bRequireBothSlots)
{
    if (!InCategory(Candidate.WeaponTags, FGameplayTag::RequestGameplayTag(TEXT("Weapon"))))
        return Reject(Result, ECyberwareResult::InvalidLoadout);
    for (const auto* Item : {Candidate.Slot1.Get(), Candidate.Slot2.Get()})
    {
        if (!Item)
        {
            if (bRequireBothSlots) return Reject(Result, ECyberwareResult::EmptySlot);
            continue;
        }
        if (!IsDefinitionValid(Item)) return Reject(Result, ECyberwareResult::InvalidDefinition);
        if (!Candidate.WeaponTags.HasAll(Item->RequiredWeaponTags))
            return Reject(Result, ECyberwareResult::MissingWeapon);
    }
    if (Candidate.Slot1 && Candidate.Slot2 && Candidate.Slot1->CyberwareID == Candidate.Slot2->CyberwareID)
        return Reject(Result, ECyberwareResult::DuplicateImplant);
    Result = ECyberwareResult::Success;
    return true;
}

bool UCyberwareComponent::TryApplyCyberwareLoadout(const FCyberwareLoadout& Candidate,
    ECyberwareResult& Result, bool bRequireBothSlots)
{
    return CommitLoadout(Candidate, Result, bRequireBothSlots, false);
}

bool UCyberwareComponent::CommitLoadout(const FCyberwareLoadout& Candidate,
    ECyberwareResult& Result, bool bRequireBothSlots, bool bKeepPending)
{
    if (!ValidateCyberwareLoadout(Candidate, Result, bRequireBothSlots)) return false;
    const bool bSlotsChanged = Candidate.Slot1 != Loadout.Slot1 || Candidate.Slot2 != Loadout.Slot2;
    if (!bSlotsChanged && Candidate.WeaponTags == Loadout.WeaponTags)
    {
        if (!bKeepPending) bWaitingSlot1 = bWaitingSlot2 = false;
        bInitializedLoadout = true;
        return true;
    }

    TArray<FRPGStatModifier> Before;
    AppendStatModifiers(Before);
    const FCyberwareLoadout Previous = Loadout;
    Loadout = Candidate;
    TArray<FRPGStatModifier> After;
    AppendStatModifiers(After);
    if (bSlotsChanged && (!Before.IsEmpty() || !After.IsEmpty()) && GetOwner())
    {
        auto* Stats = GetOwner()->FindComponentByClass<UCharacterStatsComponent>();
        if (Stats && Stats->HasBeenInitialized())
        {
            const auto* Attributes = GetOwner()->FindComponentByClass<URPGAttributesComponent>();
            FRPGCharacterStats Preview;
            if (!Attributes || !Stats->PreviewStats(Attributes->GetAttributes(), Preview))
            {
                Loadout = Previous;
                return Reject(Result, ECyberwareResult::InvalidLoadout);
            }
            Stats->RecalculateStats();
        }
    }
    bInitializedLoadout = true;
    bWaitingSlot1 = bKeepPending && bWaitingSlot1 && !Loadout.Slot1;
    bWaitingSlot2 = bKeepPending && bWaitingSlot2 && !Loadout.Slot2;
    if (CurrentWeaponTag.IsValid() && !Loadout.WeaponTags.HasTagExact(CurrentWeaponTag))
        ClearActiveWeaponTag();
    OnCyberwareChanged.Broadcast();
    return true;
}

bool UCyberwareComponent::CanEquipCyberware(ECyberwareSlot Slot, UCyberwareData* Implant, ECyberwareResult& Result) const
{
    if (!IsSlot(Slot)) return Reject(Result, ECyberwareResult::InvalidSlot);
    if (!IsValid(Implant)) return Reject(Result, ECyberwareResult::InvalidDefinition);
    FCyberwareLoadout Candidate = Loadout;
    (Slot == ECyberwareSlot::Slot1 ? Candidate.Slot1 : Candidate.Slot2) = Implant;
    return ValidateCyberwareLoadout(Candidate, Result, false);
}

bool UCyberwareComponent::TryEquipCyberware(ECyberwareSlot Slot, UCyberwareData* Implant, ECyberwareResult& Result)
{
    if (!IsSlot(Slot)) return Reject(Result, ECyberwareResult::InvalidSlot);
    if (!IsValid(Implant)) return Reject(Result, ECyberwareResult::InvalidDefinition);
    FCyberwareLoadout Candidate = Loadout;
    (Slot == ECyberwareSlot::Slot1 ? Candidate.Slot1 : Candidate.Slot2) = Implant;
    return CommitLoadout(Candidate, Result, false, true);
}

bool UCyberwareComponent::UnequipCyberware(ECyberwareSlot Slot, ECyberwareResult& Result)
{
    if (!IsSlot(Slot)) return Reject(Result, ECyberwareResult::InvalidSlot);
    if (!GetEquippedCyberware(Slot)) return Reject(Result, ECyberwareResult::EmptySlot);
    FCyberwareLoadout Candidate = Loadout;
    (Slot == ECyberwareSlot::Slot1 ? Candidate.Slot1 : Candidate.Slot2) = nullptr;
    return CommitLoadout(Candidate, Result, false, true);
}

bool UCyberwareComponent::RegisterWeaponTag(FGameplayTag WeaponTag, ECyberwareResult& Result)
{
    if (!Under(WeaponTag, FGameplayTag::RequestGameplayTag(TEXT("Weapon"))))
        return Reject(Result, ECyberwareResult::InvalidWeaponTag);

    FCyberwareLoadout Candidate = Loadout;
    Candidate.WeaponTags.AddTag(WeaponTag);
    // Initial implants can depend on weapons spawned by the character after component registration.
    auto Restore = [&](bool bWaiting, UCyberwareData* Initial, TObjectPtr<UCyberwareData>& Slot)
    {
        if (bWaiting && !Slot && IsValid(Initial) && Candidate.WeaponTags.HasAll(Initial->RequiredWeaponTags))
            Slot = Initial;
    };
    Restore(bWaitingSlot1, InitialLoadout.Slot1, Candidate.Slot1);
    Restore(bWaitingSlot2, InitialLoadout.Slot2, Candidate.Slot2);
    return CommitLoadout(Candidate, Result, false, true);
}

bool UCyberwareComponent::UnregisterWeaponTag(FGameplayTag WeaponTag, ECyberwareResult& Result)
{
    if (!Under(WeaponTag, FGameplayTag::RequestGameplayTag(TEXT("Weapon"))))
        return Reject(Result, ECyberwareResult::InvalidWeaponTag);
    if (!Loadout.WeaponTags.HasTagExact(WeaponTag))
        return Reject(Result, ECyberwareResult::WeaponNotRegistered);
    FCyberwareLoadout Candidate = Loadout;
    Candidate.WeaponTags.RemoveTag(WeaponTag);
    return CommitLoadout(Candidate, Result, false, true);
}

bool UCyberwareComponent::HasWeaponTag(FGameplayTag WeaponTag) const
{
    return Loadout.WeaponTags.HasTag(WeaponTag);
}

bool UCyberwareComponent::SetActiveWeaponTag(FGameplayTag WeaponTag, ECyberwareResult& Result)
{
    if (!Under(WeaponTag, FGameplayTag::RequestGameplayTag(TEXT("Weapon"))))
        return Reject(Result, ECyberwareResult::InvalidWeaponTag);
    if (!Loadout.WeaponTags.HasTagExact(WeaponTag))
        return Reject(Result, ECyberwareResult::WeaponNotRegistered);
    Result = ECyberwareResult::Success;
    if (CurrentWeaponTag != WeaponTag)
    {
        CurrentWeaponTag = WeaponTag;
        OnActiveWeaponChanged.Broadcast(CurrentWeaponTag);
    }
    return true;
}

void UCyberwareComponent::ClearActiveWeaponTag()
{
    if (!CurrentWeaponTag.IsValid()) return;
    CurrentWeaponTag = FGameplayTag();
    OnActiveWeaponChanged.Broadcast(CurrentWeaponTag);
}

bool UCyberwareComponent::CanUseCyberware(FGameplayTag CyberwareID,
    const FGameplayTagContainer& StateTags, ECyberwareResult& Result) const
{
    const UCyberwareData* Item = FindByID(CyberwareID);
    if (!Item) return Reject(Result, ECyberwareResult::NotEquipped);
    if (!Item->AllowedActiveWeaponTags.IsEmpty() &&
        (!CurrentWeaponTag.IsValid() || !CurrentWeaponTag.MatchesAny(Item->AllowedActiveWeaponTags)))
        return Reject(Result, ECyberwareResult::WrongActiveWeapon);
    if (StateTags.HasAny(Item->BlockedStateTags)) return Reject(Result, ECyberwareResult::BlockedState);
    if (!StateTags.HasAll(Item->RequiredStateTags)) return Reject(Result, ECyberwareResult::MissingState);
    Result = ECyberwareResult::Success;
    return true;
}

void UCyberwareComponent::AppendStatModifiers(TArray<FRPGStatModifier>& Out) const
{
    for (const auto* Item : {Loadout.Slot1.Get(), Loadout.Slot2.Get()})
    {
        if (IsValid(Item)) Out.Append(Item->StatModifiers);
    }
}
