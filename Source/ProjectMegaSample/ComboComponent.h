#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ComboComponent.generated.h"

class UAnimInstance;
class UAnimMontage;
class UANS_ComboHitWindow;
class USkeletalMeshComponent;
struct FBranchingPointNotifyPayload;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FComboStepStarted, int32, StepIndex, UAnimMontage*, Montage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FComboFinished, bool, bInterrupted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(FComboHitDetected, AActor*, HitActor, const FHitResult&, Hit,
    FVector, HitDirection, int32, StepIndex, float, DamageMultiplier);

/** One component per character. Combo timing comes from native notify states on the montages. */
UCLASS(ClassGroup=(Animation), meta=(BlueprintSpawnableComponent))
class PROJECTMEGASAMPLE_API UComboComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UComboComponent();

    /** Ordered, non-looping montages in the same slot group. Configure before starting. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combo")
    TArray<TObjectPtr<UAnimMontage>> AttackMontages;

    /** Optional mesh on the owner. Defaults to Character.Mesh, then the first skeletal mesh. */
    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Combo")
    TObjectPtr<USkeletalMeshComponent> MeshOverride;

    /** Call once per press. True if started, advanced or stored one pending press. */
    UFUNCTION(BlueprintCallable, Category="Combo")
    bool RequestComboAttack(float PlayRate = 1.f);

    /** Discard pending input and stop only this component's montage instance. */
    UFUNCTION(BlueprintCallable, Category="Combo")
    void CancelCombo(float BlendOutTime = 0.1f);

    UFUNCTION(BlueprintPure, Category="Combo")
    bool IsAttacking() const { return ComboIndex != INDEX_NONE; }

    /** Zero-based. -1 while idle. */
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Combo")
    int32 ComboIndex = INDEX_NONE;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Combo")
    bool bCanBufferInput = false;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Combo")
    bool bCanContinueCombo = false;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Combo")
    bool bAttackBuffered = false;

    /** Use this for per-step gameplay costs, including steps started from the buffer. */
    UPROPERTY(BlueprintAssignable, Category="Combo")
    FComboStepStarted OnComboStepStarted;

    UPROPERTY(BlueprintAssignable, Category="Combo")
    FComboFinished OnComboFinished;

    /** One contact per actor per notify window. Apply team checks and damage in the listener. */
    UPROPERTY(BlueprintAssignable, Category="Combo|Contacts")
    FComboHitDetected OnComboHit;

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    friend class UANS_ComboWindow;
    friend class UANS_ComboInputBuffer;
    friend class UANS_ComboHitWindow;
    friend class FComboPlaybackTest;
    bool MatchesActiveMontage(const FBranchingPointNotifyPayload& Payload) const;
    void OpenContacts(const FBranchingPointNotifyPayload& Payload, UANS_ComboHitWindow* Window);
    void EndContacts(const FBranchingPointNotifyPayload& Payload, UANS_ComboHitWindow* Window);
    void SampleContacts();
    void ClearContacts();
    void HandleWindow(const FBranchingPointNotifyPayload& Payload, bool bBuffer, bool bOpening);
    bool PlayStep(int32 Index, float PlayRate);
    void ClearWindows();
    void Finish(bool bInterrupted, bool bStop, float BlendOutTime = 0.f, bool bBroadcast = true);
    void HandleBlendOut(UAnimMontage* Montage, bool bInterrupted, int32 InstanceId);
    void HandleEnded(UAnimMontage* Montage, bool bInterrupted, int32 InstanceId);

    UFUNCTION()
    void HandleAnimInitialized();

    TWeakObjectPtr<USkeletalMeshComponent> ActiveMesh;
    TWeakObjectPtr<UAnimInstance> ActiveAnim;
    TWeakObjectPtr<UAnimMontage> ActiveMontage;
    int32 ActiveId = INDEX_NONE;
    float BufferedRate = 1.f;
    bool bChangingStep = false;

    // Notify assets can be shared by multiple actors. All mutable data belongs to this play.
    TWeakObjectPtr<UANS_ComboHitWindow> ContactWindow;
    TWeakObjectPtr<USkeletalMeshComponent> ContactSource;
    FDelegateHandle PoseHandle;
    TSet<TWeakObjectPtr<AActor>> Contacted;
    FVector LocalStart = FVector::ZeroVector;
    FVector LocalEnd = FVector::ZeroVector;
    FVector PreviousStart = FVector::ZeroVector;
    FVector PreviousEnd = FVector::ZeroVector;
    bool bLastContactPose = false;
};
