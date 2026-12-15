#include "BloodImpactSubsystem.h"

#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace BloodFX
{
    constexpr int32 MaxSprays = 16;
    constexpr int32 MaxStains = 48;
    // SM_BloodSpray has 144 drops. M_BloodSpray also draws one strand per group of eight.
    constexpr int32 DropsPerUnit = 72;
    constexpr float SprayLifetime = .54f; // Longest droplet lives for .51 s.
}

UBloodImpactSubsystem::UBloodImpactSubsystem()
{
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(
        TEXT("/Game/VFXy_Klaudii/BloodImpact/SM_BloodSpray.SM_BloodSpray"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
        TEXT("/Game/VFXy_Klaudii/BloodImpact/M_BloodStain.M_BloodStain"));
    SprayMesh = Mesh.Object;
    StainMaterial = Material.Object;
}

void UBloodImpactSubsystem::SpawnBloodImpact(const UObject* WorldContextObject, const FHitResult& Hit,
    float BloodAmount, float StainDiameter, float StainLifetime, FVector Direction)
{
    if (!GEngine || !FMath::IsFinite(BloodAmount) || BloodAmount <= 0.f ||
        Hit.ImpactPoint.ContainsNaN() || Direction.ContainsNaN())
    {
        return;
    }
    UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
    if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer) return;
    UBloodImpactSubsystem* FX = World->GetSubsystem<UBloodImpactSubsystem>();
    if (!FX) return;

    if (!Direction.Normalize())
    {
        Direction = (Hit.TraceEnd - Hit.TraceStart).GetSafeNormal();
        if (Direction.IsNearlyZero()) Direction = -Hit.ImpactNormal.GetSafeNormal();
        if (Direction.IsNearlyZero()) Direction = FVector::ForwardVector;
    }
    const float Amount = FMath::Min(BloodAmount, 2.f);
    FX->Spray(Hit.ImpactPoint, Direction, FMath::Max(1, FMath::RoundToInt(BloodFX::DropsPerUnit * Amount)));
    if (!FX->StainMaterial || !FMath::IsFinite(StainDiameter) || StainDiameter <= 0.f ||
        !FMath::IsFinite(StainLifetime) || StainLifetime <= 0.f) return;

    // Limit collision work to one forward probe, the floor, and an optional side spray.
    FCollisionQueryParams Params(SCENE_QUERY_STAT(BloodImpact), false, Hit.GetActor());
    const FVector Down = FVector::DownVector;
    const FVector Start = Hit.ImpactPoint;
    const int32 Probes = Amount > 1.35f ? 3 : 2;
    FVector LastLocation = FVector::ZeroVector;
    bool bPlaced = false;
    for (int32 Index = 0; Index < Probes; ++Index)
    {
        FVector Offset = Direction * 270.f + Down * 32.f;
        if (Index == 1) Offset = Direction.GetSafeNormal2D() * FMath::FRandRange(10.f, 55.f) + Down * 245.f;
        if (Index == 2) Offset = FMath::VRandCone(Direction, .42f) * 210.f + Down * 60.f;

        FHitResult Surface;
        if (!World->LineTraceSingleByChannel(Surface, Start, Start + Offset, ECC_Visibility, Params) ||
            Surface.bStartPenetrating || !Surface.GetComponent() ||
            Surface.GetComponent()->Mobility != EComponentMobility::Static ||
            !Surface.GetComponent()->bReceivesDecals) continue;
        const float Size = FMath::Clamp(StainDiameter, 1.f, 300.f) * (bPlaced ? .62f : 1.f);
        if (bPlaced && FVector::DistSquared(LastLocation, Surface.ImpactPoint) < FMath::Square(Size * .55f)) continue;
        FX->Stain(Surface, Size, FMath::Min(StainLifetime, 120.f));
        LastLocation = Surface.ImpactPoint;
        bPlaced = true;
        if (Amount < .65f) break;
    }
}

void UBloodImpactSubsystem::Spray(const FVector& Point, const FVector& Direction, int32 Count)
{
    if (!SprayMesh) return;
    const int32 Slot = NextSpray;
    NextSpray = (NextSpray + 1) % BloodFX::MaxSprays;
    if (!Sprays.IsValidIndex(Slot))
    {
        Sprays.Add(nullptr);
        HideTimers.AddDefaulted();
    }
    UStaticMeshComponent* Mesh = Sprays[Slot];
    if (!IsValid(Mesh))
    {
        Mesh = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
        Sprays[Slot] = Mesh;
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCastShadow(false);
        Mesh->SetReceivesDecals(false);
        Mesh->SetStaticMesh(SprayMesh);
        // The unit mesh expands in the shader. Include travel and gravity in the bounds.
        Mesh->SetBoundsScale(290.f);
        Mesh->RegisterComponentWithWorld(GetWorld());
    }
    Mesh->SetWorldLocation(Point);
    // M_BloodSpray custom primitive data: direction XYZ, game time, visible drop count, seed.
    Mesh->SetCustomPrimitiveDataVector4(0, FVector4(Direction, GetWorld()->GetTimeSeconds()));
    Mesh->SetCustomPrimitiveDataVector2(4, FVector2D(Count, FMath::FRand()));
    Mesh->SetVisibility(true);
    GetWorld()->GetTimerManager().SetTimer(HideTimers[Slot],
        FTimerDelegate::CreateWeakLambda(Mesh, [Mesh]() { Mesh->SetVisibility(false); }), BloodFX::SprayLifetime, false);
}

void UBloodImpactSubsystem::Stain(const FHitResult& Hit, float Diameter, float Lifetime)
{
    // The 4x4 atlas has two shared rows, a row of pools and a row of vertical drips.
    const bool bWall = FMath::Abs(Hit.ImpactNormal.Z) < .55f;
    TArray<uint8>& Tiles = bWall ? WallStainTiles : FloorStainTiles;
    if (Tiles.IsEmpty())
    {
        Tiles.Reserve(12);
        for (uint8 Index = 0; Index < 12; ++Index)
        {
            Tiles.Add(bWall && Index >= 8 ? Index + 4 : Index);
        }
    }
    int32 Pick = FMath::RandHelper(Tiles.Num());
    if (Tiles[Pick] == LastStainTile && Tiles.Num() > 1)
    {
        Pick = (Pick + 1) % Tiles.Num();
    }
    const uint8 Tile = Tiles[Pick];
    Tiles.RemoveAtSwap(Pick, 1, EAllowShrinking::No);
    LastStainTile = Tile;

    FRotator Rotation = (-Hit.ImpactNormal).Rotation();
    // Local Z points up the wall at zero roll. Keep runs aligned with gravity.
    Rotation.Roll = Tile >= 12 ? 0.f : FMath::FRandRange(-180.f, 180.f);
    const FVector Size(FMath::Clamp(Diameter * .075f, 1.f, 6.f), Diameter * .5f, Diameter * .5f);
    UDecalComponent* Decal = UGameplayStatics::SpawnDecalAtLocation(GetWorld(), StainMaterial,
        Size, Hit.ImpactPoint, Rotation, Lifetime);
    if (!Decal) return;
    // M_BloodStain reads the UV offset from RG and the mirror flag from B.
    Decal->SetDecalColor(FLinearColor((Tile % 4) * .25f, (Tile / 4) * .25f, FMath::RandBool() ? 1.f : 0.f));
    const float Fade = FMath::Min(2.f, Lifetime * .35f);
    Decal->SetFadeOut(Lifetime - Fade, Fade, false);
    Decal->SetFadeScreenSize(.006f);
    if (!Stains.IsValidIndex(NextStain)) Stains.AddDefaulted();
    if (UDecalComponent* Old = Stains[NextStain].Get()) Old->DestroyComponent();
    Stains[NextStain] = Decal;
    NextStain = (NextStain + 1) % BloodFX::MaxStains;
}

void UBloodImpactSubsystem::Deinitialize()
{
    for (FTimerHandle& Handle : HideTimers) GetWorld()->GetTimerManager().ClearTimer(Handle);
    for (UStaticMeshComponent* Mesh : Sprays) if (IsValid(Mesh)) Mesh->DestroyComponent();
    for (const auto& Ref : Stains) if (UDecalComponent* Decal = Ref.Get()) Decal->DestroyComponent();
    Sprays.Reset();
    HideTimers.Reset();
    Stains.Reset();
    Super::Deinitialize();
}

