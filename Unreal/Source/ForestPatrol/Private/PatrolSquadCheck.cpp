#include "PatrolRuntime.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

using namespace Patrol;
using namespace Patrol::Ambush;

// A local input test. No network requests, match codes or server hooks.
bool FPatrolRuntime::SquadCheck(APlayerController& PC)
{
#if WITH_EDITOR
    if (!TestTicks && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return true;
#endif
    int T=++TestTicks;
    if (TestRole==TEXT("Roles") && T>400)
    {
        // Let the approach run in real simulation time at 60 fps before
        // resuming the camera and input script for the final dive.
        constexpr int ApproachFrames=(DiveTicks-SirenTicks)*60/100;
        if (T<=400+ApproachFrames)
        {
            if (T==668) Expect(Raid.air.Incoming(Raid.ticks) && !Land.crater.active &&
                Raid.air.SirenAge(Raid.ticks)<0.,TEXT("strike still approaching after the old impact time"));
            return true;
        }
        T-=ApproachFrames;
    }
    auto press=[&](int tick,FKey key,int duration=1) {
        if (T==tick || T==tick+duration) TestKey(PC,key,T==tick);
    };
    if (TestRole==TEXT("Roles"))
    {
        if (T==15 || T==910)
        {
            if (T>15) GoHome(PC);
            Activate(PC,0);
            Activate(PC,0);
        }
        if (T==21) Capture(TEXT("Roles-Menu.png"));
        press(25,EKeys::Six);
        press(915,EKeys::Five);
        if (T==30 || T==921)
        {
            if (!Bots || !Drill || !OnFoot())
            {
                TestReport(false,TEXT("failed to join specialist"));
                return false;
            }
            Drill->seed=2;
            StartPractice(true);
            Expect(Raid.Briefing() && Soldier().specialty==(T==30?Specialty::Scout:Specialty::Engineer) &&
                Raid.feet[1].specialty==Specialty::AntiTank,TEXT("selected specialty persists on matching layout"));
        }
        if (T==37) Capture(TEXT("Roles-Brief.png"));
        if (T==45 || T==930)
        {
            // Keep this input and optics check independent of approach speed.
            auto& Match=Drill->match;
            Tank.Place(Route(320.),RouteHeading(320.));
            War.outcome=Outcome::Fighting;
            Bots->hold=true;
            Match.state.ready=0;
            War.units[0].p=Route(36.);
            FootInput.yaw=RouteHeading(36.);
            FootInput.pitch=-.097;
            PracticeEvents();
        }
        if (T==64) Capture(TEXT("Roles-MP40.png"));
        press(70,EKeys::RightMouseButton,54);
        if (T==98) Capture(TEXT("Roles-Sight.png"));
        press(102,EKeys::LeftMouseButton,19);
        if (T==128) Expect(Soldier().kit==Kit::MP40 && Soldier().rounds<=30 && Soldier().rounds>=28,
            TEXT("MP 40 fires a measured automatic burst"));
        if (T==128) War.pressure[0]=1.;
        if (T==135)
        {
            Expect(StressLens && Pressure>.76,TEXT("near fire narrows peripheral vision"));
            Capture(TEXT("Roles-Suppressed.png"));
        }
        if (T==137) War.pressure[0]=Drill->match.state.feet[0].shock=0.;
        press(138,EKeys::B);
        press(212,EKeys::LeftMouseButton);
        if (T==225)
        {
            Expect(Raid.Marked() && Soldier().Optics() && !Raid.air.Spent(),TEXT("binoculars share a sighting without calling a strike"));
            Capture(TEXT("Roles-Optics.png"));
        }
        press(232,EKeys::G,21);
        if (T==259) Expect(!Raid.air.Spent() && !Soldier().radio,TEXT("abort transmission by releasing G"));
        press(268,EKeys::G,85);
        if (T==320) Capture(TEXT("Roles-Radio.png"));
        if (T==359)
        {
            Expect(Raid.air.Incoming(Raid.ticks),TEXT("scout commits the only dive"));
            Capture(TEXT("Roles-Warning.png"));
        }
        press(361,EKeys::B);
        press(371,EKeys::N);
        if (T==378) Capture(TEXT("Roles-Map.png"));
        press(385,EKeys::N);
        if (T>=409 && T<=628)
        {
            const auto Flight=Art::Dive(Raid.air,-Raid.air.Until(Raid.ticks)*Step);
            const Vec D=Flight.plane.p-FootEye(War.units[0],Soldier());
            FootInput.yaw=std::atan2(D.y,D.x);
            FootInput.pitch=std::atan2(D.z,std::sqrt(D.FlatSq()));
        }
        if (T==616) Capture(TEXT("Roles-Dive.png"));
        if (T==629) { FootInput.yaw=RouteHeading(36.); FootInput.pitch=-.068; }
        if (T==669) Capture(TEXT("Roles-BombFlash.png"));
        if (T==679) Capture(TEXT("Roles-Blast.png"));
        if (T==697) Capture(TEXT("Roles-Earth.png"));
        if (T==699)
        {
            Expect(Land.crater.active && Raid.air.Spent() && !Raid.air.Incoming(Raid.ticks),TEXT("strike deforms the road"));
            FootInput.pitch=-.231;
        }
        if (T==710)
        {
            War.units[0].p=Land.Ground(Raid.air.target-Direction(FootInput.yaw)*8.);
            for (int I=0;I<450;++I) Bots->Advance(FootInput);
            PracticeEvents();
        }
        if (T==862) Capture(TEXT("Roles-Crater.png"));
        press(886,EKeys::F5);
        if (T==900)
            Expect(Raid.Briefing() && !Land.crater.active && !Raid.air.Spent() && Soldier().specialty==Specialty::Scout,
                TEXT("retry restores fresh terrain, scout and air support"));
        press(935,EKeys::Three);
        press(985,EKeys::C);
        press(993,EKeys::LeftMouseButton,179);
        if (T==1116) Capture(TEXT("Roles-Mine.png"));
        if (T==1180) Expect(Raid.used==1 && Soldier().kit==Kit::Mine,TEXT("engineer plants by holding LMB"));
        press(1185,EKeys::X);
        if (T==1200)
        {
            Expect(!Raid.used,TEXT("engineer recovers unspent mine"));
            GoHome(PC);
            TestReport(true,TEXT("specialties, scout radio, MP 40, bomb, crater, retry and mines"));
            return false;
        }
        return true;
    }
    if (T==14) Capture(TEXT("Squad-Home.png"));
    press(18,EKeys::Enter);
    if (T==39) Capture(TEXT("Squad-Menu.png"));
    press(43,EKeys::Enter);
    if (T==46)
    {
        Expect(Page==EPanel::AmbushRole && Buttons().Num()==7,TEXT("three defender specialties and three Sherman stations"));
        Capture(TEXT("Squad-Roles.png"));
    }
    press(47,EKeys::Enter);
    if (T>48 && T<480 && (!Bots || !Drill || Online || Remote || !OnFoot()))
    {
        TestReport(false,TEXT("offline squad failed to start"));
        return false;
    }
    if (T==51)
    {
        Expect(Raid.Briefing() && Raid.Count(true)==3 && Raid.Count(false)==3 && Player().Man()==0,
            TEXT("full teams in the offline briefing"));
        Drill->seed=2;
        StartPractice(true);
    }
    if (T==58) Capture(TEXT("Squad-Briefing.png"));
    press(66,EKeys::Enter);
    if (T==79)
        Expect(Raid.Deploying() && Raid.ready>1400 && Raid.ticks==0,TEXT("skipping briefing leaves deployment and race intact"));
    if (T==91) Capture(TEXT("Squad-Deploy.png"));
    press(96,EKeys::F1);
    if (T==101) Expect(Bots->defenders[1].ordered || Bots->defenders[2].ordered,TEXT("F1 assigns cover"));
    // The two guns and our spawn may now both be on the approach.
    // Check the distance gained from this post, not a fixed map point.
    if (T==104)
        CheckAim.bearing=std::min(FinishRoad-7.,std::max(RoadAt(War.units[0].p)+63.,Bots->defenders[1].sector+35.));
    press(105,EKeys::F2);
    if (T==111) Expect(!Bots->defenders[1].ordered && !Bots->defenders[2].ordered &&
        Bots->defenders[1].sector>=CheckAim.bearing-.01,TEXT("F2 orders a fallback from the current post"));
    press(119,EKeys::F3);
    press(126,EKeys::V);
    press(130,EKeys::F7);
    if (T==134) Expect(Bots->defenders[2].gun && !Drill->hold && Raid.Deploying(),TEXT("F3 resumes plan, practice shortcuts cannot stop the opponent"));
    press(138,EKeys::N);
    if (T==146) Capture(TEXT("Squad-Map.png"));
    press(152,EKeys::N);
    press(157,EKeys::H);
    if (T==164) { CheckAim.bearing=Raid.ready; Capture(TEXT("Squad-Help.png")); }
    if (T==174) Expect(Paused && Raid.ready==CheckAim.bearing,TEXT("offline pause freezes both teams"));
    press(180,EKeys::H);
    press(186,EKeys::F6);
    if (T==192)
    {
        Expect(Raid.Briefing() && Drill->seed!=2,TEXT("F6 changes layout and stays in squad mode"));
        Drill->seed=2;
    }
    press(195,EKeys::F5);
    if (T==198) Expect(Drill->seed==2 && Raid.Briefing(),TEXT("F5 retries squad on the same layout"));
    press(202,EKeys::Enter);
    if (T==207)
    {
        while (Drill->match.state.ready>0) Bots->Advance({});
        PracticeEvents();
        Expect(Raid.Fighting() && !Raid.ticks && Soldier().rockets==RocketCount,TEXT("three-minute race begins at full strength"));
    }
    if (T>=208 && T<395)
    {
        // Advance the quiet approach quickly using the same fixed steps.
        for (int I=0;I<10;++I) { Bots->Advance({}); PracticeEvents(); }
        if (T==286) Capture(TEXT("Squad-Road.png"));
        if (!TestFlags && Tank.gun.shots)
        {
            TestFlags=1;
            Capture(TEXT("Squad-Contact.png"));
        }
    }
    if (T==395)
    {
        Expect(Tank.gun.shots>0 || War.mg.rounds<RoofGun::BeltSize,TEXT("enemy crew engages an exposed defender"));
        // A dead player's remaining rockets move to a recoverable world item.
        const int Rounds=Raid.launcher.rounds+Raid.feet[0].rockets+Raid.feet[1].rockets+Raid.feet[2].rockets;
        Expect((Player().dead?!Soldier().rockets:Soldier().rockets==RocketCount) && Rounds==RocketCount,
            TEXT("the launcher retains its ammunition on a casualty"));
        StartPractice();
        Raid.result=Ambush::Result::Destroyed;
        War.outcome=Outcome::Lost;
        War.health=0;
        War.units[0].p=Lane(78.);
        FootInput.yaw=RouteHeading(78.);
        FootInput.pitch=0.;
    }
    // At the current pace give the survivor 1.2 seconds to walk, and the
    // dismounted operator a full second to back away with his equipment.
    press(398,EKeys::W,72);
    press(412,EKeys::LeftMouseButton);
    if (T==470)
    {
        Expect(Roam.Active && (Roam.Walker.p-Lane(78.)).Length()>1.7 &&
            (War.units[0].p-Lane(78.)).Length()<.001 && Soldier().rockets==RocketCount && WatchingFinish(),
            TEXT("survivor walks without changing the result, firing or moving the authoritative soldier"));
        Capture(TEXT("Squad-Aftermath.png"));
    }
    press(474,EKeys::M);
    if (T==479) Expect(!WatchingFinish() && Raid.Finished(),TEXT("M skips the aftermath"));
    if (T==481) { GoHome(PC); StartPractice(); Drill->seed=2; StartPractice(true); Submit(Action::UseGun); }
    if (T==575)
    {
        Expect(Soldier().gun==0,TEXT("mounted for end-of-round check"));
        Raid.result=Ambush::Result::Time;
        War.outcome=Outcome::Lost;
    }
    press(579,EKeys::S,60);
    if (T==643)
    {
        Expect(Roam.Active && Soldier().gun==0 && Roam.Body.travel>.6,TEXT("field gun operator can walk away"));
        StartPractice(true,true);
        Raid.result=Ambush::Result::Reached;
        War.outcome=Outcome::Won;
    }
    // Keep the remaining driver, seat and hatch sequence on its own clock.
    if (T<643) return true;
    T=595+(T-643);
    press(604,EKeys::W,44);
    if (T==649)
    {
        Expect(Roam.Active && Raid.Can(Slot,0) && Roam.Body.travel>1.,TEXT("driver walks outside without surrendering seat"));
        Capture(TEXT("Squad-CheckPoint.png"));
        DeathTime=DebriefDelay-.05;
    }
    if (T==658) Expect(!WatchingFinish() && Raid.result==Ambush::Result::Reached,TEXT("automatic debrief after thirty seconds"));
    if (T==664)
    {
        GoHome(PC);
        Expect(!Bots && !Drill && !Roam.Active && Page==EPanel::Home,TEXT("leaving restores the main menu"));
        StartPractice();
        StartPractice(true,true);
    }
    press(677,EKeys::Three);
    press(800,EKeys::Four);
    press(923,EKeys::Two);
    press(1046,EKeys::Y);
    press(1158,EKeys::Three);
    if (T==685) Expect(MovingSeat() && FromSeat()==0 && ToSeat()==1 && Mode==EPatrolView::Interior,
        TEXT("driver leaves controls to climb to gunner"));
    if (T==790) Expect(!MovingSeat() && Raid.Can(Slot,1),TEXT("gunner available after the climb"));
    if (T==850 || T==973 || T==1090 || T==1197)
        Expect(MovingSeat() && Mode==EPatrolView::Interior && (ToSeat()==ExitSeat?
            (Patrol::View::Metres(Lens.Location)-Tank.hull.position).Length()<4.:Lens.Location.Z<-5000.),
            TEXT("camera stays inside the fighting compartment throughout a transfer"));
    if (T==917) Expect(!MovingSeat() && Raid.Can(Slot,2),TEXT("commander available after the climb"));
    if (T==1042) Expect(!MovingSeat() && Raid.Can(Slot,0),TEXT("return to driver"));
    if (T==1152) Expect(!MovingSeat() && OnFoot() && Soldier().support==Support::Deck,TEXT("climbed onto the deck"));
    if (T>677 && T<1266 && T%13==0 && MovingSeat())
        Capture(*FString::Printf(TEXT("Climb-%04d.png"),T));
    if (T==1274)
    {
        Expect(!MovingSeat() && Raid.Can(Slot,1),TEXT("entered the gunner's position from outside"));
        GoHome(PC);
        StartPractice(false,false,true);
        Bots->SkipBriefing();
        while (Drill->match.state.ready>0) Bots->Advance({});
        Drill->match.Kill(Slot);
        PracticeEvents();
        Expect(!Soldier().rockets && Raid.launcher.rounds==RocketCount,TEXT("eliminated anti-tank soldier drops the launcher"));
    }
    if (T==1318)
    {
        Expect(DeathView() && FollowSlot<0 && Mode==EPatrolView::Foot &&
            Player().dead && !FastForward && LossIndex>=0 && !SilentCasualty(),TEXT("first-person fall stays with the player"));
        Capture(TEXT("Squad-Fall.png"));
    }
    press(1322,EKeys::V);
    if (T==1324)
    {
        Expect(SpectatingSquad() && FollowMan==1,TEXT("first V opts into watching Otto"));
        Capture(TEXT("Squad-Spectator.png"));
    }
    press(1325,EKeys::V);
    press(1326,EKeys::SpaceBar);
    press(1329,EKeys::LeftMouseButton);
    if (T==1344)
    {
        Expect(FollowMan==2 && FastForward && SilentCasualty() && Player().dead && Raid.ticks>165 &&
            !Soldier().rockets && !War.units[0].shots && !War.units[0].inFlight,
            TEXT("spectator changes view and pace without firing"));
        Drill->match.Kill(5);
        PracticeEvents();
        Expect(DeathView(),TEXT("a second casualty never forces a camera change to another player"));
        FollowSquad(true);
        Expect(FollowMan==1,TEXT("V finds the last surviving teammate"));
        Drill->match.Kill(3);
        PracticeEvents();
        FollowSquad(true);
        Expect(DeathView() && FollowSlot<0 && !Can(Seat::Driver),TEXT("no enemy spectator views"));
    }
    if (T==1356) Capture(TEXT("Squad-Approach.png"));
    press(1363,EKeys::F5);
    if (T==1378)
    {
        Expect(Bots && Raid.Briefing() && !Out() && FollowMan<0 && !FastForward && Mode==EPatrolView::Foot,
            TEXT("retry returns control to the human defender"));
        GoHome(PC);
        // Use an empty infantry slot in the offline drill to inspect each
        // pose up close from the same viewpoint, well clear of brush.
        StartPractice();
        Drill->hold=true;
        HideUI=true;
        auto& Person=War.units[1];
        Person=War.units[0];
        Person.p=Lane(343.);
        Person.yaw=Person.aim=RouteHeading(343.);
        Person.intent=Maneuver::Crouched;
        Person.prone=true;
        Person.rifle=false;
        Raid.feet[1].kit=Kit::Launcher;
        const Vec At=Person.p-Direction(Person.aim)*.34+Direction(Person.aim).Right()*2.38;
        War.units[0].p=Surface(At.x,At.y);
        FootInput={0.,0.,Wrap(Person.aim-Pi*.5),-.464};
    }
    if (T==1388)
    {
        Expect(Scenery.HasUniforms() && Scenery.ShowsSoldier(1) && !Scenery.ShowsSoldier(0),
            TEXT("Otto visible from the defender, own world body hidden"));
        Capture(TEXT("Squad-OttoProne.png"));
    }
    if (T==1389) War.units[1].prone=false;
    if (T==1416) Capture(TEXT("Squad-OttoKneeling.png"));
    if (T==1420)
    {
        War.units[1].tanker=War.units[1].working=true;
        War.units[1].rifle=true;
    }
    if (T==1433) Capture(TEXT("Squad-Mechanic.png"));
    if (T==1436)
    {
        auto& Person=War.units[1];
        Person.CasualtyAt(0,Person.p,Direction(Person.aim),false);
        Person.members=Person.hp=0;
    }
    if (T==1490) Capture(TEXT("Squad-FallenCrew.png"));
    if (T==1495 || T==1710 || T==1910)
    {
        GoHome(PC);
        Activate(PC,0);
        Activate(PC,0);
    }
    press(1499,EKeys::Escape);
    if (T==1503) Expect(Page==EPanel::AmbushMenu && Menu==0,TEXT("back returns to Ambush vs computer"));
    press(1504,EKeys::Enter);
    press(1509,EKeys::Two);
    press(1715,EKeys::Three);
    press(1915,EKeys::Four);
    if (T==1516 || T==1721 || T==1921)
    {
        const int Station=T==1516?0:T==1721?1:2;
        if (!Drill || !Bots || !Bots->TankSide() || !Raid.Can(Slot,Station) || int(Mode)!=Station+1)
        {
            TestReport(false,TEXT("could not join the requested station"));
            return false;
        }
        Expect(!Online && !Remote && Raid.Briefing() && Raid.Count(true)==3 && Raid.Count(false)==3 &&
            Bots->human==Slot,TEXT("human has one job in a local 3 vs 3 match"));
        Capture(*FString::Printf(TEXT("Squad-TankBrief%d.png"),Station));
    }
    press(1520,EKeys::Enter);
    press(1724,EKeys::Enter);
    press(1924,EKeys::Enter);
    if (T==1526 || T==1730 || T==1930)
    {
        Expect(Raid.Deploying() && !Raid.Mobile(Player()) && !Raid.ticks,TEXT("crew waits during defender head start"));
        while (Drill->match.state.ready>0) Bots->Advance({},Order);
        PracticeEvents();
        Expect(Raid.Fighting() && Raid.Seconds()==180,TEXT("crew gets the full three minutes"));
    }
    press(1530,EKeys::W,127);
    if (T==1539) TestFlags=Scenery.GroundHits();
    press(1540,EKeys::RightMouseButton,33);
    if (T==1546)
    {
        PC.InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseX,IE_Axis,83.f,1));
        PC.InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseY,IE_Axis,-71.f,1));
    }
    if (T==1558)
    {
        Expect(Tank.hull.sight.yaw>.01 && std::abs(Tank.hull.sight.pitch)>.003 &&
            !Glance && !GlanceUp && !Order.driver.steer && BowGuide>0.,
            TEXT("mouse slews the bow gun independently of the periscope and steering"));
        Capture(TEXT("Squad-Bow.png"));
    }
    if (T==1559)
        PC.InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseX,IE_Axis,-192.f,1));
    if (T==1580)
    {
        const auto Hit=War.SightBow(Land,Tank,BowTarget);
        Expect(Tank.hull.sight.yaw<-.025 && Hit.hit && Scenery.GroundHits()!=TestFlags,
            TEXT("bow crosses the road with the mouse and kicks up dirt"));
        Capture(TEXT("Squad-BowLeft.png"));
    }
    press(1584,EKeys::C);
    if (T==1594) Expect(!Tank.hull.sight.yaw && !Tank.hull.sight.pitch,TEXT("C centers the ball mount"));
    press(1536,EKeys::V);
    press(1658,EKeys::SpaceBar,31);
    if (T==1653)
    {
        Expect(Mode==EPatrolView::Driver && Tank.hull.distance>1.5 && War.Outside(),
            TEXT("human drives with a computer commander watching the road"));
        Capture(TEXT("Squad-Driver.png"));
        Expect(War.bow.rounds<Browning::BeltSize && Tank.gun.shots==0,TEXT("driver fires bow gun on RMB"));
    }
    press(1695,EKeys::F5);
    if (T==1704) Expect(Raid.Briefing() && Raid.Can(Slot,0),TEXT("retry retains driver"));
    press(1736,EKeys::D,59);
    press(1736,EKeys::S,84);
    press(1800,EKeys::F1);
    if (T==1814) TestFlags=Scenery.GroundHits();
    press(1815,EKeys::RightMouseButton,41);
    if (T==1840)
    {
        Expect(!Tank.gun.shots && Scenery.GroundHits()!=TestFlags,TEXT("coax kicks up dirt without a cannon shot"));
        Capture(TEXT("Squad-CoaxDirt.png"));
    }
    press(1843,EKeys::LeftMouseButton);
    if (T==1860)
    {
        Expect(Bots->hold && Raid.Can(Slot,1) && Tank.hull.distance>.36 && std::abs(Tank.hull.speed)<.1 &&
            Tank.gun.bearing>.05 && Tank.gun.shots==1,TEXT("human lays and fires while AI driver stops on order"));
        Capture(TEXT("Squad-Gunner.png"));
        Expect(War.coax.rounds<Browning::BeltSize && Zoom==1. && Tank.gun.reload>0.,TEXT("coax fires during reload without zooming"));
    }
    press(1865,EKeys::F1);
    if (T==1895) Expect(!Bots->hold && Tank.hull.speed>.02,TEXT("second F1 releases the brake"));
    press(1898,EKeys::F6);
    if (T==1906) Expect(Raid.Briefing() && Raid.Can(Slot,1),TEXT("new layout retains gunner"));
    press(1934,EKeys::F1);
    press(1936,EKeys::F);
    if (T==1940) Expect(War.mark.time>0. && Bots->request!=ShotRequest::None,
        TEXT("F places an order from the commander's optics"));
    press(1941,EKeys::X);
    if (T==1945)
    {
        Expect(!War.mark.time && Bots->request==ShotRequest::None,TEXT("X cancels the pending shot"));
        Expect(Bots->hold && !War.hatchOpen && !Tank.gun.shots,TEXT("commander controls the hatch and orders a halt"));
        Capture(TEXT("Squad-Commander.png"));
        Submit(Action::Mark,Lane(StartRoad+25.)+Vec{0.,0.,1.1});
    }
    press(1951,EKeys::O);
    if (T==2040)
    {
        Expect(War.Outside() && Tank.gun.shots==1,TEXT("AI gunner takes the commander's marked shot"));
        Capture(TEXT("Squad-CommanderOpen.png"));
    }
    press(2044,EKeys::E);
    press(2224,EKeys::LeftMouseButton,28);
    if (T==2258)
    {
        Expect(War.mg.Manned() && War.mg.rounds<RoofGun::BeltSize,TEXT("human fires the roof gun"));
        Capture(TEXT("Squad-RoofGun.png"));
    }
    if (T==2265)
    {
        Drill->match.Kill(Slot);
        PracticeEvents();
    }
    if (T==2268) Expect(DeathView() && !FastForward && !Bots->hold,TEXT("commander death holds the cupola view"));
    press(2270,EKeys::V);
    if (T==2272) Expect(SpectatingSquad() && Mode==EPatrolView::Driver,TEXT("V watches a living crewman"));
    press(2274,EKeys::V);
    if (T==2310)
    {
        Expect(SpectatingSquad() && Mode==EPatrolView::Gunner && !Can(Seat::Gunner),
            TEXT("spectator cycles to surviving gunner"));
        Capture(TEXT("Squad-FollowGunner.png"));
    }
    if (T==2315)
    {
        GoHome(PC);
        StartPractice(false,false,true,1);
        Bots->SkipBriefing();
        auto& Match=Drill->match;
        while (Match.state.ready>0) Bots->Advance({},Order);
        // Isolate a track repair and a change of driver from incoming fire.
        for (int Role=3;Role<Capacity;++Role) Match.Kill(Match.state.AtRole(Role));
        War.health=39;
        War.damage=TrackFault|EngineFault|TraverseFault;
        War.sinceHit=8.;
        War.wear.Record({0.,TrackHalf,.5},ScarType::Track,false);
        for (int I=0;I<800 && Match.state.feet[3].task!=Task::Repair;++I) Bots->Advance({},Order);
        PracticeEvents();
    }
    if (T==2325)
    {
        Expect(Raid.Can(Slot,1) && Raid.feet[3].task==Task::Repair && !Raid.Busy(0),
            TEXT("computer driver works on the track outside the Sherman"));
        Capture(TEXT("Squad-TrackRepair.png"));
    }
    press(2330,EKeys::Two);
    if (T==2450)
    {
        Expect(Raid.Can(Slot,0) && (War.damage&TrackFault),TEXT("gunner can take the wheel during a repair"));
        for (int I=0;I<500 && (War.damage&TrackFault);++I) Bots->Advance({},Order);
        PracticeEvents();
    }
    if (T==2462)
    {
        Expect(!(War.damage&TrackFault) && Raid.people[0].OnFoot() && Raid.people[0].next>=0,
            TEXT("mechanic climbs back in through a free hatch"));
        Expect(War.health==39 && War.damage==(EngineFault|TraverseFault),
            TEXT("fitting a track preserves critical hull and other component damage"));
        Capture(TEXT("Squad-Boarding.png"));
    }
    if (T==2570)
    {
        Expect(Raid.Can(Slot,0) && Raid.Can(Raid.AtStation(1),1) && Raid.Can(Raid.AtStation(2),2) &&
            Raid.Count(false,true)==3,TEXT("all three jobs staffed after changing drivers"));
        Capture(TEXT("Squad-Relief.png"));
    }
    if (T==2575)
    {
        GoHome(PC);
        TestReport(true,TEXT("both sides, three Sherman stations, aftermath and crew changes complete"));
        return false;
    }
    return true;
}
