#include "PatrolOverlay.h"

namespace PatrolUI
{
using namespace Patrol;
namespace RaidUI
{
const TCHAR* Roles[]={TEXT("DRIVER"),TEXT("GUNNER"),TEXT("COMMANDER")};
const TCHAR* Work[]={TEXT(""),TEXT("EQUIPPING"),TEXT("RELOADING"),TEXT("SETTING MINE"),TEXT("MANNING PAK 38"),TEXT("LEAVING PAK 38"),TEXT("PULLING UP"),TEXT("REFITTING TRACK")};
const TCHAR* Postures[]={TEXT("STANDING"),TEXT("CROUCHED"),TEXT("PRONE")};

void Timed(const FOverlay& UI,FString Title,double Fraction,double Seconds)
{
    const double X=UI.W*.5,Y=UI.H*.789;
    UI.Rect(X-172,Y-21,344,52,Ink);
    UI.Label(Title,X-150,Y,13,Ivory,false,true);
    UI.Label(FString::Printf(TEXT("%.1f s"),Seconds),X+112,Y,13,Gold,true,true);
    UI.Rect(X-150,Y+15,300,3,Dark);
    UI.Rect(X-150,Y+15,300*Clamp(Fraction),3,Gold);
}
void Rifleman(const FOverlay& UI)
{
    using namespace Patrol::Ambush;
    const auto& Game=UI.Sim;
    const auto& Man=Game.Soldier();
    const auto& R=Game.Raid;
    const auto& Actor=Game.War.units[Game.Player().Man()];
    const bool Gun=Man.gun>=0;
    const bool Rifle=Firearm(Man.kit);
    const bool Crew=!Game.Player().Defender();
    const bool Near=AtHull(Game.Tank,Actor.p);
    const bool Mine=Man.kit==Kit::Mine;
    const bool Aim=Game.AimBlend>.89;
    const bool Close=R.NearGun(Game.War,Game.Player().Man())>=0;
    const double X=UI.W*.5,B=UI.H-60.,U=UI.W-295.;
    const int Rounds=Gun?0:Mine?MineCount-R.used:Rifle?Man.rounds:Man.rockets;
    const double Loading=Gun?Game.War.units[FirstGun+Man.gun].reload:Man.delay;
    const bool Empty=!Gun && (!Rounds || (!Mine && !Rifle && !Man.loaded));
    const bool Available=Rifle?Man.clips>0:Man.rockets>0;
    const bool Wait=Man.Busy() || Loading>.01;
    FString Prompt;
    if (Man.Busy()) Timed(UI,Work[int(Man.task)],1.-Man.remaining/Man.Duration(),Man.remaining);
    else if (Gun)
    {
        if (Loading>0.) Timed(UI,TEXT("LOADING AP"),1.-Loading/Stats(Unit::Pak38).loading,Loading);
        if (!Aim && !Wait) Prompt=TEXT("RMB   Sight     LMB   Fire      F   Leave gun");
    }
    else if (Crew && Game.War.health && (Game.War.damage&TrackFault) && !Aim)
    {
        if (Man.Riding())
            Prompt=Game.War.wear.TrackSide()<0?TEXT("WASD   Step down to the left track"):TEXT("WASD   Step down to the right track");
        else if (Man.support!=Support::Ground || !Game.War.BesideTrack(Game.Tank,Actor.p))
            Prompt=Game.War.wear.TrackSide()<0?TEXT("Move beside the left track"):TEXT("Move beside the right track");
        else if (Game.War.sinceHit<5.) Prompt=FString::Printf(TEXT("Under fire   /   Wait %.1f s"),5.-Game.War.sinceHit);
        else Prompt=TEXT("Stand still and hold T to refit the track");
    }
    else if (!Aim && Near && FacingHull(Game.Tank,Actor,Man))
    {
        if (Man.Riding()) Prompt=TEXT("Space   Climb onto the turret");
        else if (std::abs(Game.Tank.hull.speed)>GrabSpeed) Prompt=TEXT("Wait for the Sherman to slow");
        else Prompt=Crew && Game.War.health?TEXT("2 / 3 / 4   Board a station     Space   Climb on top"):TEXT("Space   Pull yourself onto the Sherman");
    }
    else if (Mine)
    {
        if (Man.support!=Support::Ground) Prompt=TEXT("Return to the ground to set a mine");
        else if (!Rounds) Prompt=TEXT("No mines left   /   1   Launcher     2   Rifle");
        else if (Man.stance==Stance::Stand) Prompt=TEXT("C   Crouch to set a mine");
        else if (!CanPlant(Game.Land,R,MinePoint(Actor))) Prompt=TEXT("Find clear ground away from the start, finish and other mines");
        else Prompt=TEXT("Stand still and hold LMB to set a mine");
    }
    else if (Empty) Prompt=Available?TEXT("R   Reload"):Crew?TEXT("Out of ammunition"):TEXT("Out of ammunition   /   1-3   Switch equipment");
    else if (Crew && !Aim && Near && Game.War.health) Prompt=TEXT("2  Driver     3  Gunner     4  Commander");
    else if (!Aim && Close) Prompt=TEXT("F   Man the 50 mm Pak 38");
    else if (!Rifle && Man.stance==Stance::Prone) Prompt=TEXT("C   Kneel to shoulder the launcher");
    else if (R.ticks<900 && !Aim) Prompt=TEXT("RMB   Hold to aim      Shift   Sprint      H   Controls");
    if (Game.NoticeTime>0.) Prompt=Game.Message;
    if (!Prompt.IsEmpty())
    {
        UI.Rect(X-250,B-21,500,42,Ink);
        UI.Label(Prompt,X,B,14,Ivory,true);
    }
    if (!Aim || Empty || Wait)
    {
        UI.Rect(U,B-37,264,74,Ink);
        UI.Rect(U,B-37,3,74,Empty?Red:Gold);
        UI.Label(Gun?TEXT("PAK 38    /    50 MM"):Mine?TEXT("TELLERMINE"):Man.kit==Kit::Pistol?TEXT("M1911A1"):
            Man.kit==Kit::Thompson?TEXT("THOMPSON"):Rifle?TEXT("KARABINER 98K"):
            TEXT("PANZERSCHRECK"),U+19,B-14,16,Ivory);
        UI.Label(Gun?TEXT("AP"):FString::Printf(TEXT("%02d"),Rounds),U+218,B-11,18,Empty?Red:Gold,true,true);
        const FString Detail=Gun?(Wait?TEXT("BREECH OPEN"):TEXT("ROUND READY")):Mine?TEXT("SHARED   /   HOLD LMB"):
            Crew?FString::Printf(TEXT(".45 ACP   /   %d MAGS"),Man.clips):
            Rifle?FString::Printf(TEXT("7.92 MM   /   %d CLIPS"),Man.clips):Man.loaded?TEXT("ROCKET   /   LOADED"):TEXT("ROCKET   /   EMPTY");
        UI.Label(Detail,U+19,B+14,11,Wait?Gold:Pale,false,true);
        UI.Label(Gun?TEXT("ON GUN"):Man.running?TEXT("SPRINT"):Postures[int(Man.stance)],43,B-16,12,Ivory,false,true);
        UI.Label(Gun?TEXT("F   DISMOUNT"):Crew?TEXT("US CREW  /  ON FOOT"):TEXT("1    2    3     /     KIT"),43,B+12,11,Pale,false,true);
    }
    if (Man.breath<.995 || Game.FootInput.steady)
    {
        UI.Rect(43,B+32,176,4,Shadow);
        UI.Rect(43,B+32,176*Man.breath,4,Man.winded?Red:Ivory);
        if (Man.winded) UI.Label(TEXT("WINDED"),207,B-15,11,Red,false,true);
    }
}
}

void FOverlay::AmbushHUD() const
{
    using namespace Ambush;
    const auto& S=Sim.Raid;
    const auto& P=Sim.Player();
    const auto& War=Sim.War;
    const double X=W*.5,Y=H*.5;
    const int Seconds=S.Seconds();
    const bool Defender=P.Defender(), FootView=Sim.OnFoot();
    const bool Moving=Sim.MovingSeat();
    const bool Dead=Sim.Out();
    const bool Glass=Sim.Mode==EPatrolView::Driver || Sim.BehindGlass();
    const bool Gunner=Sim.Mode==EPatrolView::Gunner;
    const bool FieldScope=FootView && !Sim.Roam.Active && Sim.EyeBody().gun>=0 && Sim.AimBlend>.75;
    if ((S.Briefing() || (S.Deploying() && !Defender)) && !Dead)
    {
        AmbushChart();
        if (Sim.Paused) AmbushGuide();
        return;
    }

    if (Sim.SpectatingSquad())
    {
        if (Glass) Vision();
        else if (FieldScope) Scope();
        const int Who=Sim.FollowMan;
        const TCHAR* Name=Who==1?TEXT("OTTO"):Who==2?TEXT("EMIL"):Who<0?TEXT("SHERMAN"):TEXT("SURVIVING CREW");
        const double Fade=1.-Smooth(.16,.63,Sim.LostTime);
        if (Fade>0.) Rect(0,0,W,H,Color(.019f,.006f,.004f,float(Fade)));
        Rect(29,24,262,64,Ink);
        Rect(29,24,3,64,Red);
        Label(TEXT("KILLED IN ACTION"),47,44,12,Gold,false,true);
        Label(FString::Printf(TEXT("Following %s"),Name),47,67,15,Ivory);
        Rect(X-261,H-75,522,40,Ink);
        const TCHAR* Switch=S.Count(true,true)>1?TEXT("V   NEXT    /    "):TEXT("");
        Label(FString::Printf(TEXT("%sSPACE   %s    /    F5   RETRY    /    F6   NEW LAYOUT"),
            Switch,Sim.FastForward?TEXT("PLAY AT 1x"):TEXT("PLAY AT 4x")),X,H-55,12,Ivory,true,true);
    }
    else if (Dead)
    {
        Rect(0,0,W,H,Color(.005f,.009f,.008f));
        if (!S.Finished())
        {
            Rect(X-38,Y-85,76,2,Red);
            Label(TEXT("KILLED IN ACTION"),X,Y-31,31,Ivory,true);
            Label(Sim.Drill?TEXT("Enter   Retry this position       F6   New layout"):
                TEXT("One life per round. Your squad continues without you."),X,Y+25,15,Pale,true);
            Label(TEXT("ESC   /   OPTIONS"),X,Y+104,12,Gold,true,true);
        }
    }
    else if (Moving)
    {
        const double T=Sim.SeatProgress();
        const double Close=P.next==ExitSeat?0.:Smooth(.884,.995,T);
        Rect(0,0,W,H,Color(.003f,.004f,.002f,float(1.-Smooth(.0,.092,T)*(1.-Close))));
        if (!Sim.HideUI)
        {
            const bool Exit=P.next==ExitSeat;
            RaidUI::Timed(*this,Exit?TEXT("CLIMBING OUT"):Sim.Clearing()?TEXT("CLEARING STATION"):
                FootView?TEXT("BOARDING"):TEXT("CHANGING STATION"),T,P.transfer);
            Label(Exit?TEXT("ON FOOT"):RaidUI::Roles[P.next],X,H*.86,13,Ivory,true,true);
        }
    }
    else
    {
        if (Glass) Vision();
        // Physical optics remain in place with instruments hidden.
        if (FieldScope || Gunner || (Sim.Mode==EPatrolView::Commander && !Glass)) Scope();
        if (!Sim.HideUI && !S.Finished())
        {
            if (Glass) Station();
            else Compass();
            if (Gunner) TraverseDial();
            if (FootView) RaidUI::Rifleman(*this);
            else if (!Glass)
            {
                const auto& G=Sim.Tank.gun;
                const auto& MG=War.mg;
                if (Gunner)
                {
                    Rect(W-317,H-113,289,78,Ink);
                    Label(G.round==Shell::HE?TEXT("75 MM    /    HE"):TEXT("75 MM    /    AP"),W-295,H-88,15,Ivory);
                    Label(G.reload>0.?FString::Printf(TEXT("LOADING   %.1f s"),G.reload):TEXT("READY"),W-295,H-57,13,G.reload>0.?Gold:Ready,false,true);
                    Label(FString::Printf(TEXT("%.0fx"),Sim.Zoom),W-77,H-88,13,Gold,true,true);
                }
                else
                {
                    const FString Text=MG.Manned() ? FString::Printf(TEXT(".50 CAL    /    %03d"),MG.rounds):
                        MG.Busy()?FString::Printf(TEXT("MOUNT    /    %.1f s"),MG.remaining):
                        TEXT("HATCH OPEN    /    EXPOSED");
                    Rect(W-302,H-86,272,53,Ink);
                    Label(Text,W-166,H-60,13,Gold,true,true);
                }
                const TCHAR* Help=Gunner?TEXT("WASD   Aim     Shift   Fine     B   Shell     RMB   Zoom"):
                    MG.Manned()?TEXT("Mouse   Aim    Shift   Fine    LMB   Fire    E   Leave"):TEXT("RMB   Binoculars     F   Mark     E   Mount .50     O   Cover");
                if (Sim.NoticeTime>0. || S.ticks<1050)
                {
                    Rect(X-251,H-93,502,42,Ink);
                    Label(Sim.NoticeTime>0.?Sim.Message:FString(Help),X,H-72,13,Ivory,true);
                }
                if (War.mark.time>0.)
                {
                    const Vec Delta=War.mark.point-Sim.Tank.hull.position;
                    const int Heading=(FMath::RoundToInt(std::atan2(Delta.y,Delta.x)/Deg)+360)%360;
                    Label(FString::Printf(TEXT("MARK %03d DEG   %03d M"),Heading,FMath::RoundToInt32(Delta.Length())),W-280,100,12,Cyan,false,true);
                }
            }
            if (!FootView)
            {
                const double Start=Glass?Y-366*std::min(W/2048.,H/1152.):136.;
                for (int I=0;I<3;++I)
                {
                    const bool Here=P.station==I;
                    const double V=Start+I*28.;
                    const Color ColorHere=Here?Gold:S.Blocked(I)?Red:S.Busy(I)?Pale:Ivory;
                    Label(FString::Printf(TEXT("%d   %s"),I+2,RaidUI::Roles[I]),37,V,12,ColorHere,false,true);
                    Label(Here?TEXT("YOU"):S.Blocked(I)?TEXT("KIA"):S.Busy(I)?TEXT("BUSY"):TEXT("OPEN"),183,V,11,ColorHere,false,true);
                }
                Label(TEXT("Y   LEAVE TANK"),37,Start+92.,11,Pale,false,true);
                if (War.damage&TrackFault)
                    Label(War.wear.TrackSide()<0?TEXT("LEFT TRACK OUT   /   REPAIR OUTSIDE"):TEXT("RIGHT TRACK OUT   /   REPAIR OUTSIDE"),
                        X,148,13,Red,true,true);
            }
            if (Sim.Remote && Sim.NetTime-Sim.LastReceive>.93) Label(TEXT("Waiting for server..."),X,116,13,Gold,true);
        }
        if (Sim.Flash>0.) Rect(0,0,W,H,Color(1.f,.685f,.298f,float(Sim.Flash*(Glass?.42:1.85))));
    }

    if ((!Sim.HideUI || Dead) && !S.Finished())
    {
        const double U=W-206.;
        Rect(U,24,177,59,Ink);
        Rect(U,24,3,59,Seconds<=30?Red:Gold);
        Label(FString::Printf(TEXT("%d:%02d"),Seconds/60,Seconds%60),U+19,53,22,Seconds<=30?Red:Ivory,false,true);
        Label(Defender?TEXT("HOLD"):TEXT("PUSH"),U+133,54,12,Gold,true,true);
        if (!Defender && !Dead)
        {
            Rect(U,85,177,32,Ink);
            Label(FString::Printf(TEXT("ACROSS   %d / %d"),S.Arrivals(),S.Count(false,true)),U+88,101,12,P.reached?Ready:Pale,true,true);
        }
        if (!Dead && !Moving && !Glass)
        {
            const double D=FootView?(Route(FinishRoad)-War.units[P.Man()].p).Length():FinishRoad-RoadAt(Sim.Tank.hull.position);
            Rect(29,24,250,61,Ink);
            Label(Sim.Bots?TEXT("AMBUSH VS COMPUTER"):Sim.Drill?(Defender?TEXT("AMBUSH PRACTICE"):TEXT("RECOVERY DRILL")):Defender?TEXT("DEFEND THE ROAD"):P.reached?TEXT("YOU CROSSED"):TEXT("CHECKPOINT"),47,45,14,Ivory);
            Label(Sim.Bots?TEXT("N   MAP      H   ORDERS"):Sim.Drill && Defender?(Sim.Drill->hold?TEXT("V  RESUME    F5  RETRY"):TEXT("V  PARK      F5  RETRY")):
                Defender?TEXT("ONE LIFE    /    N   MAP"):FString::Printf(TEXT("%03d M    /    N   MAP"),FMath::Max(0,FMath::RoundToInt32(D))),
                47,68,11,Gold,false,true);
            if (Sim.Bots && Sim.AimBlend<.45)
            {
                const TCHAR* Tasks[]={TEXT("MOVING"),TEXT("WATCHING"),TEXT("FLANKING"),TEXT("AIMING"),
                    TEXT("RELOADING"),TEXT("PAK 38"),TEXT("COVERING"),TEXT("KIA")};
                Rect(29,89,250,62,Ink);
                for (int I=0;I<2;++I)
                {
                    const Enemy& Ally=War.units[I+1];
                    const auto Task=Ally.Up()?Sim.Bots->friends[I].duty:Duty::Down;
                    const double YPos=107.+I*26.;
                    Label(I?TEXT("EMIL"):TEXT("OTTO"),47,YPos,11,Ally.Up()?Ivory:Red,false,true);
                    Label(Tasks[int(Task)],103,YPos,11,Ally.Up()?Pale:Red,false,true);
                    if (Ally.Up()) Label(FString::Printf(TEXT("%dm"),FMath::RoundToInt32((Ally.p-War.units[0].p).Length())),
                        243,YPos,11,Ivory,true,true);
                }
            }
            else if (Sim.Drill && !Sim.Bots)
            {
                Rect(29,89,250,60,Ink);
                Label(TEXT("F6  NEW LAYOUT    H  HELP"),47,108,11,Pale,false,true);
                Label(TEXT("F7  CHANGE ROLE    N  MAP"),47,130,11,Gold,false,true);
            }
        }
        else if (!Dead && Glass)
        {
            if (Sim.Drill) Label(TEXT("F7   CHANGE ROLE"),X,116,12,Gold,true,true);
            const double D=FinishRoad-RoadAt(Sim.Tank.hull.position);
            Label(FString::Printf(TEXT("CHECKPOINT    %03d M    /    N   MAP"),FMath::Max(0,FMath::RoundToInt32(D))),
                X,88,12,Gold,true,true);
        }
    }
    if (S.Deploying() && !Dead && !Sim.Chart)
    {
        Rect(X-222,91,444,41,Ink);
        Label(FString::Printf(TEXT("TAKE POSITION      /      %02d s TO START"),(S.ready+99)/100),X,111,13,Gold,true,true);
        Rect(X-222,130,444.*S.ready/DeployTicks,2,Gold);
    }
    if (!War.health && !S.Finished() && !Dead && !Sim.HideUI)
        Label(Defender?TEXT("SHERMAN LOST   /   STOP THE SURVIVORS"):TEXT("SHERMAN LOST   /   CONTINUE ON FOOT"),X,114,13,Gold,true,true);
    if (Sim.WatchingFinish())
    {
        const bool Crossed=S.result==Result::Reached;
        const bool Won=Crossed!=Defender;
        const TCHAR* Reason=S.result==Result::Destroyed?TEXT("SHERMAN DESTROYED"):
            S.result==Result::NoCrew?TEXT("CREW LOST"):Crossed?TEXT("CHECKPOINT REACHED"):TEXT("ROAD HELD");
        const double Slide=43.*(1.-Smooth(0.,.34,Sim.DeathTime));
        const double Top=36.-Slide;
        // Leave the centre of the sight clear until the player chooses the report.
        Rect(X-246,Top,492,62,Ink);
        Rect(X-246,Top,4,62,Won?Gold:Red);
        Label(Won?TEXT("VICTORY"):TEXT("DEFEAT"),X-160,Top+31.,25,Won?Gold:Red,true);
        Rect(X-83,Top+15,1,32,Pale);
        Label(Reason,X+81.,Top+31.,15,Ivory,true,true);
        const int Left=FMath::CeilToInt(FPatrolRuntime::DebriefDelay-Sim.DeathTime);
        Rect(X-244,H-75,488.,40.,Ink);
        Label(FString::Printf(TEXT("WASD   WALK    /    M   RESULTS    /    %02d s"),Left),X,H-55.,14,Ivory,true,true);
    }
    else if (S.Finished()) AmbushResult();
    else if (Sim.Paused) AmbushGuide();
    else if (Sim.Chart && !Sim.HideUI && !Dead) AmbushChart();
}

}
