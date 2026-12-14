#include "MZGameMode.h"

#include "Characters/MageCharacter.h"
#include "Characters/ZombieCharacter.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "UI/MZHUD.h"

void AMZPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindAction(TEXT("Restart"), IE_Pressed, this, &AMZPlayerController::RestartRun);
    InputComponent->BindAction(TEXT("Perception"), IE_Pressed, this, &AMZPlayerController::TogglePerception);
}

void AMZPlayerController::RestartRun()
{
    const AMZGameMode* Mode = GetWorld()->GetAuthGameMode<AMZGameMode>();
    if (Mode && Mode->bRunEnded)
    {
        UGameplayStatics::OpenLevel(this, *UGameplayStatics::GetCurrentLevelName(this, true));
    }
}

void AMZPlayerController::TogglePerception()
{
    if (AMZHUD* HUD = GetHUD<AMZHUD>())
    {
        HUD->TogglePerception();
    }
}

AMZGameMode::AMZGameMode()
{
    DefaultPawnClass = AMageCharacter::StaticClass();
    PlayerControllerClass = AMZPlayerController::StaticClass();
    HUDClass = AMZHUD::StaticClass();
    ZombieClass = AZombieCharacter::StaticClass();
}

void AMZGameMode::BeginPlay()
{
    Super::BeginPlay();
    StartTime = GetWorld()->GetTimeSeconds();

    if (ZombieClass == AZombieCharacter::StaticClass())
    {
        if (UClass* ZombieBlueprint = LoadClass<AZombieCharacter>(nullptr,
            TEXT("/Game/Characters/Zombie/BP_Zombie.BP_Zombie_C"), nullptr, LOAD_NoWarn))
        {
            ZombieClass = ZombieBlueprint;
        }
    }

    for (TActorIterator<ATargetPoint> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(TEXT("WaveSpawn")))
        {
            WaveSpawns.Add(*It);
        }
    }

    GetWorldTimerManager().SetTimerForNextTick(this, &AMZGameMode::SpawnFirstWave);
    GetWorldTimerManager().SetTimer(WaveTimer, this, &AMZGameMode::SpawnNextWave, WaveInterval, true);
}

bool AMZGameMode::SpawnZombieAt(const FVector& Position, const FRotator& Rotation)
{
    if (!ZombieClass || ActiveZombies.Num() >= MaxActiveZombies)
    {
        return false;
    }

    const float HalfHeight = ZombieClass->GetDefaultObject<AZombieCharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    FActorSpawnParameters Parameters;
    Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
    AZombieCharacter* Zombie = GetWorld()->SpawnActor<AZombieCharacter>(ZombieClass,
        Position + FVector(0, 0, HalfHeight + 4.0f), Rotation, Parameters);
    if (!Zombie)
    {
        return false;
    }

    ActiveZombies.Add(Zombie);
    return true;
}

void AMZGameMode::SpawnFirstWave()
{
    for (TActorIterator<AZombieCharacter> It(GetWorld()); It; ++It)
    {
        ActiveZombies.Add(*It);
    }
    for (TActorIterator<ATargetPoint> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(TEXT("ZombieSpawn")))
        {
            SpawnZombieAt(It->GetActorLocation(), It->GetActorRotation());
        }
    }
}

void AMZGameMode::SpawnNextWave()
{
    for (auto It = ActiveZombies.CreateIterator(); It; ++It)
    {
        if (!It->IsValid())
        {
            It.RemoveCurrent();
        }
    }

    APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
    if (bRunEnded || !Player)
    {
        return;
    }

    const FVector Origin = Player->GetActorLocation();
    const float MinDistance = 650.0f;
    const int32 Count = FMath::Min(3 + Wave, 9);
    int32 Spawned = 0;

    TArray<ATargetPoint*> Points;
    for (const TWeakObjectPtr<ATargetPoint>& Spawn : WaveSpawns)
    {
        if (ATargetPoint* Point = Spawn.Get();
            Point && FVector::DistSquared2D(Point->GetActorLocation(), Origin) > FMath::Square(MinDistance))
        {
            Points.Add(Point);
        }
    }
    Points.Sort([&Origin](const ATargetPoint& First, const ATargetPoint& Second)
    {
        return FVector::DistSquared2D(First.GetActorLocation(), Origin)
            < FVector::DistSquared2D(Second.GetActorLocation(), Origin);
    });

    UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    for (int32 Index = 0; Index < Count * 4 && Spawned < Count && ActiveZombies.Num() < MaxActiveZombies; ++Index)
    {
        FVector Position;
        if (Points.IsValidIndex(Index) && FVector::DistSquared2D(Points[Index]->GetActorLocation(), Origin) < FMath::Square(1550.0f))
        {
            Position = Points[Index]->GetActorLocation();
        }
        else
        {
            FNavLocation NavPoint;
            const float Angle = Index * 2.39996323f + Wave;
            const FVector Search = Origin + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0) * (900.0f + 55.0f * (Index % 4));
            if (!Navigation || !Navigation->ProjectPointToNavigation(Search, NavPoint, FVector(220, 220, 280)))
            {
                continue;
            }
            Position = NavPoint.Location;
            if (FVector::DistSquared2D(Position, Origin) < FMath::Square(MinDistance))
            {
                continue;
            }
        }

        Spawned += SpawnZombieAt(Position, FRotator(0, (Origin - Position).Rotation().Yaw, 0)) ? 1 : 0;
    }

    if (Spawned > 0)
    {
        ++Wave;
    }
}

void AMZGameMode::NotifyHeroKilled()
{
    if (!bRunEnded)
    {
        FinalTime = GetSurvivalTime();
        bRunEnded = true;
        GetWorldTimerManager().ClearTimer(WaveTimer);
    }
}

void AMZGameMode::NotifyZombieKilled(AZombieCharacter* Zombie)
{
    ActiveZombies.Remove(Zombie);
    KillCount += bRunEnded ? 0 : 1;
}

float AMZGameMode::GetSurvivalTime() const
{
    return bRunEnded ? FinalTime : GetWorld()->GetTimeSeconds() - StartTime;
}