#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "MZGameMode.generated.h"

class ATargetPoint;
class AZombieCharacter;

UCLASS()
class MAGEVSZOMBIES_API AMZPlayerController : public APlayerController
{
    GENERATED_BODY()

protected:
    virtual void SetupInputComponent() override;

private:
    void RestartRun();
    void TogglePerception();
};

UCLASS()
class MAGEVSZOMBIES_API AMZGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AMZGameMode();

    void NotifyHeroKilled();
    void NotifyZombieKilled(AZombieCharacter* Zombie);
    float GetSurvivalTime() const;

    UPROPERTY(BlueprintReadOnly, Category="Survival")
    int32 KillCount = 0;

    UPROPERTY(BlueprintReadOnly, Category="Survival")
    int32 Wave = 1;

    UPROPERTY(BlueprintReadOnly, Category="Survival")
    bool bRunEnded = false;

protected:
    virtual void BeginPlay() override;

private:
    void SpawnFirstWave();
    void SpawnNextWave();
    bool SpawnZombieAt(const FVector& Position, const FRotator& Rotation);

    UPROPERTY(EditDefaultsOnly, Category="Survival", meta=(ClampMin="5.0"))
    float WaveInterval = 26.0f;

    UPROPERTY(EditDefaultsOnly, Category="Survival", meta=(ClampMin="4"))
    int32 MaxActiveZombies = 20;

    UPROPERTY(EditDefaultsOnly, Category="Survival")
    TSubclassOf<AZombieCharacter> ZombieClass;

    TArray<TWeakObjectPtr<ATargetPoint>> WaveSpawns;
    TSet<TWeakObjectPtr<AZombieCharacter>> ActiveZombies;
    FTimerHandle WaveTimer;
    float StartTime = 0.0f;
    float FinalTime = 0.0f;
};