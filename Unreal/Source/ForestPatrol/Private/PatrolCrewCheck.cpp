#include "PatrolRuntime.h"
#include "PatrolMode.h"
#include "Engine/World.h"
#include "Engine/NetDriver.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/PlatformTime.h"
#include "IPAddress.h"
#include "InputCoreTypes.h"

using namespace Patrol;

// An explicitly requested same-machine integration run. Use the regular
// travel, pre-login, input, RPC and rendering paths in separate processes.
bool FPatrolRuntime::CrewCheck(APlayerController& PC)
{
    auto* GI=Owner.GetGameInstance<UPatrolInstance>();
    const double Now=FPlatformTime::Seconds();
    const bool Duo=TestRole.StartsWith(TEXT("Duo"));
    const bool LocalHost=TestRole.EndsWith(TEXT("Host"));
    const bool Reject=TestRole==TEXT("Wrong");
    const int Need=Duo ? 2 : 3;
    auto Done=[&](bool Good,const FString& Result)
    {
        TestReport(Good,FString::Printf(TEXT("%s step=%d seats=%d slot=%d range=%.2f shots=%d hits=%d hp=%d flags=%d %s"),
            *Result,TestStep,Team.Count(),Slot,Tank.hull.distance,Tank.gun.shots,Tank.gun.hits,War.health,TestFlags,*Alert));
        return false;
    };
    if (!FParse::Param(FCommandLine::Get(),TEXT("unattended")) ||
        !FString(FCommandLine::Get()).Contains(TEXT("-MULTIHOME=127.0.0.1")))
        return Done(false,TEXT("Crew checks require loopback"));
    if (Now-TestStart>104.) return Done(false,TEXT("timeout"));
    ++TestTicks;
    if (Reject && Now-TestStart>12.) return Done(false,TEXT("rejection did not return to menu"));
    if (!Online)
    {
        if (TestTicks<22) return true;
        if (!GI->TestTravel)
        {
            GI->TestTravel=true;
            if (LocalHost) { Activate(PC,1); Activate(PC,2); }
            else
            {
                FString Copy;
                FParse::Value(FCommandLine::Get(),TEXT("PatrolInvite="),Copy);
                Copy.ReplaceInline(TEXT("_"),TEXT("#"));
                JoinText=Copy;
                if (!JoinText.StartsWith(TEXT("127.0.0.1:"))) return Done(false,TEXT("test needs local invite"));
                Open(EPanel::Join);
                JoinRoom(PC);
            }
        }
        else if (Page==EPanel::Home && !Alert.IsEmpty())
        {
            if (Reject) Expect(Alert.Contains(TEXT("declined")),TEXT("wrong code rejected in lobby"));
            return Done(Reject,TEXT("connection ended"));
        }
        return true;
    }
    if (Reject && HasFrame) return Done(false,TEXT("bad code admitted"));
    if (!Host && !HasFrame) return true;
    if (TestStep==0 && Page==EPanel::Lobby)
    {
        if (Host)
        {
            auto* Driver=Owner.GetWorld()->GetNetDriver();
            const auto Addr=Driver ? Driver->GetLocalAddr() : nullptr;
            if (!Addr.IsValid() || Addr->ToString(false)!=TEXT("127.0.0.1")) return Done(false,TEXT("unexpected interface"));
            FFileHelper::SaveStringToFile(Invite,*(FPaths::ProjectSavedDir()/TEXT("PatrolInvite.txt")));
            if (Duo) Submit(Action::ToggleView);
        }
        else
        {
            // A client cannot start the session or take the driver's controls.
            Submit(Action::Start);
        }
        TestStep=1;
        TestStamp=Now;
    }
    if (TestStep==1 && Page==EPanel::Lobby)
    {
        if (Team.Count()<Need) { TestStamp=Now; return true; }
        if (Now-TestStamp>.25 && !(TestFlags&1))
        {
            Capture(TEXT("Crew-Lobby.png"));
            TestFlags|=1;
            Expect(!Team.underway && Team.Count()==Need,TEXT("roster in lobby before host launches"));
        }
        if (Host && Now-TestStamp>2.1) Submit(Action::Start);
    }
    if (TestStep==1 && Page==EPanel::Game && !War.Finished())
    {
        TestStep=2;
        TestStamp=Now;
        Expect(Team.Count()==Need,TEXT("all seats present"));
        Expect(Mode==(Duo ? EPatrolView::Overhead : EPatrolView(Team.seats[Slot]+1)),TEXT("selected team camera"));
        if (!Host) Submit(Action::Start);
    }
    if (TestStep==2 && !War.Finished())
    {
        const double Time=Now-TestStamp;
        if (!(TestFlags&2))
        {
            TestFlags|=2;
            // Attempt a brake from the other seats while the driver advances.
            // S now lowers a gunner's sight, changing the intended impact.
            TestKey(PC,Host ? EKeys::W : EKeys::SpaceBar,true);
        }
        if (Time>.72 && !(TestFlags&4))
        {
            TestFlags|=4;
            if (Host)
            {
                TestKey(PC,EKeys::W,false);
                TestKey(PC,EKeys::SpaceBar,true);
            }
            else TestKey(PC,EKeys::SpaceBar,false);
        }
        if (Time>1.42 && !(TestFlags&8))
        {
            if (Host) TestKey(PC,EKeys::SpaceBar,false);
            TestFlags|=8;
            Capture(TEXT("Crew-Seat.png"));
        }
        if (Can(Seat::Commander) && Time>1.8 && !(TestFlags&16))
        {
            if (Mode==EPatrolView::Commander)
            {
                const Vec V=Tank.hull.Inverse(War.units[0].AimAt()-War.CommanderEye(Tank));
                Glance=std::atan2(V.y,V.x);
                GlanceUp=std::atan2(V.z,std::sqrt(V.FlatSq()));
            }
            if (Time>2.14)
            {
                TestKey(PC,EKeys::J,true);
                TestFlags|=16;
            }
        }
        if ((TestFlags&16) && Time>2.28) TestKey(PC,EKeys::J,false);
        if (War.mark.time>0. && !(TestFlags&32))
        {
            TestFlags|=32;
            Expect(War.mark.id==0,TEXT("valid mark broadcast to crew"));
            if (Can(Seat::Gunner)) TestKey(PC,EKeys::G,true);
        }
        if (Time>2.85 && (TestFlags&32) && !(TestFlags&64))
        {
            TestFlags|=64;
            Capture(TEXT("Crew-Target.png"));
            if (Can(Seat::Gunner)) TestKey(PC,EKeys::G,false);
        }
        if (Can(Seat::Gunner) && Time>3.22)
        {
            if (Tank.gun.shots>0 && Tank.gun.reload>0.)
            {
                TestKey(PC,EKeys::F,false);
                Order.gunner=Tank.Lay(War.units[0].AimAt());
            }
            else if (Tank.gun.reload<=0. && IsHit) TestKey(PC,EKeys::F,true);
        }
        if (Tank.gun.hits>0 && !(TestFlags&128))
        {
            TestFlags|=128;
            Expect(War.units[0].wear.Pierced(),TEXT("first impact left a replicated armor breach"));
            Capture(TEXT("Crew-Combat.png"));
        }
    }
    if (TestStep==2 && War.count==7 && !War.units[0].Up())
    {
        Expect(War.mission==Mission::Patrol && War.Remaining()==6 && !War.Finished(),
            TEXT("first position cleared on every machine with six left"));
        Expect(Tank.hull.position.x>.13 && Tank.hull.position.x<3.4,TEXT("driver moved and stopped, other pedals ignored"));
        Expect(Tank.gun.shots==2 && Tank.gun.hits==2,TEXT("two gunner shots and two hits"));
        Expect((TestFlags&32)!=0,TEXT("received designation"));
        Capture(TEXT("Crew-FirstPosition.png"));
        TestStamp=Now;
        TestStep=Duo?3:9;
    }
    if (TestStep==9)
    {
        // Exercise the full hatch cycle once the gunner clears the Panzer.
        // Keep the hatch up long enough for each peer to receive the open state.
        if (Can(Seat::Commander) && !(TestFlags&4096))
        {
            TestFlags|=4096;
            TestKey(PC,EKeys::O,true);
        }
        if ((TestFlags&4096) && !(TestFlags&8192) && Now-TestStamp>.16)
        {
            TestFlags|=8192;
            TestKey(PC,EKeys::O,false);
        }
        if (War.Outside() && !(TestFlags&16384))
        {
            TestFlags|=16384;
            TestStamp=Now;
            Capture(TEXT("Crew-Open.png"));
        }
        if (Can(Seat::Commander) && (TestFlags&16384) && Now-TestStamp>.6 && !(TestFlags&32768))
        {
            TestFlags|=32768;
            TestKey(PC,EKeys::O,true);
        }
        if ((TestFlags&32768) && !(TestFlags&65536) && Now-TestStamp>.8)
        {
            TestFlags|=65536;
            TestKey(PC,EKeys::O,false);
        }
        if (Now-TestStamp>5. || !War.commanderAlive) return Done(false,TEXT("commander hatch cycle interrupted"));
        if ((TestFlags&16384) && !War.hatchOpen && War.hatch<=.001)
        {
            Expect(!War.Exposed() && War.commanderAlive,
                TEXT("commander opened hatch and returned to safety on all machines"));
            TestStamp=Now;
            TestStep=10;
        }
    }
    if (TestStep==10)
    {
        // Repeat with a lethal hit during the second look. The host resolves
        // a real shot and all three clients process the replicated loss.
        const double Elapsed=Now-TestStamp;
        if (Slot==2 && Elapsed>.42 && !(TestFlags&2097152))
        {
            TestKey(PC,EKeys::O,true);
            TestFlags|=2097152;
        }
        if (Slot==2 && Elapsed>.58 && !(TestFlags&4194304))
        {
            TestKey(PC,EKeys::O,false);
            TestFlags|=4194304;
        }
        if (Host && War.Outside() && !(TestFlags&8388608))
        {
            const Vec Axis=Tank.hull.Forward();
            War.RifleShot(Land,Tank,1,War.CommanderEye(Tank)+Axis*3.,Axis*(-1.));
            TestFlags|=8388608;
        }
        if (!War.commanderAlive)
        {
            TestStamp=Now;
            TestStep=11;
        }
        else if (Elapsed>5.) return Done(false,TEXT("missing exposed commander casualty"));
    }
    if (TestStep==11)
    {
        const double Elapsed=Now-TestStamp;
        if (Elapsed>1.12 && !(TestFlags&16777216))
        {
            TestFlags|=16777216;
            if (Slot==2)
            {
                Expect(Watching() && DeathView() && Mode==EPatrolView::Commander && LossActive && LostTime>.58,
                    TEXT("dedicated commander stays at the cupola until V"));
                Capture(TEXT("Crew-Casualty.png"));
            }
            else Expect(!DeathView() && Can(Host?Seat::Driver:Seat::Gunner),TEXT("surviving Patrol seats stay in control"));
        }
        if (Slot==2 && Elapsed>1.68 && !(TestFlags&33554432))
        {
            TestFlags|=33554432;
            TestKey(PC,EKeys::V,true);
        }
        if (Elapsed>2.12)
        {
            if (Slot==2)
            {
                TestKey(PC,EKeys::V,false);
                Expect(!DeathView() && Watching() && Mode==EPatrolView::Driver,
                    TEXT("V switches to the driver without granting control"));
            }
            TestStep=3;
            TestStamp=Now;
        }
    }
    if (TestStep==3 && Host && Now-TestStamp>1.85 && Team.underway) Submit(Action::Lobby);
    if (TestStep==3 && Page==EPanel::Lobby)
    {
        Expect(War.health==MaxHealth && !Tank.gun.shots,TEXT("shared reset"));
        TestStep=4;
        TestStamp=Now;
    }
    if (TestStep==4 && !Duo && Page==EPanel::Lobby)
    {
        const double Delay=Now-TestStamp;
        if (Host && Delay>.6 && !(TestFlags&256))
        {
            Submit(Action::ToggleView);
            Submit(Action::Choose,{1.});
            TestFlags|=256;
        }
        if (Slot==1 && Team.requests[0]==1 && !(TestFlags&512))
        {
            TestKey(PC,EKeys::Y,true);
            TestFlags|=512;
        }
        else if (Slot==1 && (TestFlags&512)) TestKey(PC,EKeys::Y,false);
        if (Team.seats[0]==1 && Team.seats[1]==0 && Team.mission==Mission::Patrol && Team.view==TeamView::Overhead)
        {
            Expect(Team.Can(1,Seat::Driver) && Team.Can(0,Seat::Gunner),TEXT("agreed driver and gunner trade"));
            Capture(TEXT("Crew-Traded.png"));
            TestStep=5;
            TestStamp=Now;
        }
    }
    if (TestStep==5)
    {
        if (Host && Now-TestStamp>1.4 && !Team.underway) Submit(Action::Start);
        if (Team.underway && Page==EPanel::Game)
        {
            Expect(War.count==7 && Mode==EPatrolView::Overhead,TEXT("second mission and team camera replicated"));
            TestStamp=Now;
            TestStep=6;
        }
    }
    if (TestStep==6)
    {
        const double Delay=Now-TestStamp;
        if (Delay>.31 && !(TestFlags&1024))
        {
            TestFlags|=1024;
            if (Host) TestKey(PC,EKeys::B,true);
            if (Slot==1) TestKey(PC,EKeys::W,true);
        }
        if (Delay>1.12 && !(TestFlags&2048))
        {
            TestFlags|=2048;
            if (Host) TestKey(PC,EKeys::B,false);
            if (Slot==1) { TestKey(PC,EKeys::W,false); TestKey(PC,EKeys::SpaceBar,true); }
        }
        if (Delay>2.2)
        {
            Expect(Tank.gun.round==Shell::HE && Tank.hull.distance>.12,TEXT("new driver and gunner commands accepted"));
            Capture(TEXT("Crew-Forest.png"));
            TestStep=8;
            TestStamp=Now;
        }
    }
    if (TestStep==8)
    {
        const double Delay=Now-TestStamp;
        const Enemy& Target=War.units[1];
        // Put the host on the approach to the next encounter. The gunner
        // still has to land an HE shot through the normal input path.
        if (Host && Delay>.57 && !(TestFlags&131072))
        {
            TestFlags|=131072;
            for (int Offset=27;Offset>=12;--Offset)
            {
                const double At=Target.road-Offset;
                Tank.Place(Route(At),RouteHeading(At));
                Tank.gun.round=Order.shell=Shell::HE;
                Order.gunner=Tank.Lay(Target.AimAt());
                Tank.gun.bearing=Order.gunner.bearing;
                Tank.gun.elevation=Order.gunner.elevation;
                if (War.Predict(Land,Tank).actor==1) break;
            }
            Inputs.Reset(Tank);
        }
        if (Delay>1.07 && Host && !(TestFlags&262144) && Observed==1 && IsHit)
        {
            TestFlags|=262144;
            TestKey(PC,EKeys::F,true);
        }
        else if (Host && (TestFlags&262144)) TestKey(PC,EKeys::F,false);
        if (!Target.Up() && !(TestFlags&524288))
        {
            const bool Delivered=Target.fallen[0].cause==Fall::Blast && Target.fallen[1].cause!=Fall::None;
            Expect(Delivered && Target.fallen[0].age<1.,TEXT("crew sees both rocket team casualties on impact"));
            TestFlags|=524288;
        }
        if (Target.fallen[0].age>.33 && !(TestFlags&1048576))
        {
            TestFlags|=1048576;
            Capture(TEXT("Crew-Blast.png"));
        }
        if (Target.fallen[0].age>=Casualty::Duration)
        {
            Expect((TestFlags&524288) && (TestFlags&1048576) && Target.fallen[1].age>=Casualty::Duration,
                TEXT("both falls settle on every peer"));
            Capture(TEXT("Crew-Aftermath.png"));
            TestStep=7;
            TestStamp=Now;
        }
        else if (Delay>13.) return Done(false,TEXT("missing HE impact or casualty state"));
    }
    if (TestStep==7 && !Host && Now-TestStamp>.6) return Done(true,TEXT("client complete"));
    if (TestStep==4 && Duo && !Host && Now-TestStamp>.4) return Done(true,TEXT("client complete"));
    if ((TestStep==7 || (Duo && TestStep==4)) && Host && Team.Count()==1)
    {
        Expect(Can(Seat::Driver) && Can(Seat::Gunner) && Can(Seat::Commander),TEXT("empty controls recovered after disconnects"));
        return Done(true,TEXT("host complete"));
    }
    return true;
}
