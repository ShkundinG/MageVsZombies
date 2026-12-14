#include "UI/MZHUD.h"

#include "Characters/MageCharacter.h"
#include "Characters/ZombieCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "MZGameMode.h"

namespace
{
    const FLinearColor Panel(0.026f, 0.047f, 0.065f, 0.94f);
    const FLinearColor Line(0.29f, 0.46f, 0.51f, 0.38f);
    const FLinearColor TextColor(0.86f, 0.92f, 0.91f, 1.0f);
    const FLinearColor Muted(0.58f, 0.72f, 0.75f, 1.0f);
    const FLinearColor Ember(1.0f, 0.42f, 0.16f, 1.0f);
    const FLinearColor Ice(0.39f, 0.91f, 1.0f, 1.0f);

    FString FormatTime(float Seconds)
    {
        const int32 Total = FMath::Max(0, FMath::FloorToInt(Seconds));
        return FString::Printf(TEXT("%02d:%02d"), Total / 60, Total % 60);
    }

    FString FormatCount(int32 Count)
    {
        return FString::Printf(TEXT("%02d"), Count);
    }
}

void AMZHUD::Label(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, bool bCentered)
{
    UFont* Font = GEngine->GetMediumFont();
    if (bCentered)
    {
        float Width, Height;
        GetTextSize(Text, Width, Height, Font, Size);
        X -= Width * 0.5f;
    }
    DrawText(Text, Color, X, Y, Font, Size, false);
}

void AMZHUD::SpellCard(float X, float Y, const FString& Key, const FString& Name, const FLinearColor& Tint, float Cooldown, float Duration)
{
    const float Charge = Duration > 0.0f ? 1.0f - FMath::Clamp(Cooldown / Duration, 0.0f, 1.0f) : 1.0f;

    DrawRect(Panel, X, Y, 160, 57);
    DrawRect(Line, X, Y + 55, 160, 2);
    DrawRect(Tint, X, Y + 55, Charge * 160, 2);
    DrawRect(FLinearColor(Tint.R, Tint.G, Tint.B, 0.17f), X + 9, Y + 10, 36, 36);
    Label(Key, X + 27, Y + 19, 0.85f, Tint, true);
    Label(Name, X + 54, Y + 7, 1.02f, TextColor);
    const FString Status = Cooldown > 0.04f ? FString::Printf(TEXT("%.1f с"), Cooldown) : TEXT("Готово");
    Label(Status, X + 54, Y + 29, 0.82f, Cooldown > 0.04f ? Muted : Tint);
}

void AMZHUD::DrawCrosshair(float X, float Y, const FLinearColor& Color)
{
    DrawLine(X - 11, Y, X - 5, Y, Color, 1.4f);
    DrawLine(X + 5, Y, X + 11, Y, Color, 1.4f);
    DrawLine(X, Y - 11, X, Y - 5, Color, 1.4f);
    DrawLine(X, Y + 5, X, Y + 11, Color, 1.4f);
    DrawRect(Color, X - 1, Y - 1, 2, 2);
}

void AMZHUD::DrawWorldCircle(const FVector& Center, float Radius, const FLinearColor& Color)
{
    constexpr int32 Segments = 44;
    APlayerController* Controller = GetOwningPlayerController();
    FVector2D Previous = FVector2D::ZeroVector;
    bool bHasPrevious = false;
    for (int32 Index = 0; Index <= Segments; ++Index)
    {
        const float Angle = 2.0f * UE_PI * Index / Segments;
        const FVector Point = Center + Radius * FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0);
        FVector2D Screen = FVector2D::ZeroVector;
        const bool bVisible = Controller->ProjectWorldLocationToScreen(Point, Screen, true);
        if (bVisible && bHasPrevious)
        {
            DrawLine(Previous.X, Previous.Y, Screen.X, Screen.Y, Color, 1.15f);
        }
        Previous = Screen;
        bHasPrevious = bVisible;
    }
}

void AMZHUD::DrawPerception(const FVector& HeroLocation)
{
    const FLinearColor Detection(0.35f, 0.81f, 1.0f, 0.37f);
    const FLinearColor Growl(1.0f, 0.52f, 0.17f, 0.47f);
    for (TActorIterator<AZombieCharacter> It(GetWorld()); It; ++It)
    {
        if (!It->IsDead() && FVector::DistSquared2D(It->GetActorLocation(), HeroLocation) < FMath::Square(2100.0f))
        {
            const FVector Ground = It->GetActorLocation() - FVector(0, 0, It->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 3.0f);
            DrawWorldCircle(Ground, It->GetDetectionRadius(), Detection);
            DrawWorldCircle(Ground, It->GetRoarRadius(), Growl);
        }
    }
    DrawRect(Panel, 24, 24, 211, 53);
    Label(TEXT("Обнаружение"), 37, 29, 0.73f, FLinearColor(Detection.R, Detection.G, Detection.B));
    Label(TEXT("Рычание и разбег"), 37, 49, 0.73f, FLinearColor(Growl.R, Growl.G, Growl.B));
}

void AMZHUD::DrawHUD()
{
    Super::DrawHUD();

    const AMageCharacter* Hero = GetOwningPawn() ? Cast<AMageCharacter>(GetOwningPawn()) : nullptr;
    const AMZGameMode* Mode = GetWorld()->GetAuthGameMode<AMZGameMode>();
    if (!Canvas || !Hero || !Mode || !GEngine)
    {
        return;
    }

    const float Width = Canvas->ClipX;
    const float Height = Canvas->ClipY;
    constexpr float Margin = 24.0f;
    const float CenterX = Width * 0.5f;
    const float SurvivalTime = Mode->GetSurvivalTime();
    const FString Time = FormatTime(SurvivalTime);
    const FString Kills = FormatCount(Mode->KillCount);

    if (bShowPerception && !Mode->bRunEnded)
    {
        DrawPerception(Hero->GetActorLocation());
    }
    else if (!Mode->bRunEnded && SurvivalTime < 7.5f)
    {
        const float Opacity = FMath::Min(1.0f, (7.5f - SurvivalTime) / 1.2f);
        DrawRect(FLinearColor(Panel.R, Panel.G, Panel.B, Panel.A * Opacity), Margin, Margin, 194, 58);
        DrawRect(FLinearColor(Ember.R, Ember.G, Ember.B, Opacity), Margin, Margin, 2, 58);
        Label(TEXT("МАГ ПРОТИВ ЗОМБИ"), Margin + 13, Margin + 8, 1.03f, FLinearColor(TextColor.R, TextColor.G, TextColor.B, Opacity));
        Label(TEXT("Ночной некрополь"), Margin + 13, Margin + 31, 0.86f, FLinearColor(Muted.R, Muted.G, Muted.B, Opacity));
    }

    DrawRect(Panel, CenterX - 81, Margin, 162, 58);
    DrawRect(Line, CenterX - 81, Margin + 56, 162, 2);
    Label(FString::Printf(TEXT("ВОЛНА %d"), Mode->Wave), CenterX, Margin + 5, 0.78f, Muted, true);
    Label(Time, CenterX, Margin + 19, 1.80f, TextColor, true);

    DrawRect(Panel, Width - Margin - 140, Margin, 140, 58);
    DrawRect(Line, Width - Margin - 140, Margin + 56, 140, 2);
    Label(TEXT("УНИЧТОЖЕНО"), Width - Margin - 72, Margin + 5, 0.76f, Muted, true);
    Label(Kills, Width - Margin - 72, Margin + 19, 1.80f, TextColor, true);

    const float StatusY = Height - Margin - 57;
    const float Health = FMath::Clamp(Hero->GetHealth(), 0.0f, Hero->GetMaxHealth());
    const float HealthFraction = Hero->GetMaxHealth() > 0.0f ? Health / Hero->GetMaxHealth() : 0.0f;
    const FLinearColor LifeColor = HealthFraction > 0.30f ? FLinearColor(0.92f, 0.58f, 0.32f) : FLinearColor(1.0f, 0.24f, 0.2f);
    DrawRect(Panel, Margin, StatusY, 190, 57);
    Label(TEXT("ЗДОРОВЬЕ"), Margin + 12, StatusY + 7, 0.84f, Muted);
    Label(FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(Health), FMath::CeilToInt(Hero->GetMaxHealth())),
        Margin + 150, StatusY + 7, 0.91f, TextColor, true);
    DrawRect(Line, Margin + 12, StatusY + 37, 166, 6);
    DrawRect(LifeColor, Margin + 12, StatusY + 37, 166 * HealthFraction, 6);

    const float FireCooldown = Hero->GetSpellCooldown(false);
    const float FrostCooldown = Hero->GetSpellCooldown(true);
    SpellCard(Width - Margin - 330, StatusY, TEXT("ЛКМ"), TEXT("Огненный шар"), Ember, FireCooldown, Hero->GetSpellCooldownDuration(false));
    SpellCard(Width - Margin - 160, StatusY, TEXT("ПКМ"), TEXT("Мороз"), Ice, FrostCooldown, Hero->GetSpellCooldownDuration(true));

    if (Mode->bRunEnded)
    {
        const float Top = Height * 0.5f - 115.0f;
        DrawRect(FLinearColor(0.012f, 0.026f, 0.043f, 0.63f), 0, 0, Width, Height);
        DrawRect(Panel, CenterX - 215, Top, 430, 222);
        DrawRect(Ember, CenterX - 215, Top, 430, 2);
        Label(TEXT("МАГ ПРОТИВ ЗОМБИ"), CenterX, Top + 18, 0.90f, Muted, true);
        Label(TEXT("Вы пали"), CenterX, Top + 46, 2.45f, TextColor, true);
        Label(FString::Printf(TEXT("Время %s     Зомби %s"), *Time, *Kills), CenterX, Top + 106, 1.22f, TextColor, true);
        DrawRect(Line, CenterX - 151, Top + 151, 302, 1);
        Label(TEXT("R   •   Играть снова"), CenterX, Top + 171, 1.11f, Ice, true);
        return;
    }

    DrawCrosshair(CenterX, Height * 0.5f, FLinearColor(0.83f, 0.94f, 0.92f, 0.85f));

    if (SurvivalTime < 7.5f)
    {
        const float Alpha = FMath::Min(1.0f, (7.5f - SurvivalTime) / 1.2f);
        DrawRect(FLinearColor(Panel.R, Panel.G, Panel.B, Panel.A * Alpha), CenterX - 173, Height - 123, 346, 33);
        Label(TEXT("WASD   •   Движение       Мышь   •   Прицел"), CenterX, Height - 116, 0.89f,
            FLinearColor(TextColor.R, TextColor.G, TextColor.B, Alpha), true);
    }
}