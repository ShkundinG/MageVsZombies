#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MZSpell.generated.h"

class AMageCharacter;
class UBoxComponent;
class UPointLightComponent;
class USphereComponent;
class UStaticMeshComponent;

UCLASS()
class MAGEVSZOMBIES_API AMZSpell : public AActor
{
    GENERATED_BODY()

public:
    AMZSpell();

    static void LaunchFire(AMageCharacter* Caster, const FVector& Origin, const FVector& Direction);
    static void LaunchFrost(AMageCharacter* Caster, const FVector& Direction);
    virtual void Tick(float DeltaTime) override;

private:
    enum class EPhase : uint8 { Fire, Blast, Frost };

    void StartFire(const FVector& Direction);
    void StartFrost(const FVector& Direction);
    void Explode(const FHitResult& Hit);
    void AnimateFire();
    void AnimateBlast();
    void AnimateFrost();
    void UpdateFrostHits();
    void ClearVisuals();

    UStaticMeshComponent* AddVisual(const TCHAR* MeshPath, const TCHAR* MaterialPath,
        const FLinearColor& Color, const FVector& Location, const FVector& Scale);
    void SetStrength(UStaticMeshComponent* Mesh, float Strength) const;
    void PlaySpellSound(const TCHAR* SoundPath, float Volume) const;
    bool HasCover(const AActor* Target, const FVector& Source) const;
    FVector FindGround(const FVector& Origin) const;

    UPROPERTY()
    TObjectPtr<USphereComponent> Body;
    UPROPERTY()
    TObjectPtr<UBoxComponent> FrostZone;
    UPROPERTY()
    TObjectPtr<UPointLightComponent> Light;
    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> Visuals;

    TSet<TWeakObjectPtr<AActor>> FrostTargets;
    FVector Travel = FVector::ForwardVector;
    EPhase Phase = EPhase::Fire;
    float Age = 0.0f;
};