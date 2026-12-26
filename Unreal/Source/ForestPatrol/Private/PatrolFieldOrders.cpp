#include "PatrolOverlay.h"

namespace PatrolUI
{
using namespace Patrol;
void FOverlay::AmbushResult() const
{
    using OutcomeType=Ambush::Result;
    const auto& S=Sim.Raid;
    const bool Through=S.result==OutcomeType::Reached;
    const bool Win=Through!=Sim.OnFoot();
    const double X=W*.5,Y=H*.5;
    const TCHAR* Explanation=Through?TEXT("The Sherman crossed the checkpoint."):
        S.result==OutcomeType::Time?TEXT("The road held for three minutes."):
        S.result==OutcomeType::NoCrew?TEXT("The Sherman has no surviving crew."):TEXT("The Sherman was destroyed.");
    Rect(0,0,W,H,Color(.002f,.006f,.005f,.75f));
    Rect(X-317,Y-209,634,418,Panel);
    Rect(X-317,Y-209,634,4,Win?Gold:Red);
    Label(Through?TEXT("AMBUSH    /    US ARMOR"):TEXT("AMBUSH    /    GERMAN DEFENCE"),X,Y-163,12,Gold,true,true);
    Label(Win?TEXT("VICTORY"):TEXT("DEFEAT"),X,Y-103,37,Win?Ivory:Red,true);
    Label(Explanation,X,Y-47,17,Ivory,true);
    const int Elapsed=S.ticks/100;
    Label(FString::Printf(TEXT("%d:%02d ELAPSED      %d CREW ALIVE      %d DEFENDERS ALIVE"),
        Elapsed/60,Elapsed%60,S.Count(false,true),S.Count(true,true)),X,Y+8,12,Pale,true,true);
    Label(Sim.Drill?TEXT("F5   Repeat this position      F6   Try a new position"):
        Sim.Host?TEXT("Return to the lobby to change sides or play again."):
        TEXT("Stay here to rejoin the lobby with your host."),X,Y+68,14,Gold,true);
    Buttons();
}

void FOverlay::AmbushGuide() const
{
    using namespace Patrol::Layout;
    const double X=W*.5,Y=H*.5;
    Rect(0,0,W,H,Color(.003f,.006f,.005f,.63f));
    Rect(X-379,Y-318,758,620,Panel);
    Rect(X-379,Y-318,758,4,Gold);
    Label(Sim.OnFoot()?TEXT("DEFEND THE ROAD"):TEXT("SHERMAN CREW"),X,Y-266,27,Ivory,true);
    Label(Sim.Drill?TEXT("Practice paused. The Sherman drives but does not fire back."):
        TEXT("The clock keeps running. Leaving costs your life for this round."),X,Y-222,14,Gold,true);
    const TCHAR* FootKeys[]={TEXT("WASD  /  MOUSE"),TEXT("SHIFT  /  Q  E"),TEXT("C  /  Z"),TEXT("1  /  2  /  3"),
        TEXT("HOLD RMB"),TEXT("LMB  /  R"),TEXT("RMB + SHIFT"),TEXT("HOLD LMB  /  MINE"),TEXT("F  /  NEAR 88"),
        TEXT("N  /  TAB  /  M"),TEXT("H  /  ESC")};
    const TCHAR* FootText[]={TEXT("Move   /   look and aim"),TEXT("Sprint   /   lean left or right"),
        TEXT("Toggle crouch   /   toggle prone"),TEXT("Panzerschreck   /   rifle   /   shared mines"),
        TEXT("Aim down sights. Kneel or stand for rockets."),TEXT("Fire   /   reload"),
        TEXT("Steady your aim until you run out of breath"),TEXT("Crouch and keep still. Release to cancel."),
        TEXT("Man or leave the gun. Mouse aims and RMB zooms."),TEXT("Paper map   /   instruments   /   sound"),TEXT("Resume")};
    const TCHAR* TankKeys[]={TEXT("2  /  3  /  4"),TEXT("WASD  /  SPACE"),TEXT("HOLD T"),TEXT("WASD  /  SHIFT"),
        TEXT("LMB  /  B  /  G"),TEXT("O  /  RMB"),TEXT("F  /  X"),TEXT("E  /  HOLD LMB"),TEXT("J  /  MOUNTED"),
        TEXT("N  /  TAB  /  M"),TEXT("H  /  ESC")};
    const TCHAR* TankText[]={TEXT("Driver   /   gunner   /   commander"),
        TEXT("Drive   /   brake. Vision is fixed to the hull."),TEXT("Repair at rest, five seconds after the last hit"),
        TEXT("Traverse and elevate   /   fine aim. RMB zooms."),TEXT("Fire   /   change shell   /   aim at crew mark"),
        TEXT("Open or close hatch   /   binoculars when exposed"),TEXT("Mark a position   /   clear the mark"),
        TEXT("Mount or leave the .50 cal   /   fire"),TEXT("Mark   /   hold Shift for fine .50 aim"),
        TEXT("Paper map   /   instruments   /   sound"),TEXT("Resume")};
    for (int I=0;I<11;++I)
    {
        Label(Sim.OnFoot()?FootKeys[I]:TankKeys[I],X-330,Y-172+I*28.,12,Gold,false,true);
        Label(Sim.OnFoot()?FootText[I]:TankText[I],X-92,Y-172+I*28.,13,Ivory);
    }
    Label(Sim.Drill?TEXT("V   Park or resume the tank     F5   Retry     F6   Relocate"):
        Sim.OnFoot()?TEXT("Use cover. The three mines are shared by all defenders."):
        TEXT("Switch seats in 1.8 s. Clearing a fallen crew member takes 5.4 s."),X,Y+149,13,Pale,true);
    const TCHAR* Actions[]={TEXT("Resume"),Sim.Drill?TEXT("Retry"):Sim.Chart?TEXT("Close map"):TEXT("Field map"),
        Sim.Drill?TEXT("Main menu"):TEXT("Leave match")};
    for (int I=0;I<3;++I)
    {
        const bool Enabled=I!=1 || Sim.Drill || !Sim.Out();
        Rect(X+ButtonX(I)-HalfWidth,Y+ButtonY-HalfHeight,2*HalfWidth,2*HalfHeight,I==Sim.Menu?Gold:Dark);
        Label(Actions[I],X+ButtonX(I),Y+ButtonY,15,I==Sim.Menu?Dark:Enabled?Ivory:Pale,true);
    }
    Label(TEXT("ARROWS    SELECT        ENTER OR CLICK    CONFIRM"),X,Y+264,10,Pale,true,true);
}

void FOverlay::AmbushChart() const
{
    // Only surveyed terrain, the player's own side and its emplacements.
    // No live tank position for infantry, enemy icons or free camera.
    using namespace Ambush;
    const auto& R=Sim.Raid;
    const double X=W*.5,Y=H*.5;
    const Color Paper(.596f,.529f,.354f,.985f), Lines(.19f,.226f,.117f,.52f), Track(.127f,.089f,.034f);
    Rect(X-448,Y-312,896,624,Ink);
    Rect(X-431,Y-244,862,478,Paper);
    Label(TEXT("ARDENNES    /    CONVOY ROAD"),X-410,Y-277,16,Ivory);
    Label(TEXT("N   FOLD MAP"),X+265,Y-277,12,Gold,false,true);
    const auto project=[&](Vec p) { return FVector2D(X+(p.x-70.)*3.44,Y+(p.y-46.)*3.44); };
    for (int i=-5;i<6;++i)
        Line(X+i*78,Y-244,X+i*78,Y+233,Lines,1.);
    for (int i=-3;i<4;++i)
        Line(X-431,Y+i*70,X+431,Y+i*70,Lines,1.);
    for (const auto& Obj:Sim.Land.objects)
    {
        if (!Obj.Tree() && Obj.kind!=Kind::Cottage) continue;
        const FVector2D Dot=project(Obj.base);
        if (std::abs(Dot.X-X)>411. || std::abs(Dot.Y-Y)>220.) continue;
        if (Obj.Tree()) Rect(Dot.X-2,Dot.Y-2,5,5,Lines);
        else Rect(Dot.X-8,Dot.Y-7,16,14,Track);
    }
    for (int pass=0;pass<2;++pass)
        for (double s=StartRoad;s<=FinishRoad;s+=2.)
        {
            const auto A=project(Route(s)),B=project(Route(s+2.));
            Line(A.X,A.Y,B.X,B.Y,pass?Ivory:Track,pass?8.:12.);
        }
    for (double s=11.;s<FinishRoad;s+=47.)
    {
        const auto A=project(Route(s));
        for (double sign:{-1.,1.})
        {
            const Vec D=Direction(RouteHeading(s)+Pi+.67*sign);
            Line(A.X,A.Y,A.X+D.x*12.,A.Y+D.y*12.,Track,2.7);
        }
    }
    const auto Start=project(Route(StartRoad)),Goal=project(Route(FinishRoad));
    Ring(Start.X,Start.Y,10.,Track,2.);
    Ring(Goal.X,Goal.Y,FinishRadius*3.44,Track,3.);
    Label(TEXT("START"),Start.X,Start.Y-31.,12,Track,true,true);
    Label(TEXT("CHECKPOINT"),Goal.X+4.,Goal.Y+43.,13,Track,true,true);
    if (Sim.OnFoot())
    {
        for (int i=0;i<GunCount;++i)
        {
            const auto& Gun=Sim.War.units[FirstGun+i];
            if (!Gun.Up()) continue;
            const auto A=project(Gun.p);
            Rect(A.X-6,A.Y-6,12,12,Dark);
            Label(TEXT("88"),A.X,A.Y-17,12,Track,true,true);
        }
        for (const auto& Item:R.mines) if (Item.active)
        {
            const auto A=project(Item.p);
            Ring(A.X,A.Y,5.,Red,3.);
        }
    }
    const Vec Pos=Sim.OnFoot()?Sim.War.units[Sim.Player().Man()].p:Sim.Tank.hull.position;
    const auto Self=project(Pos);
    const double U=Clamp(Self.X,X-413,X+413), V=Clamp(Self.Y,Y-222,Y+222);
    const Vec Look=Direction(Sim.Lens.Rotation.Yaw*Deg);
    Ring(U,V,9.,Dark,5.);
    Ring(U,V,8.,Cyan,3.);
    Line(U,V,U+Look.x*25.,V+Look.y*25.,Dark,5.);
    Line(U,V,U+Look.x*25.,V+Look.y*25.,Cyan,3.);
    Label(TEXT("YOU"),U,V-20,11,Dark,true,true);
    Label(Sim.OnFoot()?TEXT("88   Field gun     /     Red rings   Planted mines     /     Blue   Your position"):
        TEXT("Follow the arrows past the logging cut. The checkpoint is on the return road."),X,Y+268,14,Ivory,true);
}
}
