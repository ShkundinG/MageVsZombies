#include "Spells/MZSpell.h"

#include "Characters/MageCharacter.h"
#include "Characters/ZombieCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"
#include "Sound/SoundWave.h"

namespace
{
    constexpr float FireSpeed = 2000.0f;
    constexpr float BlastRadius = 345.0f;
    constexpr float FrostRange = 690.0f;
    constexpr float FrostSpread = 34.0f;
    constexpr float FrostHitTime = 0.29f;
    const FLinearColor Amber(1.0f, 0.22f, 0.032f);
    const FLinearColor Gold(1.0f, 0.63f, 0.18f);
    const FLinearColor Cyan(0.06f, 0.57f, 1.0f);
    const FLinearColor WhiteIce(0.57f, 1.0f, 1.0f);
    constexpr const TCHAR* SphereMesh = TEXT("/Engine/BasicShapes/Sphere.Sphere");
    constexpr const TCHAR* ConeMesh = TEXT("/Engine/BasicShapes/Cone.Cone");
    constexpr const TCHAR* PlaneMesh = TEXT("/Engine/BasicShapes/Plane.Plane");
    constexpr const TCHAR* CoreMaterial = TEXT("/Game/Spells/M_MagicCore.M_MagicCore");
    constexpr const TCHAR* GlowMaterial = TEXT("/Game/Spells/M_MagicGlow.M_MagicGlow");
    constexpr const TCHAR* GroundMaterial = TEXT("/Game/Spells/M_MagicGround.M_MagicGround");
}

AMZSpell::AMZSpell()
{
    PrimaryActorTick.bCanEverTick = true;

    Body = CreateDefaultSubobject<USphereComponent>(TEXT("ProjectileCollision"));
    Body->InitSphereRadius(17.0f);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetCollisionObjectType(ECC_WorldDynamic);
    Body->SetCollisionResponseToAllChannels(ECR_Ignore);
    Body->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
    Body->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
    Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Body->SetGenerateOverlapEvents(false);
    SetRootComponent(Body);

    FrostZone = CreateDefaultSubobject<UBoxComponent>(TEXT("FrostCollision"));
    FrostZone->SetupAttachment(Body);
    FrostZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    FrostZone->SetCollisionObjectType(ECC_WorldDynamic);
    FrostZone->SetCollisionResponseToAllChannels(ECR_Ignore);
    FrostZone->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    FrostZone->SetBoxExtent(FVector(FrostRange * 0.50f, FrostRange * 0.61f, 112.0f));
    FrostZone->SetRelativeLocation(FVector(FrostRange * 0.50f, 0, 85.0f));

    Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("SpellLight"));
    Light->SetupAttachment(Body);
    Light->SetUseInverseSquaredFalloff(false);
    Light->SetCastShadows(false);
    Light->SetAttenuationRadius(350.0f);
}

void AMZSpell::LaunchFire(AMageCharacter* Caster, const FVector& Origin, const FVector& Direction)
{
    if (!IsValid(Caster))
    {
        return;
    }

    FActorSpawnParameters Parameters;
    Parameters.Owner = Caster;
    Parameters.Instigator = Caster;
    Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (AMZSpell* Spell = Caster->GetWorld()->SpawnActor<AMZSpell>(Origin, Direction.Rotation(), Parameters))
    {
        Spell->StartFire(Direction);
    }
}

void AMZSpell::LaunchFrost(AMageCharacter* Caster, const FVector& Direction)
{
    if (!IsValid(Caster))
    {
        return;
    }

    const FVector PlanarDirection = Direction.GetSafeNormal2D(UE_SMALL_NUMBER, Caster->GetActorForwardVector());
    const FVector Center = Caster->GetActorLocation() + PlanarDirection * 28.0f;
    FActorSpawnParameters Parameters;
    Parameters.Owner = Caster;
    Parameters.Instigator = Caster;
    Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (AMZSpell* Spell = Caster->GetWorld()->SpawnActor<AMZSpell>(Center, PlanarDirection.Rotation(), Parameters))
    {
        Spell->StartFrost(PlanarDirection);
        Spell->PlaySpellSound(TEXT("/Game/Audio/S_FrostCast.S_FrostCast"), 0.57f);
    }
}

UStaticMeshComponent* AMZSpell::AddVisual(const TCHAR* MeshPath, const TCHAR* MaterialPath,
    const FLinearColor& Color, const FVector& Location, const FVector& Scale)
{
    UStaticMeshComponent* Visual = NewObject<UStaticMeshComponent>(this);
    Visual->SetupAttachment(Body);
    Visual->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, MeshPath));
    Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Visual->SetGenerateOverlapEvents(false);
    Visual->SetCastShadow(false);
    Visual->SetRelativeLocation(Location);
    Visual->SetRelativeScale3D(Scale);

    UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, MaterialPath, nullptr, LOAD_NoWarn);
    if (!Material)
    {
        Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    }
    if (Material)
    {
        UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, Visual);
        Dynamic->SetVectorParameterValue(TEXT("Tint"), Color);
        Dynamic->SetVectorParameterValue(TEXT("Color"), Color);
        Visual->SetMaterial(0, Dynamic);
    }
    Visual->RegisterComponent();
    Visuals.Add(Visual);
    return Visual;
}

void AMZSpell::SetStrength(UStaticMeshComponent* Mesh, float Strength) const
{
    if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)))
    {
        Material->SetScalarParameterValue(TEXT("Strength"), Strength);
    }
}

void AMZSpell::PlaySpellSound(const TCHAR* SoundPath, float Volume) const
{
    if (USoundWave* Sound = LoadObject<USoundWave>(nullptr, SoundPath, nullptr, LOAD_NoWarn))
    {
        UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), Volume);
    }
}

void AMZSpell::StartFire(const FVector& Direction)
{
    Travel = Direction.GetSafeNormal();
    Body->IgnoreActorWhenMoving(GetOwner(), true);
    Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Light->SetLightColor(Amber);
    Light->SetIntensity(16.0f);
    AddVisual(SphereMesh, CoreMaterial, Gold, FVector::ZeroVector, FVector(0.42f, 0.29f, 0.29f));
    AddVisual(SphereMesh, GlowMaterial, Amber, FVector::ZeroVector, FVector(0.68f));
    for (int32 Index = 0; Index < 11; ++Index)
    {
        AddVisual(SphereMesh, Index < 4 ? GlowMaterial : CoreMaterial, Index % 3 == 0 ? Gold : Amber,
            FVector::ZeroVector, FVector(0.12f));
    }
    PlaySpellSound(TEXT("/Game/Audio/S_FireCast.S_FireCast"), 0.52f);
    AnimateFire();
}

void AMZSpell::ClearVisuals()
{
    for (UStaticMeshComponent* Visual : Visuals)
    {
        Visual->DestroyComponent();
    }
    Visuals.Reset();
}

FVector AMZSpell::FindGround(const FVector& Origin) const
{
    FHitResult Hit;
    FCollisionQueryParams Parameters(SCENE_QUERY_STAT(SpellGround), false, this);
    return GetWorld()->LineTraceSingleByObjectType(Hit, Origin + FVector(0, 0, 34), Origin - FVector(0, 0, 360),
        FCollisionObjectQueryParams(ECC_WorldStatic), Parameters) ? Hit.ImpactPoint : Origin - FVector(0, 0, 70);
}

bool AMZSpell::HasCover(const AActor* Target, const FVector& Source) const
{
    FCollisionQueryParams Parameters(SCENE_QUERY_STAT(SpellCover), false, this);
    Parameters.AddIgnoredActor(GetOwner());
    Parameters.AddIgnoredActor(Target);
    return GetWorld()->LineTraceTestByObjectType(Source, Target->GetActorLocation(),
        FCollisionObjectQueryParams(ECC_WorldStatic), Parameters);
}

void AMZSpell::Explode(const FHitResult& Hit)
{
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    const FVector GroundNormal = Hit.ImpactNormal.GetSafeNormal();
    const FVector Center = Hit.ImpactPoint + (GroundNormal.IsNearlyZero() ? -Travel : GroundNormal) * 11.0f;
    AZombieCharacter* Direct = Cast<AZombieCharacter>(Hit.GetActor());
    if (IsValid(Direct))
    {
        Direct->ReceiveFireImpact();
    }

    for (TActorIterator<AZombieCharacter> It(GetWorld()); It; ++It)
    {
        if (*It == Direct || It->IsDead())
        {
            continue;
        }

        const float Distance = FVector::Distance(It->GetActorLocation(), Center);
        if (Distance < BlastRadius && !HasCover(*It, Center))
        {
            It->ReceiveFireSplash(78.0f * (1.0f - Distance / BlastRadius));
        }
    }

    ClearVisuals();
    SetActorLocationAndRotation(Center, FRotator::ZeroRotator);
    Phase = EPhase::Blast;
    Age = 0.0f;
    Light->SetAttenuationRadius(590.0f);
    AddVisual(SphereMesh, GlowMaterial, Amber, FVector::ZeroVector, FVector(1.0f));
    AddVisual(PlaneMesh, GroundMaterial, Gold, FindGround(Center) - Center + FVector(0, 0, 4), FVector(1.0f));
    for (int32 Index = 0; Index < 17; ++Index)
    {
        AddVisual(SphereMesh, CoreMaterial, Index % 3 == 0 ? Gold : Amber, FVector::ZeroVector, FVector(0.1f));
    }
    PlaySpellSound(TEXT("/Game/Audio/S_FireImpact.S_FireImpact"), 0.68f);
    AnimateBlast();
}

void AMZSpell::StartFrost(const FVector& Direction)
{
    Phase = EPhase::Frost;
    Travel = Direction;
    SetActorLocation(FindGround(GetActorLocation()) + FVector(0, 0, 5));
    FrostZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Light->SetLightColor(Cyan);
    Light->SetRelativeLocation(FVector(200, 0, 62));
    Light->SetAttenuationRadius(560.0f);

    for (int32 Row = 0; Row < 4; ++Row)
    {
        for (int32 Column = -2; Column <= 2; ++Column)
        {
            const float Scatter = FMath::Sin((5 * Row + Column) * 2.13f);
            const float X = 118.0f + Row * 142.0f + 6.0f * FMath::Abs(Column) + Scatter * 28.0f;
            const float Y = X * Column * 0.24f + Scatter * 16.0f;
            const FVector Local(X, Y, 0);
            const FVector Target = GetActorTransform().TransformPosition(Local);
            const float Z = FindGround(Target + FVector(0, 0, 38)).Z - GetActorLocation().Z;
            AddVisual(PlaneMesh, GroundMaterial, Column == 0 ? WhiteIce : Cyan,
                FVector(X, Y, Z + 7.0f), FVector(0.24f));
            UStaticMeshComponent* Crystal = AddVisual(ConeMesh, CoreMaterial, (Row + Column) % 2 == 0 ? WhiteIce : Cyan,
                FVector(X, Y, Z - 19.0f), FVector(0.065f));
            Crystal->SetRelativeRotation(FRotator(14.0f + Scatter * 20.0f, Column * 31.0f, Column * 9.0f + Row * 4.0f));
        }
    }

    AnimateFrost();
}

void AMZSpell::UpdateFrostHits()
{
    TArray<AActor*> Overlaps;
    FrostZone->GetOverlappingActors(Overlaps, AZombieCharacter::StaticClass());
    const FVector Eye = GetActorLocation() + FVector(0, 0, 80);
    const float Radius = FrostRange * FMath::Clamp(Age / (FrostHitTime * 0.88f), 0.26f, 1.0f);
    for (AActor* Actor : Overlaps)
    {
        AZombieCharacter* Zombie = Cast<AZombieCharacter>(Actor);
        if (!IsValid(Zombie) || Zombie->IsDead() || FrostTargets.Contains(Zombie))
        {
            continue;
        }

        const FVector Delta = Zombie->GetActorLocation() - GetActorLocation();
        const float Dot = FVector::DotProduct(Delta.GetSafeNormal2D(), Travel);
        if (Delta.SizeSquared2D() <= FMath::Square(Radius) &&
            (Delta.SizeSquared2D() <= FMath::Square(90.0f) || Dot >= FMath::Cos(FMath::DegreesToRadians(FrostSpread))) &&
            !HasCover(Zombie, Eye))
        {
            FrostTargets.Add(Zombie);
            Zombie->ReceiveFrost(0.9f, 4.65f);
        }
    }
}

void AMZSpell::AnimateFire()
{
    SetStrength(Visuals[0], 4.3f + 0.45f * FMath::Sin(Age * 53.0f));
    SetStrength(Visuals[1], 0.72f);
    for (int32 Index = 2; Index < Visuals.Num(); ++Index)
    {
        const float T = static_cast<float>(Index - 1) / 11.0f;
        const float Angle = Index * 2.4f + Age * (23.0f - 10.0f * T);
        const float Radius = T * 26.0f;
        Visuals[Index]->SetRelativeLocation(FVector(-17.0f - 125.0f * T,
            FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius));
        Visuals[Index]->SetRelativeScale3D(FVector(0.41f, 0.16f, 0.16f) * (1.0f - 0.70f * T));
        SetStrength(Visuals[Index], Index < 6 ? 0.54f : 1.65f);
    }
}

void AMZSpell::AnimateBlast()
{
    const float T = FMath::Clamp(Age / 0.75f, 0.0f, 1.0f);
    const float Expansion = 1.0f - FMath::Pow(1.0f - T, 2.4f);
    const float Decay = 1.0f - T;
    Light->SetIntensity(55.0f * FMath::Square(Decay));
    Visuals[0]->SetRelativeScale3D(FVector(0.85f + 5.8f * Expansion));
    SetStrength(Visuals[0], Decay * Decay * 0.94f);
    Visuals[1]->SetRelativeScale3D(FVector(0.8f + 6.1f * Expansion));
    SetStrength(Visuals[1], 0.78f * Decay);
    for (int32 Index = 2; Index < Visuals.Num(); ++Index)
    {
        const float Angle = Index * 2.39996323f;
        const float Distance = 16.0f + Expansion * (114.0f + 20.0f * (Index % 6));
        const float Elevation = 12.0f + T * (138.0f + 28.0f * (Index % 5)) - 121.0f * T * T;
        Visuals[Index]->SetRelativeLocation(FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, Elevation));
        Visuals[Index]->SetRelativeScale3D(FVector(0.018f + 0.067f * Decay));
        SetStrength(Visuals[Index], 2.8f * Decay);
    }
}

void AMZSpell::AnimateFrost()
{
    Light->SetIntensity(35.0f * FMath::Max(0.0f, 1.0f - Age / 0.62f));
    for (int32 Index = 0; Index < Visuals.Num(); Index += 2)
    {
        const float Start = (Index / 10) * 0.057f;
        const float T = FMath::Clamp((Age - Start) / 0.7f, 0.0f, 1.0f);
        const float Rise = FMath::Min(1.0f, T * 9.0f);
        const float Fall = 1.0f - FMath::SmoothStep(0.55f, 1.0f, T);
        UStaticMeshComponent* Mark = Visuals[Index];
        UStaticMeshComponent* Crystal = Visuals[Index + 1];

        Mark->SetVisibility(Age >= Start);
        Crystal->SetVisibility(Age >= Start);
        Mark->SetRelativeScale3D(FVector(0.44f + 1.19f * FMath::Sqrt(T)));
        SetStrength(Mark, Rise * Fall * 0.7f);
        const float Size = 0.68f + 0.45f * FMath::Abs(FMath::Sin(Index * 0.8f));
        Crystal->SetRelativeScale3D(FVector(0.14f, 0.11f, (0.24f + 0.09f * (Index % 5)) * Fall) * Size * Rise);
        Crystal->SetRelativeLocation(Mark->GetRelativeLocation() + FVector(0, 0, 19.0f * Rise * Fall));
        SetStrength(Crystal, 2.6f * Fall);
    }
}

void AMZSpell::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    Age += DeltaTime;

    if (Phase == EPhase::Fire)
    {
        FHitResult Hit;
        AddActorWorldOffset(Travel * FireSpeed * DeltaTime, true, &Hit);
        if (Hit.bBlockingHit)
        {
            Explode(Hit);
        }
        else if (Age >= 1.95f)
        {
            Destroy();
        }
        else
        {
            AnimateFire();
        }
        return;
    }

    if (Phase == EPhase::Blast)
    {
        AnimateBlast();
        if (Age >= 0.75f)
        {
            Destroy();
        }
        return;
    }

    if (FrostZone->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
    {
        UpdateFrostHits();
        if (Age >= FrostHitTime)
        {
            FrostZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
    }
    AnimateFrost();
    if (Age >= 0.90f)
    {
        Destroy();
    }
}