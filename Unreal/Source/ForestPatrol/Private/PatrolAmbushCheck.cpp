#include "PatrolRuntime.h"
#include "PatrolMode.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "InputCoreTypes.h"
#include "GameFramework/PlayerController.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

using namespace Patrol;
using namespace Patrol::Ambush;

// Offline camera and animation pass, completely disconnected from online play.
// Exercises the same procedural meshes, camera transforms and instrument masks.
bool FPatrolRuntime::AmbushStudy()
{
#if WITH_EDITOR
    if (!TestTicks && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return true;
#endif
    ++TestTicks;
    const int Stage=TestTicks/19;
    const int FrameNumber=TestTicks%19;
    if (Stage==0 && FrameNumber==14) Capture(TEXT("A00-Title.png"));
    if (Stage==1 && !FrameNumber)
    {
        Ambushing=Host=true;
        Open(EPanel::Lobby);
        Mission=Mission::Ambush;
        Reset();
        Match Local(Land,Tank,War);
        Local.Init(451328);
        for (int I=0;I<4;++I) Local.Join();
        Raid=Local.state;
        Invite=TEXT("TEST-PLAY");
        Slot=0;
    }
    if (Stage==1 && FrameNumber==13) Capture(TEXT("A01-Lobby.png"));
    if (Stage==2 && !FrameNumber)
    {
        Open(EPanel::Game);
        Raid.active=true;
        Raid.ticks=1950;
        War.outcome=Outcome::Fighting;
        Slot=1;
        FootInput={0.,0.,Soldier().yaw,Soldier().pitch};
        StanceEye=Soldier().EyeHeight();
        ChooseCamera();
    }
    if (Stage>=2 && Stage<12)
    {
        auto& B=Raid.feet[0];
        B.kit=Stage<4?Kit::Launcher:Stage<6?Kit::Rifle:Stage<8?Kit::Mine:Stage<10?Kit::Launcher:Kit::Rifle;
        AimBlend=B.ads=Stage==3 || Stage==5 || Stage==9 ? 1. : 0.;
        B.stance=Stage==6 || Stage==7 ? Stance::Crouch : Stance::Stand;
        B.gun=Stage==8 || Stage==9 ? 0 : -1;
        B.task=Stage==7?Task::Plant:Stage==10?Task::Reload:Task::None;
        B.remaining=B.Duration()*.69;
        StanceEye=B.EyeHeight();
        Chart=Stage==11;
        if (FrameNumber==13)
        {
            const TCHAR* Frames[]={TEXT("A02-Launcher.png"),TEXT("A03-Sight.png"),TEXT("A04-Rifle.png"),TEXT("A05-Irons.png"),
                TEXT("A06-Mine.png"),TEXT("A07-Planting.png"),TEXT("A08-Breech.png"),TEXT("A09-Pak.png"),
                TEXT("A10-Reload.png"),TEXT("A11-Map.png")};
            Capture(Frames[Stage-2]);
        }
    }
    if (Stage==12 && !FrameNumber)
    {
        Chart=false;
        Slot=0;
        Raid.people[2].dead=true;
        Raid.bodies=2;
        ChooseCamera();
    }
    if (Stage==12 && FrameNumber==14) Capture(TEXT("A12-Driver.png"));
    if (Stage>=13 && Stage<=18)
    {
        auto& Person=Raid.people[0];
        const double T=Clamp((Stage-13)*.172+.017+FrameNumber*.0085);
        Person.next=1;
        Person.transfer=(1.-T)*ClearSeconds;
        SeatStart=NetTime;
        SeatOffset=T;
        if (Stage==13 && !FrameNumber) ChooseCamera();
        if (FrameNumber==10)
        {
            const FString Name=FString::Printf(TEXT("A%02d-Clear.png"),Stage);
            Capture(*Name);
        }
    }
    if (Stage==19 && !FrameNumber)
    {
        Raid.people[0]={0,1};
        Raid.bodies=0;
        Tank.Place(Route(361.),RouteHeading(361.));
        ChooseCamera();
    }
    if (Stage==19 && FrameNumber==13) Capture(TEXT("A19-Gunner.png"));
    if (Stage==20 && !FrameNumber) { Raid.people[0]={0,2}; War.hatchOpen=true; War.hatch=1.; ChooseCamera(); }
    if (Stage==20 && FrameNumber==13) Capture(TEXT("A20-Finish.png"));
    if (Stage==21 && !FrameNumber) { Raid.people[0].dead=true; ChooseCamera(); }
    if (Stage==21 && FrameNumber==13) Capture(TEXT("A21-Death.png"));
    if (Stage==22 && !FrameNumber)
    {
        Raid.result=Ambush::Result::Time;
        War.outcome=Outcome::Lost;
    }
    if (Stage==22 && FrameNumber==13) Capture(TEXT("A22-Outcome.png"));
    if (Stage==23 && !FrameNumber)
    {
        Raid.result=Ambush::Result::Playing;
        Raid.people[0].dead=false;
        War.outcome=Outcome::Fighting;
        War.mg.state=MountState::Manned;
        War.mg.bearing=.015;
        War.mg.elevation=-.063;
        ChooseCamera();
    }
    if (Stage==23 || Stage==24)
    {
        if (Stage==23 && FrameNumber==4) Capture(TEXT("M2-Irons.png"));
        if (FrameNumber==6)
        {
            War.mg.interval=0.;
            Tank.events.clear();
            War.OperateMG(Land,Tank,{War.mg.bearing,War.mg.elevation,true});
            for (const auto& E:Tank.events) ProcessEvent(E);
            Expect(Scenery.HasBeltTrace(),TEXT("mounted .50 launches a visible streak"));
        }
        if (FrameNumber==(Stage==23?9:11)) Capture(Stage==23?TEXT("A23-Tracer.png"):TEXT("A24-Burst.png"));
    }
    if (Stage==25 && !FrameNumber)
    {
        War.mg={};
        War.hatchOpen=false;
        War.hatch=0.;
        Tank.Place(Route(StartRoad),RouteHeading(StartRoad));
        Raid.ready=ReadyTicks-10;
        Raid.ticks=0;
        Slot=1;
        ChooseCamera();
    }
    if (Stage==25 && FrameNumber==13) Capture(TEXT("A25-DefenderBrief.png"));
    if (Stage==26 && !FrameNumber) { Slot=0; ChooseCamera(); }
    if (Stage==26 && FrameNumber==13) Capture(TEXT("A26-CrewBrief.png"));
    if (Stage==27 && !FrameNumber) { Raid.ready=DeployTicks-20; Slot=1; ChooseCamera(); }
    if (Stage==27 && FrameNumber==13) Capture(TEXT("A27-Deploy.png"));
    if (Stage==28 && !FrameNumber)
    {
        Raid.ready=0;
        Tank.Place(Route(74.),RouteHeading(74.));
        War.hatchOpen=true;
        War.hatch=1.;
        auto& B=Raid.feet[0];
        auto& Man=War.units[0];
        const Vec P=Tank.hull.Point({-4.,4.8,0.});
        Man.p=Surface(P.x,P.y);
        const Vec V=War.CommanderEye(Tank)-FootEye(Man,B);
        FootInput={0.,0.,B.yaw=std::atan2(V.y,V.x),B.pitch=std::atan2(V.z-.6,std::sqrt(V.FlatSq()))};
        B.kit=Kit::Rifle;
        Chart=false;
        ChooseCamera();
    }
    if (Stage==28 && FrameNumber==14) Capture(TEXT("A28-Exposed.png"));
    if (Stage==29 && !FrameNumber)
    {
        Tank.events.clear();
        const Vec Eye=FootEye(War.units[0],Raid.feet[0]);
        const Vec Shot=War.CommanderEye(Tank)-Eye;
        War.RifleShot(Land,Tank,0,Eye,Shot*(1./Shot.Length()));
        Expect(!War.commanderAlive && War.hatchOpen,TEXT("observer stays visible after hit"));
        for (const auto& E:Tank.events) ProcessEvent(E);
    }
    if (Stage==29 && FrameNumber==6) Capture(TEXT("A29-Impact.png"));
    if (Stage==33 && FrameNumber==15) Capture(TEXT("A33-Fallen.png"));
    if (Stage==34 && !FrameNumber)
    {
        Raid.result=Ambush::Result::Destroyed;
        War.health=0;
        War.outcome=Outcome::Lost;
        DeathTime=0.;
        ProcessEvent({EventType::CrewLost,Tank.hull.Point({0.,0.,1.2}),-1,0.,33});
    }
    if (Stage==35 && FrameNumber==13) Capture(TEXT("A35-Victory.png"));
    if (Stage==36 && !FrameNumber) DeathTime=DebriefDelay;
    if (Stage==36 && FrameNumber==13) Capture(TEXT("A36-Score.png"));
    if (Stage>36) { TestReport(true,TEXT("views complete")); return false; }
    return true;
}

bool FPatrolRuntime::AmbushCheck(APlayerController& PC)
{
#if WITH_EDITOR
    if (TestRole==TEXT("Replay")) return ReplayCheck(PC);
    if (TestRole==TEXT("Figures") && FParse::Param(FCommandLine::Get(),TEXT("RocketSequence")))
    {
        if (!TestTicks && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return true;
        return RocketCheck(PC);
    }
    if (TestRole==TEXT("Figures") && FParse::Param(FCommandLine::Get(),TEXT("BlastSequence")))
    {
        if (!TestTicks && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return true;
        return BlastCheck(PC);
    }
#endif
    if (Studying()) return TestRole==TEXT("Figures") ? FigureCheck() : AmbushStudy();
    if (TestRole==TEXT("Modes") || (AdminBuild && TestRole==TEXT("Practice"))) return PracticeCheck(PC);
    if (TestRole==TEXT("Squad") || TestRole==TEXT("Roles")) return SquadCheck(PC);
    // The test only drives normal clients. It has no server-side commands,
    // coordinate overrides or privileged API, even on the loopback server.
    const double Now=FPlatformTime::Seconds();
    int Count=0,Index=-1;
    FParse::Value(FCommandLine::Get(),TEXT("PatrolPlayers="),Count);
    FParse::Value(FCommandLine::Get(),TEXT("PatrolIndex="),Index);
    const bool Duo=Count==2;
    auto Done=[&](bool Good,const FString& Why)
    {
        const FString Status=FString::Printf(TEXT("%s slot=%d members=%d step=%d tick=%d result=%d flags=%d %s"),
            *Why,Slot,Count,TestStep,Raid.ticks,int(Raid.result),TestFlags,*Alert);
        if (Remote) HangUp();
        TestReport(Good,Status);
        return false;
    };
    auto StepTo=[&](int Stage) { TestStep=Stage; TestStamp=Now; };
    if ((!Duo && Count!=6) || Index<0 || Index>=Count ||
        (!LocalPort && !FParse::Param(FCommandLine::Get(),TEXT("PatrolLiveCheck"))))
        return Done(false,TEXT("unknown check arguments"));
    if (Now-TestStart>195.) return Done(false,TEXT("timeout"));
    if (!TestStep)
    {
        if (++TestTicks<16) return true;
        if (!Index) { Activate(PC,0); Activate(PC,1); }
        else
        {
            FParse::Value(FCommandLine::Get(),TEXT("PatrolInvite="),JoinText);
            if (JoinText.Len()!=9 || JoinText[4]!='-') return Done(false,TEXT("invalid test code"));
            Activate(PC,2);
            Activate(PC,0);
        }
        StepTo(1);
        return true;
    }
    if (Page==EPanel::Home) return Done(false,TEXT("could not join or disconnected"));
    if (!HasFrame) return true;
    if (!Ambushing) return Done(false,TEXT("wrong mode"));
    if (TestStep==1 && Page==EPanel::Lobby)
    {
        const int Job[]={0,3,1,4,2,5};
        Expect(Remote && Invite.Len()==9 && Slot==Index && Player().role==Job[Index],
            TEXT("room code, lobby order and side assignment"));
        FFileHelper::SaveStringToFile(Invite,*(FPaths::ProjectSavedDir()/TEXT("PatrolInvite.txt")));
        StepTo(2);
    }
    if (TestStep==2)
    {
        if (Page==EPanel::Lobby)
        {
            if (Raid.Count(true)+Raid.Count(false)<Count) TestStamp=Now;
            else
            {
                if (!(TestFlags&1)) { TestFlags|=1; Capture(TEXT("Ambush-Lobby.png")); }
                if (Host && Now-TestStamp>1.1) { Activate(PC,0); TestStamp=Now; }
            }
            return true;
        }
        Expect(Raid.ready>0 && Raid.Seconds()==180 && Raid.Count(true)==Count/2 && Raid.Count(false)==Count/2,
            TEXT("both sides enter a full three-minute game together"));
        Expect(OnFoot()?Mode==EPatrolView::Foot:int(Mode)==Player().station+1,TEXT("forced station or infantry view"));
        StepTo(3);
    }
    if (TestStep==3 && Raid.ready)
    {
        if (Raid.Briefing() && Raid.ready<4300 && !(TestFlags&4))
        {
            TestFlags|=4;
            Expect(OnFoot()?Tank.hull.position.x<MinX:!War.units[FirstGun].Up(),TEXT("briefing omits opposing locations"));
            Capture(TEXT("Ambush-Briefing.png"));
        }
        if (Raid.ready<280 && !(TestFlags&2)) { TestFlags|=2; Capture(TEXT("Ambush-Ready.png")); }
        return true;
    }
    if (TestStep==3)
    {
        TestFlags=0;
        StepTo(4);
    }
    if (TestStep==4 && Raid.Finished())
    {
        Expect(Host==(Index==1) && Raid.result==Ambush::Result::NoCrew,TEXT("defenders win after last crew loss, host migrates"));
        Expect(WatchingFinish(),TEXT("victory stays on the last battlefield view"));
        Capture(TEXT("Ambush-Win.png"));
        TestFlags=0;
        StepTo(5);
        return true;
    }
    if (TestStep==5)
    {
        if (Page==EPanel::Lobby)
        {
            Expect(!Raid.active && Player().Alive() && Player().Defender() && !Raid.Ready(),TEXT("host can reopen a lobby after the round"));
            Expect(TestFlags==1 && !Replay.Available() && !Playback,TEXT("network replay cleared when the lobby reopens"));
            return Done(true,TEXT("lobby recovered"));
        }
        if (Replay.Playing() && !TestFlags && Replay.Progress()>.06)
        {
            TestFlags=1;
            Expect(Raid.Finished() && Raid.result==Ambush::Result::NoCrew,TEXT("network result stays locked during replay"));
            Capture(TEXT("Ambush-Replay.png"));
        }
        // The host skips while other viewers are playing. Everyone must
        // receive the new lobby, including clients still watching the clip.
        if (!TestFlags && Now-TestStamp>12.) return Done(false,TEXT("no online replay"));
        if (Host && TestFlags && WatchingFinish() && Now-TestStamp>3.4) TestKey(PC,EKeys::M,true);
        if (!WatchingFinish() && PC.IsInputKeyDown(EKeys::M)) TestKey(PC,EKeys::M,false);
        if (Host && Now-TestStamp>4.4 && DeathTime>=DebriefDelay) { Activate(PC,0); TestStamp=Now; }
        return true;
    }
    if (Page!=EPanel::Game || Mode==EPatrolView::Overhead || Paused || Out())
        return Done(false,TEXT("unexpected state"));
    const double T=Raid.ticks*.01;
    auto Key=[&](FKey K,bool Down) {
        if (PC.IsInputKeyDown(K)!=Down) TestKey(PC,K,Down);
    };
    auto Tap=[&](FKey K,int Flag,bool Active)
    {
        if (Active && !(TestFlags&Flag)) { TestFlags|=Flag; TestKey(PC,K,true); }
        else if (TestFlags&Flag) Key(K,false);
    };
    auto Image=[&](int Flag,bool Active,const TCHAR* File)
    {
        if (Active && !(TestFlags&Flag)) { TestFlags|=Flag; Capture(File); }
    };
    if (Index==0)
    {
        Tap(EKeys::One,1,T>.16);
        Tap(EKeys::V,2,T>.39);
        Key(EKeys::W,T>.47 && T<3.06);
        Key(EKeys::SpaceBar,T>=3.06 && T<4.25);
        Image(4,T>2.,TEXT("Ambush-Driver.png"));
        if (T>4.5 && !(TestFlags&8))
        {
            TestFlags|=8;
            Expect(Mode==EPatrolView::Driver && Tank.hull.distance>2. && Tank.hull.distance<22.,
                TEXT("movement and brake, overhead and free look locked out"));
        }
        if (Raid.Blocked(1)) TestFlags|=16;
        Tap(EKeys::Three,32,T>6.15 && (Duo || Raid.Blocked(1)));
        if (MovingSeat())
        {
            if (Mode!=EPatrolView::Interior || Can(Seat::Driver) || Can(Seat::Gunner))
                return Done(false,TEXT("seat change did not release controls"));
            if (FParse::Param(FCommandLine::Get(),TEXT("PatrolFrameTrace")))
                TestLog+=FString::Printf(TEXT("Transfer tick %d, time %.4f, serial %u, progress %.3f, flags %d, clearing %d\n"),
                    Raid.ticks,Now-TestStamp,Latest.serial,SeatProgress(),TestFlags,int(Clearing()));
            Image(64,SeatProgress()>.26,TEXT("Ambush-Reach.png"));
            Image(128,SeatProgress()>.51,TEXT("Ambush-Pull.png"));
            Image(256,SeatProgress()>.79,TEXT("Ambush-Clear.png"));
            if (Clearing() && Exerted) TestFlags|=512;
        }
        if (Can(Seat::Gunner) && T>6.2)
        {
            if (!(TestFlags&1024))
            {
                Expect(T>=(Duo?7.91:11.51) && !Raid.Blocked(1) && Mode==EPatrolView::Gunner,
                    TEXT("server unlocks the destination only after the complete change"));
                Expect(Duo ? !(TestFlags&528) : (TestFlags&528)==528,TEXT("body removal and exertion only at occupied casualty station"));
            }
            Image(1024,true,TEXT("Ambush-Takeover.png"));
            Tap(EKeys::F,2048,T>12.35);
        }
        if (T>15.8 && Raid.Count(false)==1 && (Tank.gun.shots>=(Duo?1:2) || T>20.))
        {
            Expect((TestFlags&3564)==3564 && Tank.gun.shots>=(Duo?1:2),
                TEXT("survivor takes over the 75 mm and fires"));
            Expect(Raid.used==0,TEXT("defender mine positions stay private"));
            return Done(true,TEXT("driver left"));
        }
    }
    else if (Index==1)
    {
        if (T<3.4) Tap(EKeys::F,1,T>.24);
        const auto& B=Soldier();
        if (B.gun>=0) TestFlags|=2;
        Key(EKeys::RightMouseButton,(T>1.65 && T<3.25) || (T>7.6 && T<9.65));
        Key(EKeys::Up,(T>1.7 && T<2.39) || (T>7.6 && T<8.6));
        Image(4,B.gun>=0 && AimBlend>.89,TEXT("Ambush-FieldGun.png"));
        if (T<6.) Tap(EKeys::LeftMouseButton,8,T>2.6 && B.gun>=0);
        if (War.units[FirstGun].reload>0.) TestFlags|=16;
        if (T>3.4) Tap(EKeys::F,32,true);
        Tap(EKeys::Two,64,T>4.8 && B.gun<0);
        Image(128,T>5.75 && B.kit==Kit::Rifle,TEXT("Ambush-Rifle.png"));
        if (T>=6. && T<7.32) Tap(EKeys::LeftMouseButton,256,true);
        if (B.rounds<Magazine) TestFlags|=512;
        Tap(EKeys::One,1024,T>7.37);
        if (T>7.32)
        {
            Image(2048,B.kit==Kit::Launcher && AimBlend>.94,TEXT("Ambush-Rocket.png"));
            Tap(EKeys::LeftMouseButton,4096,T>8.78 && B.kit==Kit::Launcher && B.ads>.93);
            Tap(EKeys::R,65536,B.rockets==2 && T>9.57);
            Image(131072,B.task==Task::Reload && T>10.4,TEXT("Ambush-Reload.png"));
        }
        Tap(EKeys::N,8192,T>12.5);
        Image(16384,Chart && T>12.75,TEXT("Ambush-Chart.png"));
        if (T>13.9 && !(TestFlags&32768))
        {
            Expect((TestFlags&8191)==8191 && (TestFlags&196608)==196608 && B.rockets==2,
                TEXT("man Pak 38, fire, leave, fire rifle and reload the only launcher"));
            Expect(Duo || (Raid.used && Raid.mines[0].active),TEXT("see engineer mine on defender chart"));
            Expect(Tank.hull.distance>2. && Tank.gun.shots>0,TEXT("shared Sherman movement and main gun"));
            TestFlags|=32768;
        }
    }
    else if (Index==2)
    {
        Key(EKeys::S,T>.1 && T<1.36);
        Tap(EKeys::F,1,T>1.61);
        Image(2,T>2. && Tank.gun.shots>0,TEXT("Ambush-Hit.png"));
        if (T>5.08)
        {
            Expect(Tank.gun.shots==1 && Tank.gun.elevation<-.025,TEXT("WASD lays and fires main gun"));
            return Done(true,TEXT("gunner left during round"));
        }
    }
    else if (Index==3)
    {
        const auto& B=Soldier();
        // The battery can be on either shoulder. Strafe into the lane,
        // away from the solid gun shield alongside the starting position.
        const Vec Away=War.units[Player().Man()].p-War.units[FirstGun+1].p;
        const bool Right=Away.Dot(Direction(B.yaw).Right())>0.;
        Key(EKeys::D,Right && T>.32 && T<1.49);
        Key(EKeys::A,!Right && T>.32 && T<1.49);
        Tap(EKeys::Three,1,T>1.85);
        if (B.stance==Stance::Stand) Tap(EKeys::C,2,T>3.03);
        else Key(EKeys::C,false);
        Key(EKeys::LeftMouseButton,T>3.55 && T<8.28 && !Raid.used);
        Image(4,B.task==Task::Plant,TEXT("Ambush-Mine.png"));
        if (Raid.used && Raid.mines[0].active) TestFlags|=8;
        if (T>9.2 && !(TestFlags&16))
        {
            Expect(!B.rockets && B.specialty==Specialty::Engineer && (TestFlags&15)==15,
                TEXT("engineer kneels away from the carriage and plants a mine"));
            Expect(B.travel>.14,TEXT("walking on foot"));
            TestFlags|=16;
        }
    }
    else if (Index==4)
    {
        Tap(EKeys::O,1,T>.3);
        Tap(EKeys::E,2,War.Outside() && T>1.51);
        Key(EKeys::F,War.mg.Manned() && T<7.65);
        if (War.mg.Manned() && War.mg.rounds<98 && Scenery.HasBeltTrace())
            Image(4,true,TEXT("Ambush-Fifty.png"));
        if (T>8.) Tap(EKeys::O,8,true);
        if (T>13.26)
        {
            Expect((TestFlags&15)==15 && War.mg.rounds<95 && !War.Exposed() && !War.mg.Busy(),
                TEXT("commander hatch, manned gun, .50 tracers, dismount and cover"));
            return Done(true,TEXT("commander left during round"));
        }
    }
    else
    {
        Tap(EKeys::Two,1,T>.16);
        Key(EKeys::Q,T>1.2 && T<2.94);
        Image(2,Soldier().lean<-.2,TEXT("Ambush-Lean.png"));
        Tap(EKeys::Z,4,T>3.2);
        Key(EKeys::RightMouseButton,T>3.74 && T<5.54);
        Image(8,AimBlend>.96 && Soldier().stance==Stance::Prone,TEXT("Ambush-Prone.png"));
        Tap(EKeys::C,16,T>6.2);
        if (T>7.5 && !(TestFlags&32))
        {
            Expect((TestFlags&31)==31 && Soldier().stance==Stance::Crouch && Soldier().kit==Kit::MP40,
                TEXT("scout MP 40, lean, prone, sights and kneeling"));
            TestFlags|=32;
        }
        Tap(EKeys::B,64,T>8.);
        Image(128,AimBlend>.95 && Soldier().Optics(),TEXT("Ambush-Scout.png"));
        if (T>10. && !(TestFlags&256))
        {
            Expect((TestFlags&192)==192 && Soldier().Optics(),TEXT("shared scout binoculars"));
            TestFlags|=256;
        }
    }
    return true;
}

bool FPatrolRuntime::PracticeCheck(APlayerController& PC)
{
#if WITH_EDITOR
    if (!TestTicks && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return true;
#endif
    const int T=++TestTicks;
    const auto Press=[&](int At,FKey Key,int Frames=1)
    {
        if (T==At || T==At+Frames) TestKey(PC,Key,T==At);
    };
    if (T==12)
    {
        const auto Home=Buttons();
        Expect(Page==EPanel::Home && Home.Num()==(AdminBuild?5:4) &&
            Home[0].Label==TEXT("Ambush") && Home[1].Label==TEXT("Forest Patrol") &&
            Home[2].Label==TEXT("Join crew") && Home.Last().Label==TEXT("Exit game") &&
            (!AdminBuild || Home[3].Label==TEXT("Training")),TEXT("home choices match the distribution"));
        Capture(AdminBuild?TEXT("Admin-Home.png"):TEXT("Desktop-Home.png"));
    }
    if (!AdminBuild)
    {
        if (T==17)
        {
            Play(Mission::Range);
            Play(Mission::Contact);
            StartPractice();
            Expect(Page==EPanel::Home && !Drill,TEXT("cannot enter a training mission in public play"));
        }
        Press(20,EKeys::Down);
        Press(24,EKeys::Enter);
        if (T==29)
        {
            Expect(Page==EPanel::PatrolMenu && Buttons().Num()==4,TEXT("solo, online and LAN patrol"));
            Capture(TEXT("Desktop-Patrol.png"));
        }
        Press(33,EKeys::Enter);
        if (T==39)
        {
            Expect(Page==EPanel::Game && Mission==Mission::Patrol && War.count==7 && !Drill,TEXT("full patrol from home"));
            GoHome(PC);
        }
        Press(45,EKeys::Enter);
        if (T==50)
        {
            Expect(Page==EPanel::AmbushMenu && Buttons().Num()==3,TEXT("computer and online ambush"));
            Capture(TEXT("Desktop-Ambush.png"));
        }
        Press(55,EKeys::Enter);
        Press(60,EKeys::Enter);
        Press(65,EKeys::F7);
        if (T==70)
        {
            Expect(Page==EPanel::Game && Mission==Mission::Ambush && Bots && Raid.Briefing() &&
                Player().Defender(),TEXT("F7 cannot leave the computer match for a drill"));
            GoHome(PC);
            Activate(PC,2);
            Expect(Page==EPanel::Join,TEXT("one join screen for both game modes"));
            Capture(TEXT("Desktop-Join.png"));
        }
        Press(76,EKeys::Escape);
        if (T==80)
        {
            Expect(Page==EPanel::Home && Menu==2,TEXT("escape focuses Join crew again"));
            TestReport(true,TEXT("public desktop modes complete"));
            return false;
        }
        return true;
    }
    if (T==18)
    {
        Activate(PC,3);
        Expect(Page==EPanel::Training && Buttons().Num()==5,TEXT("local testing menu"));
        Activate(PC,0);
        Expect(Page==EPanel::Game && Mission==Mission::Contact && War.count==1,TEXT("First Contact"));
        GoHome(PC);
        Activate(PC,3);
        Activate(PC,1);
        Expect(Page==EPanel::Game && Mission==Mission::Range && !War.Active(),TEXT("practice range"));
        GoHome(PC);
        Activate(PC,3);
        Activate(PC,3);
        Expect(Drill && !Bots && Drill->crewRole==0 && War.damage,TEXT("direct track repair drill"));
        GoHome(PC);
        Activate(PC,3);
    }
    Press(25,EKeys::Down);
    Press(30,EKeys::Down);
    if (T==36) Capture(TEXT("Practice-Menu.png"));
    Press(41,EKeys::Enter);
    if (T>=48 && T<713 && (!Drill || Online || Remote || !OnFoot() || Mode!=EPatrolView::Foot))
    {
        TestReport(false,TEXT("failed to start offline on foot"));
        return false;
    }
    if (T==56)
    {
        CheckAim.bearing=Drill->seed;
        CheckAim.elevation=War.units[FirstGun].road;
        Expect(Raid.Fighting() && Raid.NearGun(War,0)==0,TEXT("practice starts beside first Pak 38"));
        Capture(TEXT("Practice-Spawn.png"));
    }
    Press(65,EKeys::V);
    Press(72,EKeys::RightMouseButton,63);
    if (T==116)
    {
        // A hit on the driver makes the commander duck inside to take
        // over. Check the initial sight picture before firing the rocket.
        Expect(Drill->hold && Tank.hull.distance==0. && War.Outside(),
               TEXT("parked target with exposed commander before the shot"));
        Capture(TEXT("Practice-Sight.png"));
    }
    Press(121,EKeys::LeftMouseButton);
    Press(152,EKeys::R);
    if (T==176)
    {
        Expect(Drill->hold && Tank.hull.distance==0.,TEXT("target stays parked after the shot"));
        Expect(War.Outside() || Raid.people[0].dead || Raid.people[Practice::Observer].dead,
               TEXT("commander stays exposed unless a crewman is hit"));
        Expect(Soldier().task==Task::Reload && Soldier().rockets==2,TEXT("shoulder, fire and reload"));
        Capture(TEXT("Practice-Reload.png"));
    }
    Press(185,EKeys::F5);
    if (T==195)
    {
        Expect(Drill->seed==CheckAim.bearing && War.units[FirstGun].road==CheckAim.elevation,
               TEXT("F5 restores the same position"));
        Expect(Soldier().rockets==RocketCount && Soldier().loaded && !Drill->hold && Raid.ticks<30,
               TEXT("F5 resets the clock, ammunition and target"));
    }
    Press(198,EKeys::F);
    Press(286,EKeys::RightMouseButton,69);
    if (T==322)
    {
        Expect(Soldier().gun==0 && AimBlend>.95,TEXT("man the Pak 38 and use the sight"));
        Capture(TEXT("Practice-Gun.png"));
    }
    Press(330,EKeys::LeftMouseButton);
    if (T==357) Expect(War.units[FirstGun].shots==1 && Tank.hull.distance>.1,TEXT("fire Pak 38 on moving Sherman"));
    Press(365,EKeys::F6);
    if (T==378)
        Expect(Drill->seed!=CheckAim.bearing && War.units[FirstGun].road!=CheckAim.elevation && Soldier().gun<0,
               TEXT("F6 changes position and leaves field gun"));
    Press(386,EKeys::Two);
    Press(437,EKeys::RightMouseButton,75);
    if (T==479) Capture(TEXT("Practice-Rifle.png"));
    Press(486,EKeys::LeftMouseButton);
    Press(518,EKeys::C);
    Press(529,EKeys::Three);
    Press(578,EKeys::LeftMouseButton,58);
    if (T==619)
    {
        Expect(Soldier().stance==Stance::Crouch && Soldier().rounds==4 && Soldier().kit==Kit::Mine,TEXT("aim rifle and switch to mines"));
        Capture(TEXT("Practice-Mine.png"));
    }
    Press(648,EKeys::H);
    if (T==659)
    {
        Expect(Paused && !Online,TEXT("practice can be paused"));
        TestFlags=Raid.ticks;
        Capture(TEXT("Practice-Help.png"));
    }
    if (T==676) Expect(TestFlags==Raid.ticks,TEXT("pause stops clock and tank"));
    Press(679,EKeys::R);
    if (T==683) Expect(Paused && TestFlags==Raid.ticks,TEXT("R leaves practice paused on the same mission"));
    Press(691,EKeys::H);
    Press(716,EKeys::F7);
    if (T==730)
    {
        Expect(Drill && Raid.Can(Slot,0) && (War.damage&TrackFault),TEXT("F7 enters driver recovery practice"));
        Capture(TEXT("Practice-Disabled.png"));
    }
    Press(736,EKeys::Y);
    if (T==787) Capture(TEXT("Practice-Bail.png"));
    if (T==870)
    {
        Expect(OnFoot() && Soldier().kit==Kit::Pistol && Soldier().support==Support::Deck &&
            !War.BesideTrack(Tank,War.units[Player().Man()].p),TEXT("driver emerges on top via the hull hatch"));
        Capture(TEXT("Practice-Pistol.png"));
    }
    Press(875,EKeys::LeftMouseButton);
    // Hold the movement key through the reload until the driver steps off
    // the deck, then release it in the air. Give landing a fixed deadline.
    if (T==879) TestKey(PC,EKeys::A,true);
    if (T>879 && T<=989 && (Soldier().support!=Support::Deck || T==989) && PC.IsInputKeyDown(EKeys::A))
        TestKey(PC,EKeys::A,false);
    Press(899,EKeys::R);
    if (T==918) Expect(Soldier().task==Task::Reload && Soldier().rounds==6,TEXT("R reloads pistol without restart"));
    if (T==1026) Expect(Soldier().support==Support::Ground && War.BesideTrack(Tank,War.units[Player().Man()].p),
        TEXT("step off the hull to reach the broken track"));
    Press(1030,EKeys::T,91);
    if (T==1100)
    {
        Expect(Soldier().task==Task::Repair && Soldier().remaining<4. && Soldier().remaining>3.5,TEXT("five second track job starts outside"));
        Capture(TEXT("Practice-Wrench.png"));
    }
    if (T==1129) Expect(!Soldier().Busy() && (War.damage&TrackFault),TEXT("leaving repair early keeps track disabled"));
    Press(1135,EKeys::Two);
    if (T==1265) Expect(Raid.Can(Slot,0) && !OnFoot(),TEXT("driver can board again"));
    Press(1271,EKeys::F7);
    Press(1285,EKeys::Y);
    if (T==1412)
    {
        Expect(OnFoot() && Soldier().kit==Kit::Thompson && Soldier().support==Support::Roof,
            TEXT("commander climbs onto the turret with Thompson"));
        Capture(TEXT("Practice-Thompson.png"));
    }
    Press(1415,EKeys::RightMouseButton,69);
    if (T==1452) Capture(TEXT("Practice-ThompsonSight.png"));
    Press(1454,EKeys::LeftMouseButton,27);
    if (T==1494) Expect(Soldier().rounds<28,TEXT("held trigger fires automatic burst"));
    Press(1500,EKeys::F7);
    if (T==1513) Expect(Player().Defender() && OnFoot() && !War.damage,TEXT("F7 returns to infantry"));
    Press(1520,EKeys::H);
    Press(1530,EKeys::Down);
    Press(1540,EKeys::Down);
    Press(1550,EKeys::Enter);
    if (T==1564)
    {
        Expect(!Drill && !Ambushing && !Online && Page==EPanel::Home,TEXT("practice returns to main menu"));
        TestReport(true,TEXT("offline practice complete"));
        return false;
    }
    return true;
}
