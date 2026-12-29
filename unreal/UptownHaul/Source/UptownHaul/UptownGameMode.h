#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "UptownGameMode.generated.h"

class AUptownWorld;

/** Spawns the world. The map itself is empty. */
UCLASS()
class AUptownGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AUptownGameMode();
	virtual void StartPlay() override;
};

/** Speed, weight, cargo and messages, drawn as plain text. */
UCLASS()
class AUptownHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
private:
	void Line(const FString& Text, float X, float Y, float Size, const FLinearColor& Colour, float Align = 0.f);
};
