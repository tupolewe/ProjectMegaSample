#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StructUtils/InstancedStruct.h"
#include "ParryComponent.generated.h"

class UANS_MeleeParryWindow;
class UAnimInstance;
class USkeletalMeshComponent;
struct FAnimNotifyEvent;

UENUM(BlueprintType)
enum class EParryOutcome : uint8
{
    PerfectParry,
    NormalBlock,
    BlockFailed
};

USTRUCT(BlueprintType)
struct PROJECTMEGASAMPLE_API FParryResolution
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Parry")
    int32 AttackId = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category="Parry")
    EParryOutcome Outcome = EParryOutcome::BlockFailed;

    /** Can be null if the source has left the world. */
    UPROPERTY(BlueprintReadOnly, Category="Parry")
    TObjectPtr<AActor> Source = nullptr;

    UPROPERTY(BlueprintReadOnly, Category="Parry")
    float IncomingAmount = 0.f;

    UPROPERTY(BlueprintReadOnly, Category="Parry")
    float ReflectedAmount = 0.f;

    /** Original damage payload. Confirmed melee contacts include the actual trace hit. */
    UPROPERTY(BlueprintReadOnly, Category="Parry")
    FInstancedStruct DamageInfo;

    /** Copy for the recipient. Uses ReflectedAmount for perfect results, otherwise IncomingAmount.
     * Both defense flags are cleared to avoid applying the same defense twice. */
    UPROPERTY(BlueprintReadOnly, Category="Parry")
    FInstancedStruct ResolvedDamageInfo;
};

/** Reflected so the collector can traverse object references inside each queued payload. */
USTRUCT()
struct FParryPendingContact
{
    GENERATED_BODY()

    int32 Id = INDEX_NONE;
    TWeakObjectPtr<AActor> Source;
    float Amount = 0.f;
    double Opens = 0.0;
    double Due = 0.0;
    bool bBlockable = false;
    bool bParryable = false;

    UPROPERTY()
    FInstancedStruct DamageInfo;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FParryResolved, const FParryResolution&, Resolution);
DECLARE_MULTICAST_DELEGATE_OneParam(FParryResolvedNative, const FParryResolution&);

/** Local game-time defense for confirmed incoming contacts. One perfect result per physical press.
 * Resolution is reported to the caller. No damage or animation is applied here. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class PROJECTMEGASAMPLE_API UParryComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UParryComponent();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Parry|Timing", meta=(ClampMin="0", Units="s"))
    float HitDelay = 0.50f;

    /** Earliest press relative to registration that can qualify for a perfect result. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Parry|Timing", meta=(ClampMin="0", Units="s"))
    float ParryStartDelay = 0.20f;

    /** Maximum age of a fresh press at the scheduled contact. Zero disables perfect results. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Parry|Timing", meta=(ClampMin="0", Units="s"))
    float PerfectParryWindow = 0.18f;

    /** Applies to normal blocks only. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Parry|Timing", meta=(ClampMin="0", Units="s"))
    float BlockStartupTime = 0.03f;

    /** Minimum time from a perfect result until a new press can qualify. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Parry|Timing", meta=(ClampMin="0", Units="s"))
    float ParryCooldown = 0.15f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Parry|Amounts", meta=(ClampMin="0", ClampMax="1"))
    float BlockDamageMultiplier = 0.25f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Parry|Amounts", meta=(ClampMin="0"))
    float ReflectDamageMultiplier = 1.5f;

    /** Call on Started. Repeated calls without StopBlock do not refresh the press. */
    UFUNCTION(BlueprintCallable, Category="Parry")
    bool StartBlock();

    /** Call on Completed, Canceled and unequip. Pending contacts still resolve. */
    UFUNCTION(BlueprintCallable, Category="Parry")
    void StopBlock();

    UFUNCTION(BlueprintPure, Category="Parry")
    bool IsBlocking() const { return bHeld; }

    /** Straight-line flight time in seconds for Delay Override. Invalid inputs return -1 to use Hit Delay.
     * @param Distance Distance from the projectile origin to the target in cm at launch.
     * @param ProjectileSpeed Constant speed in cm/s.
     */
    UFUNCTION(BlueprintPure, Category="Parry|Projectile", meta=(ReturnDisplayName="Hit Delay (Seconds)"))
    static float CalculateProjectileHitDelay(float Distance, float ProjectileSpeed);

    /** Returns an ID unique to this component or -1 on failure. Even zero delay is queued.
     * @param DelayOverride Seconds to impact. Negative uses Hit Delay.
     * @param ParryStartDelayOverride Earliest perfect press in seconds after registration. Negative uses Parry Start Delay.
     * @param PerfectParryWindowOverride Seconds before impact for a perfect press. Negative uses Perfect Parry Window, zero disables it for this hit.
     */
    UFUNCTION(BlueprintCallable, Category="Parry")
    int32 RegisterIncomingAttack(AActor* Source, float BaseAmount, bool bCanBeBlocked = true,
        bool bCanBeParried = true, float DelayOverride = -1.f,
        float ParryStartDelayOverride = -1.f, float PerfectParryWindowOverride = -1.f);

    /** Wrap S_DamageInfo with Make Instanced Struct. Returns -1 for invalid or incompatible data.
     * @param DelayOverride Seconds to impact. Negative uses Hit Delay.
     * @param ParryStartDelayOverride Earliest perfect press in seconds after registration. Negative uses Parry Start Delay.
     * @param PerfectParryWindowOverride Seconds before impact for a perfect press. Negative uses Perfect Parry Window, zero disables it for this hit.
     */
    UFUNCTION(BlueprintCallable, Category="Parry")
    int32 RegisterIncomingAttackFromDamageInfo(AActor* Source, const FInstancedStruct& DamageInfo,
        float DelayOverride = -1.f, float ParryStartDelayOverride = -1.f, float PerfectParryWindowOverride = -1.f);

    /** Look up the windup on this defender using the attacking hitbox's Mesh Comp and optional Strike Key. */
    UFUNCTION(BlueprintPure, Category="Parry|Melee")
    int32 GetPendingMeleeAttackId(USkeletalMeshComponent* AttackerMesh, FName StrikeKey = NAME_None) const;

    /** Resolve once at trace time. Pass Make Instanced Struct (S_DamageInfo) and the original Out Hit.
     * False means no resolution. Do not apply a second hit after a rejection. */
    UFUNCTION(BlueprintCallable, Category="Parry|Melee")
    bool ConfirmIncomingAttack(int32 AttackId, const FInstancedStruct& DamageInfo, const FHitResult& HitResult);

    UFUNCTION(BlueprintCallable, Category="Parry")
    bool CancelIncomingAttack(int32 AttackId);

    /** Discards all pending contacts and press state, e.g. on respawn. */
    UFUNCTION(BlueprintCallable, Category="Parry")
    void ResetParry();

    /** Preview at the scheduled time assuming the current input is held. Never consumes input. */
    UFUNCTION(BlueprintPure, Category="Parry")
    bool EvaluateBlock(int32 AttackId, EParryOutcome& PredictedOutcome) const;

    /** Time until the specified contact closes its window. Zero for unknown or non-parryable IDs. */
    UFUNCTION(BlueprintPure, Category="Parry")
    float GetParryRemainingTime(int32 AttackId) const;

    UFUNCTION(BlueprintPure, Category="Parry")
    bool IsParryWindowOpen(int32 AttackId) const;

    UPROPERTY(BlueprintAssignable, Category="Parry")
    FParryResolved OnPerfectParry;

    UPROPERTY(BlueprintAssignable, Category="Parry")
    FParryResolved OnNormalBlock;

    UPROPERTY(BlueprintAssignable, Category="Parry")
    FParryResolved OnBlockFailed;

    FParryResolvedNative OnResolvedNative;

protected:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    friend class UANS_MeleeParryWindow;
    using FPendingContact = FParryPendingContact;
    // Unconfirmed melee contacts cannot become damage just because a deadline passed.
    struct FMeleeWindup
    {
        int32 Id = INDEX_NONE;
        TWeakObjectPtr<USkeletalMeshComponent> Mesh;
        TWeakObjectPtr<UAnimInstance> Anim;
        TWeakObjectPtr<AActor> Source;
        int32 InstanceId = INDEX_NONE;
        FName StrikeKey;
        float BeginPosition = 0.f;
        float ImpactPosition = 0.f;
        float ExpirePosition = 0.f;
        double EarliestPress = 0.;
        float Window = 0.f;
        float ReflectMultiplier = 0.f;
        bool bBlockable = false;
        bool bDrawDebug = false;

        bool GetTimeToImpact(double& Remaining) const;
        void SetTiming(FPendingContact& Contact, double Due) const;
    };
    TArray<FMeleeWindup> MeleeWindups;
    void BeginMeleeAttack(USkeletalMeshComponent* Mesh, int32 InstanceId,
        const FAnimNotifyEvent& Event, const UANS_MeleeParryWindow& Window);
    void UpdateTickState();
    int32 QueueContact(AActor* Source, float BaseAmount, bool bCanBeBlocked,
        bool bCanBeParried, float DelayOverride, float ParryStartDelayOverride,
        float PerfectParryWindowOverride, const FInstancedStruct& DamageInfo);

    const FPendingContact* FindContact(int32 Id, FPendingContact& MeleePreview) const;
    EParryOutcome Predict(const FPendingContact& Contact) const;
    void ResolveContact(FPendingContact&& Contact, float ReflectMultiplier);
    void ResolveDue(double Now, bool bIncludeNow);

    UPROPERTY(Transient)
    TArray<FParryPendingContact> Pending;
    int32 LastId = 0;
    bool bHeld = false;
    bool bFreshPress = false;
    bool bParriedThisHold = false;
    bool bResolving = false;
    double PressTime = 0.0;
    double NextPressTime = 0.0;
};
