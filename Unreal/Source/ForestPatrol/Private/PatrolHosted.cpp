#include "PatrolRuntime.h"
#include "PatrolMode.h"
#include "Simulation/Channel.h"
#include "IWebSocket.h"
#include "WebSocketsModule.h"

using namespace Patrol;

void FPatrolRuntime::HangUp()
{
    if (Remote)
    {
        Remote->OnConnected().Clear();
        Remote->OnConnectionError().Clear();
        Remote->OnClosed().Clear();
        Remote->OnRawMessage().Clear();
        if (Remote->IsConnected())
        {
            const uint8 Bye=Channel::Leave;
            Remote->Send(&Bye,1,true);
        }
        Remote->Close();
        Remote.Reset();
    }
    Partial.Reset();
    RemoteError.Reset();
}

void FPatrolRuntime::Dial(const FString& Code,bool CreateAmbush)
{
    if (Online || (!Code.IsEmpty() && Code.Len()!=Channel::CodeSize)) return;
    auto* Instance=Owner.GetGameInstance<UPatrolInstance>();
    Instance->Failure.Reset();
    Instance->Silent=Muted;
    Online=true;
    Host=HasFrame=false;
    Team={};
    Raid={};
    Ambushing=false;
    Slot=0;
    LastSend=-2.;
    Invite.Reset();
    Open(EPanel::Pending);
    // Only the unattended integration check can select an unencrypted
    // loopback socket. An invite can never change the public destination.
    const FString Url=LocalPort ? FString::Printf(TEXT("ws://127.0.0.1:%d/patrol"),LocalPort)
        : TEXT("wss://tanks.sterkowitz.com/patrol");
    TMap<FString,FString> Headers;
    Headers.Add(TEXT("X-Forest-Patrol"),TEXT("windows"));
    Remote=FWebSocketsModule::Get().CreateWebSocket(Url,FString(),Headers);
    const TWeakPtr<FPatrolRuntime> Weak=Owner.PatrolState;
    Remote->OnConnected().AddLambda([Weak,Code,CreateAmbush]()
    {
        if (auto Game=Weak.Pin(); Game && Game->Remote)
        {
            uint8 Bytes[7+Channel::CodeSize]{};
            Channel::Output Out{Bytes};
            Out.Byte(Channel::Hello);
            Out.Byte(Snapshot::Version);
            Out.Long(Game->Land.LayoutId());
            Out.Byte(Channel::AmbushCapability+int(CreateAmbush));
            for (const TCHAR C:Code) Out.Byte(int(C));
            Game->Remote->Send(Bytes,Out.size,true);
        }
    });
    Remote->OnConnectionError().AddLambda([Weak](const FString&)
    {
        if (auto Game=Weak.Pin(); Game && Game->RemoteError.IsEmpty())
            Game->RemoteError=TEXT("Cannot reach online co-op. Try again or play offline.");
    });
    Remote->OnClosed().AddLambda([Weak](int32, const FString&, bool)
    {
        if (auto Game=Weak.Pin(); Game && Game->RemoteError.IsEmpty())
            Game->RemoteError=Game->Ambushing && Game->Raid.active ? TEXT("Disconnected. You can rejoin in the next lobby.") :
                TEXT("Connection ended. Rejoin with the room code.");
    });
    Remote->OnRawMessage().AddLambda([Weak](const void* Data,SIZE_T Size,SIZE_T Left)
    {
        if (auto Game=Weak.Pin()) Game->RemoteMessage(Data,Size,Left);
    });
    Remote->Connect();
}

void FPatrolRuntime::RemoteSample()
{
    if (!Remote || !Remote->IsConnected()) return;
    uint8 Bytes[Channel::MotionSize]{};
    Channel::Output Out{Bytes};
    if (OnFoot()) Out.FootPacket(Team.revision,FootInput);
    else Out.Sample(Team.revision,Order);
    Remote->Send(Bytes,Out.size,true);
}

void FPatrolRuntime::RemoteAction(Action What, Vec Data)
{
    if (!Remote || !Remote->IsConnected()) return;
    uint8 Bytes[Channel::OrderSize]{};
    Channel::Output Out{Bytes};
    Out.ActionPacket(Team.revision,What,Data);
    Remote->Send(Bytes,Out.size,true);
}

void FPatrolRuntime::RemoteMessage(const void* Data, SIZE_T Length, SIZE_T Remaining)
{
    if (!Remote || !RemoteError.IsEmpty()) return;
    const auto Reject=[&]() { RemoteError=TEXT("Crew data mismatch. Please update and rejoin."); };
    if (!Length || Length>Channel::MaxFrame || Remaining>Channel::MaxFrame ||
        Length+Remaining+Partial.Num()>Channel::MaxFrame) { Reject(); return; }
    Partial.Append(static_cast<const uint8*>(Data),int32(Length));
    if (Remaining) return;
    TArray<uint8> Complete=MoveTemp(Partial);
    Channel::Input In{{Complete.GetData(),size_t(Complete.Num())}};
    const int Type=In.Byte();
    if (Type==Channel::Error)
    {
        switch (In.Byte())
        {
            case Channel::Mismatch: RemoteError=TEXT("A new version is required. Run the launcher."); break;
            case Channel::Missing: RemoteError=TEXT("Room not found. Check the code with your crew."); break;
            case Channel::Full: RemoteError=TEXT("Room full. All positions are taken."); break;
            case Channel::InProgress: RemoteError=TEXT("Ambush in progress. Join once the round ends."); break;
            case Channel::Capacity: RemoteError=TEXT("All crews are busy. Try again in a minute."); break;
            case Channel::Expired: RemoteError=TEXT("The room closed after ten minutes of inactivity."); break;
            default: RemoteError=TEXT("Online co-op unavailable. Try again shortly."); break;
        }
        return;
    }
    if (Type==Channel::Hello)
    {
        const bool Extended=Complete.Num()==Channel::CodeSize+3;
        if (In.Byte()!=Snapshot::Version || (!Extended && Complete.Num()!=Channel::CodeSize+2) || !Invite.IsEmpty())
        { Reject(); return; }
        for (int I=0;I<Channel::CodeSize;++I)
        {
            const int C=In.Byte();
            if (!((C>='A' && C<='Z') || (C>='2' && C<='9'))) { Reject(); return; }
            if (I==4) Invite.AppendChar('-');
            Invite.AppendChar(TCHAR(C));
        }
        if (Extended && In.Byte()!=Channel::AmbushCapability+1) { Reject(); return; }
        Ambushing=Extended;
        JoinText=Invite;
        Owner.GetGameInstance<UPatrolInstance>()->LastInvite=Invite;
        return;
    }
    if (Invite.IsEmpty()) { Reject(); return; }
    if (Type==Channel::State || Type==Channel::Baseline)
    {
        const int Count=In.Short();
        const int Extra=Complete.Num()-3-Count;
        if (Count<2 || Count>(Ambushing?Ambush::Frame::Limit:1000) || Extra<0 || Extra%2 || (Type==Channel::State && Extra) ||
            Complete[3]!=(Ambushing?Ambush::Frame::Version:Snapshot::Version)) { Reject(); return; }
        TArray<uint8> Packet(Complete.GetData()+3,Count);
        In.pos+=Count;
        TArray<uint16> Broken;
        for (int I=0;I<Extra;I+=2)
        {
            const uint16 Id=In.Short();
            if (Id>=Land.objects.size()) { Reject(); return; }
            Broken.Add(Id);
        }
        if (Ambushing)
        {
            if (!ReceiveAmbush(Packet,Type==Channel::Baseline ? &Broken : nullptr)) Reject();
        }
        else ReceiveState(Packet,Type==Channel::Baseline ? &Broken : nullptr);
        if (!HasFrame) Reject();
        return;
    }
    if (Type!=Channel::Effect || !HasFrame) { Reject(); return; }
    const uint16 Round=In.Short();
    Event Effect{};
    if (!In.Cue(Effect) || Effect.index< -1 || Effect.index>=int(Land.objects.size())) { Reject(); return; }
    if (Team.round!=Round) return;
    if (Effect.type==EventType::Crack)
    {
        if (Effect.index<0) { Reject(); return; }
        Land.objects[Effect.index].broken=true;
    }
    ProcessEvent(Effect);
}
