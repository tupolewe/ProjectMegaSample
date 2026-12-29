#if WITH_DEV_AUTOMATION_TESTS
#include "../CharacterStatsComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGAllocationTest, "ProjectMegaSample.RPG.Allocation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRPGAllocationTest::RunTest(const FString&)
{
    auto* A = NewObject<URPGAttributesComponent>();
    TestEqual(TEXT("Default budget"), A->GetAvailablePoints(), 8);
    TestFalse(TEXT("Minimum level"), A->TryRemoveAttributePoint(ERPGAttribute::Body));
    TestFalse(TEXT("Incomplete preset"), A->ValidateBuild(A->GetAttributes()));
    for (int32 i = 0; i < 4; ++i)
    {
        TestTrue(TEXT("Add Body"), A->TryAddAttributePoint(ERPGAttribute::Body));
        TestTrue(TEXT("Add Reflexes"), A->TryAddAttributePoint(ERPGAttribute::Reflexes));
    }
    TestTrue(TEXT("Full build"), A->ValidateBuild(A->GetAttributes()));
    TestFalse(TEXT("No points"), A->TryAddAttributePoint(ERPGAttribute::Intelligence));
    TestTrue(TEXT("Refund"), A->TryRemoveAttributePoint(ERPGAttribute::Reflexes));
    TestFalse(TEXT("Maximum level"), A->TryAddAttributePoint(ERPGAttribute::Body));
    FRPGAttributes Invalid;
    Invalid.Ninjutsu = 0;
    TestFalse(TEXT("Invalid preset"), A->ApplyBuild(Invalid));
    TestEqual(TEXT("Atomic failure"), A->GetAvailablePoints(), 1);
    TestEqual(TEXT("Body unchanged"), A->GetAttributeLevel(ERPGAttribute::Body), 5);
    A->ResetAttributes();
    TestEqual(TEXT("Budget restored"), A->GetAvailablePoints(), 8);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRPGStatsTest, "ProjectMegaSample.RPG.SilesiaBalance",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRPGStatsTest::RunTest(const FString&)
{
    const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false)
        .CreateNavigation(false).CreateAISystem(false).CreateFXSystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
        ERHIFeatureLevel::Num, &Settings);
    if (!TestNotNull(TEXT("Transient world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    AActor* Owner = World->SpawnActor<AActor>();
    auto* A = NewObject<URPGAttributesComponent>(Owner);
    auto* S = NewObject<UCharacterStatsComponent>(Owner);
    A->RegisterComponent();
    S->RegisterComponent();
    // A transient world skips the normal level startup that initializes components.
    Owner->InitializeComponents();
    Owner->DispatchBeginPlay();
    if (!TestTrue(TEXT("Both balance assets loaded on initialization"), S->HasValidStats())) return false;
    TestTrue(TEXT("Scaling table loaded"), !S->AttributeScaling->GetRowMap().IsEmpty());
    TestEqual(TEXT("Base HP"), S->GetFinalStats().MaxHealth, 100.f);
    TestEqual(TEXT("Base stamina"), S->GetFinalStats().MaxStamina, 100.f);
    TestTrue(TEXT("Spend one point"), A->TryAddAttributePoint(ERPGAttribute::Body));
    TestEqual(TEXT("Event refresh"), S->GetFinalStats().MaxHealth, 110.f);

    struct FExample { int32 Body, Reflexes, Intelligence, Ninjutsu; float HP, Dash, Barrel, Detection; };
    const FExample Examples[] = {
        {4,5,1,2,130,33,107,.9f}, {1,2,4,5,100,42,130,.6f}, {5,3,1,3,140,39,99,.8f},
        {3,5,1,3,120,33,115,.8f}, {2,1,5,4,110,45,123,.7f}
    };
    for (const FExample& E : Examples)
    {
        FRPGAttributes B;
        B.Body = E.Body;
        B.Reflexes = E.Reflexes;
        B.Intelligence = E.Intelligence;
        B.Ninjutsu = E.Ninjutsu;
        FRPGCharacterStats Preview;
        const int32 Remaining = A->GetAvailablePoints();
        TestTrue(TEXT("Preview"), S->PreviewStats(B, Preview));
        TestEqual(TEXT("Preview spends nothing"), A->GetAvailablePoints(), Remaining);
        TestTrue(TEXT("Apply complete build"), A->ApplyBuild(B, true));
        const auto Stats = S->GetFinalStats();
        TestEqual(TEXT("HP"), Stats.MaxHealth, E.HP);
        TestEqual(TEXT("Body stamina"), Stats.MaxStamina, E.HP);
        TestEqual(TEXT("Body regeneration"), Stats.StaminaRegenAmount, 4.f + .2f*(E.Body-1), .0001f);
        TestEqual(TEXT("Dash"), Stats.DashCost, E.Dash);
        TestEqual(TEXT("Barrel total"), Stats.BarrelPullCost + Stats.BarrelThrowCost, E.Barrel);
        TestEqual(TEXT("Detection"), Stats.DetectionRateMultiplier, E.Detection, .0001f);
        TestEqual(TEXT("Noise"), Stats.NoiseRadiusMultiplier, E.Detection, .0001f);
        TestEqual(TEXT("Preview matches actual"), Preview.MaxHealth, Stats.MaxHealth);
        TestEqual(TEXT("Melee"), Stats.MeleeDamageMultiplier, 1.f + .1f*(E.Body-1), .0001f);
        TestEqual(TEXT("Reload"), Stats.ReloadSpeedMultiplier, 1.f + .05f*(E.Reflexes-1), .0001f);
        TestEqual(TEXT("Recoil"), Stats.RecoilMultiplier, 1.f - .05f*(E.Reflexes-1), .0001f);
        TestEqual(TEXT("Hack speed"), Stats.HackingSpeedMultiplier, 1.f + .1f*(E.Intelligence-1), .0001f);
        TestEqual(TEXT("Hack cost"), Stats.HackingCostMultiplier, 1.f - .05f*(E.Intelligence-1), .0001f);
        TestEqual(TEXT("Stealth HS"), Stats.StealthHeadshotMultiplier, 1.f + .15f*(E.Ninjutsu-1), .0001f);
    }
    TestEqual(TEXT("Hacker conversion"), S->GetFinalStats().OverclockConversionRate, .4f, .0001f);
    A->ResetAttributes();
    TestEqual(TEXT("No stacking"), S->GetFinalStats().DashCost, 45.f);
    S->AttributeScaling.Reset();
    TestFalse(TEXT("Missing table"), S->RecalculateStats());
    TestFalse(TEXT("Invalid state reported"), S->HasValidStats());
    return true;
}
#endif
