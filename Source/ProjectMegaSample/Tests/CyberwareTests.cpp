#if WITH_DEV_AUTOMATION_TESTS
#include "../CyberwareComponent.h"
#include "../CharacterStatsComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    FGameplayTag CyberTestTag(const TCHAR* Name)
    {
        return FGameplayTag::RequestGameplayTag(FName(Name));
    }

    UCyberwareData* LoadImplant(const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/RPG/Cyberware/DA_Cyberware_%s.DA_Cyberware_%s"), Name, Name);
        return LoadObject<UCyberwareData>(nullptr, *Path);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCyberwareSlotsTest, "ProjectMegaSample.RPG.Cyberware.SlotsAndTags",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCyberwareSlotsTest::RunTest(const FString&)
{
    auto* C = NewObject<UCyberwareComponent>();
    TArray<UCyberwareData*> Items;
    for (const TCHAR* Name : {TEXT("Deflector"), TEXT("SynaBurn"), TEXT("Virus"), TEXT("Hercules"), TEXT("Overclock")})
    {
        auto* Item = LoadImplant(Name);
        if (!TestNotNull(Name, Item)) return false;
        TestEqual(TEXT("Stable ID"), Item->CyberwareID.ToString(), FString(TEXT("Cyberware.")) + Name);
        TestFalse(TEXT("Grants abilities"), Item->GrantedTags.IsEmpty());
        Items.Add(Item);
    }
    const FGameplayTag Katana = CyberTestTag(TEXT("Weapon.Melee.Katana"));
    const FGameplayTag Gun = CyberTestTag(TEXT("Weapon.Ranged.Automatic"));
    ECyberwareResult Why;
    FCyberwareLoadout Set;
    TestFalse(TEXT("Full build needs two slots"), C->ValidateCyberwareLoadout(Set, Why));
    TestFalse(TEXT("Katana missing"), C->TryEquipCyberware(ECyberwareSlot::Slot1, Items[0], Why));
    TestTrue(TEXT("Reason"), Why == ECyberwareResult::MissingWeapon);
    Set.WeaponTags.AddTag(Katana);
    Set.WeaponTags.AddTag(Gun);
    for (int32 A = 0; A < Items.Num(); ++A)
    {
        for (int32 B = A+1; B < Items.Num(); ++B)
        {
            Set.Slot1 = Items[A];
            Set.Slot2 = Items[B];
            TestTrue(TEXT("Valid pair"), C->TryApplyCyberwareLoadout(Set, Why, true));
            TestTrue(TEXT("Tags"), C->GetCyberwareTags().HasAllExact(Items[A]->GrantedTags)
                && C->GetCyberwareTags().HasAllExact(Items[B]->GrantedTags));
        }
    }
    TestTrue(TEXT("No overclock for barrels"), C->HasMatchingGameplayTag(CyberTestTag(TEXT("Ability.Overclock.Hack")))
        && Items[4]->GrantedTags.Num() == 2 && Items[4]->GrantedTags.HasTagExact(CyberTestTag(TEXT("Ability.Overclock.Dash"))));
    TestTrue(TEXT("Both Hercules actions"), C->HasMatchingGameplayTag(CyberTestTag(TEXT("Ability.BarrelPull")))
        && C->HasMatchingGameplayTag(CyberTestTag(TEXT("Ability.BarrelThrow"))));
    TestTrue(TEXT("Replace slot 1"), C->TryEquipCyberware(ECyberwareSlot::Slot1, Items[0], Why));
    TestTrue(TEXT("Replace slot 2"), C->TryEquipCyberware(ECyberwareSlot::Slot2, Items[1], Why));
    TestFalse(TEXT("Duplicate ID"), C->TryEquipCyberware(ECyberwareSlot::Slot2, Items[0], Why));
    TestTrue(TEXT("Rejected change kept previous item"), Why == ECyberwareResult::DuplicateImplant &&
        C->GetEquippedCyberware(ECyberwareSlot::Slot2) == Items[1]);
    TestTrue(TEXT("Select firearm"), C->SetActiveWeaponTag(Gun, Why));
    TestFalse(TEXT("Deflector holstered"), C->CanUseCyberware(Items[0]->CyberwareID, {}, Why));
    TestTrue(TEXT("Draw katana"), C->SetActiveWeaponTag(Katana, Why));
    TestTrue(TEXT("Katana active"), C->CanUseCyberware(Items[0]->CyberwareID, {}, Why));
    TestTrue(TEXT("Switch back to firearm"), C->SetActiveWeaponTag(Gun, Why));
    FGameplayTagContainer States;
    TestFalse(TEXT("Hip fire"), C->CanUseCyberware(Items[1]->CyberwareID, States, Why));
    States.AddTag(CyberTestTag(TEXT("State.Aiming")));
    TestTrue(TEXT("Aiming a firearm"), C->CanUseCyberware(Items[1]->CyberwareID, States, Why));
    States.AddTag(CyberTestTag(TEXT("State.BulletTime")));
    TestFalse(TEXT("No refresh"), C->CanUseCyberware(Items[1]->CyberwareID, States, Why));
    TestTrue(TEXT("Unequip"), C->UnequipCyberware(ECyberwareSlot::Slot1, Why));
    TestFalse(TEXT("No stale tag"), C->HasMatchingGameplayTag(CyberTestTag(TEXT("Ability.ProjectileReflection"))));
    TestFalse(TEXT("No stale ID"), C->HasCyberware(Items[0]->CyberwareID));
    TestTrue(TEXT("Other slot retained"), C->HasCyberware(Items[1]->CyberwareID));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCyberwareWeaponTest, "ProjectMegaSample.RPG.Cyberware.WeaponLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCyberwareWeaponTest::RunTest(const FString&)
{
    auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false)
        .CreateNavigation(false).CreateAISystem(false).CreateFXSystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
        ERHIFeatureLevel::Num, &Settings);
    if (!TestNotNull(TEXT("World"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    AActor* Owner = World->SpawnActor<AActor>();
    auto* C = NewObject<UCyberwareComponent>(Owner);
    auto* Deflector = LoadImplant(TEXT("Deflector"));
    auto* SynaBurn = LoadImplant(TEXT("SynaBurn"));
    if (!TestNotNull(TEXT("Deflector"), Deflector) || !TestNotNull(TEXT("SynaBurn"), SynaBurn)) return false;
    C->InitialLoadout.Slot1 = Deflector;
    C->InitialLoadout.Slot2 = SynaBurn;
    C->RegisterComponent();
    ECyberwareResult Why;
    const auto Katana = CyberTestTag(TEXT("Weapon.Melee.Katana"));
    const auto Gun = CyberTestTag(TEXT("Weapon.Ranged.Automatic"));
    const auto ID = Deflector->CyberwareID;
    TestTrue(TEXT("Independent implant works before weapons spawn"), C->HasCyberware(SynaBurn->CyberwareID));
    TestFalse(TEXT("Deflector waits"), C->HasCyberware(ID));
    TestFalse(TEXT("Invalid category"), C->RegisterWeaponTag(ID, Why));
    TestFalse(TEXT("Cannot select unowned weapon"), C->SetActiveWeaponTag(Katana, Why));
    TestTrue(TEXT("Register gun"), C->RegisterWeaponTag(Gun, Why));
    TestTrue(TEXT("Idempotent registration"), C->RegisterWeaponTag(Gun, Why) && C->GetCyberwareLoadout().WeaponTags.Num() == 1);
    TestTrue(TEXT("Parent query"), C->HasWeaponTag(CyberTestTag(TEXT("Weapon.Ranged"))));
    TestTrue(TEXT("Register katana after spawn"), C->RegisterWeaponTag(Katana, Why));
    TestTrue(TEXT("Deflector restored"), C->HasCyberware(ID));
    TestFalse(TEXT("Inventory alone cannot reflect"), C->CanUseCyberware(ID, {}, Why));
    TestTrue(TEXT("Equip katana"), C->SetActiveWeaponTag(Katana, Why) && C->CanUseCyberware(ID, {}, Why));
    TestFalse(TEXT("Cannot drop required katana"), C->UnregisterWeaponTag(Katana, Why));
    TestTrue(TEXT("Failed drop is atomic"), Why == ECyberwareResult::MissingWeapon &&
        C->GetActiveWeaponTag() == Katana && C->HasWeaponTag(Katana));
    C->ClearActiveWeaponTag();
    TestTrue(TEXT("Holster keeps inventory"), !C->CanUseCyberware(ID, {}, Why) && C->HasWeaponTag(Katana));
    TestTrue(TEXT("Select firearm"), C->SetActiveWeaponTag(Gun, Why));
    TestTrue(TEXT("Drop active firearm"), C->UnregisterWeaponTag(Gun, Why) && !C->GetActiveWeaponTag().IsValid());
    TestTrue(TEXT("Remove implant first"), C->UnequipCyberware(ECyberwareSlot::Slot1, Why));
    TestTrue(TEXT("Remove katana"), C->UnregisterWeaponTag(Katana, Why));
    TestTrue(TEXT("Removed implant is not restored"), C->RegisterWeaponTag(Katana, Why) && !C->HasCyberware(ID));
    TestTrue(TEXT("Select before full replacement"), C->SetActiveWeaponTag(Katana, Why));
    TestTrue(TEXT("Empty loadout clears weapon"), C->TryApplyCyberwareLoadout({}, Why) && !C->GetActiveWeaponTag().IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCyberwareStatsTest, "ProjectMegaSample.RPG.Cyberware.PassiveStats",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCyberwareStatsTest::RunTest(const FString&)
{
    auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false)
        .CreateNavigation(false).CreateAISystem(false).CreateFXSystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
        ERHIFeatureLevel::Num, &Settings);
    if (!TestNotNull(TEXT("World"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    AActor* Owner = World->SpawnActor<AActor>();
    auto* A = NewObject<URPGAttributesComponent>(Owner);
    auto* S = NewObject<UCharacterStatsComponent>(Owner);
    auto* C = NewObject<UCyberwareComponent>(Owner);
    auto* Bonus = NewObject<UCyberwareData>();
    Bonus->CyberwareID = CyberTestTag(TEXT("Cyberware.Virus"));
    FRPGStatModifier M;
    M.Stat = ERPGStat::MaxStamina;
    M.Value = 20.f;
    Bonus->StatModifiers.Add(M);
    M.Operation = ERPGScalingOperation::AddPercent;
    M.Value = .25f;
    Bonus->StatModifiers.Add(M);
    C->InitialLoadout.Slot1 = Bonus;
    A->RegisterComponent();
    S->RegisterComponent();
    C->RegisterComponent();
    Owner->InitializeComponents();
    Owner->DispatchBeginPlay();
    TestEqual(TEXT("Startup: (100 + 20) * 1.25"), S->GetFinalStats().MaxStamina, 150.f);
    ECyberwareResult Why;
    auto* Duplicate = NewObject<UCyberwareData>();
    Duplicate->CyberwareID = Bonus->CyberwareID;
    TestFalse(TEXT("Same ID on a different asset"), C->CanEquipCyberware(ECyberwareSlot::Slot2, Duplicate, Why));
    TestTrue(TEXT("No stacking"), C->TryEquipCyberware(ECyberwareSlot::Slot1, Bonus, Why));
    A->TryAddAttributePoint(ERPGAttribute::Body);
    TestEqual(TEXT("Body and equipment"), S->GetFinalStats().MaxStamina, 162.5f);
    FRPGCharacterStats Preview;
    TestTrue(TEXT("Preview"), S->PreviewStats(FRPGAttributes(), Preview));
    TestEqual(TEXT("Preview includes equipment"), Preview.MaxStamina, 150.f);
    TestTrue(TEXT("Remove modifier"), C->UnequipCyberware(ECyberwareSlot::Slot1, Why));
    TestEqual(TEXT("Attribute retained"), S->GetFinalStats().MaxStamina, 110.f);
    TestTrue(TEXT("Re-equip"), C->TryEquipCyberware(ECyberwareSlot::Slot2, Bonus, Why));
    TestEqual(TEXT("Recomputed once"), S->GetFinalStats().MaxStamina, 162.5f);
    return true;
}
#endif
