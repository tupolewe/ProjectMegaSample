#include "RPGAttributesComponent.h"

int32 FRPGAttributes::GetLevel(ERPGAttribute Attribute) const
{
    switch (Attribute)
    {
    case ERPGAttribute::Body: return Body;
    case ERPGAttribute::Reflexes: return Reflexes;
    case ERPGAttribute::Intelligence: return Intelligence;
    case ERPGAttribute::Ninjutsu: return Ninjutsu;
    default: return 0;
    }
}

int64 FRPGAttributes::Spent() const
{
    return int64(Body) + Reflexes + Intelligence + Ninjutsu - 4;
}

bool FRPGAttributes::IsValidAllocation(int32 Budget, bool bRequireAllPoints) const
{
    for (int32 Level : {Body, Reflexes, Intelligence, Ninjutsu})
    {
        if (Level < 1 || Level > 5) return false;
    }
    return bRequireAllPoints ? Spent() == Budget : Spent() <= Budget;
}

URPGAttributesComponent::URPGAttributesComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void URPGAttributesComponent::OnRegister()
{
    Super::OnRegister();
    if (GetWorld() && GetWorld()->IsGameWorld() && !ValidateBuild(Attributes, false))
    {
        UE_LOG(LogTemp, Warning, TEXT("%s: Invalid starting allocation, resetting RPG attributes."), *GetPathName());
        ResetAttributes();
    }
}

int32 URPGAttributesComponent::GetAvailablePoints() const
{
    return int32(FMath::Clamp<int64>(int64(PointBudget) - Attributes.Spent(), 0, 16));
}

bool URPGAttributesComponent::ValidateBuild(const FRPGAttributes& Build, bool bRequireAllPoints) const
{
    return Build.IsValidAllocation(PointBudget, bRequireAllPoints);
}

bool URPGAttributesComponent::ApplyBuild(const FRPGAttributes& Build, bool bRequireAllPoints)
{
    if (!ValidateBuild(Build, bRequireAllPoints)) return false;
    if (Attributes.Body == Build.Body && Attributes.Reflexes == Build.Reflexes &&
        Attributes.Intelligence == Build.Intelligence && Attributes.Ninjutsu == Build.Ninjutsu) return true;
    Attributes = Build;
    OnAttributesChanged.Broadcast(Attributes);
    return true;
}

bool URPGAttributesComponent::ChangeLevel(ERPGAttribute Attribute, int32 Delta)
{
    if (!ValidateBuild(Attributes, false)) return false;
    FRPGAttributes Next = Attributes;
    switch (Attribute)
    {
    case ERPGAttribute::Body: Next.Body += Delta; break;
    case ERPGAttribute::Reflexes: Next.Reflexes += Delta; break;
    case ERPGAttribute::Intelligence: Next.Intelligence += Delta; break;
    case ERPGAttribute::Ninjutsu: Next.Ninjutsu += Delta; break;
    default: return false;
    }
    return ApplyBuild(Next);
}

bool URPGAttributesComponent::TryAddAttributePoint(ERPGAttribute Attribute)
{
    return ChangeLevel(Attribute, 1);
}

bool URPGAttributesComponent::TryRemoveAttributePoint(ERPGAttribute Attribute)
{
    return ChangeLevel(Attribute, -1);
}

void URPGAttributesComponent::ResetAttributes()
{
    ApplyBuild(FRPGAttributes());
}
