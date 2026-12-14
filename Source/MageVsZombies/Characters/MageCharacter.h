#pragma once

#include "CoreMinimal.h"
#include "Characters/MZCharacterAnimation.h"
#include "GameFramework/Character.h"
#include "MageCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;

UCLASS()
class MAGEVSZOMBIES_API AMageCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AMageCharacter();

    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

    UFUNCTION(BlueprintPure, Category = "Mage|Health")
    float GetHealth() const { return Health; }

    UFUNCTION(BlueprintPure, Category = "Mage|Health")
    float GetMaxHealth() const { return MaxHealth; }

    UFUNCTION(BlueprintPure, Category = "Mage|Health")
    bool IsDead() const { return bDead; }

    UFUNCTION(BlueprintPure, Category = "Mage|Spells")
    float GetSpellCooldown(bool bFrost) const;

    UFUNCTION(BlueprintPure, Category = "Mage|Spells")
    float GetSpellCooldownDuration(bool bFrost) const { return bFrost ? FrostCooldown : FireCooldown; }

    void ReceiveMeleeHit(float Damage);

protected:
    virtual void BeginPlay() override;

private:
    enum class ECast : uint8
    {
        None,
        Fire,
        Frost
    };

    UPROPERTY(VisibleAnywhere, Category = "Mage|Camera")
    TObjectPtr<USpringArmComponent> CameraBoom;

    UPROPERTY(VisibleAnywhere, Category = "Mage|Camera")
    TObjectPtr<UCameraComponent> Camera;

    UPROPERTY(EditDefaultsOnly, Category = "Mage|Health", meta = (ClampMin = "1.0"))
    float MaxHealth = 100.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Mage|Movement", meta = (ClampMin = "1.0"))
    float WalkSpeed = 415.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Mage|Movement", meta = (ClampMin = "1.0"))
    float SprintSpeed = 615.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Mage|Spells", meta = (ClampMin = "0.1"))
    float FireCooldown = 1.50f;

    UPROPERTY(EditDefaultsOnly, Category = "Mage|Spells", meta = (ClampMin = "0.1"))
    float FrostCooldown = 5.20f;

    UPROPERTY(EditDefaultsOnly, Category = "Mage|Spells", meta = (ClampMin = "0.05", ClampMax = "0.95"))
    float FireReleasePhase = 0.40f;

    UPROPERTY(EditDefaultsOnly, Category = "Mage|Spells", meta = (ClampMin = "0.05", ClampMax = "0.95"))
    float FrostReleasePhase = 0.58f;

    UPROPERTY(Transient)
    FMZCharacterAnimation Animation;

    FName CastHand;
    float Health = 100.0f;
    float FireReadyTime = 0.0f;
    float FrostReadyTime = 0.0f;
    float ReleaseTime = 0.0f;
    float CastEndTime = 0.0f;
    float HitReactionEndTime = 0.0f;
    ECast Cast = ECast::None;
    bool bSprint = false;
    bool bDead = false;
    bool bCastReleased = false;

    void MoveForward(float Value);
    void MoveRight(float Value);
    void Turn(float Value);
    void LookUp(float Value);
    void StartSprinting();
    void StopSprinting();
    void StartJump();
    void StartFire();
    void StartFrost();
    void StartCast(ECast Spell);
    void ReleaseSpell();
    void UpdatePose();
    void Die();
};
