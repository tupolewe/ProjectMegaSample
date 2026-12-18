#include "ANS_ComboHitWindow.h"
#include "ComboComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

UANS_ComboHitWindow::UANS_ComboHitWindow()
{
    bIsNativeBranchingPoint = true;
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(245, 113, 48);
    bShouldFireInEditor = false;
#endif
}

#if WITH_EDITOR
bool UANS_ComboHitWindow::CanBePlaced(UAnimSequenceBase* Animation) const
{
    return IsValid(Animation) && Animation->IsA<UAnimMontage>();
}
#endif

namespace
{
    UComboComponent* ContactCombo(const FBranchingPointNotifyPayload& Payload)
    {
        AActor* Owner = IsValid(Payload.SkelMeshComponent) ? Payload.SkelMeshComponent->GetOwner() : nullptr;
        return IsValid(Owner) ? Owner->FindComponentByClass<UComboComponent>() : nullptr;
    }

    // Child world transforms may still describe the previous pose when bones are finalized.
    FTransform ContactTransform(const USkeletalMeshComponent* Mesh, const USkeletalMeshComponent* Source)
    {
        return Source->GetRelativeTransform() * Mesh->GetSocketTransform(Source->GetAttachSocketName());
    }

    // Apply reach after socket and weapon scale, preserving the original sweep direction.
    void ExtendBladeTip(const UANS_ComboHitWindow& Window, FVector& Start, FVector& End)
    {
        if (Window.ExtraReach <= 0.f) return;
        const FVector Extension = (End - Start).GetSafeNormal() * Window.ExtraReach;
        if (Window.bUseMeshBounds && Window.bTipAtBoundsMin)
            Start -= Extension;
        else
            End += Extension;
    }
}

void UANS_ComboHitWindow::BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload)
{
    if (UComboComponent* Combo = ContactCombo(Payload)) Combo->OpenContacts(Payload, this);
}

void UANS_ComboHitWindow::BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload)
{
    if (UComboComponent* Combo = ContactCombo(Payload)) Combo->EndContacts(Payload, this);
}

void UComboComponent::OpenContacts(const FBranchingPointNotifyPayload& Payload, UANS_ComboHitWindow* Window)
{
    if (!AllowsContactWindow(Payload)) return;
    ClearContacts();
    USkeletalMeshComponent* Mesh = ActiveMesh.Get();
    USkeletalMeshComponent* Source = nullptr;
    for (USceneComponent* Child : Mesh->GetAttachChildren())
    {
        auto* Candidate = Cast<USkeletalMeshComponent>(Child);
        if (IsValid(Candidate) && Candidate->GetAttachSocketName() == Window->AttachmentSocket &&
            Candidate->IsVisible() && !Candidate->bHiddenInGame && Candidate->GetSkeletalMeshAsset())
        {
            Source = Candidate;
            break;
        }
    }
    if (!Source || !Mesh->DoesSocketExist(Window->AttachmentSocket))
    {
        UE_LOG(LogTemp, Warning, TEXT("Combo Hit Window: no visible skeletal attachment on %s.%s"),
            *GetNameSafe(GetOwner()), *Window->AttachmentSocket.ToString());
        return;
    }

    LocalStart = Window->StartLocal;
    LocalEnd = Window->EndLocal;
    if (Window->bUseMeshBounds)
    {
        const FBoxSphereBounds Bounds = Source->GetSkeletalMeshAsset()->GetBounds();
        const FVector& Extent = Bounds.BoxExtent;
        const int32 XY = Extent.X >= Extent.Y ? 0 : 1;
        const int32 Axis = Extent.Z > Extent[XY] ? 2 : XY;
        FVector Offset = FVector::ZeroVector;
        Offset[Axis] = Bounds.BoxExtent[Axis];
        LocalStart = Bounds.Origin - Offset;
        LocalEnd = Bounds.Origin + Offset;
    }

    ContactSource = Source;
    ContactWindow = Window;
    const FTransform Previous = ContactTransform(Mesh, Source);
    PreviousStart = Previous.TransformPosition(LocalStart);
    PreviousEnd = Previous.TransformPosition(LocalEnd);
    ExtendBladeTip(*Window, PreviousStart, PreviousEnd);
    PoseHandle = Mesh->RegisterOnBoneTransformsFinalizedDelegate(
        FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &UComboComponent::SampleContacts));
}

void UComboComponent::EndContacts(const FBranchingPointNotifyPayload& Payload, UANS_ComboHitWindow* Window)
{
    if (Payload.MontageInstanceID != ActiveId || Payload.SkelMeshComponent != ActiveMesh.Get() ||
        ContactWindow.Get() != Window) return;
    // A short window may start and end during the same animation update.
    if (Payload.bReachedEnd && MatchesActiveMontage(Payload)) bLastContactPose = true;
    else ClearContacts();
}

void UComboComponent::ClearContacts()
{
    if (PoseHandle.IsValid() && ActiveMesh.IsValid())
        ActiveMesh->UnregisterOnBoneTransformsFinalizedDelegate(PoseHandle);
    PoseHandle.Reset();
    ContactSource.Reset();
    ContactWindow.Reset();
    Contacted.Reset();
    bLastContactPose = false;
}

void UComboComponent::SampleContacts()
{
    USkeletalMeshComponent* Mesh = ActiveMesh.Get();
    USkeletalMeshComponent* Source = ContactSource.Get();
    const UANS_ComboHitWindow* Window = ContactWindow.Get();
    UWorld* World = GetWorld();
    const auto* Instance = ActiveAnim.IsValid() && ActiveMontage.IsValid()
        ? ActiveAnim->GetActiveInstanceForMontage(ActiveMontage.Get()) : nullptr;
    if (!World || !Window || !Mesh || !Source || !Instance || Instance->GetInstanceID() != ActiveId ||
        Mesh->GetAnimInstance() != ActiveAnim.Get() || Source->GetAttachParent() != Mesh ||
        Source->GetAttachSocketName() != Window->AttachmentSocket || !Source->IsVisible() || Source->bHiddenInGame)
    {
        ClearContacts();
        return;
    }

    const FTransform Current = ContactTransform(Mesh, Source);
    FVector Start = Current.TransformPosition(LocalStart);
    FVector End = Current.TransformPosition(LocalEnd);
    ExtendBladeTip(*Window, Start, End);
    const float Radius = FMath::Max(1.f, Window->Radius);
    const int32 Intervals = FMath::Clamp(FMath::CeilToInt(FVector::Distance(Start, End) / (1.5 * Radius)), 1, 24);
    const FCollisionShape Shape = FCollisionShape::MakeSphere(Radius);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ComboContacts), false, GetOwner());
    Params.AddIgnoredComponent(Source);
    const FCollisionObjectQueryParams Targets(ECC_Pawn);
    TArray<FHitResult> Hits;
    const FDelegateHandle Sampling = PoseHandle;
    const FVector Origin = GetOwner()->GetActorLocation();

    // Cover the current segment and the motion between consecutive poses.
    for (int32 Index = 0; Index <= Intervals + 1; ++Index)
    {
        const bool bSegment = Index > Intervals;
        const double Alpha = double(Index) / Intervals;
        const FVector From = bSegment ? Start : FMath::Lerp(PreviousStart, PreviousEnd, Alpha);
        const FVector To = bSegment ? End : FMath::Lerp(Start, End, Alpha);
#if ENABLE_DRAW_DEBUG
        if (Window->bDrawDebug)
        {
            DrawDebugLine(World, From, To, bSegment ? FColor::Orange : FColor::Cyan, false, 0.15f);
            DrawDebugSphere(World, To, Radius, 8, FColor::Orange, false, 0.08f);
        }
#endif
        World->SweepMultiByObjectType(Hits, From, To, FQuat::Identity, Targets, Shape, Params);
        for (const FHitResult& Hit : Hits)
        {
            AActor* Target = Hit.GetActor();
            if (!IsValid(Target) || Target == GetOwner() || Contacted.Contains(Target)) continue;
            if (Window->bCheckVisibility)
            {
                FCollisionQueryParams Sight(SCENE_QUERY_STAT(ComboVisibility), false, GetOwner());
                Sight.AddIgnoredActor(Target);
                if (World->LineTraceTestByChannel(Origin, Hit.ImpactPoint, ECC_Visibility, Sight)) continue;
            }
            Contacted.Add(Target);
#if ENABLE_DRAW_DEBUG
            if (Window->bDrawDebug) DrawDebugPoint(World, Hit.ImpactPoint, 12.f, FColor::Green, false, 0.4f);
#endif
            const FVector Direction = (To - From).GetSafeNormal(UE_SMALL_NUMBER, (Target->GetActorLocation() - Origin).GetSafeNormal());
            OnComboHit.Broadcast(Target, Hit, Direction, ComboIndex, Window->DamageMultiplier);
            // The listener may cancel, start a new step or destroy the owner.
            if (Sampling != PoseHandle || !IsValid(this) || !IsValid(Source) || !IsValid(GetOwner())) return;
        }
    }
    PreviousStart = Start;
    PreviousEnd = End;
    if (bLastContactPose) ClearContacts();
}
