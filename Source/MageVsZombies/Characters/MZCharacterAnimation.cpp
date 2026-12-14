#include "Characters/MZCharacterAnimation.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

namespace
{
    const FName AnimationSlot(TEXT("DefaultSlot"));
}

void FMZCharacterAnimation::Initialize(USkeletalMeshComponent& Mesh, const TCHAR* CharacterName)
{
    Character = CharacterName;
    const FString Root = FString::Printf(TEXT("/Game/Characters/%s"), CharacterName);
    if (!Mesh.GetSkeletalMeshAsset())
    {
        const FString MeshPath = FString::Printf(TEXT("%s/SK_%s.SK_%s"), *Root, CharacterName, CharacterName);
        if (USkeletalMesh* SkeletalMesh = LoadObject<USkeletalMesh>(nullptr, *MeshPath))
        {
            Mesh.SetSkeletalMeshAsset(SkeletalMesh);
        }
    }

    if (!Mesh.GetAnimClass())
    {
        const FString BlueprintPath = FString::Printf(TEXT("%s/ABP_%s.ABP_%s_C"), *Root, CharacterName, CharacterName);
        if (UClass* AnimationClass = LoadClass<UAnimInstance>(nullptr, *BlueprintPath))
        {
            Mesh.SetAnimInstanceClass(AnimationClass);
        }
    }

    if (!Mesh.GetAnimInstance())
    {
        Mesh.SetAnimationMode(EAnimationMode::AnimationSingleNode);
    }
}

float FMZCharacterAnimation::Play(USkeletalMeshComponent& Mesh, FName Clip, float PlayRate, bool bLoop,
    float FallbackDuration, bool bRestart, bool bHoldLastPose)
{
    UAnimSequence* Sequence = LoadClip(Clip);
    const float SafeRate = FMath::Max(0.01f, PlayRate);
    const float Duration = Sequence ? Sequence->GetPlayLength() / SafeRate : FallbackDuration;
    const bool bSamePlayback = CurrentClip == Clip && FMath::IsNearlyEqual(CurrentRate, SafeRate)
        && bCurrentLoop == bLoop;
    if (!Sequence || (bSamePlayback && !bRestart))
    {
        return Duration;
    }

    CurrentClip = Clip;
    CurrentRate = SafeRate;
    bCurrentLoop = bLoop;

    if (UAnimSingleNodeInstance* SingleNode = Mesh.GetSingleNodeInstance())
    {
        SingleNode->SetAnimationAsset(Sequence, bLoop, SafeRate);
        SingleNode->SetPosition(0.0f, false);
        SingleNode->SetPlaying(true);
        return Duration;
    }

    if (UAnimInstance* Instance = Mesh.GetAnimInstance())
    {
        const float Blend = bHoldLastPose ? 0.09f : (bLoop ? 0.15f : 0.10f);
        if (Montage)
        {
            Instance->Montage_Stop(Blend, Montage);
        }

        // Locomotion uses a repeating slot segment. Timed actions enter a fresh montage.
        Montage = UAnimMontage::CreateSlotAnimationAsDynamicMontage(
            Sequence, AnimationSlot, Blend, Blend, 1.0f, bLoop ? 8192 : 1);
        if (Montage)
        {
            Montage->bEnableAutoBlendOut = !bHoldLastPose;
            Instance->Montage_Play(Montage, SafeRate, EMontagePlayReturnType::Duration, 0.0f, false);
        }
    }
    return Duration;
}

FName FMZCharacterAnimation::FindBone(const USkeletalMeshComponent& Mesh, const FString& Suffix)
{
    for (int32 BoneIndex = 0; BoneIndex < Mesh.GetNumBones(); ++BoneIndex)
    {
        const FName Bone = Mesh.GetBoneName(BoneIndex);
        if (Bone.ToString().EndsWith(Suffix, ESearchCase::IgnoreCase))
        {
            return Bone;
        }
    }
    return NAME_None;
}

UAnimSequence* FMZCharacterAnimation::LoadClip(FName Clip)
{
    if (const TObjectPtr<UAnimSequence>* Loaded = LoadedClips.Find(Clip))
    {
        return Loaded->Get();
    }

    const FString Asset = FString::Printf(TEXT("AS_%s_%s"), *Character, *Clip.ToString());
    const FString Path = FString::Printf(TEXT("/Game/Characters/%s/Animations/%s.%s"), *Character, *Asset, *Asset);
    UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, *Path);
    LoadedClips.Add(Clip, Sequence);
    return Sequence;
}
