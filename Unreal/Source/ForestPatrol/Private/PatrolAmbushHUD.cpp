#include "PatrolOverlay.h"

namespace PatrolUI
{
using namespace Patrol;
namespace RaidUI
{
const TCHAR* Roles[]={TEXT("DRIVER"),TEXT("GUNNER"),TEXT("COMMANDER")};
const TCHAR* Work[]={TEXT(""),TEXT("EQUIPPING"),TEXT("RELOADING"),TEXT("SETTING MINE"),TEXT("MANNING PAK 38"),TEXT("LEAVING PAK 38"),TEXT("PULLING UP"),TEXT("REFITTING TRACK")};
const TCHAR* Postures[]={TEXT("STANDING"),TEXT("CROUCHED"),TEXT("PRONE")};

const TCHAR* CrewStatus(const FPatrolRuntime& Game,int Station)
{
    using namespace Patrol::Ambush;
    const auto& Crew=*Game.Bots;
    const int Slot=Game.Raid.AtStation(Station);
    if (!Game.Raid.Can(Slot,Station)) return TEXT("MOVING");
    if (Station==0)
    {
        if (Crew.hold || Game.OnFoot()) return TEXT("HOLDING");
        if (Crew.tactic==Tactic::EngageGun) return TEXT("PAK 38");
        if (Crew.tactic==Tactic::Withdraw) return TEXT("REVERSING");
        if (Crew.tactic==Tactic::Face) return TEXT("FACING");
        if (Crew.escaping) return TEXT("BAIL OUT");
        if (Crew.tactic==Tactic::Recover) return Game.Raid.ticks<Crew.safeAfter?TEXT("IN COVER"):TEXT("REPAIR");
        return TEXT("DRIVING");
    }
    if (Station==1)
    {
        if (Crew.request==ShotRequest::Blocked) return TEXT("NO SHOT");
        if (Game.Tank.gun.reload>0.) return TEXT("LOADING");
        return Crew.target>=0 || Crew.request==ShotRequest::Aiming?TEXT("AIMING"):TEXT("READY");
    }
    if (Game.War.mg.Manned()) return TEXT(".50 CAL");
    return Game.War.Outside()?TEXT("OBSERVING"):TEXT("IN COVER");
}

void TrackAndCrew(const FOverlay& UI)
{
    using namespace Patrol::Ambush;
    const auto& Game=UI.Sim;
    const auto& War=Game.War;
    const bool Broken=(War.damage&TrackFault)!=0;
    const TCHAR* Side=War.wear.TrackSide()<0?TEXT("LEFT"):TEXT("RIGHT");
    const double X=UI.W*.5;
    if (Game.Bots && War.health)
    {
        // A driver can be outside while a different crewman has the
        // controls. Show the repair and the climb back in separately.
        for (const auto& Mate:Game.Raid.people)
        {
            if (!Mate.Alive() || Mate.Defender() || !Mate.OnFoot() || Mate.reached) continue;
            const auto& Body=Game.Raid.feet[Mate.Man()];
            FString Status;
            if (Body.task==Task::Repair)
                Status=FString::Printf(TEXT("REPAIRING %s TRACK   /   %.1f s"),Side,Body.remaining);
            else if (Broken)
                Status=FString::Printf(TEXT("%s TRACK OUT   /   COVER THE REPAIR"),Side);
            else if (Mate.next>=0)
                Status=FString::Printf(TEXT("HOLD STILL   /   BOARDING   %.1f s"),Mate.transfer);
            else
            {
                const Vec Offset=War.units[Mate.Man()].p-Game.Tank.hull.position;
                Status=FString::Printf(TEXT("CREWMAN OUTSIDE   /   %d M"),FMath::RoundToInt32(Offset.Length()));
            }
            UI.Rect(X-180,131.,360.,34.,Ink);
            UI.Label(Status,X,148,13,Gold,true,true);
            return;
        }
    }
    if (Broken)
        UI.Label(FString::Printf(TEXT("%s TRACK OUT   /   REPAIR OUTSIDE"),Side),X,148,13,Red,true,true);
}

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
    const bool Optics=!Gun && Man.kit==Kit::Glasses;
    const bool Aim=Game.AimBlend>.89;
    const bool Close=R.NearGun(Game.War,Game.Player().Man())>=0;
    const double X=UI.W*.5,B=UI.H-60.,U=UI.W-295.;
    const int Rounds=Gun?0:Mine?MineCount-R.used:Rifle?Man.rounds:Man.rockets;
    const double Loading=Gun?Game.War.units[FirstGun+Man.gun].reload:Man.delay;
    const bool Empty=!Gun && !Optics && (!Rounds || (!Mine && !Rifle && !Man.loaded));
    const bool Available=Rifle?Man.clips>0:Man.rockets>0;
    const bool Wait=Man.Busy() || Loading>.01;
    FString Prompt;
    if (Man.Busy()) Timed(UI,Work[int(Man.task)],1.-Man.remaining/Man.Duration(),Man.remaining);
    else if (Gun)
    {
        if (Loading>0.) Timed(UI,TEXT("LOADING AP"),1.-Loading/Stats(Unit::Pak38).loading,Loading);
        if (!Aim && !Wait) Prompt=TEXT("RMB   Sight     LMB   Fire      F   Leave gun");
    }
    else if (Optics)
    {
        const auto Look=ScoutSight(Game.Land,Game.Tank,Actor,Man);
        const double Distance=std::sqrt((Look.point-Actor.p).FlatSq());
        Prompt=!R.Fighting()?TEXT("Radio opens when the race starts     B   MP 40"):
            R.air.Spent()?TEXT("LMB   Share sighting     B   MP 40"):
            !Look.hit?TEXT("Aim at the road or the Sherman     B   MP 40"):
            Distance<11.?TEXT("Target too close   /   Minimum 11 m"):
            Man.support!=Support::Ground?TEXT("Return to the ground to call the Stuka"):
            FString::Printf(TEXT("LMB   Spot      Hold G   Stuka in %d s      B   MP 40"),StrikeSeconds);
        if (Look.hit && Aim)
            UI.Label(FString::Printf(TEXT("6x    /    %.0f m"),Distance),X,UI.H*.73,13,Gold,true,true);
        if (Man.radio>0.) Timed(UI,TEXT("RADIO   /   STUKA"),Man.radio/RadioSeconds,RadioSeconds-Man.radio);
    }
    else if (!Crew && !Aim && R.Pickup(Game.War,Game.Player().Man()))
        Prompt=FString::Printf(TEXT("X   Recover Panzerschreck   /   %d left"),R.launcher.rounds);
    else if (!Crew && !Aim && R.RecoverableMine(Game.War,Game.Player().Man())>=0)
        Prompt=TEXT("X   Recover laid mine");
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
        else if (!Rounds) Prompt=TEXT("No mines left   /   2   Rifle");
        else if (Man.stance==Stance::Stand) Prompt=TEXT("C   Crouch to set a mine");
        else if (!CanPlant(Game.Land,R,MinePoint(Actor))) Prompt=TEXT("Find clear ground away from the start, finish and other mines");
        else Prompt=TEXT("Stand still and hold LMB to set a mine");
    }
    else if (Empty) Prompt=Available?TEXT("R   Reload"):TEXT("Out of ammunition");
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
    if (!Optics && (!Aim || Empty || Wait))
    {
        UI.Rect(U,B-37,264,74,Ink);
        UI.Rect(U,B-37,3,74,Empty?Red:Gold);
        UI.Label(Gun?TEXT("PAK 38    /    50 MM"):Mine?TEXT("TELLERMINE"):Man.kit==Kit::Pistol?TEXT("M1911A1"):
            Man.kit==Kit::Thompson?TEXT("THOMPSON"):Man.kit==Kit::MP40?TEXT("MP 40"):Rifle?TEXT("KARABINER 98K"):
            TEXT("PANZERSCHRECK"),U+19,B-14,16,Ivory);
        UI.Label(Gun?TEXT("AP"):FString::Printf(TEXT("%02d"),Rounds),U+218,B-11,18,Empty?Red:Gold,true,true);
        const FString Detail=Gun?(Wait?TEXT("BREECH OPEN"):TEXT("ROUND READY")):Mine?TEXT("CROUCH   /   HOLD LMB"):
            Man.kit==Kit::MP40?FString::Printf(TEXT("9 MM   /   %d MAGS"),Man.clips):
            Crew?FString::Printf(TEXT(".45 ACP   /   %d MAGS"),Man.clips):
            Rifle?FString::Printf(TEXT("7.92 MM   /   %d CLIPS"),Man.clips):Man.loaded?TEXT("ROCKET   /   LOADED"):TEXT("ROCKET   /   EMPTY");
        UI.Label(Detail,U+19,B+14,11,Wait?Gold:Pale,false,true);
        UI.Label(Gun?TEXT("ON GUN"):Man.running?TEXT("SPRINT"):Postures[int(Man.stance)],43,B-16,12,Ivory,false,true);
        UI.Label(Gun?TEXT("F   DISMOUNT"):Crew?TEXT("US CREW  /  ON FOOT"):R.range?TEXT("1    2    3     /     KIT"):
            Man.specialty==Specialty::Scout?TEXT("SCOUT     B   BINOCULARS"):
            Man.specialty==Specialty::Engineer?TEXT("ENGINEER     3   MINES"):TEXT("AT    1   ROCKET    2   RIFLE"),43,B+12,11,Pale,false,true);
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
    const bool Defender=P.Defender(), FootView=Sim.ViewingFoot();
    const bool Moving=Sim.MovingSeat();
    const bool Dead=Sim.Out();
    const bool Glass=Sim.Mode==EPatrolView::Driver || Sim.BehindGlass();
    const bool Gunner=Sim.Mode==EPatrolView::Gunner;
    const bool FieldScope=FootView && !Sim.Roam.Active && Sim.EyeBody().gun>=0 && Sim.AimBlend>.75;
    const bool ScoutScope=FootView && !Sim.Roam.Active && Sim.EyeBody().Optics() && Sim.AimBlend>.55;
    if ((S.Briefing() || (S.Deploying() && !Defender)) && !Dead)
    {
        AmbushChart();
        if (Sim.Paused) AmbushGuide();
        return;
    }

    if (Sim.SpectatingSquad())
    {
        if (Glass) Vision();
        else if (ScoutScope) Binoculars();
        else if (FieldScope || Gunner || Sim.Mode==EPatrolView::Commander) Scope();
        const int Who=Sim.FollowMan;
        const TCHAR* Name=Who<0?RaidUI::Roles[-1-Who]:!Defender?TEXT("CREW ON FOOT"):
            Sim.Bots?(Who==1?TEXT("OTTO"):TEXT("EMIL")):
            S.feet[Who].specialty==Specialty::Engineer?TEXT("ENGINEER"):
            S.feet[Who].specialty==Specialty::Scout?TEXT("SCOUT"):TEXT("ANTI-TANK");
        Rect(29,24,262,64,Ink);
        Rect(29,24,3,64,Gold);
        Label(TEXT("SPECTATING"),47,44,12,Gold,false,true);
        Label(Name,47,67,15,Ivory);
    }
    else if (Dead) CasualtyNotice();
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
        if (ScoutScope) Binoculars();
        else if (FieldScope || Gunner || (Sim.Mode==EPatrolView::Commander && !Glass)) Scope();
        if (!Sim.HideUI && !S.Finished())
        {
            if (Glass) Station();
            else Compass();
            if (!Defender && !Dead && !Glass && War.health) HullStatus(28.,H-(FootView?247.:139.));
            if (Gunner) TraverseDial();
            if (FootView) { if (!Sim.Soldier().down) RaidUI::Rifleman(*this); }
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
                    Label(War.coax.loading>0.?FString::Printf(TEXT("%.1f s"),War.coax.loading):
                        FString::Printf(TEXT(".30  %03d"),War.coax.rounds),W-79,H-57,11,Gold,true,true);
                }
                else
                {
                    const FString Text=MG.Manned() ? FString::Printf(TEXT(".50 CAL    /    %03d"),MG.rounds):
                        MG.Busy()?FString::Printf(TEXT("MOUNT    /    %.1f s"),MG.remaining):
                        TEXT("HATCH OPEN    /    EXPOSED");
                    Rect(W-302,H-86,272,53,Ink);
                    Label(Text,W-166,H-60,13,Gold,true,true);
                }
                const TCHAR* Help=Gunner?TEXT("WASD   Aim    RMB   .30    B   Shell    Z   Zoom"):
                    MG.Manned()?TEXT("Mouse   Aim    LMB   Fire    E   Leave gun    Y   Exit tank"):
                    Sim.Bots?TEXT("RMB   Binoculars     F   Call shot     E   Mount .50     O   Cover"):
                    TEXT("RMB   Binoculars     F   Mark     E   Mount .50     O   Cover");
                if (Sim.NoticeTime>0. || S.ticks<1050)
                {
                    Rect(X-251,H-93,502,42,Ink);
                    Label(Sim.NoticeTime>0.?Sim.Message:FString(Help),X,H-72,13,Ivory,true);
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
                    Label(Here?TEXT("YOU"):S.Blocked(I)?TEXT("KIA"):Sim.Bots && S.AtStation(I)>=0?
                        RaidUI::CrewStatus(Sim,I):S.Busy(I)?TEXT("BUSY"):TEXT("OPEN"),183,V,11,ColorHere,false,true);
                }
                Label(TEXT("Y   LEAVE TANK"),37,Start+92.,11,Pale,false,true);
                if (P.station>=0 && P.station!=2)
                    Label(S.lids[P.station].open?TEXT("O   CLOSE HATCH"):TEXT("O   OPEN HATCH"),37,Start+164.,11,
                        S.lids[P.station].open?Gold:Pale,false,true);
                if (Sim.Bots && P.station!=0 && S.AtStation(0)>=0)
                    Label(Sim.Bots->hold?TEXT("F1   MOVE OUT"):TEXT("F1   HOLD HERE"),37,Start+116.,11,Gold,false,true);
                if (Sim.Bots && Gunner && War.mark.time>0.)
                    Label(TEXT("G   AIM AT MARK"),37,Start+140.,11,Cyan,false,true);
                RaidUI::TrackAndCrew(*this);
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
        if (S.air.Incoming(S.ticks))
        {
            Rect(X-156,93,312,33,Ink);
            const double Delay=S.air.Until(S.ticks)*Step;
            Label(FString::Printf(TEXT("STUKA    /    IMPACT IN %.1f s"),Delay),X,109,13,
                Defender?Gold:Red,true,true);
            Rect(X-156,124,312*Delay/(DiveTicks*Step),2,Defender?Gold:Red);
        }
        if (Defender && !Dead && !Moving)
        {
            const bool Radio=S.feet[P.Man()].specialty==Specialty::Scout;
            if (Radio)
            {
                Rect(U,85,177,31,Ink);
                Label(S.air.Spent()?TEXT("STUKA   /   USED"):TEXT("STUKA   /   1 READY"),U+89,101,11,
                    S.air.Spent()?Pale:Gold,true,true);
            }
            if (S.Marked())
            {
                const Vec Delta=S.spot-War.units[P.Man()].p;
                const int Angle=(FMath::RoundToInt(std::atan2(Delta.y,Delta.x)/Deg)+360)%360;
                const double Top=Radio?118.:85.;
                Rect(U,Top,177,31,Ink);
                Label(FString::Printf(TEXT("SPOT %03d    %03d M"),Angle,FMath::RoundToInt32(Delta.Length())),
                    U+89,Top+16.,11,Cyan,true,true);
            }
        }
        if (!Defender && !Dead)
        {
            Rect(U,85,177,32,Ink);
            Label(FString::Printf(TEXT("ACROSS   %d / %d"),S.Arrivals(),S.Count(false,true)),U+88,101,12,P.reached?Ready:Pale,true,true);
            if (!Moving && !FootView && War.mark.time>0.)
            {
                const Vec Delta=War.mark.point-Sim.Tank.hull.position;
                const int Heading=(FMath::RoundToInt(std::atan2(Delta.y,Delta.x)/Deg)+360)%360;
                Rect(U,119,177,32,Ink);
                Label(FString::Printf(TEXT("MARK %03d   %03d M"),Heading,FMath::RoundToInt32(Delta.Length())),
                    U+88,135,11,Cyan,true,true);
                if (Sim.Bots && P.station==2 && Sim.Bots->request==ShotRequest::Blocked)
                {
                    Rect(U,153,177,32,Ink);
                    Label(TEXT("BLOCKED   X CLEAR"),U+88,169,11,Gold,true,true);
                }
            }
        }
        if (!Dead && !Moving && !Glass)
        {
            const double D=FootView?(Route(FinishRoad)-War.units[P.Man()].p).Length():FinishRoad-RoadAt(Sim.Tank.hull.position);
            Rect(29,24,250,61,Ink);
            Label(Sim.Bots?TEXT("AMBUSH VS COMPUTER"):Sim.Drill?(Defender?TEXT("AMBUSH PRACTICE"):TEXT("RECOVERY DRILL")):Defender?TEXT("DEFEND THE ROAD"):P.reached?TEXT("YOU CROSSED"):TEXT("CHECKPOINT"),47,45,14,Ivory);
            Label(Sim.Bots && Defender?TEXT("N   MAP      H   ORDERS"):Sim.Drill && Defender?(Sim.Drill->hold?TEXT("V  RESUME    F5  RETRY"):TEXT("V  PARK      F5  RETRY")):
                Defender?TEXT("ONE LIFE    /    N   MAP"):FString::Printf(TEXT("%03d M    /    N   MAP"),FMath::Max(0,FMath::RoundToInt32(D))),
                47,68,11,Gold,false,true);
            if (Sim.Bots && Defender && Sim.AimBlend<.45)
            {
                const TCHAR* Tasks[]={TEXT("MOVING"),TEXT("WATCHING"),TEXT("FLANKING"),TEXT("AIMING"),
                    TEXT("RELOADING"),TEXT("PAK 38"),TEXT("COVERING"),TEXT("KIA")};
                Rect(29,89,250,62,Ink);
                for (int I=0;I<2;++I)
                {
                    const Enemy& Ally=War.units[I+1];
                    const auto Task=Ally.Up()?Sim.Bots->defenders[I+1].duty:Duty::Down;
                    const double YPos=107.+I*26.;
                    Label(I?TEXT("EMIL"):TEXT("OTTO"),47,YPos,11,Ally.Up()?Ivory:Red,false,true);
                    const auto& Friend=S.feet[I+1];
                    const TCHAR* Jobs[]={TEXT("AT"),TEXT("ENG"),TEXT("SCT")};
                    Label(Jobs[int(Friend.specialty)],98,YPos,10,Gold,false,true);
                    Label(Friend.down?TEXT("DOWN"):Friend.Treating()?TEXT("FIRST AID"):Friend.bleed?TEXT("WOUNDED"):Ally.Up() && Friend.radio>0.?TEXT("RADIO"):Ally.Up() && Friend.task==Task::Plant?
                        TEXT("MINING"):Tasks[int(Task)],136,YPos,10,Ally.Up()?Pale:Red,false,true);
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
            if (Sim.Drill && !Sim.Bots) Label(TEXT("F7   CHANGE ROLE"),X,116,12,Gold,true,true);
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
    if (Dead && !S.Finished() && Sim.LostTime>.58)
    {
        const int Next=Sim.NextAlly();
        FString Prompt;
        if (Next>=0 && Next!=Sim.FollowSlot)
            Prompt=Sim.SpectatingSquad()?TEXT("V   NEXT TEAMMATE"):TEXT("V   WATCH TEAMMATE");
        if (Sim.Bots)
        {
            if (!Prompt.IsEmpty()) Prompt+=TEXT("    /    ");
            Prompt+=Sim.FastForward?TEXT("SPACE   NORMAL SPEED"):TEXT("SPACE   4x SPEED");
            Prompt+=TEXT("    /    F5   RETRY    F6   NEW MAP");
        }
        else if (Sim.Drill) Prompt=TEXT("ENTER   RETRY    /    F6   NEW LAYOUT");
        else if (Prompt.IsEmpty() && !Sim.SpectatingSquad()) Prompt=TEXT("WAITING FOR THE ROUND TO END");
        if (!Prompt.IsEmpty())
        {
            const double Half=Sim.Bots?414.:226.;
            Rect(X-Half,H-96,2.*Half,36,Color(.014f,.026f,.023f,.64f));
            Label(Prompt,X,H-78,12,Ivory,true,true);
        }
    }
    if (!Dead && S.Fighting() && !Sim.Paused)
    {
        const auto& Self=Sim.Soldier();
        const int Care=S.Carer(P.Man());
        const int Target=Self.Treating()?Self.patient:S.AidTarget(War,Sim.Land,Sim.Slot);
        const int Medic=Self.Treating()?P.Man():Care;
        const auto& Patient=S.feet[Target>=0?Target:P.Man()];
        if (Self.bleed || Self.Treating() || Target>=0)
        {
            const bool Personal=Target<0 || Target==P.Man();
            const auto& Injury=Personal?Self:Patient;
            const double At=Self.down?H*.63:H*.714;
            const double Remaining=Injury.bleed*Step;
            const float Pulse=.015f+float(.012*(1.+std::sin(Sim.Clock*6.)));
            if (Self.bleed) Rect(0,0,W,H,Color(.60f,.013f,.003f,Pulse*(Self.down?2.6f:1.f)));
            const TCHAR* Title=Personal?(Self.down?TEXT("DOWN   /   NEED A TEAMMATE"):TEXT("BLEEDING")):
                Patient.down?TEXT("TEAMMATE DOWN"):TEXT("TEAMMATE WOUNDED");
            const TCHAR* Hint=Medic>=0?(Self.Treating()?(Personal?TEXT("BANDAGING"):Patient.down?
                TEXT("REVIVING TEAMMATE"):TEXT("TREATING TEAMMATE")):TEXT("RECEIVING FIRST AID")):
                Self.down?TEXT("WAIT FOR FIRST AID"):!Self.bandage?TEXT("NO BANDAGE   /   FIND A TEAMMATE"):
                Self.gun>=0?TEXT("F   LEAVE FIELD GUN TO BANDAGE"):Self.Busy()?TEXT("FINISH YOUR ACTION TO BANDAGE"):
                Personal?TEXT("HOLD 5   BANDAGE YOURSELF"):Patient.down?TEXT("HOLD 5   REVIVE"):TEXT("HOLD 5   BANDAGE TEAMMATE");
            Rect(X-204,At-30,408,61,Color(.018f,.028f,.022f,.83f));
            Rect(X-204,At-30,3,61,Personal?Red:Gold);
            Label(Title,X-184,At-11,13,Ivory,false,true);
            Label(FString::Printf(TEXT("%02d s"),int32(FMath::CeilToInt(Remaining))),X+162,At-11,14,Remaining<8.?Red:Gold,true,true);
            Label(Hint,X-184,At+12,12,Gold,false,true);
            const double Fill=Medic>=0?Clamp(double(S.feet[Medic].care)/Injury.TreatmentTime()):
                double(Injury.bleed)/(Injury.down?RescueTicks:BleedTicks);
            Rect(X-201,At+28,405*Fill,3,Medic>=0?Ready:Red);
        }
        if (!Sim.HideUI && !Moving && !Defender && FootView && War.health && !Self.down)
        {
            const int Door=S.NearbyLid(Sim.Tank,War.units[P.Man()].p);
            if (Door>=0)
            {
                const auto& Lid=S.lids[Door];
                Rect(X-174,143,348,32,Ink);
                Label(FString::Printf(TEXT("O   %s %s HATCH"),Lid.open?TEXT("CLOSE"):TEXT("OPEN"),RaidUI::Roles[Door]),
                    X,159,12,Gold,true,true);
            }
        }
    }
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
        Label(FString::Printf(TEXT("%sM   RESULTS    /    %02d s"),Dead?(Sim.NextAlly()>=0?TEXT("V   WATCH    /    "):TEXT("")):
            Sim.Soldier().down?TEXT(""):TEXT("WASD   WALK    /    "),Left),X,H-55.,14,Ivory,true,true);
    }
    else if (S.Finished()) AmbushResult();
    else if (Sim.Paused) AmbushGuide();
    else if (Sim.Chart && !Sim.HideUI && !Dead) AmbushChart();
}

}
