#pragma once

#include "CoreMinimal.h"
#include "Characters/MZCharacterAnimation.h"
#include "GameFramework/Character.h"
#include "ZombieCharacter.generated.h"

class AMageCharacter;
class UAudioComponent;
class USphereComponent;

UENUM(BlueprintType)
enum class EZombieState : uint8
{
    Idle,
    Walking,
    Roaring,
    Running,
    Attacking,
    Staggered,
    Frozen,
    Slowed,
    Dying
};

UCLASS()
class MAGEVSZOMBIES_API AZombieCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AZombieCharacter();

    virtual void Tick(float DeltaSeconds) override;

    UFUNCTION(BlueprintCallable, Category = "Zombie|Combat")
    void ReceiveFireImpact();

    UFUNCTION(BlueprintCallable, Category = "Zombie|Combat")
    void ReceiveFireSplash(float Damage);

    UFUNCTION(BlueprintCallable, Category = "Zombie|Combat")
    void ReceiveFrost(float StopDuration, float SlowDuration);

    UFUNCTION(BlueprintPure, Category = "Zombie|Perception")
    float GetDetectionRadius() const { return DetectionRadius; }

    UFUNCTION(BlueprintPure, Category = "Zombie|Perception")
    float GetRoarRadius() const { return RoarRadius; }

    UFUNCTION(BlueprintPure, Category = "Zombie|Combat")
    float GetHealthRatio() const { return Health / FMath::Max(1.0f, MaxHealth); }

    UFUNCTION(BlueprintPure, Category = "Zombie|Behavior")
    EZombieState GetZombieState() const { return State; }

    UFUNCTION(BlueprintPure, Category = "Zombie|Behavior")
    bool IsDead() const { return State == EZombieState::Dying; }

    UFUNCTION(BlueprintPure, Category = "Zombie|Behavior")
    bool IsAlerted() const
    {
        return State != EZombieState::Idle && State != EZombieState::Dying;
    }

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(VisibleAnywhere, Category = "Zombie|Combat")
    TObjectPtr<USphereComponent> AttackHitbox;

    UPROPERTY(VisibleAnywhere, Category = "Zombie|Audio")
    TObjectPtr<UAudioComponent> Voice;

    UPROPERTY(EditAnywhere, Category = "Zombie|Perception", meta = (ClampMin = "0.0", Units = "cm"))
    float DetectionRadius = 1500.0f;

    UPROPERTY(EditAnywhere, Category = "Zombie|Perception", meta = (ClampMin = "0.0", Units = "cm"))
    float RoarRadius = 660.0f;

    UPROPERTY(EditAnywhere, Category = "Zombie|Movement", meta = (ClampMin = "1.0"))
    float WalkingSpeed = 255.0f;

    UPROPERTY(EditAnywhere, Category = "Zombie|Movement", meta = (ClampMin = "1.0"))
    float RunningSpeed = 545.0f;

    UPROPERTY(EditAnywhere, Category = "Zombie|Movement", meta = (ClampMin = "1.0"))
    float SlowedSpeed = 118.0f;

    UPROPERTY(EditAnywhere, Category = "Zombie|Combat", meta = (ClampMin = "1.0"))
    float MaxHealth = 100.0f;

    UPROPERTY(EditAnywhere, Category = "Zombie|Combat", meta = (ClampMin = "1.0", Units = "cm"))
    float MeleeRange = 121.0f;

    UPROPERTY(EditAnywhere, Category = "Zombie|Combat", meta = (ClampMin = "0.0"))
    float MeleeDamage = 16.0f;

    UPROPERTY(EditAnywhere, Category = "Zombie|Combat", meta = (ClampMin = "0.0"))
    float FrostDamage = 23.0f;

    UPROPERTY(EditAnywhere, Category = "Zombie|Combat", meta = (ClampMin = "0.0"))
    float SplashStaggerDuration = 0.52f;

    UPROPERTY(Transient)
    FMZCharacterAnimation Animation;

    UPROPERTY(Transient, BlueprintReadOnly, Category = "Zombie|Behavior", meta = (AllowPrivateAccess = "true"))
    EZombieState State = EZombieState::Idle;

    float Health = 100.0f;
    float AttackEndTime = 0.0f;
    float AttackStartTime = 0.0f;
    float RoarEndTime = 0.0f;
    float StaggerEndTime = 0.0f;
    float FreezeEndTime = 0.0f;
    float SlowEndTime = 0.0f;
    float NextMoveRequestTime = 0.0f;
    bool bEnraged = false;
    bool bHasRoared = false;
    bool bAttackWindowOpen = false;
    bool bHitThisSwing = false;

    void SetState(EZombieState NewState);
    void StopNavigation();
    void Pursue(AMageCharacter& Hero, float Now);
    void TurnToward(const AMageCharacter& Hero, float DeltaSeconds);
    bool HasClearMeleePath(const AMageCharacter& Hero) const;
    void BeginRoar(float Now);
    void BeginAttack(float Now);
    void UpdateAttack(AMageCharacter& Hero, float Now, float DeltaSeconds);
    void RefreshLocomotionPose();
    void SetAttackWindow(bool bOpen);
    void TryDamageHero(AMageCharacter& Hero);

    UFUNCTION()
    void OnHandOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
        UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep,
        const FHitResult& SweepResult);
};
