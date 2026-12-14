#include "ChargeRunComponent.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"

UChargeRunComponent::UChargeRunComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UChargeRunComponent::BeginPlay()
{
    Super::BeginPlay();
    Character = Cast<ACharacter>(GetOwner());
    if (Character.IsValid())
    {
        Movement = Character->GetCharacterMovement();
        Character->GetCapsuleComponent()->OnComponentHit.AddDynamic(this, &UChargeRunComponent::OnOwnerHit);
        if (Movement.IsValid()) Movement->AddTickPrerequisiteComponent(this);
    }
}

bool UChargeRunComponent::TryStartCharge(AActor* Target, const FChargeRunSettings& Settings)
{
    ACharacter* C = Character.Get();
    UCharacterMovementComponent* Move = Movement.Get();
    if (bCharging || !C || !Move || !IsValid(Target) || Target == C || Target->GetWorld() != GetWorld()
        || !Move->IsActive() || !Move->IsMovingOnGround() || C->IsPlayingRootMotion() || Move->HasRootMotionSources()
        || !FMath::IsFinite(Settings.Speed) || Settings.Speed <= 0.f
        || !FMath::IsFinite(Settings.LockDistance) || Settings.LockDistance <= 0.f
        || !FMath::IsFinite(Settings.DistancePastTarget) || Settings.DistancePastTarget < 0.f
        || !FMath::IsFinite(Settings.TrackingTurnRate) || Settings.TrackingTurnRate <= 0.f
        || !FMath::IsFinite(Settings.MaxDuration) || Settings.MaxDuration < 0.1f
        || !FMath::IsFinite(Settings.MaxTravelDistance) || Settings.MaxTravelDistance <= 0.f
        || !FMath::IsFinite(Settings.StuckTimeout) || Settings.StuckTimeout < 0.1f)
        return false;
    const FVector Offset = Target->GetActorLocation() - C->GetActorLocation();
    if (Offset.ContainsNaN() || Offset.SizeSquared2D() < 1.f) return false;
    Direction = Offset.GetSafeNormal2D();
    TSharedPtr<FRootMotionSource_ConstantForce> Source = MakeShared<FRootMotionSource_ConstantForce>();
    Source->InstanceName = TEXT("HeavyChargeRun");
    Source->Priority = 1000;
    Source->AccumulateMode = ERootMotionAccumulateMode::Override;
    Source->Duration = Settings.MaxDuration + 1.f;
    Source->Force = Direction * Settings.Speed;
    Source->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
    Source->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
    Source->FinishVelocityParams.SetVelocity = FVector::ZeroVector;
    SourceId = Move->ApplyRootMotionSource(Source);
    if (SourceId == uint16(ERootMotionSourceID::Invalid)) return false;

    if (AAIController* AI = Cast<AAIController>(C->GetController())) AI->StopMovement();
    C->ConsumeMovementInputVector();
    ActiveSettings = Settings;
    ChargeTarget = Target;
    bSavedOrientToMovement = Move->bOrientRotationToMovement;
    bSavedControllerDesiredRotation = Move->bUseControllerDesiredRotation;
    bSavedControllerYaw = C->bUseControllerRotationYaw;
    Move->bOrientRotationToMovement = false;
    Move->bUseControllerDesiredRotation = false;
    C->bUseControllerRotationYaw = false;
    PreviousLocation = C->GetActorLocation();
    Elapsed = Travelled = StuckTime = 0.f;
    bLocked = bPendingHit = false;
    PendingHitActor.Reset();
    LockedTargetLocation = LockedEndLocation = FVector::ZeroVector;
    bCharging = true;
    ++RunId;
    SetComponentTickEnabled(true);
    C->SetActorRotation(Direction.Rotation());
    if (SpeedPowerTrail.bEnabled && GetNetMode() != NM_DedicatedServer &&
        (SpeedPowerTrail.Intensity > 0.f || SpeedPowerTrail.HeatDistortion > 0.f))
    {
        ActiveTrail = NewObject<USpeedPowerTrailComponent>(C, NAME_None, RF_Transient);
        ActiveTrail->RegisterComponent();
        ActiveTrail->StartTrail(SpeedPowerTrail);
    }
    // Lock and broadcast on the first movement tick, after the owning BT task has registered this run.
    return true;
}

void UChargeRunComponent::LockDirection()
{
    if (bLocked || !Character.IsValid() || !ChargeTarget.IsValid()) return;
    LockedTargetLocation = ChargeTarget->GetActorLocation();
    Direction = (LockedTargetLocation - Character->GetActorLocation()).GetSafeNormal2D();
    if (Direction.IsNearlyZero()) Direction = Character->GetActorForwardVector().GetSafeNormal2D();
    LockedEndLocation = LockedTargetLocation + Direction * ActiveSettings.DistancePastTarget;
    LockedEndLocation.Z = Character->GetActorLocation().Z;
    bLocked = true;
    OnDirectionLocked.Broadcast(LockedTargetLocation, LockedEndLocation);
}

void UChargeRunComponent::OnOwnerHit(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*,
    FVector, const FHitResult& Hit)
{
    if (bCharging && !bPendingHit && Movement.IsValid() && Hit.bBlockingHit
        && !Movement->IsWalkable(Hit) && FVector::DotProduct(Hit.ImpactNormal, Direction) < -0.1f)
    {
        bPendingHit = true;
        PendingHitActor = OtherActor;
    }
}

void UChargeRunComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    if (!bCharging || DeltaTime <= 0.f) return;
    ACharacter* C = Character.Get();
    UCharacterMovementComponent* Move = Movement.Get();
    if (!C || !Move || !Move->IsActive() || C->IsPlayingRootMotion()) { Finish(EChargeRunEndReason::Cancelled); return; }
    if (bPendingHit)
    {
        Finish(PendingHitActor.IsValid() && PendingHitActor == ChargeTarget
            ? EChargeRunEndReason::HitTarget : EChargeRunEndReason::HitObstacle);
        return;
    }
    if (!Move->IsMovingOnGround()) { Finish(EChargeRunEndReason::LeftGround); return; }
    Elapsed += DeltaTime;
    const FVector Position = C->GetActorLocation();
    const float Step = FVector::Dist2D(Position, PreviousLocation);
    Travelled += Step;
    PreviousLocation = Position;
    StuckTime = Step < FMath::Min(0.5f, ActiveSettings.Speed * DeltaTime * 0.1f)
        ? StuckTime + DeltaTime : 0.f;
    if (Elapsed >= ActiveSettings.MaxDuration || Travelled >= ActiveSettings.MaxTravelDistance)
    { Finish(EChargeRunEndReason::TimedOut); return; }
    if (StuckTime >= ActiveSettings.StuckTimeout) { Finish(EChargeRunEndReason::Stuck); return; }

    if (!bLocked)
    {
        if (!ChargeTarget.IsValid()) { Finish(EChargeRunEndReason::TargetLost); return; }
        const FVector Offset = ChargeTarget->GetActorLocation() - Position;
        if (Offset.ContainsNaN()) { Finish(EChargeRunEndReason::TargetLost); return; }
        // Lock before the next step would cross the threshold, so a fast run cannot skip the window.
        if (Offset.Size2D() <= ActiveSettings.LockDistance + ActiveSettings.Speed * DeltaTime)
        {
            const uint64 BeforeLockId = RunId;
            LockDirection();
            if (!bCharging || RunId != BeforeLockId) return;
        }
        else Direction = FMath::RInterpConstantTo(Direction.Rotation(), Offset.Rotation(), DeltaTime,
            ActiveSettings.TrackingTurnRate).Vector().GetSafeNormal2D();
    }
    float Speed = FMath::Min(ActiveSettings.Speed,
        FMath::Max(0.f, ActiveSettings.MaxTravelDistance - Travelled) / DeltaTime);
    if (bLocked)
    {
        const float Remaining = FVector::DotProduct(LockedEndLocation - Position, Direction);
        if (Remaining <= 1.f) { Finish(EChargeRunEndReason::Completed); return; }
        Speed = FMath::Min(Speed, Remaining / DeltaTime);
    }
    TSharedPtr<FRootMotionSource> Base = Move->GetRootMotionSourceByID(SourceId);
    if (!Base.IsValid() || Base->Status.HasFlag(ERootMotionSourceStatusFlags::MarkedForRemoval)
        || Base->Status.HasFlag(ERootMotionSourceStatusFlags::Finished))
    { Finish(EChargeRunEndReason::Cancelled); return; }
    StaticCastSharedPtr<FRootMotionSource_ConstantForce>(Base)->Force = Direction * Speed;
    C->ConsumeMovementInputVector();
    C->SetActorRotation(Direction.Rotation());
}

void UChargeRunComponent::Finish(EChargeRunEndReason Reason, bool bNotify)
{
    if (!bCharging) return;
    bCharging = false;
    LastEndReason = Reason;
    SetComponentTickEnabled(false);
    if (IsValid(ActiveTrail))
    {
        if (bNotify) ActiveTrail->StopTrail();
        else ActiveTrail->DestroyComponent();
    }
    ActiveTrail = nullptr;
    if (UCharacterMovementComponent* Move = Movement.Get())
    {
        Move->RemoveRootMotionSourceByID(SourceId);
        Move->Velocity.X = Move->Velocity.Y = 0.f;
        Move->bOrientRotationToMovement = bSavedOrientToMovement;
        Move->bUseControllerDesiredRotation = bSavedControllerDesiredRotation;
    }
    if (Character.IsValid()) Character->bUseControllerRotationYaw = bSavedControllerYaw;
    SourceId = 0;
    AActor* HitActor = PendingHitActor.Get();
    ChargeTarget.Reset();
    PendingHitActor.Reset();
    if (bNotify) OnChargeEnded.Broadcast(Reason, HitActor);
}

void UChargeRunComponent::CancelCharge() { Finish(EChargeRunEndReason::Cancelled); }

void UChargeRunComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    Finish(EChargeRunEndReason::Cancelled, false);
    if (Movement.IsValid()) Movement->RemoveTickPrerequisiteComponent(this);
    if (Character.IsValid()) Character->GetCapsuleComponent()->OnComponentHit.RemoveDynamic(this, &UChargeRunComponent::OnOwnerHit);
    Super::EndPlay(Reason);
}
