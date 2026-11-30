#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DashComponent.generated.h"

class ACharacter;
class UCharacterMovementComponent;

UENUM(BlueprintType)
enum class EDashEndReason : uint8 { Completed, Blocked, Cancelled };
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDashStarted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDashEnded, EDashEndReason, Reason);

/** Fixed horizontal speed dash through CharacterMovement, without LaunchCharacter.
 * Uses game time (including time dilation). Multiplayer prediction is not implemented. */
UCLASS(ClassGroup=(Movement), meta=(BlueprintSpawnableComponent))
class PROJECTMEGASAMPLE_API UDashComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UDashComponent();
    /** World-space direction. Zero uses last movement input, then actor forward.
     * Call once after checking stamina; charge stamina only on success. */
    UFUNCTION(BlueprintCallable, Category="Movement|Dash")
    bool TryStartDash(FVector Direction);
    UFUNCTION(BlueprintCallable, Category="Movement|Dash")
    void CancelDash();
    UFUNCTION(BlueprintPure, Category="Movement|Dash")
    bool IsDashing() const { return bDashing; }
    UFUNCTION(BlueprintPure, Category="Movement|Dash")
    float GetCooldownRemaining() const;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement|Dash", meta=(ClampMin="1", Units="cm"))
    float DashDistance = 600.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement|Dash", meta=(ClampMin="0.01", Units="s"))
    float DashDuration = 0.25f;
    /** Cooldown starts when dash ends, including cancellation. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement|Dash", meta=(ClampMin="0", Units="s"))
    float Cooldown = 0.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement|Dash")
    bool bAllowAirDash = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement|Dash")
    bool bStopOnWall = true;
    UPROPERTY(BlueprintAssignable, Category="Movement|Dash")
    FDashStarted OnDashStarted;
    UPROPERTY(BlueprintAssignable, Category="Movement|Dash")
    FDashEnded OnDashEnded;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
private:
    friend class FDashMovementTest;
    UFUNCTION()
    void OnOwnerHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
        UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);
    void FinishDash(EDashEndReason Reason, bool bNotify = true);
    TWeakObjectPtr<ACharacter> Character;
    TWeakObjectPtr<UCharacterMovementComponent> Movement;
    uint16 SourceId = 0;
    bool bDashing = false;
    bool bWallHit = false;
    bool bActiveStopOnWall = true;
    float ActiveCooldown = 0.f;
    double CooldownEndTime = 0.0;
    FVector DashDirection = FVector::ZeroVector;
};
