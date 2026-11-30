#include "DashComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"

UDashComponent::UDashComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UDashComponent::BeginPlay()
{
    Super::BeginPlay();
    Character = Cast<ACharacter>(GetOwner());
    if (Character.IsValid())
    {
        Movement = Character->GetCharacterMovement();
        Character->GetCapsuleComponent()->OnComponentHit.AddDynamic(this, &UDashComponent::OnOwnerHit);
        if (Movement.IsValid()) AddTickPrerequisiteComponent(Movement.Get());
    }
}

float UDashComponent::GetCooldownRemaining() const
{
    return GetWorld() ? float(FMath::Max(0.0, CooldownEndTime - GetWorld()->GetTimeSeconds())) : 0.f;
}

bool UDashComponent::TryStartDash(FVector Direction)
{
    ACharacter* OwnerCharacter = Character.Get();
    UCharacterMovementComponent* Move = Movement.Get();
    if (!OwnerCharacter || !Move || !GetWorld() || bDashing || GetCooldownRemaining() > 0.f
        || !Move->IsActive() || (!Move->IsMovingOnGround() && !(bAllowAirDash && Move->IsFalling()))
        || OwnerCharacter->IsPlayingRootMotion() || Move->HasRootMotionSources()
        || Direction.ContainsNaN() || !FMath::IsFinite(DashDistance) || DashDistance <= 0.f
        || !FMath::IsFinite(DashDuration) || DashDuration < 0.01f
        || !FMath::IsFinite(Cooldown) || Cooldown < 0.f) return false;

    Direction.Z = 0.0;
    if (!Direction.Normalize())
    {
        Direction = OwnerCharacter->GetLastMovementInputVector().GetSafeNormal2D();
        if (Direction.IsNearlyZero()) Direction = OwnerCharacter->GetActorForwardVector().GetSafeNormal2D();
    }
    if (Direction.IsNearlyZero()) return false;

    TSharedPtr<FRootMotionSource_ConstantForce> Source = MakeShared<FRootMotionSource_ConstantForce>();
    Source->InstanceName = TEXT("ComponentDash");
    Source->Priority = 1000;
    Source->AccumulateMode = ERootMotionAccumulateMode::Override;
    Source->Duration = DashDuration;
    Source->Force = Direction * (double(DashDistance) / DashDuration);
    Source->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
    Source->Settings.UnSetFlag(ERootMotionSourceSettingsFlags::DisablePartialEndTick);
    Source->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::MaintainLastRootMotionVelocity;
    SourceId = Move->ApplyRootMotionSource(Source);
    if (SourceId == uint16(ERootMotionSourceID::Invalid)) return false;
    DashDirection = Direction;
    ActiveCooldown = Cooldown;
    bActiveStopOnWall = bStopOnWall;
    bWallHit = false;
    bDashing = true;
    SetComponentTickEnabled(true);
    OnDashStarted.Broadcast();
    return true;
}

void UDashComponent::OnOwnerHit(UPrimitiveComponent*, AActor*, UPrimitiveComponent*, FVector, const FHitResult& Hit)
{
    // Floor/slope contacts must not cancel the dash. Defer cleanup until after movement.
    if (bDashing && bActiveStopOnWall && Movement.IsValid() && Hit.bBlockingHit
        && !Movement->IsWalkable(Hit) && FVector::DotProduct(Hit.ImpactNormal, DashDirection) < -0.1)
        bWallHit = true;
}

void UDashComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (!bDashing) return;
    UCharacterMovementComponent* Move = Movement.Get();
    if (!Move || !Move->IsActive() || (!Move->IsMovingOnGround() && !Move->IsFalling()))
    {
        FinishDash(EDashEndReason::Cancelled);
        return;
    }
    if (bWallHit)
    {
        FinishDash(EDashEndReason::Blocked);
        return;
    }
    TSharedPtr<FRootMotionSource> Source = Move->GetRootMotionSourceByID(SourceId);
    if (!Source.IsValid() || Source->Status.HasFlag(ERootMotionSourceStatusFlags::MarkedForRemoval))
        FinishDash(EDashEndReason::Cancelled);
    else if (Source->Status.HasFlag(ERootMotionSourceStatusFlags::Finished))
        FinishDash(EDashEndReason::Completed);
}

void UDashComponent::FinishDash(EDashEndReason Reason, bool bNotify)
{
    if (!bDashing) return;
    if (UCharacterMovementComponent* Move = Movement.Get())
    {
        Move->RemoveRootMotionSourceByID(SourceId);
        FVector Horizontal(Move->Velocity.X, Move->Velocity.Y, 0.0);
        Horizontal = Reason == EDashEndReason::Blocked ? FVector::ZeroVector
            : Horizontal.GetClampedToMaxSize(FMath::Max(0.f, Move->GetMaxSpeed()));
        Move->Velocity.X = Horizontal.X;
        Move->Velocity.Y = Horizontal.Y;
    }
    SourceId = 0;
    bDashing = false;
    SetComponentTickEnabled(false);
    if (GetWorld()) CooldownEndTime = GetWorld()->GetTimeSeconds() + ActiveCooldown;
    if (bNotify) OnDashEnded.Broadcast(Reason);
}

void UDashComponent::CancelDash()
{
    FinishDash(EDashEndReason::Cancelled);
}

void UDashComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    FinishDash(EDashEndReason::Cancelled, false);
    if (Character.IsValid()) Character->GetCapsuleComponent()->OnComponentHit.RemoveDynamic(this, &UDashComponent::OnOwnerHit);
    Super::EndPlay(EndPlayReason);
}
