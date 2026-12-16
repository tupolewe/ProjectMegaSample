#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StructUtils/InstancedStruct.h"
#include "ParryComponent.generated.h"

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

    /** Unmodified snapshot supplied by Register Incoming Attack From Damage Info. */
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

    /** Returns an ID unique to this component or -1 on failure. Negative delay uses HitDelay.
     * Even a zero delay is queued, so the caller can store context under the returned ID. */
    UFUNCTION(BlueprintCallable, Category="Parry")
    int32 RegisterIncomingAttack(AActor* Source, float BaseAmount, bool bCanBeBlocked = true,
        bool bCanBeParried = true, float DelayOverride = -1.f);

    /** Wrap S_DamageInfo with Make Instanced Struct. Returns -1 for invalid or incompatible data. */
    UFUNCTION(BlueprintCallable, Category="Parry")
    int32 RegisterIncomingAttackFromDamageInfo(AActor* Source, const FInstancedStruct& DamageInfo,
        float DelayOverride = -1.f);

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
    using FPendingContact = FParryPendingContact;
    int32 QueueContact(AActor* Source, float BaseAmount, bool bCanBeBlocked,
        bool bCanBeParried, float DelayOverride, const FInstancedStruct& DamageInfo);

    const FPendingContact* FindContact(int32 Id) const;
    EParryOutcome Predict(const FPendingContact& Contact) const;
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
