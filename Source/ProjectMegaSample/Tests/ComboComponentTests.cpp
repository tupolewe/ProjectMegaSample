#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "../ComboComponent.h"
#include "../ComboNotifyStates.h"
#include "../ANS_ComboHitWindow.h"
#include "Components/BoxComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FComboPlaybackTest, "ProjectMegaSample.Animation.Combo",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FComboPlaybackTest::RunTest(const FString&)
{
    auto* Manny = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny.SKM_Manny"));
    if (!TestNotNull(TEXT("Manny"), Manny)) return false;
    const auto Settings = UWorld::InitializationValues().AllowAudioPlayback(false)
        .CreateNavigation(false).CreateAISystem(false).CreateFXSystem(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
    if (!TestNotNull(TEXT("Game world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    ACharacter* Character = World->SpawnActor<ACharacter>();
    if (!TestNotNull(TEXT("Character"), Character)) return false;
    USkeletalMeshComponent* Mesh = Character->GetMesh();
    Mesh->SetSkeletalMeshAsset(Manny);
    Mesh->SetAnimInstanceClass(UAnimInstance::StaticClass());
    UAnimInstance* Anim = Mesh->GetAnimInstance();
    if (!TestNotNull(TEXT("Anim instance"), Anim)) return false;
    auto* Combo = NewObject<UComboComponent>(Character);
    Combo->RegisterComponent();
    TestFalse(TEXT("Empty list"), Combo->RequestComboAttack());

    for (const TCHAR* Name : {TEXT("A_FP_Slash_RL_v2_Montage"), TEXT("A_FP_Combo02_LR_Montage"), TEXT("A_FP_Combo03_RL_Up_Montage")})
    {
        const TCHAR* Folder = Combo->AttackMontages.IsEmpty() ? TEXT("") : TEXT("FastAttackMontages/");
        FString Path = FString::Printf(TEXT("/Game/Characters/Mannequins/Animations/FP_Trials/%s%s.%s"), Folder, Name, Name);
        UAnimMontage* Source = LoadObject<UAnimMontage>(nullptr, *Path);
        if (!TestNotNull(Name, Source)) return false;
        UAnimMontage* Copy = DuplicateObject<UAnimMontage>(Source, GetTransientPackage(), MakeUniqueObjectName(
            GetTransientPackage(), UAnimMontage::StaticClass(), TEXT("ComboTest")));
        AddInfo(FString::Printf(TEXT("%s length %.3f group %s"), Name, Copy->GetPlayLength(), *Copy->GetGroupName().ToString()));
        Copy->Notifies.Reset();
        Copy->BlendIn.SetBlendTime(0.04f);
        Copy->BlendOut.SetBlendTime(0.04f);
        Copy->RateScale = 1.f;
        auto AddWindow = [Copy](UAnimNotifyState* State, float Start, float End)
        {
            FAnimNotifyEvent& Event = Copy->Notifies.AddDefaulted_GetRef();
            Event.NotifyStateClass = State;
            Event.Link(Copy, Start);
            Event.EndLink.Link(Copy, End);
            Event.SetDuration(End - Start);
        };
        AddWindow(NewObject<UANS_ComboInputBuffer>(Copy), 0.05f, 0.13f);
        AddWindow(NewObject<UANS_ComboWindow>(Copy), 0.16f, 0.26f);
        static_cast<UAnimSequenceBase*>(Copy)->RefreshCacheData();
        Combo->AttackMontages.Add(Copy);
    }

    auto Advance = [Anim](int32 Frames)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            Anim->UpdateAnimation(0.01f, false);
            Anim->DispatchQueuedAnimEvents();
        }
    };
    TestFalse(TEXT("Invalid rate"), Combo->RequestComboAttack(0.f));
    if (!TestTrue(TEXT("Start"), Combo->RequestComboAttack())) return false;
    TestFalse(TEXT("Too early"), Combo->RequestComboAttack());
    Advance(8);
    TestTrue(TEXT("Buffer one press"), Combo->RequestComboAttack(1.25f));
    TestFalse(TEXT("Reject a second pending press"), Combo->RequestComboAttack());
    Advance(6);
    TestTrue(TEXT("Press survives the gap"), Combo->bAttackBuffered && !Combo->bCanBufferInput);
    Advance(4);
    TestEqual(TEXT("Automatic transition"), Combo->ComboIndex, 1);
    TestFalse(TEXT("Consumed once"), Combo->bAttackBuffered);
    TestEqual(TEXT("Buffered rate"), Anim->Montage_GetPlayRate(Combo->AttackMontages[1]), 1.25f);
    Advance(13);
    TestTrue(TEXT("Window open after previous montage ends"), Combo->bCanContinueCombo);
    TestTrue(TEXT("Immediate transition"), Combo->RequestComboAttack());
    TestEqual(TEXT("Last step"), Combo->ComboIndex, 2);
    Advance(8);
    TestFalse(TEXT("No buffer on final step"), Combo->RequestComboAttack());
    Advance(18);
    TestFalse(TEXT("No wraparound"), Combo->RequestComboAttack());
    Advance(500);
    TestFalse(TEXT("Natural completion"), Combo->IsAttacking());

    TestTrue(TEXT("Restart"), Combo->RequestComboAttack());
    Advance(8);
    TestTrue(TEXT("Pending before cancel"), Combo->RequestComboAttack());
    Combo->CancelCombo();
    TestFalse(TEXT("Cancel clears buffer"), Combo->bAttackBuffered);
    TestTrue(TEXT("Replay same montage while old one blends out"), Combo->RequestComboAttack());
    Advance(18);
    TestEqual(TEXT("Old callbacks ignored"), Combo->ComboIndex, 0);
    Advance(11);
    TestFalse(TEXT("Too late"), Combo->RequestComboAttack());
    Anim->Montage_Play(Combo->AttackMontages[1]);
    Advance(10);
    TestFalse(TEXT("External interruption resets combo"), Combo->IsAttacking());
    Combo->CancelCombo();
    TestTrue(TEXT("External playback unaffected"), Anim->Montage_IsPlaying(Combo->AttackMontages[1]));
    Anim->Montage_Stop(0.f);
    Advance(2);

    // Test a real attachment and scene queries, without changing any saved montage.
    auto* AttachmentAsset = LoadObject<USkeletalMesh>(nullptr,
        TEXT("/Game/Fab/Cyberpunk_Katana/cyberpunk_katana/StaticMeshes/SKM_cyberpunk_katana.SKM_cyberpunk_katana"));
    if (!TestNotNull(TEXT("Attachment"), AttachmentAsset)) return false;
    auto* Attachment = NewObject<USkeletalMeshComponent>(Character);
    Attachment->SetSkeletalMeshAsset(AttachmentAsset);
    Attachment->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Attachment->SetupAttachment(Mesh, TEXT("KatanaSocket"));
    Attachment->RegisterComponent();
    UAnimMontage* First = Combo->AttackMontages[0];
    auto* Window = NewObject<UANS_ComboHitWindow>(First);
    FAnimNotifyEvent& Notify = First->Notifies.AddDefaulted_GetRef();
    Notify.NotifyStateClass = Window;
    Notify.Link(First, 0.06f);
    Notify.EndLink.Link(First, 0.22f);
    Notify.SetDuration(0.16f);
    static_cast<UAnimSequenceBase*>(First)->RefreshCacheData();
    AddInfo(FString::Printf(TEXT("Local mesh extent %s"), *AttachmentAsset->GetBounds().BoxExtent.ToString()));

    auto SpawnBox = [World](FVector Location, ECollisionChannel Type)
    {
        AActor* Actor = World->SpawnActor<AActor>();
        UBoxComponent* Box = NewObject<UBoxComponent>(Actor);
        Actor->SetRootComponent(Box);
        Box->SetBoxExtent(FVector(4));
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->SetCollisionObjectType(Type);
        Box->SetCollisionResponseToAllChannels(ECR_Block);
        Box->SetWorldLocation(Location);
        Box->RegisterComponent();
        return Actor;
    };
    TestTrue(TEXT("Contact playback"), Combo->RequestComboAttack());
    Advance(4);
    TestFalse(TEXT("No sampling outside window"), Combo->PoseHandle.IsValid());
    Advance(4);
    if (!TestTrue(TEXT("Notify enables pose sampling"), Combo->PoseHandle.IsValid())) return false;
    const FVector Mid = (Combo->PreviousStart + Combo->PreviousEnd) * 0.5;
    const FVector Segment = Combo->PreviousEnd - Combo->PreviousStart;
    AddInfo(FString::Printf(TEXT("Socket-scaled contact length %.1f cm"), Segment.Size()));
    FVector Across, Other;
    Segment.GetSafeNormal().FindBestAxisVectors(Across, Other);
    const FVector Shift = Across * 300.0;
    // Choose the actual middle sample. This point is 150 cm from either pose.
    const int32 Count = FMath::Clamp(FMath::CeilToInt(Segment.Size() / (1.5 * Window->Radius)), 1, 24);
    const FVector Along = Combo->PreviousStart + Segment * (double(Count / 2) / Count);
    AActor* Crossed = SpawnBox(Along + Shift * 0.5, ECC_Pawn);
    AActor* AtEnd = SpawnBox(Mid + Shift, ECC_Pawn);
    AActor* Wall = SpawnBox((Mid + Shift) * 0.8, ECC_WorldStatic);
    Mesh->RefreshBoneTransforms();
    TestEqual(TEXT("Neither target overlaps the starting pose"), Combo->Contacted.Num(), 0);
    Attachment->AddWorldOffset(Shift);
    Mesh->RefreshBoneTransforms();
    TestTrue(TEXT("Between-pose contact"), Combo->Contacted.Contains(Crossed));
    TestFalse(TEXT("Visibility blocked"), Combo->Contacted.Contains(AtEnd));
    Wall->Destroy();
    Mesh->RefreshBoneTransforms();
    TestTrue(TEXT("Contact after obstruction clears"), Combo->Contacted.Contains(AtEnd));
    Mesh->RefreshBoneTransforms();
    TestEqual(TEXT("One entry per actor"), Combo->Contacted.Num(), 2);
    Advance(16);
    Mesh->RefreshBoneTransforms();
    TestFalse(TEXT("Window releases pose delegate"), Combo->PoseHandle.IsValid());
    Combo->CancelCombo();
    TestTrue(TEXT("Restart contact playback"), Combo->RequestComboAttack());
    Advance(8);
    Mesh->RefreshBoneTransforms();
    TestTrue(TEXT("New window can contact the same actor"), Combo->Contacted.Contains(AtEnd));
    Combo->CancelCombo();
    TestFalse(TEXT("Cancel releases pose delegate"), Combo->PoseHandle.IsValid());
    TestEqual(TEXT("Cancel clears contacts"), Combo->Contacted.Num(), 0);
    TestTrue(TEXT("Fast playback"), Combo->RequestComboAttack(2.f));
    Anim->UpdateAnimation(0.13f, false);
    Anim->DispatchQueuedAnimEvents();
    TestTrue(TEXT("Short window retains last sample for final pose"), Combo->bLastContactPose);
    Mesh->RefreshBoneTransforms();
    TestFalse(TEXT("Short window cleaned up"), Combo->PoseHandle.IsValid());
    return true;
}
#endif
