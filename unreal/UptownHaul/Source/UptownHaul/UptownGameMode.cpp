#include "UptownGameMode.h"
#include "UptownWorld.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AUptownGameMode::AUptownGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = AUptownHUD::StaticClass();
}

void AUptownGameMode::StartPlay()
{
	Super::StartPlay();
	TActorIterator<AUptownWorld> It(GetWorld());
	if (!It)
	{
		GetWorld()->SpawnActor<AUptownWorld>();
	}
}

void AUptownHUD::Line(const FString& Text, float X, float Y, float Size, const FLinearColor& Colour, float Align)
{
	UFont* Font = GEngine->GetLargeFont();
	const float Scale = Size * Canvas->ClipY / 1080.f / FMath::Max(1.f, Font->GetMaxCharHeight());
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, Font, Scale);
	const float Px = X - W * Align, Offset = FMath::Max(1.f, Size * .05f * Canvas->ClipY / 1080.f);
	DrawText(Text, FLinearColor(0.f, 0.f, 0.f, .55f * Colour.A), Px + Offset, Y + Offset, Font, Scale);
	DrawText(Text, Colour, Px, Y, Font, Scale);
}

void AUptownHUD::DrawHUD()
{
	Super::DrawHUD();
	TActorIterator<AUptownWorld> It(GetWorld());
	if (!It || !Canvas)
	{
		return;
	}
	const uptown::Sim& S = It->GetSim();
	const float W = Canvas->ClipX, H = Canvas->ClipY, U = H / 1080.f;
	const FLinearColor White(1.f, 1.f, 1.f, .88f), Soft(1.f, 1.f, 1.f, .6f), Amber(1.f, .72f, .12f, .95f);
	const float Kmh = FMath::Abs(float(S.speed())) * 3.6f, Weight = float(S.weight()) * 100.f, FloatKmh = float(S.world.floatSpeed(S.p)) * 3.6f;

	Line(FString::Printf(TEXT("%.0f km/h"), Kmh), 60 * U, H - 190 * U, 64, White);
	Line(FString::Printf(TEXT("PESO %.0f%%"), Weight), 60 * U, H - 118 * U, 34, Weight > 160.f || Weight < 30.f ? Amber : White);
	Line(FString::Printf(TEXT("flutua a %.0f km/h contra o giro"), FloatKmh), 60 * U, H - 76 * U, 22, Soft);

	FString Goal, Cargo;
	switch (S.job)
	{
	case uptown::Job::Cows:
		Goal = TEXT("Leve as vacas para UPTOWN, a cidade acima de você");
		Cargo = FString::Printf(TEXT("vacas a bordo %d/6"), S.cowsAboard());
		break;
	case uptown::Job::House:
		Goal = TEXT("Leve a casa pelo viaduto até o terreno em UPTOWN");
		Cargo = FString::Printf(TEXT("casa %.0f%% inteira"), S.houseHealth * 100.0);
		break;
	default:
		Goal = TEXT("Passeio livre");
		Cargo = FString::Printf(TEXT("vacas a bordo %d/6"), S.cowsAboard());
	}
	Line(Goal, 60 * U, 48 * U, 28, White);
	if (S.job != uptown::Job::Free)
	{
		Line(FString::Printf(TEXT("%.0f m"), S.targetDistance()), 60 * U, 88 * U, 24, Soft);
	}
	Line(FString::Printf(TEXT("$%.0f"), S.money), W - 60 * U, 48 * U, 40, Amber, 1.f);
	Line(Cargo, W - 60 * U, H - 118 * U, 28, White, 1.f);
	if (S.inTargetZone())
	{
		Line(TEXT("Pare aqui"), W * .5f, H * .70f, 44, Amber, .5f);
	}

	const float A = It->GetMessageAlpha();
	if (A > 0.f)
	{
		Line(It->GetMessage(), W * .5f, H * .20f, 54, FLinearColor(1.f, 1.f, 1.f, .95f * A), .5f);
	}
	if (It->ShowTitle())
	{
		Line(TEXT("UPTOWN HAUL"), W * .5f, H * .30f, 120, White, .5f);
		Line(TEXT("A gravidade vem do giro. A favor você pesa o dobro. Contra, você flutua."), W * .5f, H * .44f, 30, White, .5f);
		Line(TEXT("W A S D ou setas dirigem    ESPAÇO freio de mão    C câmera    R recomeçar    P piloto automático"), W * .5f, H * .80f, 24, Soft, .5f);
		Line(TEXT("ENTER para começar"), W * .5f, H * .86f, 34, Amber, .5f);
	}
	if (It->GetMissing() > 0)
	{
		Line(FString::Printf(TEXT("Faltam %d arquivos em /Game/Uptown. No editor: Tools > Execute Python Script > Content/Python/uptown_setup.py"), It->GetMissing()), W * .5f, H * .95f, 24, FLinearColor::Red, .5f);
	}
}
