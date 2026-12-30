#include "PatrolMode.h"
#include "PatrolRuntime.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "GameFramework/GameSession.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

using namespace Patrol;

void UPatrolInstance::Init()
{
    Super::Init();
    if (GEngine)
    {
        GEngine->OnNetworkFailure().AddUObject(this,&UPatrolInstance::NetError);
        GEngine->OnTravelFailure().AddUObject(this,&UPatrolInstance::TravelError);
    }
}

void UPatrolInstance::Shutdown()
{
    if (GEngine)
    {
        GEngine->OnNetworkFailure().RemoveAll(this);
        GEngine->OnTravelFailure().RemoveAll(this);
    }
    Super::Shutdown();
}

void UPatrolInstance::NetError(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Reason)
{
    if (World && World->GetGameInstance() && World->GetGameInstance()!=this) return;
    if (World && World->GetNetMode()==NM_ListenServer && Type!=ENetworkFailure::NetDriverListenFailure) return;
    Dialing=false;
    FailureAt=FPlatformTime::Seconds();
    if (Reason.Contains(TEXT("CREW_CODE"))) Failure=TEXT("Invite declined. Check the code with the host.");
    else if (Reason.Contains(TEXT("CREW_FULL"))) Failure=TEXT("This Sherman already has three crew.");
    else if (Type==ENetworkFailure::NetDriverListenFailure) Failure=TEXT("Could not open the host port. Close any other host.");
    else if (Reason.Contains(TEXT("CREW_VERSION")) || Type==ENetworkFailure::OutdatedClient || Type==ENetworkFailure::OutdatedServer)
        Failure=TEXT("Both computers need the same game build.");
    else if (Failure.IsEmpty()) Failure=TEXT("Connection ended. Check the address and host.");
}

void UPatrolInstance::TravelError(UWorld* World, ETravelFailure::Type Type, const FString& Reason)
{
    if (World && World->GetGameInstance() && World->GetGameInstance()!=this) return;
    Dialing=false;
    FailureAt=FPlatformTime::Seconds();
    if (Failure.IsEmpty()) Failure=TEXT("Could not open the session. Check your invite.");
}

FPatrolRuntime* APatrolController::LocalState() const
{
    const auto* PawnNow=Cast<APatrolTank>(GetPawn());
    return PawnNow ? PawnNow->PatrolState.Get() : nullptr;
}

FPatrolRuntime* APatrolMode::Host() const
{
    return Slots[0].IsValid() ? Slots[0]->LocalState() : nullptr;
}

FPatrolRuntime* APatrolController::AuthorityState() const
{
    auto* Room=GetWorld()->GetAuthGameMode<APatrolMode>();
    return Room && CrewSlot>=0 && CrewSlot<3 && Room->Slots[CrewSlot].Get()==this ? Room->Host() : nullptr;
}

void APatrolMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& Error)
{
    Super::PreLogin(Options,Address,UniqueId,Error);
    if (!Error.IsEmpty()) return;
    const auto* Instance=GetGameInstance<UPatrolInstance>();
    const FString Code=UGameplayStatics::ParseOption(Options,TEXT("Crew"));
    if (UGameplayStatics::ParseOption(Options,TEXT("PatrolVersion"))!=FString::FromInt(Snapshot::LanVersion))
        Error=TEXT("CREW_VERSION");
    else if (!Instance || Instance->Code.IsEmpty() || !Instance->Code.Equals(Code,ESearchCase::IgnoreCase)
        || UGameplayStatics::HasOption(Options,TEXT("SpectatorOnly")))
        Error=TEXT("CREW_CODE");
    else if (Team.Count()>=3) Error=TEXT("CREW_FULL");
}

void APatrolMode::PostLogin(APlayerController* NewPlayer)
{
    auto* PC=CastChecked<APatrolController>(NewPlayer);
    PC->CrewSlot=PC->IsLocalController() ? 0 : Team.Join();
    if (PC->CrewSlot>=0) Slots[PC->CrewSlot]=PC;
    Super::PostLogin(NewPlayer);
    if (PC->CrewSlot<0)
    {
        GameSession->KickPlayer(PC,FText::FromString(TEXT("CREW_FULL")));
        return;
    }
    if (PC->CrewSlot>0)
    {
        if (auto* Game=Host()) Game->ApplyTeam(Team);
    }
}

void APatrolMode::Logout(AController* Exiting)
{
    if (auto* PC=Cast<APatrolController>(Exiting); PC && PC->CrewSlot>=0 && PC->CrewSlot<3)
    {
        const int32 Id=PC->CrewSlot;
        PC->CrewSlot=INDEX_NONE;
        Slots[Id].Reset();
        Team.Leave(Id);
        if (auto* Game=Host())
        {
            Game->ApplyTeam(Team);
            Game->Notice(TEXT("Crew member left   /   Controls reassigned"));
            Game->SendState(true);
        }
    }
    Super::Logout(Exiting);
}

void APatrolController::ServerReady_Implementation()
{
    if (Receiving) return;
    if (auto* Game=AuthorityState())
    {
        Receiving=true;
        Game->SendState(true);
    }
}

void APatrolController::ServerMotion_Implementation(uint16 Revision, float Throttle, float Steer, bool Brake,
                                                   bool Repair, float Aim, float Elevation, float RoofYaw, float RoofPitch, bool MGFire,
                                                   bool BowFire, bool CoaxFire, float BowYaw, float BowPitch)
{
    auto* Game=AuthorityState();
    if (!Game || !Receiving || Game->NetTime-LastMotion<.004) return;
    LastMotion=Game->NetTime;
    Orders Input;
    Input.driver={Throttle,Steer,Brake,{BowYaw,BowPitch}};
    Input.repair=Repair;
    Input.gunner={Aim,Elevation};
    Input.spotter={RoofYaw,RoofPitch,MGFire};
    Input.bow=BowFire;
    Input.coax=CoaxFire;
    Game->Inputs.Sample(Game->Team,CrewSlot,Revision,Input,Game->NetTime);
}

void APatrolController::ServerOrder_Implementation(uint16 Revision, uint8 Command, FVector Point)
{
    auto* Game=AuthorityState();
    // Lowering the hatch after a quick mark must still work when both
    // reliable orders arrive on the same server tick. Closing is idempotent.
    const bool Closing=Command==uint8(Action::Hatch) && Point.X<0.;
    if (!Game || !Receiving || (!Closing && Game->NetTime-LastAction<.025) || Point.ContainsNaN() ||
        (Command>uint8(Action::Mount) && Command!=uint8(Action::Dismount)) || Point.GetAbsMax()>1024.) return;
    if (!Closing) LastAction=Game->NetTime;
    Game->HostAction(CrewSlot,Revision,Action(Command),{Point.X,Point.Y,Point.Z});
}

void APatrolController::ClientFrame_Implementation(const TArray<uint8>& Packet)
{
    if (auto* Game=LocalState()) Game->ReceiveState(Packet,nullptr);
}

void APatrolController::ClientBaseline_Implementation(const TArray<uint8>& Packet, const TArray<uint16>& Broken)
{
    if (auto* Game=LocalState()) Game->ReceiveState(Packet,&Broken);
}

void APatrolController::ClientEvent_Implementation(uint16 Round, uint8 Kind, FVector At, int32 Id, float Angle, int32 Amount)
{
    auto* Game=LocalState();
    if (!Game || Game->Team.round!=Round || Kind>uint8(EventType::Belt) ||
        Id < -1 || Id>int32(Game->Land.objects.size()) || At.ContainsNaN() || !FMath::IsFinite(Angle)) return;
    if (Kind==uint8(EventType::Crack))
    {
        if (Id<0 || Id>=int32(Game->Land.objects.size())) return;
        Game->Land.objects[Id].broken=true;
    }
    Game->ProcessEvent({EventType(Kind),{At.X,At.Y,At.Z},Id,Angle,Amount});
}

void APatrolController::ClientBrief_Implementation(const FString& Text)
{
    if (auto* Game=LocalState()) Game->Notice(Text);
}
