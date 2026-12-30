#include "PatrolRuntime.h"
#include "PatrolMode.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "IPAddress.h"
#include "SocketSubsystem.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

using namespace Patrol;

void FPatrolRuntime::Open(EPanel NewPage)
{
    Page=NewPage;
    PageTime=0.;
    Paused=Chart=false;
    Menu=0;
    MenuPointer={-1.,-1.};
    ModeSet=false;
    Order.driver={};
    Order.repair=Order.gunner.fire=Order.spotter.fire=Order.bow=Order.coax=false;
    Sound.Mute(Muted);
    AlertTime=0.;
    if (Page==EPanel::Lobby) Menu=Host ? 0 : 3;
}

void FPatrolRuntime::Play(Patrol::Mission Choice)
{
    if (Choice!=Mission::Patrol && Choice!=Mission::Ambush && !AdminBuild && !Checking && !CombatChecking) return;
    Mission=Choice;
    Open(EPanel::Game);
    Reset();
}

void FPatrolRuntime::GoHome(APlayerController& PC)
{
    auto* GI=Owner.GetGameInstance<UPatrolInstance>();
    GI->Failure.Reset();
    GI->Code.Reset();
    GI->Dialing=false;
    GI->Silent=Muted;
    if (Remote || Drill)
    {
        if (Remote) HangUp();
        Bots.Reset();
        Drill.Reset();
        Ambushing=false;
        Raid={};
        FootInput={};
        Online=Host=HasFrame=false;
        Team={};
        Slot=0;
        Invite.Reset();
        Invites.Reset();
    }
    if (Online)
    {
        Open(EPanel::Pending);
        UGameplayStatics::OpenLevel(&PC,FName(TEXT("/Engine/Maps/Entry")),true);
    }
    else
    {
        if (GEngine) GEngine->CancelPending(PC.GetWorld());
        Open(EPanel::Home);
        Mission=Mission::Range;
        Reset();
    }
}

void FPatrolRuntime::HostRoom(APlayerController& PC)
{
    auto* GI=Owner.GetGameInstance<UPatrolInstance>();
    GI->Code=FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(10).ToUpper();
    GI->Silent=Muted;
    GI->Failure.Reset();
    GI->Dialing=true;
    Open(EPanel::Pending);
    UGameplayStatics::OpenLevel(&PC,FName(TEXT("/Engine/Maps/Entry")),true,TEXT("listen"));
}

// The player can only supply an address, optional UDP port and room code.
// Never treat pasted input as map names, travel options or console commands.
static bool ParseInvite(FString S, FString& Endpoint, FString& Code)
{
    S.TrimStartAndEndInline();
    S.ReplaceInline(TEXT(" "),TEXT("#"));
    FString Dest;
    if (S.Len()>96 || !S.Split(TEXT("#"),&Dest,&Code) || Code.Len()!=10 || Dest.IsEmpty()) return false;
    Code.ToUpperInline();
    for (TCHAR C : Code) if (!FChar::IsHexDigit(C)) return false;
    FString Address=Dest, Port=TEXT("7777");
    if (Dest.Contains(TEXT(":")) && !Dest.Split(TEXT(":"),&Address,&Port)) return false;
    if (Port.IsEmpty() || Port.Len()>5 || Address.IsEmpty() || Address.Len()>72) return false;
    for (TCHAR C : Port) if (!FChar::IsDigit(C)) return false;
    const int32 Number=FCString::Atoi(*Port);
    if (Number<1 || Number>65535 || Address.StartsWith(TEXT(".")) || Address.EndsWith(TEXT(".")) ||
        Address.Contains(TEXT(".."))) return false;
    for (TCHAR C : Address)
        if (!(FChar::IsAlnum(C) || C=='.' || C=='-') || C>127) return false;
    Endpoint=Address+TEXT(":")+FString::FromInt(Number);
    return true;
}

void FPatrolRuntime::JoinRoom(APlayerController& PC)
{
    FString Endpoint, Code;
    FString Short=JoinText.TrimStartAndEnd().ToUpper();
    if (Short.Len()==9 && (Short[4]=='-' || Short[4]=='#' || Short[4]==' ')) Short.RemoveAt(4);
    if (Short.Len()==8)
    {
        for (TCHAR C:Short) if (C>127 || !FChar::IsAlnum(C))
        {
            Report(TEXT("Check the eight letters and digits in your code."));
            return;
        }
        Dial(Short);
        return;
    }
    if (!ParseInvite(JoinText,Endpoint,Code))
    {
        Report(TEXT("Enter the 8-character code or paste a LAN invite."));
        return;
    }
    auto* GI=Owner.GetGameInstance<UPatrolInstance>();
    GI->Failure.Reset();
    GI->Silent=Muted;
    GI->LastInvite=JoinText;
    GI->Dialing=true;
    GI->Code.Reset();
    Open(EPanel::Pending);
    PC.ClientTravel(Endpoint+TEXT("?Crew=")+Code+TEXT("?PatrolVersion=")+FString::FromInt(Snapshot::LanVersion),TRAVEL_Absolute);
}

void FPatrolRuntime::Report(const FString& Text)
{
    Alert=Text;
    AlertTime=6.;
}

void FPatrolRuntime::ChooseCamera()
{
    if (Ambushing)
    {
        const auto& Person=Player();
        if (Out()) return;
        FromCupola=MovingSeat() && Person.next==Ambush::ExitSeat && Person.station==2 && SeatOffset>.69;
        if (FromCupola)
        {
            const auto& H=Tank.hull;
            const auto Hull=Patrol::View::Transform({H.position,H.yaw,H.pitch.value,H.roll.value});
            ExitLook=FTransform(Lens.Rotation,Lens.Location).GetRelativeTransform(Hull);
        }
        if (MovingSeat()) View(EPatrolView::Interior);
        else if (OnFoot()) View(EPatrolView::Foot);
        else View(EPatrolView(Person.station+1));
        return;
    }
    if (DeathView()) return;
    if (!Online || Team.view==TeamView::Overhead || Team.Count()==1)
    {
        View(EPatrolView::Overhead);
        return;
    }
    const int Role=Slot>=0 && Slot<3 ? Team.seats[Slot] : 0;
    View(Role==2 ? EPatrolView::Commander : Role==1 ? EPatrolView::Gunner : EPatrolView::Driver);
}

void FPatrolRuntime::ApplyTeam(const Crew& Roster)
{
    const bool RoundChanged=Team.round!=Roster.round || Mission!=Roster.mission ||
        Roster.underway!=(Page==EPanel::Game) || (Page!=EPanel::Lobby && Page!=EPanel::Game);
    const bool Changed=Team.revision!=Roster.revision;
    if (LocalAuthority() && !RoundChanged && Team.Owner(Seat::Commander)!=Roster.Owner(Seat::Commander))
        War.TakeCover(Tank);
    Team=Roster;
    if (RoundChanged)
    {
        Open(Team.underway ? EPanel::Game : EPanel::Lobby);
        Mission=Team.mission;
        Reset();
        if (Team.underway) ChooseCamera();
        else Menu=Host ? 0 : 3;
    }
    else if (Changed && Team.underway)
    {
        ChooseCamera();
        Notice(TEXT("Crew updated   /   H for controls"));
    }
    if (Changed || RoundChanged) Inputs.Reset(Tank);
}

void FPatrolRuntime::Submit(Action What, Vec Data)
{
    if (Drill)
    {
        auto& Local=Drill->match;
        Local.Move(Slot,Raid.revision,FootInput);
        Local.Command(Slot,Raid.revision,What,Data);
        PracticeEvents();
    }
    else if (Remote) { if (HasFrame) RemoteAction(What,Data); }
    else if (!Online || Host) HostAction(Slot,Team.revision,What,Data);
    else if (HasFrame)
        CastChecked<APatrolController>(Owner.GetController())->ServerOrder(Team.revision,uint8(What),FVector(Data.x,Data.y,Data.z));
}

void FPatrolRuntime::HostAction(int32 Who, uint16 Revision, Action What, Vec Data)
{
    if (Who<0 || Who>=3 || Revision!=Team.revision || Team.seats[Who]<0) return;
    if (What==Action::Dismount && (!Online || (Team.underway && Team.Can(Who,Seat::Driver))))
    {
        War.Service(Land,Tank);
        return;
    }
    if (Online)
    {
        auto* Room=Owner.GetWorld()->GetAuthGameMode<APatrolMode>();
        if (!Room) return;
        if (Room->Team.LobbyAction(Who,What,int(Data.x)))
        {
            ApplyTeam(Room->Team);
            SendState(true);
            return;
        }
        if (!Team.underway || War.Finished()) return;
        if (Inputs.Trigger(Team,Who,Revision,What,Tank)) return;
        if (!Team.Can(Who,Seat::Commander)) return;
    }
    const auto Before=Tank.events.size();
    CommanderOrder(War,Land,Tank,What,Data);
    for (auto I=Before; I<Tank.events.size(); ++I)
    {
        ProcessEvent(Tank.events[I]);
        ShareEvent(Tank.events[I]);
    }
}

void FPatrolRuntime::SendState(bool Baseline)
{
    if (!LocalAuthority()) return;
    auto* Room=Owner.GetWorld()->GetAuthGameMode<APatrolMode>();
    if (!Room) return;
    LastState=NetTime;
    const Snapshot State{Team,++Serial,Tank.hull,Tank.gun,War};
    TArray<uint16> Broken;
    if (Baseline)
        for (int32 I=0; I<int32(Land.objects.size()); ++I)
            if (Land.objects[I].broken && Land.objects[I].kind!=Kind::Target) Broken.Add(uint16(I));
    for (int32 I=1; I<3; ++I)
    {
        auto* To=Room->Slots[I].Get();
        if (!To || !To->Receiving) continue;
        const auto Bytes=State.Encode(I);
        if (Bytes.empty()) continue;
        TArray<uint8> Packet(Bytes.data(),int32(Bytes.size()));
        if (Baseline) To->ClientBaseline(Packet,Broken);
        else To->ClientFrame(Packet);
    }
}

void FPatrolRuntime::ReceiveState(const TArray<uint8>& Packet, const TArray<uint16>* Broken)
{
    if (!Online || LocalAuthority() || Packet.Num()>1000 || (!Broken && !HasFrame)) return;
    Snapshot Next;
    int Who=0;
    // Legacy LAN hosts could send First Contact. Only valid patrol rosters
    // can enter the co-op lobby. Discard incomplete motion updates quietly.
    const bool Decoded=Next.Decode({Packet.GetData(),size_t(Packet.Num())},Who);
    if (Broken && !Decoded)
    {
        GoHome(*CastChecked<APatrolController>(Owner.GetController()));
        auto* GI=Owner.GetGameInstance<UPatrolInstance>();
        GI->Failure=TEXT("Incompatible crew. Update both games and host Forest Patrol.");
        GI->FailureAt=FPlatformTime::Seconds();
        return;
    }
    if (!Decoded || (Who<1 && !Remote)) return;
    // Unreliable states may overtake the reliable roster. A fresh baseline
    // always establishes the new round before motion or FX can be applied.
    if (!Broken && (Next.team.round!=Team.round || Next.team.revision!=Team.revision)) return;
    if (HasFrame && int32(Next.serial-Latest.serial)<=0) return;
    const bool Beginning=!HasFrame || Next.team.round!=Team.round;
    const bool RoleChanged=Beginning || Next.team.revision!=Team.revision;
    const bool Promoted=Remote && HasFrame && !Host && Who==0;
    if (Remote) Host=Who==0;
    Slot=Who;
    Latest=Next;
    LastReceive=NetTime;
    HasFrame=true;
    ApplyTeam(Next.team);
    if (Broken)
    {
        bool Extra=false;
        for (uint16 I : *Broken)
            if (I<Land.objects.size() && !Land.objects[I].broken) { Land.objects[I].broken=true; Extra=true; }
        if (Extra) Scenery.Reset(Land);
    }
    if (RoleChanged)
    {
        Latest.Present(Tank,War,0.,true);
        Order.gunner={Tank.gun.bearing,Tank.gun.elevation};
        if (Team.underway) ChooseCamera();
    }
    if (Promoted)
    {
        if (Page==EPanel::Lobby) { Menu=0; Report(TEXT("The host left. You now lead this crew.")); }
        else Notice(TEXT("You now lead the crew"),3.f);
    }
}

void FPatrolRuntime::ShareEvent(const Event& E)
{
    if (!LocalAuthority()) return;
    const auto* Room=Owner.GetWorld()->GetAuthGameMode<APatrolMode>();
    if (!Room) return;
    for (int32 I=1; I<3; ++I)
        if (auto* To=Room->Slots[I].Get(); To && To->Receiving)
            To->ClientEvent(Team.round,uint8(E.type),FVector(E.point.x,E.point.y,E.point.z),E.index,float(E.direction),E.amount);
}

void FPatrolRuntime::CrewFrame(double Dt)
{
    auto* PC=CastChecked<APatrolController>(Owner.GetController());
    if (LocalAuthority())
    {
        if (Page==EPanel::Game)
        {
            Inputs.Sample(Team,Slot,Team.revision,Order,NetTime);
            Advance(Dt);
        }
        if (NetTime-LastState>=(Team.underway ? .032 : .22)) SendState(false);
    }
    else if (!HasFrame)
    {
        if (!Remote && NetTime-LastSend>.75) { PC->ServerReady(); LastSend=NetTime; }
    }
    else if (Page==EPanel::Game)
    {
        if (NetTime-LastSend>=.026 && (!Ambushing || Raid.Mobile(Player())))
        {
            LastSend=NetTime;
            if (Remote) RemoteSample();
            else PC->ServerMotion(Team.revision,float(Order.driver.throttle),float(Order.driver.steer),
                Order.driver.brake,Order.repair,float(Order.gunner.bearing),float(Order.gunner.elevation),
                float(Order.spotter.bearing),float(Order.spotter.elevation),Order.spotter.fire,Order.bow,Order.coax,
                float(Order.driver.sight.yaw),float(Order.driver.sight.pitch));
        }
        Latest.Present(Tank,War,Dt,false);
        if (!Can(Seat::Gunner)) Order.gunner={Tank.gun.bearing,Tank.gun.elevation};
        Clock+=Dt;
    }
}
