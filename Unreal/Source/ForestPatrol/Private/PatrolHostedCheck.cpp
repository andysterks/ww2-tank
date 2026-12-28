#include "PatrolRuntime.h"
#include "PatrolMode.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "InputCoreTypes.h"

using namespace Patrol;

// Three ordinary game clients using the shipped web socket, menus and controls.
// The server does not expose any debug commands, spawns or invincibility.
bool FPatrolRuntime::HostedCheck(APlayerController& PC)
{
    const bool Founder=TestRole==TEXT("Founder");
    const bool GunnerTest=TestRole==TEXT("Gunner");
    const bool Commander=TestRole==TEXT("Commander");
    const double Now=FPlatformTime::Seconds();
    const double Age=Now-TestStamp;
    auto End=[&](bool Good,const FString& Why) {
        TestReport(Good,FString::Printf(TEXT("%s step=%d slot=%d crew=%d flags=%d hp=%d rounds=%d %s"),
            *Why,TestStep,Slot,Team.Count(),TestFlags,War.health,War.mg.rounds,*Alert));
        return false;
    };
    auto StepTo=[&](int N) { TestStep=N; TestStamp=Now; };
    if ((!LocalPort && !FParse::Param(FCommandLine::Get(),TEXT("PatrolLiveCheck"))) ||
        (!Founder && !GunnerTest && !Commander)) return End(false,TEXT("invalid check arguments"));
    if (Now-TestStart>120.) return End(false,TEXT("timeout"));
    if (TestStep==0)
    {
        if (++TestTicks==12) Capture(TEXT("Online-Menu.png"));
        if (TestTicks<20) return true;
        if (Founder) { Activate(PC,1); Activate(PC,1); }
        else
        {
            FParse::Value(FCommandLine::Get(),TEXT("PatrolInvite="),JoinText);
            if (JoinText.Len()!=9 || JoinText[4]!='-') return End(false,TEXT("invalid test invite"));
            Activate(PC,2);
            Activate(PC,0);
        }
        StepTo(1);
        return true;
    }
    if (Page==EPanel::Home) return End(false,TEXT("could not join"));
    if (!HasFrame) return true;
    if (TestStep==1 && Page==EPanel::Lobby)
    {
        Expect(Remote && Invite.Len()==9 && Slot==(Founder?0:GunnerTest?1:2),TEXT("online room and assigned station"));
        FFileHelper::SaveStringToFile(Invite,*(FPaths::ProjectSavedDir()/TEXT("PatrolInvite.txt")));
        StepTo(2);
    }
    if (TestStep==2)
    {
        if (Team.Count()<3) { TestStamp=Now; return true; }
        if (Page==EPanel::Lobby)
        {
            if (!(TestFlags&1)) { Capture(TEXT("Online-Lobby.png")); TestFlags|=1; }
            if (Founder && Age>1.) { Activate(PC,0); TestStamp=Now; }
        }
        if (Page==EPanel::Game)
        {
            Expect(Team.underway && Team.mission==Mission::Patrol && War.count==7 &&
                Team.view==TeamView::Stations && int(Mode)==Slot+1,
                TEXT("captain launched three first-person stations"));
            StepTo(3);
        }
        return true;
    }
    if (TestStep==3)
    {
        if (War.mark.time>0.) TestFlags|=2;
        if (Tank.gun.shots>0 && Tank.gun.hits>0) TestFlags|=4;
        if (War.mg.state==MountState::Mounting) TestFlags|=8;
        if (War.mg.Manned() && War.mg.rounds<100) TestFlags|=16;
        if (War.mg.state==MountState::Dismounting && War.Exposed()) TestFlags|=32;
        if (Commander)
        {
            if (!(TestFlags&64))
            {
                const Vec V=Tank.hull.Inverse(War.units[0].AimAt()-War.CommanderEye(Tank));
                Glance=std::atan2(V.y,V.x);
                GlanceUp=std::atan2(V.z,std::sqrt(V.FlatSq()));
                TestFlags|=64;
            }
            if (Age>.19 && !(TestFlags&128))
            {
                TestKey(PC,EKeys::F,true); TestFlags|=128;
            }
            else if (TestFlags&128) TestKey(PC,EKeys::F,false);
            // A full mount and dismount under the Panzer's guns is lethal.
            // Stay buttoned up until the gunner has actually cleared the first position.
            if (!War.units[0].Up() && (TestFlags&4) && !(TestFlags&256))
            {
                TestKey(PC,EKeys::O,true); TestFlags|=256;
            }
            else if (TestFlags&256) TestKey(PC,EKeys::O,false);
            if (War.Outside() && !(TestFlags&512))
            {
                TestKey(PC,EKeys::E,true); TestFlags|=512;
            }
            else if (TestFlags&512) TestKey(PC,EKeys::E,false);
            if (War.mg.Manned())
            {
                TestKey(PC,EKeys::LeftMouseButton,War.mg.rounds>96);
                if (War.mg.rounds<=96 && !(TestFlags&1024))
                {
                    Capture(TEXT("Online-MG.png"));
                    TestKey(PC,EKeys::O,true);
                    TestFlags|=1024;
                }
            }
            else if (TestFlags&1024) TestKey(PC,EKeys::O,false);
        }
        if (GunnerTest)
        {
            const auto& Panzer=War.units[0];
            if (Tank.gun.shots==0)
            {
                Order.gunner=Tank.Lay(Panzer.p+Vec{0,0,2.124});
                if (Age>1.18 && IsHit && Aimed && !(TestFlags&64))
                {
                    TestKey(PC,EKeys::F,true);
                    TestFlags|=64;
                }
            }
            else if (Tank.gun.shots==1 && Panzer.Up())
            {
                Order.gunner=Tank.Lay(Panzer.AimAt());
                TestKey(PC,EKeys::F,Tank.gun.reload<=0. && IsHit && Aimed);
            }
            else if (TestFlags&64) TestKey(PC,EKeys::F,false);
        }
        if (Age>7. && !War.Exposed() && !War.mg.Busy() && (TestFlags&63)==63)
        {
            Expect(!War.units[0].Up() && War.commanderAlive && !War.hatchOpen,
                TEXT("shared mark, cannon hit, burst and exposed dismount"));
            Capture(TEXT("Online-Crew.png"));
            StepTo(4);
        }
        if (Age>26.) return End(false,FString::Printf(TEXT("missing combat state, shots=%d hits=%d panzer=%d"),
            Tank.gun.shots,Tank.gun.hits,int(War.units[0].Up())));
        return true;
    }
    if (TestStep==4)
    {
        if (Founder && Age>1.)
        {
            Submit(Action::Lobby);
            TestStamp=Now;
        }
        if (Page==EPanel::Lobby) StepTo(5);
        return true;
    }
    if (TestStep==5 && Page==EPanel::Lobby)
    {
        if (Founder && Age>.55)
        {
            if (Team.view!=TeamView::Overhead) Activate(PC,2);
            else Activate(PC,0);
            TestStamp=Now;
        }
        return true;
    }
    if (TestStep==5 && Page==EPanel::Game)
    {
        Expect(Mode==EPatrolView::Overhead && War.count==7 && War.mg.rounds==100,
            TEXT("second mission resets the shared tank in overhead view"));
        StepTo(6);
        return true;
    }
    if (TestStep==6)
    {
        if (Age>.16 && !(TestFlags&2048))
        {
            if (Founder) TestKey(PC,EKeys::W,true);
            if (GunnerTest) TestKey(PC,EKeys::Right,true);
            TestFlags|=2048;
        }
        if (Age>1.22 && !(TestFlags&4096))
        {
            if (Founder) TestKey(PC,EKeys::W,false);
            if (GunnerTest) TestKey(PC,EKeys::Right,false);
            TestFlags|=4096;
        }
        if (Tank.hull.distance>.27 && Tank.gun.bearing>.119 && Age>1.63)
        {
            Expect(Team.underway,TEXT("remote driver and gunner independently control hull and turret"));
            Capture(TEXT("Online-Overhead.png"));
            StepTo(7);
        }
        if (Age>6.) return End(false,TEXT("missing motion"));
        return true;
    }
    if (TestStep==7)
    {
        if (Founder && Age>1.) { HangUp(); return End(true,TEXT("host left")); }
        if (!Founder && Team.Count()==2 && Team.underway)
        {
            if (!(TestFlags&8192))
            {
                Expect(Host==GunnerTest && Team.seats[Slot]==(GunnerTest?1:2),TEXT("room survives captain leaving"));
                TestFlags|=8192;
            }
            if (Host && Age>1.62 && !(TestFlags&16384))
            {
                TestFlags|=16384;
                Submit(Action::Lobby);
            }
        }
        if (!Founder && Page==EPanel::Lobby)
        {
            if (!GunnerTest || Age>2.4)
            {
                Expect((TestFlags&8192) && (Team.Count()==2 || (GunnerTest && Team.Count()==1)),TEXT("new captain controls lobby"));
                return End(true,TEXT("handoff complete"));
            }
        }
    }
    return true;
}
