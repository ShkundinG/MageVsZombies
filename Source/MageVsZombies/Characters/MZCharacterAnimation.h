#pragma once

#include "CoreMinimal.h"
#include "MZCharacterAnimation.generated.h"

class UAnimMontage;
class UAnimSequence;
class USkeletalMeshComponent;

USTRUCT()
struct FMZCharacterAnimation
{
    GENERATED_BODY()

    void Initialize(USkeletalMeshComponent& Mesh, const TCHAR* CharacterName);
    float Play(USkeletalMeshComponent& Mesh, FName Clip, float PlayRate, bool bLoop,
        float FallbackDuration = 1.0f, bool bRestart = false, bool bHoldLastPose = false);

    static FName FindBone(const USkeletalMeshComponent& Mesh, const FString& Suffix);

private:
    UAnimSequence* LoadClip(FName Clip);

    UPROPERTY(Transient)
    TMap<FName, TObjectPtr<UAnimSequence>> LoadedClips;

    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> Montage;

    FString Character;
    FName CurrentClip;
    float CurrentRate = 1.0f;
    bool bCurrentLoop = false;
};
