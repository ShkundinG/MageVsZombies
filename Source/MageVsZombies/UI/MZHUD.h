#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "MZHUD.generated.h"

UCLASS()
class MAGEVSZOMBIES_API AMZHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;
    void TogglePerception() { bShowPerception = !bShowPerception; }

private:
    void Label(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, bool bCentered = false);
    void SpellCard(float X, float Y, const FString& Key, const FString& Name, const FLinearColor& Tint, float Cooldown, float Duration);
    void DrawPerception(const FVector& HeroLocation);
    void DrawWorldCircle(const FVector& Center, float Radius, const FLinearColor& Color);

    bool bShowPerception = false;

    void DrawCrosshair(float X, float Y, const FLinearColor& Color);
};