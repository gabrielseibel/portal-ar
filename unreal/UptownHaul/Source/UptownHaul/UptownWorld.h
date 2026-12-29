#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
THIRD_PARTY_INCLUDES_START
#include "UptownScenery.h"
THIRD_PARTY_INCLUDES_END
#include "UptownWorld.generated.h"

class UAudioComponent;
class UCameraComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class UPostProcessComponent;
class UProceduralMeshComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Everything you see. The rules live in UptownSim.h, the scenery in UptownScenery.h; this actor turns both into
 * components, reads the controls and moves the camera. Unreal physics is not used: gravity here has no single direction.
 */
UCLASS()
class AUptownWorld : public AActor
{
	GENERATED_BODY()
public:
	AUptownWorld();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;

	const uptown::Sim& GetSim() const { return Sim; }
	const FString& GetMessage() const { return Message; }
	float GetMessageAlpha() const { return FMath::Clamp(MessageLeft, 0.f, 1.f); }
	bool ShowTitle() const { return bTitle; }
	int32 GetMissing() const { return Missing; }

	/** Physics is right handed and in metres, Unreal is left handed and in centimetres. */
	static FVector ToUE(const uptown::V3& P) { return FVector(P.x, -P.y, P.z) * 100.0; }
	static FVector DirUE(const uptown::V3& P) { return FVector(P.x, -P.y, P.z); }
	static FQuat ToUE(const uptown::Quat& Q) { return FQuat(-Q.x, Q.y, -Q.z, Q.w); }

private:
	uptown::Sim Sim;

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UPointLightComponent> Sun;
	UPROPERTY() TObjectPtr<UPostProcessComponent> Post;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> BridgeMesh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Truck;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Hauler;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> House;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> HouseStraps;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> ParkedHouse;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> TruckWheels;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> HaulerWheels;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> LooseStraps;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Cows;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Bales;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Cars;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Puffs;
	UPROPERTY() TObjectPtr<UAudioComponent> Engine;
	UPROPERTY() TObjectPtr<UAudioComponent> Wind;
	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Sounds;

	struct FPuff { FVector P, V; float Life = 0.f, Max = 1.f, Size = 1.f; };
	TArray<FPuff> PuffState;
	int32 NextPuff = 0, Missing = 0, View = 0;
	float PuffDebt = 0.f, MessageLeft = 0.f, Shake = 0.f, MooTimer = 6.f;
	bool bTitle = true, bAuto = true;
	FString Message;
	FVector CamPos = FVector::ZeroVector, CamLook = FVector::ZeroVector, CamUp = FVector::UpVector;
	bool bCut = true;

	void BuildLight();
	void BuildGround();
	void BuildProps();
	void BuildActors();
	UProceduralMeshComponent* AddMesh(const TCHAR* Name, const uptown::Mesh& M, UMaterialInterface* Material, bool bShadow);
	UStaticMeshComponent* AddStatic(UStaticMesh* Mesh, float Cull = 0.f);
	UStaticMesh* LoadMesh(const TCHAR* Name);
	UMaterialInterface* LoadMat(const TCHAR* Name);
	uptown::Input ReadInput();
	void HandleEvents();
	void Show(float Dt);
	void MoveCamera(float Dt);
	void MovePuffs(float Dt);
	void Puff(const FVector& P, const FVector& V, float Life, float Size);
	void Play(FName Name, const FVector& At, float Volume, float Pitch = 1.f);
	void Say(const FString& Text, float Seconds = 3.5f);
};
