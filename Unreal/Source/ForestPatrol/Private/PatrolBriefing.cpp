#include "PatrolOverlay.h"
#include "GeneralProjectSettings.h"

namespace PatrolUI
{
void FOverlay::Buttons() const
{
    const auto Items=Sim.Buttons();
    for (int I=0; I<Items.Num(); ++I)
    {
        const auto& B=Items[I];
        const bool Lobby=Sim.Page==EPanel::Lobby;
        const bool Highlight=I==Sim.Menu && B.Enabled;
        const Color Text=Highlight?Color(.017f,.026f,.017f):Ivory;
        const Color Sub=Highlight?Color(.045f,.077f,.04f):Pale;
        const double V=B.Y+B.H*.5;
        const double U=B.X+21;
        Rect(B.X,B.Y,B.W,B.H,Highlight ? Gold : B.Enabled ? Dark : Ink);
        if (!Highlight) Rect(B.X,B.Y+B.H-1.,B.W,1.,Color(.27f,.33f,.23f,.47f));
        if (Lobby && Sim.Ambushing && I>=1 && I<=6)
        {
            const bool Yours=Sim.Player().role==I-1;
            Label(FString::FromInt(I),U-5,V,12,Highlight?Text:Gold,false,true);
            Label(B.Label,U+16,V,15,B.Enabled?Text:Pale);
            Label(B.Detail,B.X+B.W-41,V,12,Highlight?Text:Yours?Ready:Ivory,true,true);
            if (Yours) Rect(B.X,B.Y,4,B.H,Ready);
        }
        else if (Sim.Page==EPanel::AmbushRole && I<6)
        {
            constexpr int Number[]={1,5,6,2,3,4};
            Rect(U-5,V-15,28.,30.,Highlight?Dark:Ink);
            Label(FString::FromInt(Number[I]),U+9,V,14,Gold,true,true);
            Label(B.Label,U+38,V-10,16,Text);
            Label(B.Detail,U+38,V+12,12,Sub);
        }
        else if (Lobby && (I==1||I==2))
        {
            Label(B.Detail,U,V-14,10,Highlight?Text:Gold,false,true);
            Label(B.Label,U,V+10,17,Text);
        }
        else if (Lobby && I>=3 && I<=5)
        {
            const bool Yours=Sim.Team.seats[Sim.Slot]==I-3;
            Label(FString::FromInt(I-2),U,V,12,Highlight?Text:Gold,false,true);
            Label(B.Label,U+32,V,16,Text);
            Label(B.Detail,B.X+B.W-98,V,12,Highlight?Text:Yours?Ready:Ivory,true,true);
            if (Yours) Rect(B.X,B.Y,4,B.H,Ready);
        }
        else if (Lobby && I==(Sim.Ambushing?7:6))
        {
            Label(B.Label,U,V,15,Text);
            if (Sim.Remote || Sim.Ambushing) Label(B.Detail,U+355,V,19,Highlight?Text:Gold,true,true);
            else Label(B.Detail,U+162,V,B.Detail.Len()>30?10:12,Highlight?Text:Gold,false,true);
        }
        else if (Sim.Page==EPanel::Game || Sim.Page==EPanel::Join || Lobby)
        {
            Label(B.Label,B.X+B.W*.5,V,16,B.Enabled ? Text : Pale,true);
        }
        else
        {
            const bool Two=!B.Detail.IsEmpty();
            Label(B.Label,U,V-(Two?10.:0.),Two ? 19 : 16,Text);
            if (Two) Label(B.Detail,U,V+14,12,Sub);
            if (Sim.Page==EPanel::Home && I<2)
            {
                Rect(B.X,B.Y,4,B.H,Highlight?Dark:Gold);
                Label(I==0?TEXT("3 MIN"):TEXT("CO-OP"),B.X+B.W-82,V-9,11,Highlight?Text:Gold,true,true);
            }
            if (Highlight)
            {
                Line(B.X+B.W-35,V-7,B.X+B.W-28,V,Text,2.);
                Line(B.X+B.W-28,V,B.X+B.W-35,V+7,Text,2.);
            }
        }
    }
}

void FOverlay::Front() const
{
    const double Y=H*.5;
    const bool Lobby=Sim.Page==EPanel::Lobby;
    const bool Title=Sim.Page==EPanel::Home;
    // A soft left-hand scrim leaves the actual Sherman in full light.
    const double Edge=Lobby?624.:556.;
    Rect(0,0,Edge,H,Color(.005f,.012f,.01f,.94f));
    for (int I=0; I<82; ++I)
    {
        const double K=1.-Patrol::Smooth(0.,82.,double(I));
        const double Start=FMath::RoundToDouble((Edge+I*3.)*Scale);
        const double End=FMath::RoundToDouble((Edge+(I+1)*3.)*Scale);
        Rect(Start/Scale,0,(End-Start)/Scale,H,Color(.005f,.012f,.01f,float(K*.94)));
    }
    const double U=80.;
    const double Top=Y-304.;
    // The unit insignia is a small side profile of the Sherman.
    Rect(U+2,Top-2,34,6,Gold);
    Rect(U+10,Top-9,16,7,Gold);
    Rect(U+21,Top-7,21,2,Gold);
    Rect(U+15,Top-12,8,3,Gold);
    Line(U+3,Top+5,U+7,Top+10,Gold,2.);
    Line(U+7,Top+10,U+31,Top+10,Gold,2.);
    Line(U+31,Top+10,U+35,Top+5,Gold,2.);
    for (int I=0;I<4;++I) Rect(U+8+I*6.,Top+5,4,3,Gold);
    const bool Raid=Lobby && Sim.Ambushing;
    Label(Raid?TEXT("PRIVATE MATCH    /    FIRST PERSON"):Lobby?TEXT("CREW ROSTER     /     CO-OP"):
        Sim.AdminBuild?TEXT("ADMIN BUILD    /    LOCAL TESTING"):TEXT("BELGIUM     /     DECEMBER 1944"),U+60,Top,12,Gold,false,true);
    const TCHAR* PageTitle=Title?TEXT("ARDENNES"):Raid?TEXT("AMBUSH"):Lobby?TEXT("CREW LOBBY"):
        Sim.Page==EPanel::AmbushMenu?TEXT("AMBUSH"):Sim.Page==EPanel::PatrolMenu?TEXT("FOREST PATROL"):
        Sim.Page==EPanel::Training?TEXT("TRAINING"):Sim.Page==EPanel::AmbushRole?TEXT("CHOOSE YOUR ROLE"):
        Sim.Page==EPanel::Pending?TEXT("CONNECTING"):TEXT("JOIN CREW");
    Label(PageTitle,U-3,Y-(Title?225.:244.),Title?57:39,Ivory);
    if (Title)
    {
        static const FString Version=TEXT("v")+GetDefault<UGeneralProjectSettings>()->ProjectVersion;
        Label(TEXT("F O R E S T   P A T R O L"),U+1,Y-160,20,Gold);
        Label(Version,U+394,Y-160,15,Pale,true,true);
        Line(U,Y-114,U+438,Y-114,Color(.32f,.363f,.242f,.83f),1.);
    }
    else if (Sim.Page==EPanel::AmbushMenu)
    {
        Label(TEXT("Reach the flags in three minutes or stop the Sherman."),U,Y-176,14,Ivory);
        Label(TEXT("First person   /   One life per soldier"),U,Y-148,13,Pale);
    }
    else if (Sim.Page==EPanel::PatrolMenu)
    {
        Label(TEXT("Clear seven enemy positions in the Ardennes."),U,Y-176,14,Ivory);
        Label(TEXT("Station views and overhead   /   Up to three crew"),U,Y-148,13,Pale);
    }
    else if (Sim.AdminBuild && Sim.Page==EPanel::Training)
    {
        Label(TEXT("Local scenarios for testing equipment and controls."),U,Y-176,14,Ivory);
        Label(TEXT("F7 changes roles during Ambush and repair drills."),U,Y-148,13,Pale);
    }
    else if (Sim.Page==EPanel::AmbushRole)
    {
        Label(TEXT("Ambush   /   Three minutes. One life each."),U,Y-176,14,Ivory);
        Label(TEXT("Two computer teammates take the other positions."),U,Y-148,13,Pale);
    }
    else if (Sim.Page==EPanel::Join)
    {
        Label(TEXT("Enter the eight characters from either online lobby."),U,Y-177,14,Ivory);
        Label(TEXT("ROOM CODE   /   LAN INVITE"),U,Y-109,11,Gold,false,true);
        Rect(U,Y-84,450,62,Ink);
        Rect(U,Y-23,450,2,Gold);
        const bool Empty=Sim.JoinText.IsEmpty();
        const FString Field=Empty ? FString(TEXT("ABCD-2345")) : Sim.JoinText.Right(36);
        Label(Field+(!Empty && std::fmod(Sim.PageTime,1.)<.57 ? TEXT("|") : TEXT("")),U+15,Y-54,13,Empty ? Pale : Ivory,false,true);
        Label(TEXT("Ctrl + V   Paste      Space   #      Del   Clear"),U,Y+10,11,Pale,false,true);
        Label(TEXT("LAN players can paste the full address and invite."),U,Y+221,12,Pale);
    }
    else if (Sim.Page==EPanel::Pending)
    {
        Label(Sim.Online ? TEXT("Synchronising the crew...") : TEXT("Opening a connection..."),U,Y-107,16,Ivory);
        Rect(U,Y-42,438,4,Dark);
        Rect(U+345.*(.5+.5*std::sin(Sim.PageTime*3.14)),Y-42,93,4,Gold);
    }
    else if (Raid)
    {
        Label(TEXT("Three minutes. One life each. No reinforcements."),U,Y-190,15,Ivory);
        Label(TEXT("30 s on the map. 15 s for defenders to move. Then the race starts."),U,Y-158,12,Pale);
        Label(FString::Printf(TEXT("US   /   SHERMAN    %d/3"),Sim.Raid.Count(false)),U,Y-99,12,Gold,false,true);
        Label(FString::Printf(TEXT("DE   /   DEFENCE    %d/3"),Sim.Raid.Count(true)),U+261,Y-99,12,Gold,false,true);
        Label(!Sim.Raid.Ready()?TEXT("At least one player on each side is needed to start."):
            Sim.Player().Defender()?TEXT("One of each role. Any defender can man a Pak 38."):
            TEXT("Every survivor must cross, aboard the Sherman or on foot."),U,Y+196,13,Sim.Raid.Ready()?Ivory:Gold);
    }
    else if (Lobby)
    {
        Label(TEXT("STATIONS"),U,Y-95,10,Gold,false,true);
        Label(FString::Printf(TEXT("%d / 3   CREW"),Sim.Team.Count()),U+398,Y-95,10,Ivory,false,true);
        bool Swap=false;
        for (int I=0;I<3;++I) Swap|=Sim.Team.requests[I]==Sim.Slot;
        if (Swap) Label(TEXT("Seat swap requested. Y accepts and N declines."),U,Y+192,13,Gold);
        else Label(Sim.Remote ? TEXT("C copies the private code. Friends can enter it in Join crew.") :
            Sim.Host?TEXT("Share this invite on your local network."):
            TEXT("Choose an open seat or select another player to request a swap."),U,Y+192,12,Pale);
    }
    Buttons();
    const double Footer=Y+336.;
    if (Sim.AlertTime>0.)
    {
        Rect(U-9,Footer-19,Lobby?538:486,39,Ink);
        Label(Sim.Alert,U,Footer,12,Gold);
    }
    else if (Raid)
        Label(TEXT("1-6   POSITION      C   COPY CODE      ESC   LEAVE"),U,Footer,11,Pale,false,true);
    else if (Sim.Page==EPanel::AmbushRole)
        Label(TEXT("1-6   PICK ROLE      ENTER   CONFIRM      ESC   BACK"),U,Footer,10,Pale,false,true);
    else if (Lobby)
        Label(Sim.Host ? (Sim.Invites.Num()>1 ? TEXT("1-3  SEAT    V  VIEW    A  ADDRESS    C  COPY") :
            TEXT("1-3  SEAT    V  VIEW    C  INVITE    N  DECLINE")) :
            Sim.Remote ? TEXT("1-3  SEAT    Y  ACCEPT    N  DECLINE    C  COPY") :
            TEXT("1-3  SEAT     Y  ACCEPT     N  DECLINE"),U,Footer,11,Pale,false,true);
    else if (Sim.Page!=EPanel::Pending && Sim.Page!=EPanel::Join)
        Label(TEXT("ARROWS   SELECT       ENTER   CONFIRM       M   AUDIO"),U,Footer,10,Pale,false,true);

    Rect(W-322,H-86,286,49,Ink);
    Rect(W-322,H-86,3,49,Gold);
    Label(TEXT("M4A3   SHERMAN"),W-302,H-62,15,Ivory);
    Label(TEXT("75 MM"),W-112,H-62,12,Gold,false,true);
}

void FOverlay::Result() const
{
    const bool Win=Sim.War.outcome==Patrol::Outcome::Won;
    const double X=W*.5,Y=H*.5;
    Rect(0,0,W,H,Color(.002f,.006f,.005f,.52f));
    Rect(X-317,Y-209,634,418,Panel);
    Rect(X-317,Y-209,634,4,Win?Gold:Red);
    Label(Sim.Mission==Patrol::Mission::Contact ? TEXT("FIRST CONTACT") : TEXT("FOREST PATROL"),X,Y-161,12,Gold,true,true);
    Label(Win?TEXT("MISSION COMPLETE"):TEXT("SHERMAN LOST"),X,Y-101,33,Ivory,true);
    const int32 Seconds=FMath::FloorToInt(Sim.War.elapsed);
    const FString Stats[]={FString::Printf(TEXT("%d / %d"),Sim.War.count-Sim.War.Remaining(),Sim.War.count),
        FString::Printf(TEXT("%d / %d"),Sim.Tank.gun.hits,Sim.Tank.gun.shots),
        FString::Printf(TEXT("%d:%02d"),Seconds/60,Seconds%60)};
    const TCHAR* Names[]={TEXT("DESTROYED"),TEXT("HITS / SHOTS"),TEXT("ELAPSED")};
    for (int I=0;I<3;++I)
    {
        Label(Stats[I],X+(I-1)*178,Y-18,20,Ivory,true,true);
        Label(Names[I],X+(I-1)*178,Y+18,11,Pale,true,true);
    }
    const TCHAR* Prompt=Sim.Online && !Sim.Host ? TEXT("Waiting for the host to restart or return to the lobby.") :
        Win ? TEXT("Choose an option below.") : TEXT("Try HE against gun crews and AP against armor.");
    Label(Prompt,X,Y+71,13,Gold,true);
    Buttons();
}

void FOverlay::Briefing() const
{
    using namespace Patrol::Layout;
    const double X=W*.5,Y=H*.5;
    Rect(0,0,W,H,Color(.003f,.006f,.005f,.58f));
    Rect(X-379,Y-318,758,620,Panel);
    Rect(X-379,Y-318,758,4,Gold);
    Label(Sim.Online?TEXT("CREW CONTROLS"):TEXT("MISSION PAUSED"),X,Y-263,27,Ivory,true);
    Label(Sim.Online?TEXT("The battle continues while this menu is open."):TEXT("Use AP for armor. HE reaches infantry behind soft cover."),
        X,Y-218,13,Gold,true);
    const TCHAR* Keys[]={TEXT("WASD   /   SPACE"),TEXT("SHIFT   /   C"),TEXT("1   2   3   4"),TEXT("WASD   /   ARROWS"),
        TEXT("RMB   /   Z"),TEXT("LMB   /   F"),TEXT("B   /   G"),TEXT("J   /   X"),TEXT("O   /   RMB"),TEXT("HOLD  T"),TEXT("N   /   TAB   /   M"),TEXT("CTRL  /  MIDDLE")};
    const TCHAR* Lines[]={TEXT("Drive and steer   /   brake"),TEXT("Slow or fine control   /   centre"),
        Sim.Online && Sim.Team.Count()>1 ? TEXT("V cycles your available stations in station view") : TEXT("Overhead   /   driver   /   gunner   /   commander"),
        TEXT("Aim in gunner view   /   aim overhead"),TEXT("Driver or gunner .30   /   gunner zoom"),TEXT("Fire, or mark through binoculars"),
        TEXT("Switch AP and HE   /   aim at mark"),TEXT("Mark the sighted point   /   clear mark"),
        TEXT("Hatch   /   binoculars      E   Mount or leave .50"),
        TEXT("Track out? Y to exit, T to refit, 2 to return"),TEXT("Field map   /   instruments   /   sound"),
        TEXT("Overhead   /   bow .30 and coaxial .30")};
    for (int I=0;I<UE_ARRAY_COUNT(Keys);++I)
    {
        Label(Keys[I],X-320,Y-172+I*28.,12,Gold,false,true);
        Label(Lines[I],X-73,Y-172+I*28.,13,Ivory);
    }
    const TCHAR* Actions[]={TEXT("Resume"),Sim.Host?TEXT("Crew lobby"):Sim.Online?TEXT("Field map"):TEXT("Restart"),
        Sim.LocalAuthority()?TEXT("End session"):Sim.Online?TEXT("Leave crew"):TEXT("Main menu")};
    for (int I=0;I<3;++I)
    {
        Rect(X+ButtonX(I)-HalfWidth,Y+ButtonY-HalfHeight,2*HalfWidth,2*HalfHeight,I==Sim.Menu?Gold:Dark);
        Label(Actions[I],X+ButtonX(I),Y+ButtonY,15,I==Sim.Menu?Dark:Ivory,true);
    }
    Label(TEXT("ARROWS    SELECT        ENTER OR CLICK    CONFIRM"),X,Y+264,10,Pale,true,true);
}
}
