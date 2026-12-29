#include "UptownWorld.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"

using uptown::Prop;
using uptown::Scenery;
using uptown::V3;
using uptown::World;

namespace
{
	constexpr int32 PuffCount = 90;

	struct FAxle { double X; double Side; int32 Physics; bool bSteer; };
	const FAxle TruckAxles[] = {{2.35, .95, 0, true}, {-1.75, .95, 2, false}};
	const FAxle HaulerAxles[] = {{6.2, 1.12, 0, true}, {4.42, 1.12, 0, false}, {3.35, 1.12, 0, false}, {-4.5, 1.12, 2, false}, {-5.6, 1.12, 2, false}, {-6.7, 1.12, 2, false}};
	const double StrapX[] = {-3.5, -1.42, 1.42, 3.5};
}

AUptownWorld::AUptownWorld()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->SetFieldOfView(62.f);
	Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post"));
	Post->SetupAttachment(Root);
	Post->bUnbound = true;
}

// ------------------------------------------------------------------------------------------------ loading

UStaticMesh* AUptownWorld::LoadMesh(const TCHAR* Name)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Uptown/Meshes/SM_%s.SM_%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh)
	{
		Missing++;
		UE_LOG(LogTemp, Warning, TEXT("Uptown: mesh SM_%s is missing, run Content/Python/uptown_setup.py"), Name);
	}
	return Mesh;
}

UMaterialInterface* AUptownWorld::LoadMat(const TCHAR* Name)
{
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Uptown/Materials/M_%s.M_%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Material)
	{
		Missing++;
	}
	return Material;
}

UStaticMeshComponent* AUptownWorld::AddStatic(UStaticMesh* Mesh, float Cull)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCullDistance(Cull);
	C->SetupAttachment(Root);
	C->RegisterComponent();
	return C;
}

UProceduralMeshComponent* AUptownWorld::AddMesh(const TCHAR* Name, const uptown::Mesh& M, UMaterialInterface* Material, bool bShadow)
{
	const int32 N = int32(M.P.size());
	TArray<FVector> P, Normals;
	TArray<FVector2D> UV;
	TArray<FLinearColor> Colours;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Index;
	P.Reserve(N);
	Normals.Reserve(N);
	UV.Reserve(N);
	Colours.Reserve(N);
	Tangents.Reserve(N);
	for (int32 i = 0; i < N; i++)
	{
		const FVector Normal = DirUE(M.N[i]);
		P.Add(ToUE(M.P[i]));
		Normals.Add(Normal);
		UV.Add(FVector2D(M.U[i], M.V[i]));
		Colours.Add(FLinearColor(M.C[i * 4], M.C[i * 4 + 1], M.C[i * 4 + 2], M.C[i * 4 + 3]));
		const FVector Side = FMath::Abs(Normal.X) < .95 ? FVector::ForwardVector : FVector::RightVector;
		Tangents.Add(FProcMeshTangent((Side - Normal * (Side | Normal)).GetSafeNormal(), false));
	}
	Index.Reserve(int32(M.I.size()));
	for (const int I : M.I)
	{
		Index.Add(I);        // mirroring Y turns the winding round, which is just what Unreal expects
	}
	UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(this, FName(Name));
	C->SetMobility(EComponentMobility::Movable);
	C->SetupAttachment(Root);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(bShadow);
	C->RegisterComponent();
	C->CreateMeshSection_LinearColor(0, P, Index, Normals, UV, Colours, Tangents, false, false);
	if (Material)
	{
		C->SetMaterial(0, Material);
	}
	return C;
}

// ------------------------------------------------------------------------------------------------ building

void AUptownWorld::BeginPlay()
{
	Super::BeginPlay();
	BuildLight();
	BuildGround();
	BuildProps();
	BuildActors();
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetViewTarget(this);
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}

void AUptownWorld::BuildLight()
{
	const float R = float(Sim.world.R) * 100.f;

	// One strong light that travels with you along the axis and throws the shadows, weak ones further away. "One light, everything else weak."
	Sun = NewObject<UPointLightComponent>(this, TEXT("Sun"));
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetupAttachment(Root);
	Sun->SetIntensityUnits(ELightUnits::Candelas);
	Sun->SetIntensity(300000.f);
	Sun->SetLightColor(FLinearColor(1.f, .90f, .74f));
	Sun->SetAttenuationRadius(R * 4.f);
	Sun->SetSourceRadius(120.f);
	Sun->SetCastShadows(true);
	Sun->RegisterComponent();
	for (int32 i = -2; i <= 2; i++)
	{
		if (i == 0)
		{
			continue;
		}
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetMobility(EComponentMobility::Movable);
		L->SetupAttachment(Root);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(170000.f);
		L->SetLightColor(FLinearColor(1.f, .92f, .80f));
		L->SetAttenuationRadius(R * 3.f);
		L->SetCastShadows(false);
		L->SetSpecularScale(0.f);
		L->SetRelativeLocation(FVector(i * 25000.0, 0, 0));
		L->RegisterComponent();
	}

	USkyLightComponent* Sky = NewObject<USkyLightComponent>(this, TEXT("Ambient"));
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->SetupAttachment(Root);
	Sky->SourceType = ESkyLightSourceType::SLS_SpecifiedCubemap;
	Sky->Cubemap = LoadObject<UTextureCube>(nullptr, TEXT("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap"));
	Sky->bLowerHemisphereIsBlack = false;
	Sky->SetIntensity(1.1f);
	Sky->SetLightColor(FLinearColor(.80f, .90f, 1.f));
	Sky->RegisterComponent();

	// Haze. The falloff is almost zero, because "up" is different everywhere.
	UExponentialHeightFogComponent* Fog = NewObject<UExponentialHeightFogComponent>(this, TEXT("Haze"));
	Fog->SetMobility(EComponentMobility::Movable);
	Fog->SetupAttachment(Root);
	Fog->RegisterComponent();
	Fog->SetFogDensity(.010f);
	Fog->SetFogHeightFalloff(.001f);
	Fog->SetFogInscatteringColor(FLinearColor(1.9f, 2.25f, 2.5f));
	Fog->SetFogMaxOpacity(.96f);
	Fog->SetStartDistance(2500.f);

	FPostProcessSettings& S = Post->Settings;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = .6f;
	S.bOverride_AutoExposureSpeedUp = true;
	S.AutoExposureSpeedUp = 2.f;
	S.bOverride_AutoExposureSpeedDown = true;
	S.AutoExposureSpeedDown = 1.5f;
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = .35f;
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = .3f;
	S.bOverride_MotionBlurAmount = true;
	S.MotionBlurAmount = .35f;
	S.bOverride_AmbientOcclusionIntensity = true;
	S.AmbientOcclusionIntensity = .7f;
	S.bOverride_FilmGrainIntensity = true;
	S.FilmGrainIntensity = .12f;
	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = FVector4(1.04, 1.04, 1.04, 1.0);
	S.bOverride_ColorContrast = true;
	S.ColorContrast = FVector4(1.06, 1.06, 1.06, 1.0);

	// the bright line in the middle of the sky and the hazy ends of the world
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	const double L = Sim.world.halfLen;
	UStaticMeshComponent* Tube = AddStatic(Cylinder);
	Tube->SetRelativeTransform(FTransform(FRotator(90, 0, 0), FVector::ZeroVector, FVector(1.6, 1.6, L * 2)));
	Tube->SetMaterial(0, LoadMat(TEXT("LightTube")));
	Tube->SetCastShadow(false);
	for (int32 s = -1; s <= 1; s += 2)
	{
		UStaticMeshComponent* End = AddStatic(Cylinder);
		End->SetRelativeTransform(FTransform(FRotator(90, 0, 0), FVector(s * (L + 1) * 100, 0, 0), FVector(330, 330, 1)));
		End->SetMaterial(0, LoadMat(TEXT("EndCap")));
		End->SetCastShadow(false);
	}
}

void AUptownWorld::BuildGround()
{
	const World& W = Sim.world;
	const Scenery Make(W);
	UMaterialInterface* Ground = LoadMat(TEXT("Ground"));
	const double Edge[] = {-W.halfLen, -330, -130, 0, 130, 330, W.halfLen};
	const int32 Nx[] = {48, 66, 62, 62, 66, 48}, Sectors = 8;
	for (int32 i = 0; i < 6; i++)
	{
		for (int32 j = 0; j < Sectors; j++)
		{
			const double T0 = -uptown::Pi + 2 * uptown::Pi * j / Sectors, T1 = -uptown::Pi + 2 * uptown::Pi * (j + 1) / Sectors;
			AddMesh(*FString::Printf(TEXT("Ground_%d_%d"), i, j), Make.ground(Edge[i], Edge[i + 1], Nx[i], T0, T1, 63), Ground, false);        // the light is above everything: hills throw no long shadows
		}
	}
	AddMesh(TEXT("Road"), Make.road(), LoadMat(TEXT("Asphalt")), false);
	AddMesh(TEXT("Lines"), Make.lines(), LoadMat(TEXT("RoadPaint")), false);
	AddMesh(TEXT("DeckTop"), Make.deckTop(), LoadMat(TEXT("Asphalt")), false);
	AddMesh(TEXT("DeckStone"), Make.deckStone(), LoadMat(TEXT("StoneBlocks")), true);
	AddMesh(TEXT("Cables"), Make.cables(), LoadMat(TEXT("Steel")), false);
	AddMesh(TEXT("Water"), Make.water(), LoadMat(TEXT("Water")), false);
	BridgeMesh = AddMesh(TEXT("RopeBridge"), Make.ropeBridge(), LoadMat(TEXT("Planks")), true);
}

void AUptownWorld::BuildProps()
{
	struct FKind { const TCHAR* Name; float Cull; bool bShadow; };
	static const FKind Kinds[Prop::COUNT] = {
		{TEXT("TreeA"), 0, true}, {TEXT("TreeB"), 0, true}, {TEXT("Bush"), 32000, true}, {TEXT("Grass"), 9000, false}, {TEXT("Rock"), 40000, true}, {TEXT("HouseA"), 0, true}, {TEXT("HouseB"), 0, true}, {TEXT("HouseC"), 0, true},
		{TEXT("Church"), 0, true}, {TEXT("Barn"), 0, true}, {TEXT("Fence"), 26000, true}, {TEXT("Hay"), 40000, true}, {TEXT("Tower"), 0, true}, {TEXT("Pole"), 40000, true}, {TEXT("Wanted"), 0, true}, {TEXT("House"), 0, true}};
	const std::vector<Prop> All = Scenery(Sim.world).props();
	for (int32 k = 0; k < Prop::COUNT; k++)
	{
		UStaticMesh* Mesh = LoadMesh(Kinds[k].Name);
		if (!Mesh)
		{
			continue;
		}
		TArray<FTransform> Places;
		for (const Prop& P : All)
		{
			if (P.kind == k)
			{
				Places.Add(FTransform(ToUE(P.q), ToUE(P.p), FVector(P.s)));
			}
		}
		UHierarchicalInstancedStaticMeshComponent* C = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, FName(Kinds[k].Name));
		C->SetMobility(EComponentMobility::Movable);
		C->SetupAttachment(Root);
		C->SetStaticMesh(Mesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(Kinds[k].bShadow);
		if (Kinds[k].Cull > 0)
		{
			C->SetCullDistances(int32(Kinds[k].Cull * .75f), int32(Kinds[k].Cull));
		}
		C->RegisterComponent();
		C->AddInstances(Places, false, true);
	}
}

void AUptownWorld::BuildActors()
{
	UStaticMesh* WheelMesh = LoadMesh(TEXT("Wheel"));
	UStaticMesh* CowMesh = LoadMesh(TEXT("Cow"));
	UStaticMesh* HayMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Uptown/Meshes/SM_Hay.SM_Hay"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* HouseMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Uptown/Meshes/SM_House.SM_House"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* CarMesh = LoadMesh(TEXT("Car"));
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	Truck = AddStatic(LoadMesh(TEXT("Truck")));
	Hauler = AddStatic(LoadMesh(TEXT("Hauler")));
	House = AddStatic(HouseMesh);
	HouseStraps = AddStatic(LoadMesh(TEXT("HouseStraps")));
	ParkedHouse = AddStatic(HouseMesh);
	ParkedHouse->SetVisibility(false);
	for (int32 i = 0; i < 4; i++)
	{
		TruckWheels.Add(AddStatic(WheelMesh));
	}
	for (int32 i = 0; i < 12; i++)
	{
		HaulerWheels.Add(AddStatic(WheelMesh));
	}
	UMaterialInterface* StrapMat = LoadMat(TEXT("Strap"));
	for (int32 i = 0; i < 8; i++)
	{
		UStaticMeshComponent* C = AddStatic(Cube);
		C->SetMaterial(0, StrapMat);
		LooseStraps.Add(C);
	}
	for (int32 i = 0; i < 6; i++)
	{
		Cows.Add(AddStatic(CowMesh));
	}
	for (size_t i = 0; i < Sim.bales.size(); i++)
	{
		Bales.Add(AddStatic(HayMesh));
	}
	const FLinearColor Paint[] = {FLinearColor(.08f, .19f, .36f), FLinearColor(.62f, .55f, .40f), FLinearColor(.05f, .17f, .11f), FLinearColor(.45f, .12f, .05f), FLinearColor(.50f, .52f, .52f), FLinearColor(.03f, .03f, .035f)};
	for (size_t i = 0; i < Sim.cars.size(); i++)
	{
		UStaticMeshComponent* C = AddStatic(CarMesh);
		const int32 Slot = CarMesh ? C->GetMaterialIndex(TEXT("M_CarPaint")) : INDEX_NONE;
		if (Slot != INDEX_NONE)
		{
			if (UMaterialInstanceDynamic* D = C->CreateDynamicMaterialInstance(Slot))
			{
				D->SetVectorParameterValue(TEXT("Tint"), Paint[Sim.cars[i].colour % 6]);
			}
		}
		Cars.Add(C);
	}
	UMaterialInterface* Dust = LoadMat(TEXT("Dust"));
	PuffState.SetNum(PuffCount);
	for (int32 i = 0; i < PuffCount; i++)
	{
		UStaticMeshComponent* C = AddStatic(Sphere);
		C->SetCastShadow(false);
		C->SetVisibility(false);
		if (Dust)
		{
			C->SetMaterial(0, Dust);
		}
		Puffs.Add(C);
	}

	for (const TCHAR* Name : {TEXT("Engine"), TEXT("Wind"), TEXT("Thump"), TEXT("Moo"), TEXT("Crash"), TEXT("Creak"), TEXT("Paid")})
	{
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Uptown/Sounds/S_%s.S_%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Sounds.Add(FName(Name), Sound);
		}
	}
	const auto Loop = [this](FName Name) -> UAudioComponent*
	{
		const TObjectPtr<USoundBase>* Sound = Sounds.Find(Name);
		return Sound ? UGameplayStatics::SpawnSound2D(this, *Sound, .01f, 1.f, 0.f, nullptr, false, false) : nullptr;
	};
	Engine = Loop(TEXT("Engine"));
	Wind = Loop(TEXT("Wind"));
}

// ------------------------------------------------------------------------------------------------ playing

uptown::Input AUptownWorld::ReadInput()
{
	uptown::Input In;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return In;
	}
	const auto Down = [PC](const FKey& A, const FKey& B) { return PC->IsInputKeyDown(A) || PC->IsInputKeyDown(B); };
	if (bTitle && (PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)))
	{
		bTitle = false;
		bAuto = false;
		bCut = true;
		Sim = uptown::Sim();
		Say(TEXT("Esquerda ou direita, tanto faz: Uptown fica do outro lado do mundo"), 5.f);
	}
	if (PC->WasInputKeyJustPressed(EKeys::P) && !bTitle)
	{
		bAuto = !bAuto;
		Say(bAuto ? TEXT("Piloto automático") : TEXT("Você dirige"), 2.f);
	}
	if (PC->WasInputKeyJustPressed(EKeys::C) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top))
	{
		View = (View + 1) % 3;
		bCut = true;
	}
	if (!bTitle && (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left)))
	{
		Sim.respawn();
	}
	if (bAuto)
	{
		return Sim.autopilot(Sim.job == uptown::Job::House ? 9.0 : 13.0, -1);
	}
	const double Gas = FMath::Max(Down(EKeys::W, EKeys::Up) ? 1.0 : 0.0, double(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis)));
	const double Back = FMath::Max(Down(EKeys::S, EKeys::Down) ? 1.0 : 0.0, double(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis)));
	In.throttle = Gas;
	if (Back > 0.0)
	{
		(Sim.speed() > .8 ? In.brake : In.throttle) = Sim.speed() > .8 ? Back : -Back;        // the same key brakes and then goes back
	}
	const double Stick = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	In.steer = (Down(EKeys::A, EKeys::Left) ? 1.0 : 0.0) - (Down(EKeys::D, EKeys::Right) ? 1.0 : 0.0) - (FMath::Abs(Stick) > .12 ? Stick : 0.0);
	In.hand = Down(EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Right);
	return In;
}

void AUptownWorld::Tick(float Dt)
{
	Super::Tick(Dt);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && PC->GetViewTarget() != this)        // there is no pawn: keep the view here
	{
		PC->bAutoManageActiveCameraTarget = false;
		PC->SetViewTarget(this);
	}
	Dt = FMath::Min(Dt, .05f);
	const uptown::Input In = ReadInput();
	Sim.events.clear();
	Sim.step(Dt, In);
	HandleEvents();
	Show(Dt);
	MovePuffs(Dt);
	MoveCamera(Dt);
	MessageLeft -= Dt;
}

void AUptownWorld::HandleEvents()
{
	for (const uptown::Event& E : Sim.events)
	{
		const FVector At = ToUE(E.p);
		const float Power = float(E.power);
		switch (E.kind)
		{
		case uptown::Event::Thump:
			Play(TEXT("Thump"), At, FMath::Clamp(Power * .12f, .05f, .8f), FMath::FRandRange(.8f, 1.15f));
			break;
		case uptown::Event::Moo:
			Play(TEXT("Moo"), At, .8f, FMath::FRandRange(.85f, 1.2f));
			break;
		case uptown::Event::CowLost:
			Play(TEXT("Moo"), At, 1.f, .75f);
			Say(TEXT("Uma vaca foi embora flutuando"));
			break;
		case uptown::Event::BridgeCreak:
			Play(TEXT("Creak"), At, 1.f);
			Say(TEXT("A ponte está cedendo! Contra o giro, mais rápido é mais leve"), 1.6f);
			break;
		case uptown::Event::BridgeBreak:
			Play(TEXT("Crash"), At, 1.f, .7f);
			Say(TEXT("Pesado demais para a ponte"));
			Shake = 1.f;
			break;
		case uptown::Event::Paid:
			Play(TEXT("Paid"), At, .8f);
			Say(FString::Printf(TEXT("Entrega feita: $%.0f"), E.power), 5.f);
			if (Sim.job == uptown::Job::Free)
			{
				const V3 T = Sim.world.at(World::downX(-5 * uptown::Pi) + 1.5, uptown::Pi + 13.0 / Sim.world.R, World::PadH);
				ParkedHouse->SetWorldLocationAndRotation(ToUE(T), ToUE(uptown::lookQuat({1, 0, 0}, Sim.world.up(World::thetaOf(T)))));
				ParkedHouse->SetVisibility(true);
			}
			bCut = true;
			break;
		case uptown::Event::Respawn:
			bCut = true;
			break;
		case uptown::Event::Crash:
			Play(TEXT("Crash"), At, FMath::Clamp(Power * .10f, .1f, 1.f), FMath::FRandRange(.9f, 1.1f));
			Shake = FMath::Max(Shake, FMath::Clamp(Power * .08f, 0.f, 1.f));
			for (int32 i = 0; i < 8; i++)
			{
				Puff(At + FMath::VRand() * 60.f, DirUE(Sim.v) * 40.f + FMath::VRand() * 260.f, 1.1f, 1.f);
			}
			break;
		default:
			break;
		}
	}
	if (BridgeMesh)
	{
		BridgeMesh->SetVisibility(!Sim.world.bridgeBroken);
	}
}

void AUptownWorld::Show(float Dt)
{
	const bool bHouse = Sim.job == uptown::Job::House;
	const FVector P = ToUE(Sim.p);
	const FQuat Q = ToUE(Sim.q);
	Truck->SetVisibility(!bHouse);
	Hauler->SetVisibility(bHouse);
	House->SetVisibility(bHouse);
	HouseStraps->SetVisibility(bHouse);
	(bHouse ? Hauler : Truck)->SetWorldLocationAndRotation(P, Q);

	const auto PlaceWheels = [&](TArray<TObjectPtr<UStaticMeshComponent>>& Wheels, TArrayView<const FAxle> Axles, bool bShow)
	{
		for (int32 i = 0; i < Wheels.Num(); i++)
		{
			const FAxle& A = Axles[i / 2];
			const double Side = i % 2 ? -1.0 : 1.0;
			const uptown::Wheel& W = Sim.wheel[A.Physics + i % 2];
			const double Lift = W.ground ? FMath::Clamp(W.comp - .10, -.05, .22) : -.09;
			const V3 Local{A.X, Side * A.Side, Sim.rig.wheelR + Lift};
			// spin about the axle, steer about up, and turn the wheels of the right side round so that the rim faces outside
			const uptown::Quat Spin{0, FMath::Sin(W.spin * .5), 0, FMath::Cos(W.spin * .5)};
			const double Turn = (A.bSteer ? Sim.steer : 0.0) + (Side < 0 ? uptown::Pi : 0.0);
			const uptown::Quat Yaw{0, 0, FMath::Sin(Turn * .5), FMath::Cos(Turn * .5)};
			const uptown::Quat Roll = Side > 0 ? Spin : uptown::Quat{0, -Spin.y, 0, Spin.w};
			Wheels[i]->SetVisibility(bShow);
			Wheels[i]->SetWorldLocationAndRotation(ToUE(Sim.p + Sim.q.rot(Local)), ToUE(Sim.q * Yaw * Roll));
		}
	};
	PlaceWheels(TruckWheels, MakeArrayView(TruckAxles), !bHouse);
	PlaceWheels(HaulerWheels, MakeArrayView(HaulerAxles), bHouse);

	for (int32 i = 0; i < Cows.Num(); i++)
	{
		const bool bThere = size_t(i) < Sim.cows.size();
		Cows[i]->SetVisibility(bThere);
		if (bThere)
		{
			Cows[i]->SetWorldLocationAndRotation(ToUE(Sim.cows[i].p), ToUE(Sim.cows[i].q));
		}
	}
	for (int32 i = 0; i < Bales.Num() && size_t(i) < Sim.bales.size(); i++)
	{
		Bales[i]->SetWorldLocationAndRotation(ToUE(Sim.bales[i].p), ToUE(Sim.bales[i].q));
	}
	for (int32 i = 0; i < Cars.Num() && size_t(i) < Sim.cars.size(); i++)
	{
		Cars[i]->SetWorldLocationAndRotation(ToUE(Sim.cars[i].p), ToUE(Sim.cars[i].q));
	}
	if (bHouse)
	{
		House->SetWorldLocationAndRotation(ToUE(Sim.house.p), ToUE(Sim.house.q));
		HouseStraps->SetWorldLocationAndRotation(ToUE(Sim.house.p), ToUE(Sim.house.q));
	}
	const V3 Rest = Sim.houseRest();
	for (int32 i = 0; i < LooseStraps.Num(); i++)        // the part of each strap between trailer and house, longer when the house floats
	{
		const double S = i % 2 ? -1.0 : 1.0, X = StrapX[i / 2];
		const FVector A = ToUE(Sim.p + Sim.q.rot({Rest.x + X, S * 1.58, Rest.z - .12})), B = ToUE(Sim.house.p + Sim.house.q.rot({X, S * 2.45, .02}));
		LooseStraps[i]->SetVisibility(bHouse);
		LooseStraps[i]->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZX(B - A, Q.GetForwardVector()).ToQuat(), (A + B) * .5, FVector(.17, .02, (B - A).Size() / 100.0)));
	}

	Sun->SetIntensity(300000.f * float(FMath::Max(.2, FVector2D(P.Y, P.Z).Size() / (Sim.world.R * 100.0))));        // the tube is a long line: twice as near is twice, not four times, as bright
	Sun->SetWorldLocation(FVector(P.X + 2600.0, 0.0, 0.0));

	const float Speed = FMath::Abs(float(Sim.speed()));
	if (Engine)
	{
		const float Gear = FMath::Frac(FMath::Min(Speed, 27.9f) / 7.f);
		Engine->SetPitchMultiplier(FMath::FInterpTo(Engine->PitchMultiplier, .65f + .55f * Gear + .25f * float(FMath::Abs(Sim.throttle)) + (Sim.grounded() ? 0.f : .45f * float(FMath::Abs(Sim.throttle))), Dt, 7.f));
		Engine->SetVolumeMultiplier(.22f + .35f * float(FMath::Abs(Sim.throttle)));
	}
	if (Wind)
	{
		Wind->SetVolumeMultiplier(.10f + FMath::Square(FMath::Min(Speed, 35.f) / 35.f) * .9f);
		Wind->SetPitchMultiplier(.8f + Speed * .015f);
	}
	MooTimer -= Dt;
	if (MooTimer < 0.f && !bHouse && Sim.cowsAboard() > 0)
	{
		MooTimer = FMath::FRandRange(6.f, 17.f);
		Play(TEXT("Moo"), P, .35f, FMath::FRandRange(.8f, 1.15f));
	}

	PuffDebt += Dt * ((Sim.scraping ? 26.f : 0.f) + 14.f * float(FMath::Max(Sim.wheel[2].slip, Sim.wheel[3].slip)) + (Speed > 6.f ? 5.f : 0.f));
	while (PuffDebt > 1.f)
	{
		PuffDebt -= 1.f;
		const uptown::Wheel& W = Sim.wheel[FMath::RandBool() ? 2 : 3];
		if (W.ground)
		{
			Puff(ToUE(W.contact), DirUE(Sim.v) * 25.f + DirUE(Sim.upv()) * 90.f + FMath::VRand() * 60.f, .9f, .55f);
		}
	}
}

void AUptownWorld::Puff(const FVector& P, const FVector& V, float Life, float Size)
{
	FPuff& S = PuffState[NextPuff];
	NextPuff = (NextPuff + 1) % PuffCount;
	S.P = P;
	S.V = V;
	S.Life = S.Max = Life * FMath::FRandRange(.7f, 1.3f);
	S.Size = Size * FMath::FRandRange(.7f, 1.3f);
}

void AUptownWorld::MovePuffs(float Dt)
{
	for (int32 i = 0; i < PuffCount; i++)
	{
		FPuff& S = PuffState[i];
		const bool bLive = S.Life > 0.f;
		Puffs[i]->SetVisibility(bLive);
		if (!bLive)
		{
			continue;
		}
		S.Life -= Dt;
		S.V *= FMath::Exp(-1.8f * Dt);
		S.P += S.V * Dt;
		const float Age = 1.f - S.Life / S.Max;
		Puffs[i]->SetWorldLocation(S.P);
		Puffs[i]->SetWorldScale3D(FVector(S.Size * (.25f + 1.5f * Age)));
		Puffs[i]->SetScalarParameterValueOnMaterials(TEXT("Fade"), .16f * (1.f - Age));
	}
}

void AUptownWorld::MoveCamera(float Dt)
{
	const bool bHouse = Sim.job == uptown::Job::House;
	const V3 Up = Sim.world.up(World::thetaOf(Sim.p));
	V3 Ahead = Sim.fwd() - Up * uptown::dot(Sim.fwd(), Up);
	Ahead = uptown::norm(Ahead);
	const double Speed = uptown::len(Sim.v), Size = bHouse ? 2.0 : 1.0;
	V3 Eye, Look;
	if (bTitle)        // a slow turn round the truck behind the title
	{
		const double A = Sim.time * .12;
		const V3 Side = uptown::cross(Ahead, Up);
		Eye = Sim.p + (Ahead * FMath::Cos(A) + Side * FMath::Sin(A)) * 12.0 + Up * 3.4;
		Look = Sim.p + Up * 3.2;
	}
	else if (View == 1)        // from the side, as in the trailer
	{
		const V3 Side = uptown::cross(Ahead, Up);
		Eye = Sim.p + Side * (11.0 * Size) + Up * (2.6 * Size);
		Look = Sim.p + Up * (3.4 * Size);
	}
	else if (View == 2)        // over the bonnet
	{
		Eye = Sim.p + Sim.q.rot({bHouse ? 5.9 : 2.2, 0, bHouse ? 3.1 : 2.75});
		Look = Eye + Sim.fwd() * 10.0 + Sim.upv() * .3;
	}
	else
	{
		Eye = Sim.p - Ahead * ((9.5 + Speed * .07) * Size) + Up * (4.3 * Size);
		Look = Sim.p + Ahead * 7.0 + Up * (2.7 * Size);
	}
	const double Floor = Sim.world.surface(Eye, Sim.world.heightOf(Eye) + 1.0).h + 1.0;
	if (Sim.world.heightOf(Eye) < Floor)
	{
		Eye += Sim.world.up(World::thetaOf(Eye)) * (Floor - Sim.world.heightOf(Eye));
	}
	const bool bStiff = View == 2 && !bTitle;
	const FVector E = ToUE(Eye), L = ToUE(Look), U = bStiff ? DirUE(Sim.upv()) : DirUE(Up);
	const float K = bCut || bStiff ? 1.f : 1.f - FMath::Exp(-Dt / .15f), K2 = bCut || bStiff ? 1.f : 1.f - FMath::Exp(-Dt / .08f);
	if (!bCut)        // carried along, so that the spring only smooths and does not lag behind at speed
	{
		CamPos += DirUE(Sim.v) * 100.0 * Dt;
		CamLook += DirUE(Sim.v) * 100.0 * Dt;
	}
	CamPos = FMath::Lerp(CamPos, E, K);
	CamLook = FMath::Lerp(CamLook, L, K2);
	CamUp = FMath::Lerp(CamUp, U, K).GetSafeNormal();
	bCut = false;
	Shake = FMath::Max(0.f, Shake - Dt * 2.5f);
	const float T = GetWorld()->GetTimeSeconds(), Rough = .0010f + .00012f * float(Speed) + Shake * .02f;
	const FVector Wobble(FMath::PerlinNoise1D(T * 1.9f), FMath::PerlinNoise1D(T * 2.3f + 40.f), FMath::PerlinNoise1D(T * 2.1f + 90.f));
	const FVector Dir = ((CamLook - CamPos).GetSafeNormal() + Wobble * Rough * (Shake > 0.f ? 2.f : 1.f)).GetSafeNormal();
	Camera->SetWorldLocationAndRotation(CamPos, FRotationMatrix::MakeFromXZ(Dir, CamUp).ToQuat());
	Camera->SetFieldOfView(62.f + FMath::Clamp(float(Speed) - 8.f, 0.f, 24.f) * .42f);
}

void AUptownWorld::Play(FName Name, const FVector& At, float Volume, float Pitch)
{
	if (const TObjectPtr<USoundBase>* Sound = Sounds.Find(Name))
	{
		const float Far = float(FVector::Dist(At, CamPos)) / 100.f;
		UGameplayStatics::PlaySound2D(this, *Sound, Volume / (1.f + Far * .04f), Pitch);
	}
}

void AUptownWorld::Say(const FString& Text, float Seconds)
{
	Message = Text;
	MessageLeft = Seconds;
}
