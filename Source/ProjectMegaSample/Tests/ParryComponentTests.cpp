#if WITH_DEV_AUTOMATION_TESTS
#include "../ParryComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/UnrealType.h"
#if WITH_EDITOR
#include "../ANS_MeleeParryWindow.h"
#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FProjectileHitDelayTest, "ProjectMegaSample.Combat.ProjectileHitDelay",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FProjectileHitDelayTest::RunTest(const FString&)
{
    const auto Delay = &UParryComponent::CalculateProjectileHitDelay;
    TestEqual(TEXT("Flight time in seconds"), Delay(1200.f, 2400.f), 0.5f);
    TestEqual(TEXT("Double distance"), Delay(2400.f, 2400.f), 1.f);
    TestEqual(TEXT("Double speed"), Delay(1200.f, 4800.f), 0.25f);
    TestEqual(TEXT("Point blank"), Delay(0.f, 2400.f), 0.f);
    TestEqual(TEXT("Zero speed uses Hit Delay"), Delay(100.f, 0.f), -1.f);
    TestEqual(TEXT("Negative speed"), Delay(100.f, -1.f), -1.f);
    TestEqual(TEXT("Negative distance"), Delay(-1.f, 100.f), -1.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FParryTimingTest, "ProjectMegaSample.Combat.Parry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FParryTimingTest::RunTest(const FString&)
{
    const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false)
        .CreateNavigation(false).CreateAISystem(true).CreateFXSystem(false);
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

    Results.Reset();
    P->ResetParry();
    At(8.);
    SetInfo(20, true, true, TEXT("Melee"));
    // Same impact time, but only the second attack accepts a press at 8.15.
    const int32 Narrow = P->RegisterIncomingAttackFromDamageInfo(Source, Info, 0.30f, 0.f, 0.05f);
    const int32 Wide = P->RegisterIncomingAttackFromDamageInfo(Source, Info, 0.30f, 0.05f, 0.15f);
    const int32 Default = P->RegisterIncomingAttackFromDamageInfo(Source, Info);
    TestEqual(TEXT("Default delay unchanged"), P->HitDelay, 0.5f);
    TestEqual(TEXT("Default start unchanged"), P->ParryStartDelay, 0.2f);
    TestEqual(TEXT("Default window unchanged"), P->PerfectParryWindow, 0.18f);
    At(8.14);
    TestFalse(TEXT("Before wider opening"), P->IsParryWindowOpen(Wide));
    At(8.15);
    TestTrue(TEXT("Wider opening"), P->IsParryWindowOpen(Wide));
    TestFalse(TEXT("Narrow window not open"), P->IsParryWindowOpen(Narrow));
    P->StartBlock();
    TestTrue(TEXT("Preview narrow block"), P->EvaluateBlock(Narrow, Preview) && Preview == EParryOutcome::NormalBlock);
    TestTrue(TEXT("Preview wide parry"), P->EvaluateBlock(Wide, Preview) && Preview == EParryOutcome::PerfectParry);
    Step(8.30);
    Check(Narrow, EParryOutcome::NormalBlock);
    Check(Wide, EParryOutcome::PerfectParry);
    TestFalse(TEXT("Later attack still uses default opening"), P->IsParryWindowOpen(Default));
    At(8.32);
    TestTrue(TEXT("Default opens at 0.32 s"), P->IsParryWindowOpen(Default));
    Step(8.5);
    Check(Default, EParryOutcome::NormalBlock);
    P->StopBlock();

    At(9.);
    const int32 Disabled = P->RegisterIncomingAttackFromDamageInfo(Source, Info, -1.f, -1.f, 0.f);
    const int32 LateStart = P->RegisterIncomingAttack(Source, 20.f, true, true, -1.f, 0.4f);
    const int32 WindowOnly = P->RegisterIncomingAttack(Source, 20.f, true, true, -1.f, -1.f, 0.5f);
    At(9.19);
    TestFalse(TEXT("Window respects default start delay"), P->IsParryWindowOpen(WindowOnly));
    At(9.20);
    TestTrue(TEXT("Window override only"), P->IsParryWindowOpen(WindowOnly));
    At(9.35);
    TestFalse(TEXT("Zero disables perfect parry"), P->IsParryWindowOpen(Disabled));
    TestFalse(TEXT("Individual start clips default window"), P->IsParryWindowOpen(LateStart));
    P->StartBlock();
    At(9.40);
    TestTrue(TEXT("Delayed opening"), P->IsParryWindowOpen(LateStart));
    Step(9.5);
    Check(Disabled, EParryOutcome::NormalBlock);
    Check(LateStart, EParryOutcome::NormalBlock);
    Check(WindowOnly, EParryOutcome::PerfectParry);
    TestTrue(TEXT("All contacts resolved once"), Results.IsEmpty() && !P->IsComponentTickEnabled());
#if WITH_EDITOR
    // Two AI using a single temporary montage/notify must not share the defender's attack ID.
    P->ResetParry();
    At(10.);
    auto* Manny = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny.SKM_Manny"));
    auto* Board = LoadObject<UBlackboardData>(nullptr, TEXT("/Game/AI/BehaviorTrees/BB_Enemy_Base.BB_Enemy_Base"));
    auto* Template = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/_AnimationLibrary/RamsterZ_FreeAnims_Volume1/AnimationSequence/H2H/H2H_PunchCombo0.H2H_PunchCombo0"));
    if (!TestTrue(TEXT("Melee project assets"), Manny && Board && Template)) return false;
    auto* Montage = DuplicateObject<UAnimMontage>(Template, GetTransientPackage(),
        MakeUniqueObjectName(GetTransientPackage(), UAnimMontage::StaticClass(), TEXT("ParryTest")));
    Montage->Notifies.Reset();
    Montage->RateScale = 1.f;
    auto* Window = NewObject<UANS_MeleeParryWindow>(Montage);
    Window->StrikeKey = TEXT("Right");
    Window->ReflectDamageMultiplier = 2.f;
    FAnimNotifyEvent& Notify = Montage->Notifies.AddDefaulted_GetRef();
    Notify.NotifyStateClass = Window;
    Notify.Link(Montage, 0.05f);
    Notify.EndLink.Link(Montage, 0.35f);
    Notify.SetDuration(0.30f);
    static_cast<UAnimSequenceBase*>(Montage)->RefreshCacheData();
    auto SpawnEnemy = [&](float X) -> USkeletalMeshComponent*
    {
        auto* Enemy = World->SpawnActor<ACharacter>(FVector(X, 0, 0), FRotator::ZeroRotator);
        auto* Controller = World->SpawnActor<AAIController>();
        UBlackboardComponent* Blackboard = nullptr;
        if (!Enemy || !Controller) return nullptr;
        Controller->Possess(Enemy);
        if (!TestTrue(TEXT("Initialize enemy blackboard"), Controller->UseBlackboard(Board, Blackboard) && Blackboard)) return nullptr;
        Blackboard->SetValueAsObject(TEXT("AttackTarget"), Owner);
        auto* Mesh = Enemy->GetMesh();
        Mesh->SetSkeletalMeshAsset(Manny);
        Mesh->SetAnimInstanceClass(UAnimInstance::StaticClass());
        return Mesh->GetAnimInstance() ? Mesh : nullptr;
    };
    USkeletalMeshComponent* Left = SpawnEnemy(-200.f);
    USkeletalMeshComponent* Right = SpawnEnemy(200.f);
    if (!TestTrue(TEXT("Two melee enemies"), Left && Right)) return false;
    auto Advance = [](USkeletalMeshComponent* Mesh, int32 Frames)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            Mesh->GetAnimInstance()->UpdateAnimation(0.01f, false);
            Mesh->GetAnimInstance()->DispatchQueuedAnimEvents();
        }
    };
    auto Play = [&](USkeletalMeshComponent* Mesh, float Rate = 1.f)
    {
        Mesh->GetAnimInstance()->Montage_Play(Montage, Rate);
        Advance(Mesh, 8);
        return P->GetPendingMeleeAttackId(Mesh, TEXT("Right"));
    };
    const int32 Slow = Play(Left);
    const int32 Fast = Play(Right, 2.f);
    if (!TestTrue(TEXT("Notify registered two different IDs"), Slow > 0 && Fast > 0 && Slow != Fast)) return false;
    TestEqual(TEXT("Wrong hitbox key"), P->GetPendingMeleeAttackId(Left, TEXT("Other")), INDEX_NONE);
    TestTrue(TEXT("Preview follows montage rate"), P->GetParryRemainingTime(Slow) > 0.25f &&
        P->GetParryRemainingTime(Fast) < 0.11f && P->IsParryWindowOpen(Fast) && !P->IsParryWindowOpen(Slow));
    SetInfo(20, true, true, NAME_None);
    FHitResult Contact(Owner, nullptr, FVector(1,2,3), FVector::UpVector);
    Contact.BoneName = TEXT("spine_01");
    const FHitResult WrongTarget(Source, nullptr, FVector::ZeroVector, FVector::UpVector);
    TestFalse(TEXT("Reject unrelated hit"), P->ConfirmIncomingAttack(Fast, Info, WrongTarget));
    TestFalse(TEXT("Reject empty payload"), P->ConfirmIncomingAttack(Fast, FInstancedStruct(), Contact));
    P->StartBlock();
    Advance(Right, 11);
    Step(10.11);
    TestTrue(TEXT("Passing the expected impact alone does no damage"), Results.IsEmpty());
    TestTrue(TEXT("Hitbox confirms after end marker"), P->ConfirmIncomingAttack(Fast, Info, Contact));
    TestFalse(TEXT("Repeated trace ignored"), P->ConfirmIncomingAttack(Fast, Info, Contact));
    if (!TestEqual(TEXT("Exactly one contact"), Results.Num(), 1)) return false;
    TestTrue(TEXT("Melee perfect and override"), Results[0].Outcome == EParryOutcome::PerfectParry &&
        Results[0].Source == Right->GetOwner() && Results[0].ReflectedAmount == 40.f);
    TestTrue(TEXT("Actual trace in resolved payload"), Results[0].ResolvedDamageInfo.IsValid() &&
        Hit->ContainerPtrToValuePtr<FHitResult>(Results[0].ResolvedDamageInfo.GetMemory())->BoneName == Contact.BoneName);
    P->StopBlock();
    Advance(Left, 60);
    Step(10.7);
    TestFalse(TEXT("Miss expires"), P->ConfirmIncomingAttack(Slow, Info, Contact));
    TestTrue(TEXT("Miss silent and idle"), Results.Num() == 1 && !P->IsComponentTickEnabled());
    const int32 Interrupted = Play(Left);
    Left->GetAnimInstance()->Montage_Stop(0.12f, Montage);
    TestTrue(TEXT("Interruption invalidates immediately"), Interrupted > 0 && !P->ConfirmIncomingAttack(Interrupted, Info, Contact));
    const int32 Cancel = Play(Right);
    TestTrue(TEXT("Explicit cancel"), Cancel > 0 && P->CancelIncomingAttack(Cancel));
    TestFalse(TEXT("No hit after cancel"), P->ConfirmIncomingAttack(Cancel, Info, Contact));
    const int32 Unblocked = Play(Left);
    const int32 Ranged = P->RegisterIncomingAttack(Source, 20.f, true, true, 0.1f);
    Step(10.81);
    TestTrue(TEXT("Ranged independently resolves"), Results.Num() == 2 && Results[1].AttackId == Ranged &&
        P->IsComponentTickEnabled());
    Advance(Left, 28);
    Step(10.98);
    TestTrue(TEXT("Unblocked hit"), P->ConfirmIncomingAttack(Unblocked, Info, Contact));
    TestTrue(TEXT("Failed block delivers full damage"), Results.Num() == 3 &&
        Results[2].Outcome == EParryOutcome::BlockFailed && Results[2].IncomingAmount == 20.f);
    const int32 ResetId = Play(Right);
    P->ResetParry();
    TestTrue(TEXT("Reset discards windup"), ResetId > 0 && !P->ConfirmIncomingAttack(ResetId, Info, Contact));
#endif
    P->OnResolvedNative.Clear();
    return true;
}
#endif
