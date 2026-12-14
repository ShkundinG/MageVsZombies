#include "Characters/ZombieCharacter.h"

#include "AIController.h"
#include "Characters/MageCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "MZGameMode.h"
#include "Navigation/PathFollowingComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float SwipePlayRate = 1.57f;
    constexpr float SwipeOpenTime = 0.91f / SwipePlayRate;
    constexpr float SwipeCloseTime = 1.24f / SwipePlayRate;
}

AZombieCharacter::AZombieCharacter()
{
    PrimaryActorTick.bCanEverTick = true;

    AIControllerClass = AAIController::StaticClass();
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    GetCapsuleComponent()->InitCapsuleSize(37.0f, 93.0f);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

    USkeletalMeshComponent* CharacterMesh = GetMesh();
    CharacterMesh->SetRelativeLocation(FVector(0, 0, -93.0f));
    CharacterMesh->SetRelativeRotation(FRotator(0, -90.0f, 0));
    CharacterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    CharacterMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshAsset(
        TEXT("/Game/Characters/Zombie/SK_Zombie.SK_Zombie"));
    CharacterMesh->SetSkeletalMeshAsset(MeshAsset.Object);

    bUseControllerRotationYaw = false;
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    Movement->bOrientRotationToMovement = true;
    Movement->RotationRate = FRotator(0.0f, 520.0f, 0.0f);
    Movement->MaxWalkSpeed = WalkingSpeed;
    Movement->MaxAcceleration = 1750.0f;
    Movement->BrakingDecelerationWalking = 2200.0f;
    Movement->bUseRVOAvoidance = true;
    Movement->AvoidanceConsiderationRadius = 145.0f;

    AttackHitbox = CreateDefaultSubobject<USphereComponent>(TEXT("Right hand hitbox"));
    AttackHitbox->SetupAttachment(CharacterMesh);
    AttackHitbox->InitSphereRadius(28.0f);
    AttackHitbox->SetCollisionObjectType(ECC_WorldDynamic);
    AttackHitbox->SetCollisionResponseToAllChannels(ECR_Ignore);
    AttackHitbox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    AttackHitbox->SetGenerateOverlapEvents(true);
    AttackHitbox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    AttackHitbox->SetCanEverAffectNavigation(false);

    Voice = CreateDefaultSubobject<UAudioComponent>(TEXT("Zombie growl"));
    Voice->SetupAttachment(GetRootComponent());
    Voice->SetAutoActivate(false);
    Voice->SetVolumeMultiplier(0.70f);
    Voice->bOverrideAttenuation = true;
    Voice->AttenuationOverrides.bSpatialize = true;
    Voice->AttenuationOverrides.AttenuationShapeExtents = FVector(320.0f, 0.0f, 0.0f);
    Voice->AttenuationOverrides.FalloffDistance = 1320.0f;
    static ConstructorHelpers::FObjectFinder<USoundBase> Growl(TEXT("/Game/Audio/S_ZombieGrowl.S_ZombieGrowl"));
    Voice->SetSound(Growl.Object);
}

void AZombieCharacter::BeginPlay()
{
    Super::BeginPlay();
    Health = MaxHealth;
    Animation.Initialize(*GetMesh(), TEXT("Zombie"));

    const FName Hand = FMZCharacterAnimation::FindBone(*GetMesh(), TEXT("RightHand"));
    if (!Hand.IsNone())
    {
        AttackHitbox->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Hand);
    }
    else
    {
        AttackHitbox->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
        AttackHitbox->SetRelativeLocation(FVector(82.0f, 0.0f, 32.0f));
    }
    AttackHitbox->OnComponentBeginOverlap.AddDynamic(this, &AZombieCharacter::OnHandOverlap);
    RefreshLocomotionPose();
}

void AZombieCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (IsDead())
    {
        return;
    }

    AMageCharacter* Hero = Cast<AMageCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
    if (!Hero || Hero->IsDead())
    {
        SetState(EZombieState::Idle);
        RefreshLocomotionPose();
        return;
    }

    const float Now = GetWorld()->GetTimeSeconds();
    if (Now < FreezeEndTime || Now < StaggerEndTime)
    {
        return;
    }

    if (State == EZombieState::Attacking && Now < AttackEndTime)
    {
        UpdateAttack(*Hero, Now, DeltaSeconds);
        return;
    }

    if (State == EZombieState::Roaring)
    {
        if (Now < RoarEndTime)
        {
            TurnToward(*Hero, DeltaSeconds);
            return;
        }
        bEnraged = true;
    }

    const float DistanceSquared = FVector::DistSquared2D(GetActorLocation(), Hero->GetActorLocation());
    const bool bSlowed = Now < SlowEndTime;
    const float ActiveRoarRadius = FMath::Min(DetectionRadius, RoarRadius);

    if (!bSlowed && !bEnraged && !bHasRoared && ActiveRoarRadius > 0.0f
        && DistanceSquared <= FMath::Square(ActiveRoarRadius))
    {
        BeginRoar(Now);
        return;
    }

    if (DistanceSquared <= FMath::Square(MeleeRange)
        && FMath::Abs(GetActorLocation().Z - Hero->GetActorLocation().Z) < 110.0f
        && HasClearMeleePath(*Hero))
    {
        TurnToward(*Hero, DeltaSeconds);
        const FVector Aim = (Hero->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
        if (FVector::DotProduct(Aim, GetActorForwardVector()) >= 0.87f)
        {
            BeginAttack(Now);
            return;
        }
    }

    const float ActiveRadius = State == EZombieState::Idle ? DetectionRadius : DetectionRadius * 1.18f;
    if (bSlowed)
    {
        SetState(EZombieState::Slowed);
    }
    else if (bEnraged)
    {
        SetState(EZombieState::Running);
    }
    else if (DistanceSquared <= FMath::Square(ActiveRadius))
    {
        SetState(EZombieState::Walking);
    }
    else
    {
        SetState(EZombieState::Idle);
        RefreshLocomotionPose();
        return;
    }

    Pursue(*Hero, Now);
    RefreshLocomotionPose();
}

void AZombieCharacter::ReceiveFireImpact()
{
    if (IsDead())
    {
        return;
    }

    Health = 0.0f;
    SetState(EZombieState::Dying);
    Voice->Stop();
    GetCharacterMovement()->DisableMovement();
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    const FName DeathClip = FMath::RandBool() ? TEXT("FallBack") : TEXT("FallForward");
    const float Duration = Animation.Play(*GetMesh(), DeathClip, 1.0f, false, 3.2f, true, true);
    SetLifeSpan(Duration + 5.0f);

    if (AMZGameMode* GameMode = GetWorld()->GetAuthGameMode<AMZGameMode>())
    {
        GameMode->NotifyZombieKilled(this);
    }
}

void AZombieCharacter::ReceiveFireSplash(float Damage)
{
    if (IsDead() || Damage <= 0.0f)
    {
        return;
    }

    Health = FMath::Max(1.0f, Health - Damage);
    bEnraged = true;
    const float Now = GetWorld()->GetTimeSeconds();
    if (Now < FreezeEndTime)
    {
        return;
    }

    StaggerEndTime = Now + SplashStaggerDuration;
    SetState(EZombieState::Staggered);
    Animation.Play(*GetMesh(), TEXT("Idle"), 0.45f, true, 1.0f, true);
}

void AZombieCharacter::ReceiveFrost(float StopDuration, float SlowDuration)
{
    if (IsDead())
    {
        return;
    }

    Health = FMath::Max(1.0f, Health - FrostDamage);
    bEnraged = false;
    const float Now = GetWorld()->GetTimeSeconds();
    FreezeEndTime = FMath::Max(FreezeEndTime, Now + FMath::Max(StopDuration, 0.0f));
    SlowEndTime = FMath::Max(SlowEndTime, FreezeEndTime + FMath::Max(SlowDuration, 0.0f));
    StaggerEndTime = Now;
    SetState(EZombieState::Frozen);
    Animation.Play(*GetMesh(), TEXT("Idle"), 0.11f, true, 1.0f, true);
}

void AZombieCharacter::SetState(EZombieState NewState)
{
    if (NewState == State)
    {
        return;
    }

    if (State == EZombieState::Roaring && NewState != EZombieState::Running)
    {
        Voice->Stop();
    }
    SetAttackWindow(false);
    State = NewState;
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    switch (State)
    {
    case EZombieState::Walking:
        Movement->MaxWalkSpeed = WalkingSpeed;
        break;
    case EZombieState::Running:
        Movement->MaxWalkSpeed = RunningSpeed;
        break;
    case EZombieState::Slowed:
        Movement->MaxWalkSpeed = SlowedSpeed;
        break;
    default:
        StopNavigation();
        break;
    }
}

void AZombieCharacter::StopNavigation()
{
    if (AAIController* AI = Cast<AAIController>(GetController()))
    {
        AI->StopMovement();
    }
    GetCharacterMovement()->StopMovementImmediately();
    NextMoveRequestTime = 0.0f;
}

void AZombieCharacter::Pursue(AMageCharacter& Hero, float Now)
{
    if (AAIController* AI = Cast<AAIController>(GetController()))
    {
        if (Now >= NextMoveRequestTime && AI->GetMoveStatus() != EPathFollowingStatus::Moving)
        {
            FAIMoveRequest Request(&Hero);
            Request.SetAcceptanceRadius(FMath::Max(16.0f, MeleeRange - 17.0f));
            Request.SetReachTestIncludesAgentRadius(false);
            Request.SetReachTestIncludesGoalRadius(false);
            Request.SetCanStrafe(false);
            AI->MoveTo(Request);
            NextMoveRequestTime = Now + 0.30f;
        }
    }
}

void AZombieCharacter::TurnToward(const AMageCharacter& Hero, float DeltaSeconds)
{
    const FVector Offset = Hero.GetActorLocation() - GetActorLocation();
    const float Yaw = FMath::FixedTurn(GetActorRotation().Yaw, Offset.Rotation().Yaw, DeltaSeconds * 580.0f);
    SetActorRotation(FRotator(0.0f, Yaw, 0.0f));
}

bool AZombieCharacter::HasClearMeleePath(const AMageCharacter& Hero) const
{
    const FCollisionObjectQueryParams Objects(FCollisionObjectQueryParams::InitType::AllStaticObjects);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ZombieMelee), false, this);
    return !GetWorld()->LineTraceTestByObjectType(GetActorLocation(), Hero.GetActorLocation(), Objects, Query);
}

void AZombieCharacter::BeginRoar(float Now)
{
    bHasRoared = true;
    SetState(EZombieState::Roaring);
    RoarEndTime = Now + Animation.Play(*GetMesh(), TEXT("Roar"), 1.80f, false, 1.55f, true);
    Voice->SetPitchMultiplier(FMath::FRandRange(0.87f, 1.11f));
    Voice->Play();
}

void AZombieCharacter::BeginAttack(float Now)
{
    SetState(EZombieState::Attacking);
    SetAttackWindow(false);
    AttackStartTime = Now;
    bHitThisSwing = false;
    AttackEndTime = Now + Animation.Play(*GetMesh(), TEXT("HitRight"), SwipePlayRate, false, 1.59f, true);
}

void AZombieCharacter::UpdateAttack(AMageCharacter& Hero, float Now, float DeltaSeconds)
{
    const float Phase = Now - AttackStartTime;
    if (Phase < SwipeOpenTime)
    {
        TurnToward(Hero, DeltaSeconds);
    }

    SetAttackWindow(Phase >= SwipeOpenTime && Phase <= SwipeCloseTime);
    if (bAttackWindowOpen && AttackHitbox->IsOverlappingActor(&Hero))
    {
        TryDamageHero(Hero);
    }
}

void AZombieCharacter::RefreshLocomotionPose()
{
    const bool bMoving = GetVelocity().SizeSquared2D() > FMath::Square(16.0f);
    if (bMoving && State == EZombieState::Running)
    {
        Animation.Play(*GetMesh(), TEXT("Running"), 1.08f, true);
    }
    else if (bMoving && (State == EZombieState::Walking || State == EZombieState::Slowed))
    {
        Animation.Play(*GetMesh(), TEXT("Walk"), State == EZombieState::Slowed ? 0.68f : 1.16f, true);
    }
    else
    {
        Animation.Play(*GetMesh(), TEXT("Idle"), 1.0f, true);
    }
}

void AZombieCharacter::SetAttackWindow(bool bOpen)
{
    if (bAttackWindowOpen != bOpen)
    {
        bAttackWindowOpen = bOpen;
        AttackHitbox->SetCollisionEnabled(bOpen ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    }
}

void AZombieCharacter::TryDamageHero(AMageCharacter& Hero)
{
    if (bAttackWindowOpen && !bHitThisSwing && !Hero.IsDead() && HasClearMeleePath(Hero))
    {
        bHitThisSwing = true;
        Hero.ReceiveMeleeHit(MeleeDamage);
    }
}

void AZombieCharacter::OnHandOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
    UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    if (AMageCharacter* Hero = Cast<AMageCharacter>(OtherActor))
    {
        TryDamageHero(*Hero);
    }
}
