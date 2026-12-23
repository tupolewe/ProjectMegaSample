#include "RangedAccuracyLibrary.h"
#include "GameFramework/Actor.h"

float URangedAccuracyLibrary::CalculateRangedAccuracy(const AActor* Attacker, const AActor* Target,
    float& TargetSpeed, float& LateralSpeed, float BaseAccuracy, float MinAccuracy,
    float MaxTargetSpeed, float DirectionInfluence, float DistanceInfluence, float MaxAccuracyDistance)
{
    TargetSpeed = LateralSpeed = 0.f;
    if (!IsValid(Attacker) || !IsValid(Target) || Attacker == Target)
    {
        return 0.f;
    }

    const FVector Offset = Target->GetActorLocation() - Attacker->GetActorLocation();
    const FVector Velocity = Target->GetVelocity();
    const FVector Direction = Offset.GetSafeNormal2D();
    TargetSpeed = Velocity.Size2D();
    // Directly above/below the shooter, all horizontal motion is transverse.
    LateralSpeed = Direction.IsZero() ? TargetSpeed :
        static_cast<float>(FMath::Abs(Direction.X * Velocity.Y - Direction.Y * Velocity.X));

    const float Base = FMath::Clamp(BaseAccuracy, 0.f, 1.f);
    const float Floor = FMath::Clamp(MinAccuracy, 0.f, Base);
    const float Speed = FMath::Lerp(TargetSpeed, LateralSpeed, FMath::Clamp(DirectionInfluence, 0.f, 1.f));
    const float MotionPenalty = MaxTargetSpeed > 0.f ? FMath::Clamp(Speed / MaxTargetSpeed, 0.f, 1.f) : 0.f;
    const float Range = MaxAccuracyDistance > 0.f ?
        FMath::Clamp(static_cast<float>(Offset.Size()) / MaxAccuracyDistance, 0.f, 1.f) : 0.f;
    const float RangePenalty = Range * FMath::Clamp(DistanceInfluence, 0.f, 1.f);
    return FMath::Lerp(Floor, Base, (1.f - MotionPenalty) * (1.f - RangePenalty));
}
