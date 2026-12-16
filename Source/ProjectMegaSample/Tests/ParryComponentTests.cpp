#if WITH_DEV_AUTOMATION_TESTS
#include "../ParryComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FParryTimingTest, "ProjectMegaSample.Combat.Parry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FParryTimingTest::RunTest(const FString&)
{
    const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false)
        .CreateNavigation(false).CreateAISystem(false).CreateFXSystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
    if (!TestNotNull(TEXT("Transient game world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    AActor* Owner = World->SpawnActor<AActor>();
    AActor* Source = World->SpawnActor<AActor>();
    auto* P = NewObject<UParryComponent>(Owner);
    P->RegisterComponent();
    Owner->DispatchBeginPlay();
    TArray<FParryResolution> Results;
    P->OnResolvedNative.AddLambda([&Results](const FParryResolution& R) { Results.Add(R); });
    // Drive only this component in an isolated world, independent of editor frame rate.
    auto At = [&](double Time) { World->TimeSeconds = Time; };
    auto Step = [&](double Time)
    {
        At(Time);
        static_cast<UActorComponent*>(P)->TickComponent(0.01f, LEVELTICK_All, nullptr);
    };
    auto Check = [&](int32 Id, EParryOutcome Outcome)
    {
        if (!TestFalse(TEXT("Expected resolution present"), Results.IsEmpty())) return;
        const FParryResolution R = Results[0];
        Results.RemoveAt(0);
        TestEqual(TEXT("Resolution order"), R.AttackId, Id);
        TestTrue(TEXT("Outcome"), R.Outcome == Outcome);
        TestTrue(TEXT("Source"), R.Source == Source);
        TestEqual(TEXT("Incoming"), R.IncomingAmount, Outcome == EParryOutcome::PerfectParry ? 0.f :
            (Outcome == EParryOutcome::NormalBlock ? 5.f : 20.f));
        TestEqual(TEXT("Reflected"), R.ReflectedAmount, Outcome == EParryOutcome::PerfectParry ? 30.f : 0.f);
    };
    At(0.);
    const int32 Later = P->RegisterIncomingAttack(Source, 20.f, true, true, 0.8f);
    const int32 First = P->RegisterIncomingAttack(Source, 20.f);
    const int32 Second = P->RegisterIncomingAttack(Source, 20.f);
    TestTrue(TEXT("Pending tick"), P->IsComponentTickEnabled());
    At(0.31);
    TestFalse(TEXT("Before window"), P->IsParryWindowOpen(First));
    At(0.32);
    TestTrue(TEXT("Inclusive opening"), P->IsParryWindowOpen(First));
    TestTrue(TEXT("First press"), P->StartBlock());
    TestFalse(TEXT("Duplicate Started"), P->StartBlock());
    EParryOutcome Preview;
    TestTrue(TEXT("Preview"), P->EvaluateBlock(First, Preview) && Preview == EParryOutcome::PerfectParry);
    Step(0.49);
    TestTrue(TEXT("Not early"), Results.IsEmpty());
    Step(0.55);
    Check(First, EParryOutcome::PerfectParry);
    Check(Second, EParryOutcome::NormalBlock);
    TestFalse(TEXT("Holding cannot rearm"), P->StartBlock());
    At(0.66);
    P->StopBlock();
    P->StartBlock();
    Step(0.80);
    Check(Later, EParryOutcome::PerfectParry);
    TestFalse(TEXT("Idle tick"), P->IsComponentTickEnabled());

    At(1.);
    const int32 Held = P->RegisterIncomingAttack(Source, 20.f);
    Step(1.5);
    Check(Held, EParryOutcome::NormalBlock);
    P->StopBlock();
    const int32 Released = P->RegisterIncomingAttack(Source, 20.f);
    At(1.90);
    P->StartBlock();
    At(1.98);
    P->StopBlock();
    Step(2.);
    Check(Released, EParryOutcome::BlockFailed);

    const int32 Missed = P->RegisterIncomingAttack(Source, 20.f);
    At(2.51);
    P->StartBlock();
    Check(Missed, EParryOutcome::BlockFailed);
    P->StopBlock();
    const int32 BlockOnly = P->RegisterIncomingAttack(Source, 20.f, true, false);
    const int32 Neither = P->RegisterIncomingAttack(Source, 20.f, false, false);
    const int32 Cancelled = P->RegisterIncomingAttack(Source, 20.f);
    TestTrue(TEXT("Cancel one"), P->CancelIncomingAttack(Cancelled));
    At(2.90);
    P->StartBlock();
    Step(3.02);
    Check(BlockOnly, EParryOutcome::NormalBlock);
    Check(Neither, EParryOutcome::BlockFailed);
    P->StopBlock();

    At(4.);
    const int32 A = P->RegisterIncomingAttack(Source, 20.f);
    const int32 B = P->RegisterIncomingAttack(Source, 20.f);
    const int32 C = P->RegisterIncomingAttack(Source, 20.f, true, true, 0.6f);
    At(4.49);
    P->StartBlock();
    Step(4.50);
    Check(A, EParryOutcome::PerfectParry);
    Check(B, EParryOutcome::NormalBlock);
    P->StopBlock();
    At(4.52);
    P->StartBlock();
    Step(4.6);
    Check(C, EParryOutcome::NormalBlock);
    P->StopBlock();

    At(5.);
    P->ParryStartDelay = 0.45f;
    const int32 Early = P->RegisterIncomingAttack(Source, 20.f);
    At(5.4);
    P->StartBlock();
    Step(5.5);
    Check(Early, EParryOutcome::NormalBlock);
    P->RegisterIncomingAttack(Source, 20.f);
    P->ResetParry();
    Step(7.);
    TestTrue(TEXT("No duplicate or cancelled results"), Results.IsEmpty());
    TestFalse(TEXT("Reset clears input"), P->IsBlocking());
    TestEqual(TEXT("Missing payload"), P->RegisterIncomingAttackFromDamageInfo(Source, FInstancedStruct()), INDEX_NONE);
    FInstancedStruct Info;
    Info.InitializeAs<FHitResult>();
    TestEqual(TEXT("Incompatible payload"), P->RegisterIncomingAttackFromDamageInfo(Source, Info), INDEX_NONE);
    auto* Type = LoadObject<UScriptStruct>(nullptr, TEXT("/Game/Blueprints/DamageSystem/S_DamageInfo.S_DamageInfo"));
    if (!TestNotNull(TEXT("Project S_DamageInfo"), Type)) return false;
    Info.InitializeAs(Type);
    TMap<FString, FProperty*> Fields;
    for (TFieldIterator<FProperty> It(Type); It; ++It)
    {
        const FString Name = Type->GetAuthoredNameForField(*It);
        Fields.Add(Name, *It);
        AddInfo(Name + TEXT(" = ") + It->GetCPPType());
    }
    auto* Amount = CastField<FNumericProperty>(Fields.FindRef(TEXT("Amount")));
    auto* Block = CastField<FBoolProperty>(Fields.FindRef(TEXT("CanBeBlocked")));
    auto* Parry = CastField<FBoolProperty>(Fields.FindRef(TEXT("CanBeParried")));
    auto* Hit = CastField<FStructProperty>(Fields.FindRef(TEXT("HitResult")));
    if (!TestTrue(TEXT("Damage fields"), Amount && Block && Parry && Hit && Hit->Struct == FHitResult::StaticStruct()))
        return false;
    AddInfo(FString::Printf(TEXT("S_DamageInfo.Amount: %s"), *Amount->GetCPPType()));
    auto SetInfo = [&](int32 Value, bool bBlock, bool bParry, FName Bone)
    {
        uint8* Data = Info.GetMutableMemory();
        void* Dest = Amount->ContainerPtrToValuePtr<void>(Data);
        if (Amount->IsFloatingPoint()) Amount->SetFloatingPointPropertyValue(Dest, Value);
        else Amount->SetIntPropertyValue(Dest, int64(Value));
        Block->SetPropertyValue_InContainer(Data, bBlock);
        Parry->SetPropertyValue_InContainer(Data, bParry);
        Hit->ContainerPtrToValuePtr<FHitResult>(Data)->BoneName = Bone;
    };
    P->ParryStartDelay = 0.2f;
    SetInfo(20, true, true, TEXT("First"));
    const FInstancedStruct Original = Info;
    const int32 One = P->RegisterIncomingAttackFromDamageInfo(Source, Info);
    SetInfo(40, true, false, TEXT("Second"));
    const int32 Two = P->RegisterIncomingAttackFromDamageInfo(Source, Info);
    SetInfo(60, false, false, TEXT("Third"));
    const int32 Three = P->RegisterIncomingAttackFromDamageInfo(Source, Info);
    TestTrue(TEXT("Cancel typed contact"), P->CancelIncomingAttack(P->RegisterIncomingAttackFromDamageInfo(Source, Info)));
    Info.Reset();
    At(7.4);
    P->StartBlock();
    Step(7.51);
    if (!TestEqual(TEXT("Three separate payloads"), Results.Num(), 3)) return false;
    TestTrue(TEXT("Original preserved"), Results[0].DamageInfo == Original);
    Info.InitializeAs(Type);
    auto CheckInfo = [&](int32 Index, int32 Id, EParryOutcome Expected, int32 Value, FName Bone)
    {
        SetInfo(Value, false, false, Bone);
        TestEqual(TEXT("Payload ID"), Results[Index].AttackId, Id);
        TestTrue(TEXT("Payload outcome"), Results[Index].Outcome == Expected);
        TestTrue(TEXT("Resolved structure including nested HitResult"), Results[Index].ResolvedDamageInfo == Info);
    };
    CheckInfo(0, One, EParryOutcome::PerfectParry, 30, TEXT("First"));
    CheckInfo(1, Two, EParryOutcome::NormalBlock, 10, TEXT("Second"));
    CheckInfo(2, Three, EParryOutcome::BlockFailed, 60, TEXT("Third"));
    P->OnResolvedNative.Clear();
    return true;
}
#endif
