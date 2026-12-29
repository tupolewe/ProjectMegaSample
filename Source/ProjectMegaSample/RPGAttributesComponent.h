#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RPGAttributesComponent.generated.h"

UENUM(BlueprintType)
enum class ERPGAttribute : uint8
{
    Body, Reflexes, Intelligence, Ninjutsu
};

USTRUCT(BlueprintType)
struct PROJECTMEGASAMPLE_API FRPGAttributes
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RPG", meta=(ClampMin="1", ClampMax="5"))
    int32 Body = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RPG", meta=(ClampMin="1", ClampMax="5"))
    int32 Reflexes = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RPG", meta=(ClampMin="1", ClampMax="5"))
    int32 Intelligence = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="RPG", meta=(ClampMin="1", ClampMax="5"))
    int32 Ninjutsu = 1;

    int32 GetLevel(ERPGAttribute Attribute) const;
    bool IsValidAllocation(int32 Budget, bool bRequireAllPoints = false) const;
    int64 Spent() const;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FRPGAttributesChanged, const FRPGAttributes&, Attributes);

UCLASS(ClassGroup=(RPG), meta=(BlueprintSpawnableComponent, DisplayName="RPG Attributes"))
class PROJECTMEGASAMPLE_API URPGAttributesComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    URPGAttributesComponent();

    UFUNCTION(BlueprintPure, Category="RPG|Attributes")
    FRPGAttributes GetAttributes() const { return Attributes; }

    UFUNCTION(BlueprintPure, Category="RPG|Attributes")
    int32 GetAttributeLevel(ERPGAttribute Attribute) const { return Attributes.GetLevel(Attribute); }

    UFUNCTION(BlueprintPure, Category="RPG|Attributes")
    int32 GetAvailablePoints() const;

    UFUNCTION(BlueprintPure, Category="RPG|Attributes")
    bool ValidateBuild(const FRPGAttributes& Build, bool bRequireAllPoints = true) const;

    /** Applies all four levels atomically. Partial allocations are valid during point selection. */
    UFUNCTION(BlueprintCallable, Category="RPG|Attributes")
    bool ApplyBuild(const FRPGAttributes& Build, bool bRequireAllPoints = false);

    UFUNCTION(BlueprintCallable, Category="RPG|Attributes")
    bool TryAddAttributePoint(ERPGAttribute Attribute);

    UFUNCTION(BlueprintCallable, Category="RPG|Attributes")
    bool TryRemoveAttributePoint(ERPGAttribute Attribute);

    UFUNCTION(BlueprintCallable, Category="RPG|Attributes")
    void ResetAttributes();

    UPROPERTY(BlueprintAssignable, Category="RPG|Attributes")
    FRPGAttributesChanged OnAttributesChanged;

protected:
    virtual void OnRegister() override;

private:
    UPROPERTY(EditAnywhere, Category="RPG|Attributes", meta=(ClampMin="0", ClampMax="16"))
    int32 PointBudget = 8;

    UPROPERTY(EditAnywhere, Category="RPG|Attributes")
    FRPGAttributes Attributes;

    bool ChangeLevel(ERPGAttribute Attribute, int32 Delta);
};
