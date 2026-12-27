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
    const int T=++TestTicks;
    auto press=[&](int tick,FKey key,int duration=1) {
        if (T==tick || T==tick+duration) TestKey(PC,key,T==tick);
    };
    if (T==14) Capture(TEXT("Squad-Home.png"));
    press(18,EKeys::Enter);
    press(25,EKeys::Down);
    press(30,EKeys::Down);
    press(35,EKeys::Down);
    if (T==39) Capture(TEXT("Squad-Menu.png"));
    press(43,EKeys::Enter);
    if (T>48 && T<460 && (!Bots || !Drill || Online || Remote || !OnFoot()))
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
    if (T==101) Expect(Bots->friends[0].ordered || Bots->friends[1].ordered,TEXT("F1 assigns cover"));
    press(105,EKeys::F2);
    if (T==111) Expect(!Bots->friends[0].ordered && !Bots->friends[1].ordered && Bots->friends[0].sector>145.,TEXT("F2 orders a fallback"));
    press(119,EKeys::F3);
    press(126,EKeys::V);
    press(130,EKeys::F7);
    if (T==134) Expect(Bots->friends[1].gun && !Drill->hold && Raid.Deploying(),TEXT("F3 resumes plan, practice shortcuts cannot stop the opponent"));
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
        Expect(Soldier().rockets==RocketCount,TEXT("teammates never spend the player's ammunition"));
        StartPractice();
        Raid.result=Ambush::Result::Destroyed;
        War.outcome=Outcome::Lost;
        War.health=0;
        War.units[0].p=Lane(78.);
        FootInput.yaw=RouteHeading(78.);
        FootInput.pitch=0.;
    }
    press(398,EKeys::W,52);
    press(412,EKeys::LeftMouseButton);
    if (T==450)
    {
        Expect(Roam.Active && (Roam.Walker.p-Lane(78.)).Length()>1.7 &&
            (War.units[0].p-Lane(78.)).Length()<.001 && Soldier().rockets==RocketCount && WatchingFinish(),
            TEXT("survivor walks without changing the result, firing or moving the authoritative soldier"));
        Capture(TEXT("Squad-Aftermath.png"));
    }
    press(454,EKeys::M);
    if (T==459) Expect(!WatchingFinish() && Raid.Finished(),TEXT("M skips the aftermath"));
    if (T==461) { GoHome(PC); StartPractice(); Submit(Action::UseGun); }
    if (T==555)
    {
        Expect(Soldier().gun==0,TEXT("mounted for end-of-round check"));
        Raid.result=Ambush::Result::Time;
        War.outcome=Outcome::Lost;
    }
    press(559,EKeys::S,32);
    if (T==595)
    {
        Expect(Roam.Active && Soldier().gun==0 && Roam.Body.travel>.6,TEXT("field gun operator can walk away"));
        StartPractice(true,true);
        Raid.result=Ambush::Result::Reached;
        War.outcome=Outcome::Won;
    }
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
    }
    if (T==1318)
    {
        Expect(SpectatingSquad() && FollowMan==1 && Mode==EPatrolView::Foot &&
            Player().dead && !FastForward,TEXT("one life, spectator follows Otto"));
        Capture(TEXT("Squad-Spectator.png"));
    }
    press(1322,EKeys::V);
    press(1326,EKeys::SpaceBar);
    press(1329,EKeys::LeftMouseButton);
    if (T==1344)
    {
        Expect(FollowMan==2 && FastForward && SilentCasualty() && Player().dead && Raid.ticks>165 &&
            Soldier().rockets==RocketCount,TEXT("spectator changes view and pace without firing"));
        Drill->match.Kill(5);
        PracticeEvents();
        Expect(FollowMan==1,TEXT("follow surviving teammate after a casualty"));
        Drill->match.Kill(3);
        PracticeEvents();
        Expect(Mode==EPatrolView::Driver && FollowMan<0 && !Can(Seat::Driver),
            TEXT("spectator watches final approach without taking controls"));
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
        const Vec At=Person.p-Direction(Person.aim)*.34+Direction(Person.aim).Right()*2.38;
        War.units[0].p=Surface(At.x,At.y);
        FootInput={0.,0.,Wrap(Person.aim-Pi*.5),-.464};
    }
    if (T==1394) Capture(TEXT("Squad-OttoProne.png"));
    if (T==1397) War.units[1].prone=false;
    if (T==1406) Capture(TEXT("Squad-OttoKneeling.png"));
    if (T==1408)
    {
        War.units[1].tanker=War.units[1].working=true;
        War.units[1].rifle=true;
    }
    if (T==1416) Capture(TEXT("Squad-Mechanic.png"));
    if (T==1419)
    {
        auto& Person=War.units[1];
        Person.CasualtyAt(0,Person.p,Direction(Person.aim),false);
        Person.members=Person.hp=0;
    }
    if (T==1490) Capture(TEXT("Squad-FallenCrew.png"));
    if (T==1495)
    {
        GoHome(PC);
        TestReport(true,TEXT("offline squad, aftermath and station changes complete"));
        return false;
    }
    return true;
}
