#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SpeedPowerTrailComponent.h"
#include "ChargeRunComponent.generated.h"

class ACharacter;
class UCharacterMovementComponent;

UENUM(BlueprintType)
enum class EChargeRunEndReason : uint8
{
    Completed, HitObstacle, HitTarget, Cancelled, TargetLost, TimedOut, Stuck, LeftGround
};

USTRUCT(BlueprintType)
struct PROJECTMEGASAMPLE_API FChargeRunSettings
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charge", meta=(ClampMin="1", Units="cm/s"))
    float Speed = 1000.f;
    /** Horizontal centre-to-centre distance at which tracking ends permanently for this run. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charge", meta=(ClampMin="1", Units="cm"))
    float LockDistance = 400.f;
    /** Distance beyond the target's position at lock. Zero stops at the old target position. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charge", meta=(ClampMin="0", Units="cm"))
    float DistancePastTarget = 300.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charge", meta=(ClampMin="1", Units="deg/s"))
    float TrackingTurnRate = 180.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charge", meta=(ClampMin="0.1", Units="s"))
    float MaxDuration = 5.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charge", meta=(ClampMin="1", Units="cm"))
    float MaxTravelDistance = 5000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Charge", meta=(ClampMin="0.1", Units="s"))
    float StuckTimeout = 0.5f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FChargeRunLocked, FVector, TargetLocation, FVector, EndLocation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FChargeRunEnded, EChargeRunEndReason, Reason, AActor*, HitActor);

/** Straight ground charge using CharacterMovement collision and root-motion velocity.
 * No navigation detours, damage, montage, cooldown, ticket management or multiplayer prediction.
 * Use in-place locomotion; animation root motion conflicts with this movement source.
 */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class PROJECTMEGASAMPLE_API UChargeRunComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UChargeRunComponent();
    /** Applied on the next successful charge. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Charge|Visuals", meta=(ShowOnlyInnerProperties))
    FSpeedPowerTrailSettings SpeedPowerTrail;
    UFUNCTION(BlueprintCallable, Category="Combat|Charge")
    bool TryStartCharge(AActor* Target, const FChargeRunSettings& Settings);
    UFUNCTION(BlueprintCallable, Category="Combat|Charge")
    void CancelCharge();
    UFUNCTION(BlueprintPure, Category="Combat|Charge")
    bool IsCharging() const { return bCharging; }
    UFUNCTION(BlueprintPure, Category="Combat|Charge")
    bool IsDirectionLocked() const { return bLocked; }
    UPROPERTY(BlueprintReadOnly, Category="Combat|Charge")
    FVector LockedTargetLocation = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Combat|Charge")
    FVector LockedEndLocation = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Combat|Charge")
    EChargeRunEndReason LastEndReason = EChargeRunEndReason::Cancelled;
    UPROPERTY(BlueprintAssignable, Category="Combat|Charge")
    FChargeRunLocked OnDirectionLocked;
    UPROPERTY(BlueprintAssignable, Category="Combat|Charge")
    FChargeRunEnded OnChargeEnded;
    uint64 GetRunId() const { return RunId; }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
private:
    friend class FChargeRunTest;
    UFUNCTION()
    void OnOwnerHit(UPrimitiveComponent* Component, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
        FVector Impulse, const FHitResult& Hit);
    void Finish(EChargeRunEndReason Reason, bool bNotify = true);
    void LockDirection();
    UPROPERTY(Transient)
    TObjectPtr<USpeedPowerTrailComponent> ActiveTrail;
    TWeakObjectPtr<ACharacter> Character;
    TWeakObjectPtr<UCharacterMovementComponent> Movement;
    TWeakObjectPtr<AActor> ChargeTarget;
    TWeakObjectPtr<AActor> PendingHitActor;
    FChargeRunSettings ActiveSettings;
    FVector Direction = FVector::ZeroVector;
    FVector PreviousLocation = FVector::ZeroVector;
    float Elapsed = 0.f;
    float Travelled = 0.f;
    float StuckTime = 0.f;
    uint16 SourceId = 0;
    uint64 RunId = 0;
    bool bCharging = false;
    bool bLocked = false;
    bool bPendingHit = false;
    bool bSavedOrientToMovement = false;
    bool bSavedControllerDesiredRotation = false;
    bool bSavedControllerYaw = false;
};
