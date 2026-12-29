#include "PatrolOverlay.h"

namespace PatrolUI
{
using namespace Patrol;
void FOverlay::AmbushResult() const
{
    using OutcomeType=Ambush::Result;
    const auto& S=Sim.Raid;
    const bool Through=S.result==OutcomeType::Reached;
    const bool Win=Through!=Sim.Player().Defender();
    const double X=W*.5,Y=H*.5;
    const TCHAR* Explanation=Through?TEXT("Every surviving crew member reached the checkpoint."):
        S.result==OutcomeType::Time?TEXT("The road held for three minutes."):
        S.result==OutcomeType::NoCrew?TEXT("The Sherman has no surviving crew."):TEXT("The Sherman was destroyed.");
    Rect(0,0,W,H,Color(.002f,.006f,.005f,.75f));
    Rect(X-317,Y-209,634,418,Panel);
    Rect(X-317,Y-209,634,4,Win?Gold:Red);
    Label(Through?TEXT("AMBUSH    /    US ARMOR"):TEXT("AMBUSH    /    GERMAN DEFENCE"),X,Y-163,12,Gold,true,true);
    Label(Win?TEXT("VICTORY"):TEXT("DEFEAT"),X,Y-103,37,Win?Ivory:Red,true);
    Label(Explanation,X,Y-47,17,Ivory,true);
    const int Elapsed=S.ticks/100;
    const int Defenders=S.Count(true,true);
    Label(FString::Printf(TEXT("%d:%02d ELAPSED      %d CREW ALIVE      %d DEFENDER%s ALIVE"),
        Elapsed/60,Elapsed%60,S.Count(false,true),Defenders,Defenders==1?TEXT(""):TEXT("S")),X,Y+8,12,Pale,true,true);
    Label(Sim.Drill?TEXT("F5   Repeat this position      F6   New layout"):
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
    Label(Sim.Player().Defender()?TEXT("DEFEND THE ROAD"):TEXT("SHERMAN CREW"),X,Y-266,27,Ivory,true);
    const bool CrewAI=Sim.Bots && !Sim.Player().Defender();
    const TCHAR* OrdersHelp=Sim.OnFoot()?TEXT("Board a free station near the tank. Your crew will wait for you."):
        Sim.Player().station==0?TEXT("You drive. Your crew spots threats and fires both guns."):
        Sim.Player().station==1?TEXT("G   Aim at a crew mark        F1   Stop or resume driving"):
        TEXT("F   Request a shot at your mark        F1   Stop or resume driving");
    Label(CrewAI?OrdersHelp:Sim.Bots?TEXT("Squad paused. F1   Cover where you aim     F2   Fall back     F3   Resume plan"):
        Sim.Drill?(Sim.Player().Defender()?TEXT("Practice paused. The Sherman drives but does not fire back."):
        TEXT("Recovery drill paused. Refit the track or reach the flags on foot.")):
        TEXT("The clock keeps running. Leaving costs your life for this round."),X,Y-222,14,Gold,true);
    const TCHAR* FootKeys[]={TEXT("WASD  /  MOUSE"),TEXT("SHIFT  /  Q  E"),TEXT("C  /  Z"),TEXT("1  /  2  /  3"),
        TEXT("HOLD RMB"),TEXT("LMB  /  R"),TEXT("RMB + SHIFT"),TEXT("HOLD LMB  /  MINE"),TEXT("F  /  NEAR PAK 38"),
        TEXT("N  /  TAB  /  M"),TEXT("SPACE")};
    const FString StrikeHelp=FString::Printf(TEXT("Impact in %d s. Release early to cancel."),Ambush::StrikeSeconds);
    const FString TrackHelp=FString::Printf(TEXT("Refit a damaged track from that side, %.0f s"),TrackSeconds);
    const TCHAR* FootText[]={TEXT("Move   /   look and aim"),TEXT("Sprint   /   lean left or right"),
        TEXT("Toggle crouch   /   toggle prone"),TEXT("Panzerschreck   /   rifle   /   mines"),
        TEXT("Aim down sights. Kneel or stand for rockets."),TEXT("Fire   /   reload"),
        TEXT("Steady your aim until you run out of breath"),TEXT("Crouch and keep still. Release to cancel."),
        TEXT("Man or leave the gun. Mouse aims and RMB zooms."),TEXT("Paper map   /   instruments   /   sound"),TEXT("Jump or pull up onto a slow Sherman")};
    if (Sim.OnFoot() && Sim.Player().Defender() && !Sim.Raid.range)
    {
        const auto Job=Sim.Soldier().specialty;
        const bool Scout=Job==Ambush::Specialty::Scout;
        const bool Engineer=Job==Ambush::Specialty::Engineer;
        FootKeys[3]=Scout?TEXT("2  /  B"):Engineer?TEXT("2  /  3"):TEXT("1  /  2");
        FootText[3]=Scout?TEXT("MP 40   /   binoculars. Click to share a sighting"):
            Engineer?TEXT("Rifle   /   three Tellermines"):TEXT("Panzerschreck   /   rifle. Three rockets total");
        if (Scout || Engineer) FootText[4]=TEXT("Aim down sights");
        FootKeys[6]=TEXT("X   /   1");
        FootText[6]=TEXT("Recover a dropped launcher   /   equip it");
        FootKeys[7]=Scout?TEXT("HOLD G  /  OPTICS"):Engineer?TEXT("HOLD LMB   /   X"):TEXT("RMB + SHIFT");
        FootText[7]=Scout?*StrikeHelp:
            Engineer?TEXT("Plant while crouched   /   recover nearby mine"):TEXT("Steady your aim");
    }
    if (Sim.OnFoot() && !Sim.Player().Defender())
    {
        FootKeys[3]=TEXT("2  /  3  /  4");
        FootText[3]=TEXT("Board as driver, gunner or commander nearby");
        FootText[4]=TEXT("Aim down sights");
        const bool Captain=Sim.Soldier().kit==Ambush::Kit::Thompson;
        FootKeys[7]=Captain?TEXT("THOMPSON"):TEXT("M1911A1");
        FootText[7]=Captain?TEXT("Hold to fire automatic bursts"):TEXT("Press once for each pistol shot");
        FootKeys[8]=TEXT("HOLD T");
        FootText[8]=*TrackHelp;
    }
    const TCHAR* TankKeys[]={TEXT("2  /  3  /  4"),TEXT("WASD  /  SPACE"),TEXT("HOLD T"),TEXT("WASD  /  SHIFT"),
        TEXT("LMB  /  B  /  G"),TEXT("O  /  RMB"),TEXT("F  /  X"),TEXT("E  /  HOLD LMB"),TEXT("J  /  MOUNTED"),
        TEXT("N  /  TAB  /  M"),TEXT("Y")};
    const TCHAR* TankText[]={TEXT("Driver   /   gunner   /   commander"),
        TEXT("Drive   /   brake. Mouse aims, RMB fires"),TEXT("Track out? Y to exit, T at the broken track"),
        TEXT("Aim   /   fine. Z zooms. RMB fires coax .30"),TEXT("Fire   /   change shell   /   aim at crew mark"),
        TEXT("Open or close hatch   /   binoculars when exposed"),TEXT("Mark a position   /   clear the mark"),
        TEXT("Mount or leave the .50 cal   /   fire"),TEXT("Mark   /   hold Shift for fine .50 aim"),
        TEXT("Paper map   /   instruments   /   sound"),TEXT("Climb out at a crawl, even from the .50")};
    for (int I=0;I<11;++I)
    {
        Label(Sim.OnFoot()?FootKeys[I]:TankKeys[I],X-330,Y-172+I*28.,12,Gold,false,true);
        Label(Sim.OnFoot()?FootText[I]:TankText[I],X-92,Y-172+I*28.,13,Ivory);
    }
    Label(TEXT("HOLD 5    First aid for yourself or an ally       O    Hatch       V    Watch after death"),
        X,Y+118,11,Gold,true,true);
    Label(CrewAI?TEXT("F5   Retry      F6   New layout      Every survivor must reach the checkpoint."):
        Sim.Bots?TEXT("F5   Retry      F6   New layout      N   Squad positions      One life each"):
        Sim.Drill?TEXT("F5   Retry     F6   New layout     F7   Infantry / driver / commander"):
        Sim.Player().Defender()?TEXT("Use cover. Anyone can operate the two stationary guns."):
        TEXT("Every survivor must cross. Bail out before destruction to continue on foot."),X,Y+149,13,Pale,true);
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
    using namespace Ambush;
    const auto& R=Sim.Raid;
    const auto& Me=Sim.Player();
    const bool Defense=Me.Defender();
    const bool Brief=R.Briefing();
    const bool Orders=Brief || (R.Deploying() && !Defense);
    const double X=W*.5-(Orders?161.:0.),Y=H*.5;
    const Color Paper(.62f,.562f,.38f), Lines(.12f,.187f,.087f,.46f), Track(.127f,.089f,.034f);
    const Color RedInk(.393f,.069f,.024f), BlueInk(.012f,.166f,.235f);
    const int Left=Brief?(R.ready-DeployTicks+99)/100:(R.ready+99)/100;
    if (Orders)
    {
        const bool Squad=Sim.Bots && Defense;
        const bool Crew=Sim.Bots && !Defense;
        const bool Driver=Me.station==0, Gunner=Me.station==1;
        const TCHAR* Station=Driver?TEXT("SHERMAN    /    DRIVER"):Gunner?TEXT("SHERMAN    /    GUNNER"):
            TEXT("SHERMAN    /    COMMANDER");
        Rect(0,0,W,H,Color(.008f,.017f,.014f));
        const double U=X+464.;
        Rect(U,Y-312,301,624,Panel);
        Rect(U,Y-312,301,4,Gold);
        const TCHAR* Names[]={TEXT("ANTI-TANK"),TEXT("ENGINEER"),TEXT("SCOUT")};
        const auto Job=R.feet[Me.Man()].specialty;
        const bool Scout=Job==Specialty::Scout;
        const bool Engineer=Job==Specialty::Engineer;
        Label(Defense?FString::Printf(TEXT("DEFENCE    /    %s"),Names[int(Job)]):FString(Crew?Station:TEXT("US ARMOR")),U+23,Y-272,13,Gold,false,true);
        Label(Brief?TEXT("Study the map"):TEXT("Stand by"),U+22,Y-226,26,Ivory);
        Label(FString::Printf(TEXT("0:%02d"),Left),U+21,Y-156,44,Gold,false,true);
        Rect(U+23,Y-103,255,4,Dark);
        Rect(U+23,Y-103,255.*(Brief?(R.ready-DeployTicks)/double(BriefTicks):R.ready/double(DeployTicks)),4,Gold);
        Label(Defense?TEXT("01    TAKE POSITION"):TEXT("01    ROUTE"),U+23,Y-60,12,Pale,false,true);
        Label(Squad?FString::Printf(TEXT("Otto    /    %s"),Names[int(R.feet[1].specialty)]):FString(Defense?TEXT("Find cover near the road."):Crew && !Driver?
            TEXT("Your driver follows the road."):TEXT("Follow the yellow signs.")),U+23,Y-30,15,Ivory);
        Label(Squad?FString::Printf(TEXT("Emil    /    %s"),Names[int(R.feet[2].specialty)]):FString(Defense?TEXT("Move for 15 s before the race."):Crew?
            (Driver?TEXT("Your crew covers you."):Gunner?TEXT("Watch for crew marks."):TEXT("Mark targets for your gunner.")):
            TEXT("Watch for mines in the ruts.")),U+23,Y-4,14,Ivory);
        Label(Defense?TEXT("02    HOLD FOR 3 MIN"):TEXT("02    CROSS IN 3 MIN"),U+23,Y+52,12,Pale,false,true);
        Label(Defense?TEXT("Stop the crew, even on foot."):TEXT("Every survivor must cross."),U+23,Y+82,15,Ivory);
        Label(Squad?TEXT("15 s to deploy. Stay hidden."):Defense?TEXT("The guns stay where they are."):TEXT("Ride together or go on foot."),U+23,Y+108,14,Ivory);
        Rect(U+23,Y+160,255,1,Lines);
        const TCHAR* Controls=Driver?TEXT("WASD  Drive     Space  Brake"):Gunner?
            TEXT("WASD  Aim    LMB  Fire    G  Align"):TEXT("F  Call shot     O  Hatch     E  .50");
        const TCHAR* KitOne=Scout?TEXT("B  Binoculars    LMB  Spot"):Engineer?TEXT("3  Mine    C  Crouch    X  Recover"):TEXT("1  Launcher     2  Rifle");
        const TCHAR* KitTwo=Scout?TEXT("Hold G in optics for one Stuka"):Engineer?TEXT("Hold LMB to set a mine"):TEXT("RMB  Shoulder     R  Reload");
        Label(Crew?Controls:Defense?KitOne:TEXT("2  Driver     3  Gun     4  Spotter"),U+23,Y+190,13,Pale);
        Label(Defense?KitTwo:(Driver || Gunner)?TEXT("RMB  Fire .30 cal"):TEXT("Y  Leave the Sherman"),U+23,Y+215,13,Pale);
        if (Squad || (Crew && !Driver)) Label(Squad?TEXT("F1  Cover   F2  Fall back   F3  Auto"):
            TEXT("F1  Stop or resume driving"),U+23,Y+240,12,Pale);
        Label(Sim.Bots && Brief?(Crew?TEXT("ENTER   SKIP BRIEFING"):TEXT("ENTER   DEPLOY NOW")):
            TEXT("ONE LIFE     /     H   HELP"),U+23,Y+274,12,Gold,false,true);
    }
    Rect(X-448,Y-312,896,624,Ink);
    Rect(X-448,Y-312,896,4,Gold);
    Rect(X-431,Y-244,862,478,Paper);
    Label(TEXT("ARDENNES    /    CONVOY ROAD"),X-410,Y-277,16,Ivory);
    Label(Orders?TEXT("FIELD ORDERS"):TEXT("N   FOLD MAP"),X+264,Y-277,12,Gold,false,true);
    const auto project=[&](Vec p) { return FVector2D(X+(p.x-70.)*3.44,Y+(p.y-55.)*3.44); };
    for (int i=-5;i<6;++i) Line(X+i*78,Y-244,X+i*78,Y+233,Lines,1.);
    for (int i=-3;i<4;++i) Line(X-431,Y+i*70,X+431,Y+i*70,Lines,1.);
    for (const auto& Obj:Sim.Land.objects)
    {
        if (Obj.broken || (!Obj.Tree() && Obj.kind!=Kind::Cottage && Obj.kind!=Kind::Logs)) continue;
        const FVector2D Dot=project(Obj.base);
        if (std::abs(Dot.X-X)>411. || std::abs(Dot.Y-Y)>220.) continue;
        if (Obj.Tree()) Rect(Dot.X-2,Dot.Y-2,5,5,Lines);
        else if (Obj.kind==Kind::Cottage) Rect(Dot.X-8,Dot.Y-7,16,14,Track);
        else
        {
            const Vec d=Direction(Obj.yaw)*7.;
            Line(Dot.X-d.x,Dot.Y-d.y,Dot.X+d.x,Dot.Y+d.y,Track,4.);
        }
    }
    // Show the whole road on the defence sheet with no origin or direction.
    const double From=Defense?-49.:StartRoad;
    for (int pass=0;pass<2;++pass)
        for (double s=From;s<=FinishRoad+(Defense?9.:0.);s+=2.)
        {
            const auto A=project(Lane(s)),B=project(Lane(s+2.));
            Line(A.X,A.Y,B.X,B.Y,pass?Ivory:Track,pass?8.:12.);
        }
    for (int i=0;i<23;++i)
    {
        const auto A=project({TrailX,Bend(TrailX)+i*4.});
        Line(A.X,A.Y,A.X,A.Y+7.,Track,2.);
    }
    if (!Defense)
    {
        for (double s=11.;s<FinishRoad;s+=47.)
        {
            const auto A=project(Lane(s));
            const Vec v=Lane(s+2.)-Lane(s);
            for (double sign:{-1.,1.})
            {
                const Vec D=Direction(std::atan2(v.y,v.x)+Pi+.67*sign);
                Line(A.X,A.Y,A.X+D.x*12.,A.Y+D.y*12.,Track,2.7);
            }
        }
        const auto Start=project(Route(StartRoad));
        Ring(Start.X,Start.Y,10.,Track,2.);
        Label(TEXT("START"),Start.X,Start.Y+32.,12,Track,true,true);
    }
    const auto Goal=project(Route(FinishRoad));
    Ring(Goal.X,Goal.Y,FinishRadius*3.44,RedInk,3.);
    Rect(Goal.X-59.,Goal.Y+29.,118.,26.,Dark);
    Label(TEXT("CHECKPOINT"),Goal.X,Goal.Y+41.,12,Ivory,true,true);
    // Collect the anchors first. Two gun crews can now start in the
    // same clearing, with several nearby spawns and orders to label.
    struct FMapTag
    {
        FVector2D Pin, Preferred, At;
        const TCHAR* Text;
        Color Fill;
        double Half;
    };
    TArray<FMapTag,TInlineAllocator<10>> Tags;
    const auto Tag=[&](FVector2D Pin,double DX,double DY,const TCHAR* Text,Color Fill,double Width) {
        const FVector2D P=Pin+FVector2D(DX,DY);
        Tags.Add(FMapTag{Pin,P,P,Text,Fill,Width*.5});
    };
    if (Defense)
    {
        for (int i=0;i<GunCount;++i)
        {
            const auto& Gun=Sim.War.units[FirstGun+i];
            if (!Gun.Up()) continue;
            const auto A=project(Gun.p);
            const auto Other=project(Sim.War.units[FirstGun+1-i].p);
            double Off=A.X<Other.X?-99.:99.;
            if (std::abs(A.X+Off-X)>388.) Off=-Off;
            Rect(A.X-6,A.Y-6,12,12,RedInk);
            Tag(A,Off,15.,TEXT("PAK 38"),RedInk,72.);
        }
        for (const auto& Item:R.mines) if (Item.active)
        {
            const auto A=project(Item.p);
            Ring(A.X,A.Y,5.,RedInk,3.);
        }
    }
    if (!Orders)
    {
        const auto Icon=[&](Vec Place,const TCHAR* Text,Color InkColor) {
            const auto A=project(Place);
            if (std::abs(A.X-X)>420. || std::abs(A.Y-Y)>218.) return;
            Ring(A.X,A.Y,9.,InkColor,3.);
            Tag(A,0.,-25.,Text,InkColor,84.);
        };
        if (Defense && R.launcher.rounds) Icon(R.launcher.p,TEXT("LAUNCHER"),BlueInk);
        if (R.air.Spent() && (!R.air.Incoming(R.ticks) || Defense))
            Icon(R.air.target,R.air.Incoming(R.ticks)?TEXT("STUKA"):TEXT("CRATER"),RedInk);
        if (Defense && R.Marked() && (!R.air.Incoming(R.ticks) || (R.spot-R.air.target).FlatSq()>16.))
            Icon(R.spot,TEXT("SIGHTING"),BlueInk);
    }
    // Only this team's actual spawns or current positions are annotated.
    for (int i=0;i<Capacity;++i)
    {
        const auto& Person=R.people[i];
        if (!Person.Alive() || Person.Defender()!=Defense || (!Person.OnFoot() && i!=Sim.Slot)) continue;
        const bool Self=i==Sim.Slot;
        const Vec Pos=Person.OnFoot()?Sim.War.units[Person.Man()].p:Sim.Tank.hull.position;
        const auto Point=project(Pos);
        const double U=Clamp(Point.X,X-413,X+413), V=Clamp(Point.Y,Y-222,Y+222);
        Ring(U,V,Self?8.:6.,Dark,5.);
        Ring(U,V,Self?8.:6.,Self?Cyan:Ivory,3.);
        if (Sim.Bots && Defense && !Self)
        {
            const auto& Ally=Sim.Bots->defenders[Person.Man()];
            const auto Post=project(Ally.position);
            const auto A=FVector2D(U,V);
            const bool Walking=(Post-A).Size()>29.;
            if (Walking)
            {
                for (double t=0.;t<1.;t+=.09)
                {
                    const auto Start=A+(Post-A)*t,End=A+(Post-A)*(t+.044);
                    Line(Start.X,Start.Y,End.X,End.Y,BlueInk,1.7);
                }
                Ring(Post.X,Post.Y,7.,BlueInk,3.);
            }
            const auto At=Walking?Post:A;
            Tag(At,0.,At.Y<Y?36.:-36.,Person.Man()==1?TEXT("OTTO"):TEXT("EMIL"),BlueInk,60.);
            continue;
        }
        if (Self && !Orders)
        {
            const Vec Look=Direction(Sim.Lens.Rotation.Yaw*Deg);
            Line(U,V,U+Look.x*25.,V+Look.y*25.,Dark,5.);
            Line(U,V,U+Look.x*25.,V+Look.y*25.,Cyan,3.);
        }
        const double dy=V<Y-190. || (V>=Y && V<Y+190.)?33.:-33.;
        const TCHAR* Name=Self?(Orders && Defense?TEXT("YOUR SPAWN"):TEXT("YOU")):Orders?TEXT("SPAWN"):TEXT("ALLY");
        Tag(FVector2D(U,V),0.,dy,Name,Self?BlueInk:Dark,Self && Orders && Defense?104.:60.);
    }
    if (!Defense && Me.OnFoot() && Sim.War.health)
    {
        const auto Hull=project(Sim.Tank.hull.position);
        if (std::abs(Hull.X-X)<409. && std::abs(Hull.Y-Y)<212.) Rect(Hull.X-7,Hull.Y-5,14,10,BlueInk);
    }
    // Search near each preferred position. Reserve the checkpoint, all
    // pins and earlier labels. Draw the lines first so text stays legible.
    const auto Origin=project(Route(StartRoad));
    for (int i=0;i<Tags.Num();++i)
    {
        auto& Item=Tags[i];
        const double Half=Item.Half;
        double Best=1.e9;
        for (double Row:{0.,-30.,30.,-60.,60.,-90.,90.,-120.,120.})
            for (double Column:{0.,-1.,1.,-2.,2.})
            {
                const double U=Clamp(Item.Preferred.X+Column*(Half+46.),X-421.+Half,X+421.-Half);
                const double V=Clamp(Item.Preferred.Y+Row,Y-225.,Y+215.);
                const double Cost=Square(U-Item.Preferred.X)+Square(V-Item.Preferred.Y);
                if (Cost>=Best) continue;
                if (std::abs(U-Goal.X)<Half+64. && std::abs(V-Goal.Y-41.)<29.) continue;
                if (std::abs(U-Goal.X)<Half+32. && std::abs(V-Goal.Y)<43.) continue;
                if (!Defense && std::abs(U-Origin.X)<Half+31. && std::abs(V-Origin.Y-32.)<24.) continue;
                bool Free=true;
                for (int k=0;k<Tags.Num();++k)
                {
                    const auto& Other=Tags[k];
                    if ((std::abs(U-Other.Pin.X)<Half+12. && std::abs(V-Other.Pin.Y)<24.) ||
                        (k<i && std::abs(U-Other.At.X)<Half+Other.Half+6. && std::abs(V-Other.At.Y)<28.))
                    {
                        Free=false;
                        break;
                    }
                }
                if (Free) { Item.At=FVector2D(U,V); Best=Cost; }
            }
        const auto Start=Item.Pin+(Item.At-Item.Pin).GetSafeNormal()*7.;
        Line(Start.X,Start.Y,Item.At.X,Item.At.Y,Item.Fill,2.);
    }
    for (const auto& Item:Tags)
    {
        Rect(Item.At.X-Item.Half,Item.At.Y-11.,Item.Half*2.,22.,Item.Fill);
        Label(Item.Text,Item.At.X,Item.At.Y,11,Ivory,true,true);
    }
    Label(Defense?TEXT("Red squares   Pak 38       /       Dashes   Forest trail       /       Blue   Your position"):
        TEXT("Arrows   Sherman route       /       Dashes   Forest trail       /       Red circle   Checkpoint"),X,Y+271,14,Ivory,true);
}
}
