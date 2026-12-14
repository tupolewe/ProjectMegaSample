#include "SpeedPowerTrailComponent.h"

#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

USpeedPowerTrailComponent::USpeedPowerTrailComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
    SetCanEverAffectNavigation(false);
    SetCastShadow(false);
    SetReceivesDecals(false);
    SetAbsolute(true, true, true);

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> FireAsset(
        TEXT("/Game/VFXy_Klaudii/SpeedPowerTrail/M_SpeedPowerTrail.M_SpeedPowerTrail"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> HeatAsset(
        TEXT("/Game/VFXy_Klaudii/SpeedPowerTrail/M_SpeedHeat.M_SpeedHeat"));
    FireMaterial = FireAsset.Object;
    HeatMaterial = HeatAsset.Object;
}

void USpeedPowerTrailComponent::StartTrail(const FSpeedPowerTrailSettings& Settings)
{
    const ACharacter* OwnerCharacter = CastChecked<ACharacter>(GetOwner());
    Style = Settings;
    Style.Length = FMath::Clamp(Style.Length, 50.f, 1500.f);
    Style.WidthScale = FMath::Clamp(Style.WidthScale, .2f, 3.f);
    Style.SparkCount = FMath::Clamp(Style.SparkCount, 0, 128);
    Style.FadeTime = FMath::Clamp(Style.FadeTime, 0.f, 1.f);
    const UCapsuleComponent* Capsule = OwnerCharacter->GetCapsuleComponent();
    Height = Capsule->GetScaledCapsuleHalfHeight() * .87f * Style.WidthScale;
    // Narrow collision capsules can be considerably thinner than the character's shoulders.
    Radius = FMath::Max(Capsule->GetScaledCapsuleRadius() * 1.42f * Style.WidthScale, Height * .49f);
    SetWorldLocation(OwnerCharacter->GetActorLocation());
    if (FireMaterial && Style.Intensity > 0.f)
    {
        Fire = UMaterialInstanceDynamic::Create(FireMaterial, this);
        Fire->SetVectorParameterValue(TEXT("CoreTint"), Style.CoreColor);
        Fire->SetVectorParameterValue(TEXT("TailTint"), Style.TailColor);
        SetMaterial(0, Fire);
    }
    if (HeatMaterial && Style.HeatDistortion > 0.f)
    {
        Heat = UMaterialInstanceDynamic::Create(HeatMaterial, this);
        SetMaterial(1, Heat);
    }
    RecordPath();
}

void USpeedPowerTrailComponent::StopTrail()
{
    if (Style.FadeTime <= 0.f || Age <= 0.f)
    {
        DestroyComponent();
        return;
    }
    bFading = true;
}

void USpeedPowerTrailComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    if (!IsValid(GetOwner()) || (!Fire && !Heat))
    {
        DestroyComponent();
        return;
    }
    if (!bFading)
    {
        RecordPath();
        Age += DeltaTime;
    }
    else
    {
        FadeElapsed += DeltaTime;
        if (FadeElapsed >= Style.FadeTime)
        {
            DestroyComponent();
            return;
        }
    }
    const float Rise = FMath::SmoothStep(0.f, .085f, Age) *
        FMath::SmoothStep(0.f, 42.f, static_cast<float>(Path.Last().Distance));
    const float Fade = bFading ? 1.f - FMath::SmoothStep(0.f, Style.FadeTime, FadeElapsed) : 1.f;
    RenderTrail(Rise * Fade);
}

void USpeedPowerTrailComponent::RecordPath()
{
    const FVector P = GetOwner()->GetActorLocation() - GetComponentLocation();
    const FVector F = GetOwner()->GetActorForwardVector().GetSafeNormal2D();
    if (Path.IsEmpty() || FVector::DistSquared(P, Path.Last().Point) > FMath::Square(Style.Length))
    {
        // A teleport must not draw a ribbon through the whole level.
        Path.Reset();
        Path.Add(FSample{P, F, 0.});
        return;
    }
    const double Step = FVector::Dist(P, Path.Last().Point);
    if (Step < 2.) return;
    Path.Add(FSample{P, F, Path.Last().Distance + Step});
    int32 First = 0;
    while (First + 1 < Path.Num() && Path.Last().Distance - Path[First + 1].Distance >= Style.Length)
    {
        ++First;
    }
    if (First > 0) Path.RemoveAt(0, First, EAllowShrinking::No);
}

void USpeedPowerTrailComponent::RenderTrail(float Alpha)
{
    if (Fire)
    {
        Fire->SetScalarParameterValue(TEXT("Power"), Alpha * Style.Intensity);
        BuildLayer(0, Alpha);
    }
    if (Heat)
    {
        Heat->SetScalarParameterValue(TEXT("HeatStrength"), Alpha * FMath::Min(Style.HeatDistortion, 3.f));
        BuildLayer(1, Alpha);
    }
}

void USpeedPowerTrailComponent::BuildLayer(int32 Layer, float Alpha)
{
    constexpr int32 Rings = 40;
    constexpr int32 Sides = 32;
    constexpr int32 Nose = 5;
    constexpr int32 Stride = Sides + 1;
    const bool bHeat = Layer == 1;
    const bool bCreate = GetProcMeshSection(Layer) == nullptr || GetProcMeshSection(Layer)->ProcVertexBuffer.IsEmpty();
    const int32 Sparks = bHeat ? 0 : Style.SparkCount;
    const int32 Count = (Rings + 1) * Stride + 4 * Sparks;
    Positions.Reset(Count);
    UVs.Reset(Count);
    Indices.Reset();
    auto Quad = [this](int32 A, int32 B, int32 C, int32 D)
    {
        Indices.Append({A, B, C, B, D, C});
    };
    const FSample& Head = Path.Last();
    const float Length = FMath::Min(Style.Length, static_cast<float>(Head.Distance));
    const float Time = Age + FadeElapsed;
    FVector Centers[Rings + 1];
    FVector Rights[Rings + 1];
    int32 Segment = Path.Num() - 1;
    for (int32 I = 0; I <= Rings; ++I)
    {
        const float U = float(I) / Rings;
        const float Tail = FMath::Max(0.f, float(I - Nose) / (Rings - Nose));
        const float Front = FMath::Max(0.f, 1.f - float(I) / Nose);
        const double Distance = Head.Distance - Tail * Length;
        while (Segment > 1 && Path[Segment - 1].Distance > Distance) --Segment;
        FVector Center = Head.Point;
        FVector Forward = Head.Forward;
        if (Segment > 0)
        {
            const FSample& A = Path[Segment - 1];
            const FSample& B = Path[Segment];
            const double T = FMath::Clamp((Distance - A.Distance) / (B.Distance - A.Distance), 0., 1.);
            Center = FMath::Lerp(A.Point, B.Point, T);
            Forward = FMath::Lerp(A.Forward, B.Forward, T).GetSafeNormal2D();
        }
        const FVector Right(-Forward.Y, Forward.X, 0.);
        Center += Forward * (Front * Radius * (bHeat ? 1.28f : 1.f));
        Center.Z += Height * (.04f + .24f * Tail * Tail);
        Centers[I] = Center;
        Rights[I] = Right;
        const float Profile = FMath::Sqrt(1.f - Front * Front) * (1.f - .29f * Tail) *
            (bHeat ? 1.23f : 1.f) * (.8f + .2f * Alpha);
        for (int32 J = 0; J <= Sides; ++J)
        {
            const float V = float(J) / Sides;
            const float Angle = UE_TWO_PI * V;
            float S, C;
            FMath::SinCos(&S, &C, Angle);
            const float Ripple = 1.f + (.018f + .07f * Tail) *
                (FMath::Sin(Angle * 5 + U * 15 - Time * 17) + .55f * FMath::Sin(Angle * 9 - U * 28 + Time * 27));
            Positions.Add(Center + (Right * (Radius * C) + FVector::UpVector * (Height * S)) * (Profile * Ripple));
            UVs.Emplace(U, V);
            if (bCreate && I && J)
            {
                const int32 K = I * Stride + J;
                Quad(K - Stride - 1, K - Stride, K - 1, K);
            }
        }
    }

    // Streaks share the glow section. UV.y in [2,3] selects their shader branch.
    for (int32 I = 0; I < Sparks; ++I)
    {
        const float Seed = FMath::Frac((I + 1) * .618034f);
        const float Phase = FMath::Frac(Time * (1.34f + .96f * Seed) + I * .7548777f);
        const float Along = Nose + Phase * (Rings - Nose - 1);
        const int32 K = FMath::FloorToInt(Along);
        const float T = Along - K;
        const FVector Right = FMath::Lerp(Rights[K], Rights[K + 1], T);
        const FVector Axis(Right.Y, -Right.X, 0.);
        float S, C;
        FMath::SinCos(&S, &C, UE_TWO_PI * FMath::Frac(I * .414214f) + Phase * .39f);
        const FVector Radial = Right * C + FVector::UpVector * S;
        const FVector Pos = FMath::Lerp(Centers[K], Centers[K + 1], T) +
            (Right * (Radius * C) + FVector::UpVector * (Height * S)) * (.68f + Seed * .55f + Phase * .36f);
        const float Size = FMath::Sin(UE_PI * Phase) * FMath::Min(1.f, Length / 80.f);
        const FVector A = (Axis - Radial * .14f) * ((2.f + 10.f * Seed * Seed) * Size);
        const FVector B = (Right * (-S) + FVector::UpVector * C) * ((.7f + Seed) * Size);
        const int32 Base = Positions.Num();
        Positions.Append({Pos - A - B, Pos + A - B, Pos - A + B, Pos + A + B});
        UVs.Append({FVector2D(0, 2), FVector2D(1, 2), FVector2D(0, 3), FVector2D(1, 3)});
        if (bCreate) Quad(Base, Base + 1, Base + 2, Base + 3);
    }
    if (bCreate) CreateMeshSection(Layer, Positions, Indices, {}, UVs, {}, {}, false);
    else UpdateMeshSection(Layer, Positions, {}, UVs, {}, {});
}

