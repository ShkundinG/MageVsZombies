#include "Characters/MageCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "MZGameMode.h"
#include "Spells/MZSpell.h"
#include "UObject/ConstructorHelpers.h"

AMageCharacter::AMageCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->InitCapsuleSize(40.0f, 92.0f);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    GetCapsuleComponent()->SetGenerateOverlapEvents(true);

    USkeletalMeshComponent* CharacterMesh = GetMesh();
    CharacterMesh->SetRelativeLocation(FVector(0, 0, -92.0f));
    CharacterMesh->SetRelativeRotation(FRotator(0, -90.0f, 0));
    CharacterMesh->SetRelativeScale3D(FVector(0.113f));
    CharacterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshAsset(
        TEXT("/Game/Characters/Hero/SK_Hero.SK_Hero"));
    CharacterMesh->SetSkeletalMeshAsset(MeshAsset.Object);

    bUseControllerRotationYaw = true;
    bUseControllerRotationPitch = false;
    bUseControllerRotationRoll = false;

    UCharacterMovementComponent* Movement = GetCharacterMovement();
    Movement->bOrientRotationToMovement = false;
    Movement->MaxWalkSpeed = WalkSpeed;
    Movement->MaxAcceleration = 2400.0f;
    Movement->BrakingDecelerationWalking = 2300.0f;
    Movement->JumpZVelocity = 455.0f;
    Movement->AirControl = 0.42f;

    CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Camera boom"));
    CameraBoom->SetupAttachment(GetRootComponent());
    CameraBoom->TargetArmLength = 400.0f;
    CameraBoom->TargetOffset = FVector(0, 0, 58.0f);
    CameraBoom->SocketOffset = FVector(0, 43.0f, 14.0f);
    CameraBoom->bUsePawnControlRotation = true;
    CameraBoom->bEnableCameraLag = true;
    CameraBoom->CameraLagSpeed = 16.0f;

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Follow camera"));
    Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
    Camera->bUsePawnControlRotation = false;
    Camera->SetFieldOfView(83.0f);
}

void AMageCharacter::BeginPlay()
{
    Super::BeginPlay();
    Health = MaxHealth;
    Animation.Initialize(*GetMesh(), TEXT("Hero"));
    CastHand = FMZCharacterAnimation::FindBone(*GetMesh(), TEXT("RightHand"));
    UpdatePose();
}

void AMageCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AMageCharacter::MoveForward);
    PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AMageCharacter::MoveRight);
    PlayerInputComponent->BindAxis(TEXT("Turn"), this, &AMageCharacter::Turn);
    PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &AMageCharacter::LookUp);
    PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Pressed, this, &AMageCharacter::StartSprinting);
    PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Released, this, &AMageCharacter::StopSprinting);
    PlayerInputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &AMageCharacter::StartJump);
    PlayerInputComponent->BindAction(TEXT("Jump"), IE_Released, this, &AMageCharacter::StopJumping);
    PlayerInputComponent->BindAction(TEXT("CastFire"), IE_Pressed, this, &AMageCharacter::StartFire);
    PlayerInputComponent->BindAction(TEXT("CastFrost"), IE_Pressed, this, &AMageCharacter::StartFrost);
}

void AMageCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bDead)
    {
        return;
    }

    const float Now = GetWorld()->GetTimeSeconds();
    if (Cast != ECast::None)
    {
        if (!bCastReleased && Now >= ReleaseTime)
        {
            ReleaseSpell();
            bCastReleased = true;
        }
        if (Now >= CastEndTime)
        {
            Cast = ECast::None;
        }
    }

    GetCharacterMovement()->MaxWalkSpeed = Cast != ECast::None ? WalkSpeed * 0.48f
        : (bSprint ? SprintSpeed : WalkSpeed);
    UpdatePose();
}

float AMageCharacter::GetSpellCooldown(bool bFrost) const
{
    const UWorld* World = GetWorld();
    return World ? FMath::Max(0.0f, (bFrost ? FrostReadyTime : FireReadyTime) - World->GetTimeSeconds()) : 0.0f;
}

void AMageCharacter::ReceiveMeleeHit(float Damage)
{
    if (bDead || Damage <= 0.0f)
    {
        return;
    }

    Health = FMath::Max(0.0f, Health - Damage);
    if (Health <= 0.0f)
    {
        Die();
    }
    else if (Cast == ECast::None && GetCharacterMovement()->IsMovingOnGround())
    {
        HitReactionEndTime = GetWorld()->GetTimeSeconds() + 0.26f;
        Animation.Play(*GetMesh(), TEXT("GotHit"), 1.85f, false, 0.26f, true);
    }
}

void AMageCharacter::MoveForward(float Value)
{
    if (!bDead && Controller)
    {
        const FRotator Yaw(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
        AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Value);
    }
}

void AMageCharacter::MoveRight(float Value)
{
    if (!bDead && Controller)
    {
        const FRotator Yaw(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
        AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Value);
    }
}

void AMageCharacter::Turn(float Value)
{
    AddControllerYawInput(Value);
}

void AMageCharacter::LookUp(float Value)
{
    AddControllerPitchInput(Value);
}

void AMageCharacter::StartSprinting()
{
    bSprint = !bDead;
}

void AMageCharacter::StopSprinting()
{
    bSprint = false;
}

void AMageCharacter::StartJump()
{
    if (!bDead && Cast == ECast::None)
    {
        Jump();
    }
}

void AMageCharacter::StartFire()
{
    StartCast(ECast::Fire);
}

void AMageCharacter::StartFrost()
{
    StartCast(ECast::Frost);
}

void AMageCharacter::StartCast(ECast Spell)
{
    const bool bFrost = Spell == ECast::Frost;
    if (bDead || Cast != ECast::None || GetSpellCooldown(bFrost) > 0.0f
        || !GetCharacterMovement()->IsMovingOnGround())
    {
        return;
    }

    const float Now = GetWorld()->GetTimeSeconds();
    const float Duration = Animation.Play(*GetMesh(), bFrost ? TEXT("SpellBurst") : TEXT("SpellCast"),
        bFrost ? 2.40f : 2.15f, false, bFrost ? 1.28f : 1.07f, true);

    Cast = Spell;
    bCastReleased = false;
    ReleaseTime = Now + Duration * (bFrost ? FrostReleasePhase : FireReleasePhase);
    CastEndTime = Now + Duration;
    (bFrost ? FrostReadyTime : FireReadyTime) = Now + GetSpellCooldownDuration(bFrost);
}

void AMageCharacter::ReleaseSpell()
{
    if (Cast == ECast::Frost)
    {
        AMZSpell::LaunchFrost(this, Camera->GetForwardVector());
        return;
    }

    const FVector Forward = GetActorForwardVector();
    const FVector Chest = GetActorLocation() + FVector(0, 0, 33.0f);
    FVector Origin = Chest + Forward * 52.0f;
    if (!CastHand.IsNone())
    {
        Origin = GetMesh()->GetSocketLocation(CastHand);
        const float ForwardDistance = FVector::DotProduct(Origin - GetActorLocation(), Forward);
        Origin += Forward * FMath::Max(0.0f, 48.0f - ForwardDistance);
    }

    FHitResult MuzzleObstruction;
    FCollisionQueryParams MuzzleQuery(SCENE_QUERY_STAT(SpellMuzzle), false, this);
    FCollisionObjectQueryParams MuzzleObjects(ECC_WorldStatic);
    MuzzleObjects.AddObjectTypesToQuery(ECC_Pawn);
    if (GetWorld()->SweepSingleByObjectType(MuzzleObstruction, Chest, Origin, FQuat::Identity,
        MuzzleObjects, FCollisionShape::MakeSphere(18.0f), MuzzleQuery))
    {
        Origin = MuzzleObstruction.Location - Forward * 1.0f;
    }

    const FVector ViewLocation = Camera->GetComponentLocation();
    FVector AimPoint = ViewLocation + Camera->GetForwardVector() * 6500.0f;
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SpellAim), false, this);
    if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, AimPoint, ECC_Visibility, Query))
    {
        AimPoint = Hit.ImpactPoint;
    }

    const FVector AimDirection = (AimPoint - Origin).GetSafeNormal();
    const FVector Direction = FVector::DotProduct(AimDirection, Forward) > 0.0f
        ? AimDirection : Camera->GetForwardVector();
    AMZSpell::LaunchFire(this, Origin, Direction);
}

void AMageCharacter::UpdatePose()
{
    if (bDead || Cast != ECast::None || GetWorld()->GetTimeSeconds() < HitReactionEndTime)
    {
        return;
    }

    if (GetCharacterMovement()->IsFalling())
    {
        Animation.Play(*GetMesh(), TEXT("Jump"), 1.0f, false);
        return;
    }

    const FVector LocalVelocity = GetActorRotation().UnrotateVector(GetVelocity());
    if (LocalVelocity.SizeSquared2D() < FMath::Square(23.0f))
    {
        Animation.Play(*GetMesh(), TEXT("Idle"), 1.0f, true);
        return;
    }

    const bool bRunning = bSprint && LocalVelocity.SizeSquared2D() > FMath::Square(WalkSpeed * 0.90f);
    const bool bStrafing = FMath::Abs(LocalVelocity.Y) > FMath::Abs(LocalVelocity.X);
    FName Clip = bRunning ? TEXT("Running") : TEXT("Walking");
    if (bStrafing)
    {
        if (LocalVelocity.Y < 0.0f)
        {
            Clip = bRunning ? TEXT("RunLeft") : TEXT("WalkLeft");
        }
        else
        {
            Clip = bRunning ? TEXT("RunRight") : TEXT("WalkRight");
        }
    }
    else if (LocalVelocity.X < 0.0f)
    {
        Clip = bRunning ? TEXT("RunBack") : TEXT("WalkBack");
    }

    Animation.Play(*GetMesh(), Clip, bRunning ? 1.06f : 1.20f, true);
}

void AMageCharacter::Die()
{
    bDead = true;
    Cast = ECast::None;
    StopJumping();
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    Animation.Play(*GetMesh(), TEXT("Death"), 1.0f, false, 3.53f, true, true);

    if (AMZGameMode* GameMode = GetWorld()->GetAuthGameMode<AMZGameMode>())
    {
        GameMode->NotifyHeroKilled();
    }
}
