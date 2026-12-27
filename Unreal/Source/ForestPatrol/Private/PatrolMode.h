#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Simulation/Crew.h"
#include "GameFramework/Pawn.h"
#include "PatrolMode.generated.h"

struct FPatrolRuntime;

UCLASS()
class APatrolTank : public APawn
{
    GENERATED_BODY()
public:
    APatrolTank();
    void BeginPlay() override;
    void Tick(float DeltaTime) override;
    void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

    TSharedPtr<FPatrolRuntime> PatrolState;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UObject>> Resources;
};

UCLASS()
class APatrolHUD : public AHUD
{
    GENERATED_BODY()
public:
    APatrolHUD();
    void DrawHUD() override;
    UPROPERTY()
    TObjectPtr<class UTexture2D> Periscope;
    UPROPERTY()
    TObjectPtr<class UTexture2D> Cupola;
private:
    UPROPERTY()
    TObjectPtr<class UFont> DisplayFont;
    UPROPERTY()
    TObjectPtr<class UFont> DataFont;
};

UCLASS()
class UPatrolInstance : public UGameInstance
{
    GENERATED_BODY()
public:
    void Init() override;
    void Shutdown() override;
    void NetError(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Reason);
    void TravelError(UWorld* World, ETravelFailure::Type Type, const FString& Reason);
    FString Code, Failure, LastInvite;
    double FailureAt=-1.;
    bool Dialing=false;
    bool Silent=false;
    bool TestTravel=false;
};

UCLASS()
class APatrolController : public APlayerController
{
    GENERATED_BODY()
public:
    int32 CrewSlot=INDEX_NONE;
    bool Receiving=false;
    double LastMotion=-10., LastAction=-10.;
    FPatrolRuntime* LocalState() const;
    FPatrolRuntime* AuthorityState() const;

    UFUNCTION(Server, Reliable)
    void ServerReady();
    UFUNCTION(Server, Unreliable)
    void ServerMotion(uint16 Revision, float Throttle, float Steer, bool Brake, bool Repair, float Aim, float Elevation,
        float RoofYaw, float RoofPitch, bool MGFire, bool BowFire, bool CoaxFire, float BowYaw, float BowPitch);
    UFUNCTION(Server, Reliable)
    void ServerOrder(uint16 Revision, uint8 Command, FVector Point);
    UFUNCTION(Client, Unreliable)
    void ClientFrame(const TArray<uint8>& Packet);
    UFUNCTION(Client, Reliable)
    void ClientBaseline(const TArray<uint8>& Packet, const TArray<uint16>& Broken);
    UFUNCTION(Client, Reliable)
    void ClientEvent(uint16 Round, uint8 Kind, FVector At, int32 Id, float Angle, int32 Amount);
    UFUNCTION(Client, Reliable)
    void ClientBrief(const FString& Text);
};

UCLASS()
class APatrolMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    APatrolMode();
    void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& Error) override;
    void PostLogin(APlayerController* NewPlayer) override;
    void Logout(AController* Exiting) override;
    FPatrolRuntime* Host() const;
    TWeakObjectPtr<APatrolController> Slots[3];
    Patrol::Crew Team;
};
