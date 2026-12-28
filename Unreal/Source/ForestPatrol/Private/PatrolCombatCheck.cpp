#include "PatrolRuntime.h"
#include "PatrolMode.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

using namespace Patrol;

void FPatrolRuntime::Capture(const TCHAR* Name) const
{
    const FString Path=FPaths::ConvertRelativePathToFull(FPaths::ScreenShotDir()/FString(Name));
    FScreenshotRequest::RequestScreenshot(Path,false,false);
}

void FPatrolRuntime::TestKey(APlayerController& PC, FKey Key, bool Down) const
{
    PC.InputKey(FInputKeyEventArgs::CreateSimulated(Key,Down ? IE_Pressed : IE_Released,Down ? 1.f : 0.f));
}

void FPatrolRuntime::Expect(bool Value, const FString& Name)
{
    TestLog+=(Value ? TEXT("OK   ") : TEXT("FAIL "))+Name+TEXT("\n");
    if (!Value) CheckPassed=false;
}

void FPatrolRuntime::TestReport(bool Good, const FString& Summary)
{
    const bool Pass=Good && CheckPassed;
    const FString Tag=AmbushChecking ? TEXT("PatrolAmbushCheck") : CombatChecking ? TEXT("PatrolBattleCheck") : TEXT("PatrolCrewCheck");
    const FString S=FString::Printf(TEXT("%s %s %s %s\n%s"),*Tag,Pass?TEXT("PASS"):TEXT("FAIL"),*TestRole,*Summary,*TestLog);
    FFileHelper::SaveStringToFile(S,*(FPaths::ProjectSavedDir()/(Tag+TEXT(".txt"))));
    UE_LOG(LogTemp,Display,TEXT("%s"),*S);
    FPlatformMisc::RequestExitWithStatus(false,Pass ? 0 : 1);
}

bool FPatrolRuntime::CheckCombat(APlayerController& PC)
{
#if WITH_EDITOR
    if (!TestTicks && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return false;
#endif
    if (Shifting())
    {
        // Scripted input pauses during the climb. The roof gun keeps
        // dismounting on the live clock, so inspect it at the start.
        if (TestTicks>=2425 && TestTicks<2461 && Mode==EPatrolView::Gunner &&
            War.Exposed() && War.mg.Busy() && War.mg.closeAfter) TestFlags=1;
        return true;
    }
    ++TestTicks;
    auto Tap=[&](int Frame,FKey Key) {
        if (TestTicks==Frame || TestTicks==Frame+1) TestKey(PC,Key,TestTicks==Frame);
    };
    Tap(27,EKeys::Down);
    Tap(33,EKeys::Enter);
    Tap(46,EKeys::Enter);
    Tap(81,EKeys::Four);
    Tap(98,EKeys::F);
    Tap(119,EKeys::G);
    Tap(125,EKeys::Z);
    Tap(154,EKeys::F);
    Tap(185,EKeys::F);
    Tap(216,EKeys::One);
    Tap(250,EKeys::Two);
    Tap(293,EKeys::Three);
    Tap(312,EKeys::Z);
    Tap(342,EKeys::Z);
    Tap(464,EKeys::F);
    Tap(548,EKeys::R); // A stray reload key must leave the debrief intact.
    Tap(554,EKeys::Escape);
    Tap(559,EKeys::Down);
    Tap(562,EKeys::Enter);
    Tap(574,EKeys::Enter);
    Tap(585,EKeys::B);
    Tap(601,EKeys::N);
    Tap(631,EKeys::N);
    Tap(637,EKeys::H);
    Tap(652,EKeys::H);
    auto PositionFor=[&](int Id,Shell Round)
    {
        Play(Mission::Patrol);
        const Enemy& Target=War.units[Id];
        for (int Offset=27; Offset>8; --Offset)
        {
            const double At=Target.road-Offset;
            Tank.Place(Route(At),RouteHeading(At));
            Tank.gun.round=Order.shell=Round;
            Order.gunner=Tank.Lay(Target.AimAt());
            Tank.gun.bearing=Order.gunner.bearing;
            Tank.gun.elevation=Order.gunner.elevation;
            if (War.Predict(Land,Tank).actor==Id) break;
        }
        View(EPatrolView::Gunner);
        Zoom=Target.kind==Unit::Rocket ? 4. : 2.;
    };
    // Inspect the remote sectors from the generated road with the full forest trace.
    if (TestTicks>=668 && TestTicks<788)
    {
        constexpr int Sector[]={1,2,3,4,6};
        const TCHAR* Image[]={TEXT("25-Rockets.png"),TEXT("26-Luchs.png"),TEXT("27-Pak43.png"),
            TEXT("28-Panther.png"),TEXT("29-Tiger.png")};
        const int Index=(TestTicks-668)/24, K=(TestTicks-668)%24;
        const int Id=Sector[Index];
        if (K==0) PositionFor(Id,Id==1 || Id==3 ? Shell::HE : Shell::AP);
        if (K==17)
        {
            Expect(Observed==Id && IsHit,FString::Printf(TEXT("sector %d optical contact"),Id+1));
            Capture(Image[Index]);
        }
        if ((Id==1 || Id==3) && K==18) TestKey(PC,EKeys::F,true);
        if ((Id==1 || Id==3) && K==19) TestKey(PC,EKeys::F,false);
        if ((Id==1 || Id==3) && K==23) Expect(!War.units[Id].Up(),TEXT("HE clears exposed troops or gun"));
    }
    if (TestTicks>=790 && TestTicks<883 && !War.Finished()) Advance(.33);
    Tap(918,EKeys::Escape);
    Tap(924,EKeys::Down);
    Tap(928,EKeys::Down);
    Tap(932,EKeys::Enter);
    Tap(939,EKeys::One);
    Tap(942,EKeys::Period);
    Tap(945,EKeys::Two);
    Tap(948,EKeys::SpaceBar);
    Tap(951,EKeys::A);
    Tap(954,EKeys::F);
    Tap(968,EKeys::Escape);
    Tap(980,EKeys::RightMouseButton);
    Tap(992,EKeys::O);
    Tap(1040,EKeys::RightMouseButton); // Still lifting.
    Tap(1057,EKeys::RightMouseButton);
    Tap(1064,EKeys::O);
    Tap(1112,EKeys::Tab);
    Tap(1126,EKeys::Tab);
    Tap(1131,EKeys::O);
    Tap(1179,EKeys::Three);
    Tap(1230,EKeys::Four);
    Tap(1235,EKeys::O);
    Tap(1580,EKeys::Four);
    Tap(1586,EKeys::J);
    Tap(1614,EKeys::F);
    Tap(1704,EKeys::F);
    Tap(1974,EKeys::F);
    Tap(2046,EKeys::F);
    Tap(2130,EKeys::O);
    Tap(2178,EKeys::E); // Mounting requires a fully open hatch.
    Tap(2198,EKeys::E);
    Tap(2262,EKeys::RightMouseButton);
    Tap(2278,EKeys::F);
    Tap(2397,EKeys::O);
    Tap(2425,EKeys::Three);
    switch (TestTicks)
    {
        case 30:
            Expect(Page==EPanel::Home,TEXT("main menu"));
            Capture(TEXT("10-Title.png")); break;
        case 41:
            Expect(Page==EPanel::PatrolMenu,TEXT("patrol selection"));
            break;
        case 50:
            Expect(War.count==7 && War.mission==Mission::Patrol,TEXT("public solo patrol starts with all seven positions"));
            // Isolated combat fixture checks victory and defeat at the first position.
            Play(Mission::Contact);
            Capture(TEXT("11-Missions.png")); break;
        case 74:
            Expect(Page==EPanel::Game && War.count==1 && IsHit,TEXT("first enemy in the sights"));
            Capture(TEXT("12-Contact.png")); break;
        case 95:
            Expect(Mode==EPatrolView::Commander && IsHit,TEXT("independent commander's optics"));
            Capture(TEXT("13-Commander.png")); break;
        case 114:
            Expect(War.mark.id==0 && War.mark.time>10.,TEXT("commander target designation"));
            Capture(TEXT("14-Marked.png")); break;
        case 143:
            Expect(Mode==EPatrolView::Gunner && Zoom==2. && IsHit,TEXT("gunner receives mark"));
            Capture(TEXT("15-Sight.png")); break;
        case 156:
            Expect(Scenery.HasTrace() && Tank.gun.inFlight,TEXT("shot is visible while travelling"));
            Capture(TEXT("16a-Tracer.png")); break;
        case 157: Capture(TEXT("16-Shell.png")); break;
        case 158: Capture(TEXT("16c-Flight.png")); break;
        case 164: Capture(TEXT("16b-Strike.png")); break;
        case 209:
            Expect(Tank.gun.shots==1 && Tank.gun.hits==1 && Tank.gun.reload>3.,TEXT("AP hit and reload lockout"));
            Expect(War.units[0].wear.Pierced() && !Scenery.HasTrace(),TEXT("AP breach persists after tracer fades"));
            Capture(TEXT("17-Impact.png")); break;
        case 245: Capture(TEXT("18-Overhead.png")); break;
        case 278: Capture(TEXT("19-Visor.png")); break;
        case 373:
            Capture(TEXT("20-Armor.png")); break;
        case 409:
            Expect(War.units[0].shots>0,TEXT("Panzer returned fire"));
            Expect(War.wear.count>0,TEXT("Sherman retained the incoming impact"));
            Capture(TEXT("21-Incoming.png")); break;
        case 413:
            View(EPatrolView::Overhead);
            Boom=BoomDemand=9.1;
            Orbit=2.64;
            Incline=17.;
            HideUI=true;
            break;
        case 446: Capture(TEXT("21b-Sherman.png")); break;
        case 455:
            View(EPatrolView::Gunner);
            HideUI=false;
            Order.gunner=Tank.Lay(War.units[0].AimAt());
            break;
        case 543:
            Expect(War.outcome==Outcome::Won && Tank.gun.hits==2,TEXT("two AP hits won the mission"));
            Capture(TEXT("22-Debrief.png")); break;
        case 552:
            Expect(War.outcome==Outcome::Won && Tank.gun.hits==2,TEXT("R cannot restart a completed mission")); break;
        case 615:
            Expect(War.count==7 && War.mission==Mission::Patrol && Chart,TEXT("seven positions and map"));
            Expect(Tank.gun.round==Shell::HE && Tank.gun.reload>1.,TEXT("changing to HE takes time"));
            Capture(TEXT("23-Map.png")); break;
        case 646:
            Expect(Paused,TEXT("solo mission pauses"));
            Capture(TEXT("24-Controls.png")); break;
        case 663:
            Expect(!Paused && War.health==MaxHealth && War.elapsed==0.,TEXT("clean mission reset"));
            break;
        case 788:
            Play(Mission::Contact);
            War.outcome=Outcome::Fighting;
            break;
        case 909:
            Expect(War.outcome==Outcome::Lost && War.health==0,TEXT("idle crew is defeated"));
            Capture(TEXT("30-Lost.png"));
            break;
        case 962:
            Expect(Page==EPanel::Join && JoinText==TEXT("1.2#AF"),TEXT("manual address, separator and code input"));
            Capture(TEXT("31-Join.png"));
            break;
        case 973:
            Expect(Page==EPanel::Home,TEXT("return to main menu"));
            Play(Mission::Contact);
            War.units[0].reload=90.;
            View(EPatrolView::Commander);
            break;
        case 987:
            Expect(BehindGlass() && Zoom==1.,TEXT("closed hatch blocks binoculars")); break;
        case 1047:
            Expect(War.Exposed() && !War.Outside() && Zoom==1.,TEXT("binoculars wait for the lid to finish opening")); break;
        case 1055:
            Expect(War.Outside() && !BehindGlass(),TEXT("open hatch gives unobstructed view"));
            Capture(TEXT("32-Open.png")); break;
        case 1063:
            Expect(War.Outside() && Zoom==4.,TEXT("binoculars raised with open hatch"));
            Capture(TEXT("33-Binoculars.png")); break;
        case 1120:
            Expect(HideUI && BehindGlass() && Zoom==1. && !War.Exposed() && War.commanderAlive,
                TEXT("ducking back into cover keeps protected optics with the HUD hidden"));
            Capture(TEXT("34-Glass.png")); break;
        case 1225:
            Expect(Mode==EPatrolView::Gunner && !War.hatch && War.commanderAlive,
                TEXT("leaving the station closes the hatch")); break;
        case 1594:
            Expect(Mode==EPatrolView::Gunner && !War.commanderAlive && !War.mark.time && War.health==MaxHealth,
                TEXT("enemy machine gun can kill a spotter without destroying the Sherman"));
            Capture(TEXT("35-Exposed.png")); break;
        case 1600:
            PositionFor(1,Shell::AP);
            Expect(War.commanderAlive && !War.hatch && !War.wear.count,TEXT("fresh mission restores crew and vehicle")); break;
        case 1645:
            Expect(War.units[1].fallen[0].cause==Fall::Shot && War.units[1].Up(),TEXT("precise AP takes one man out of the fight"));
            Capture(TEXT("36-AP.png")); break;
        case 1690: PositionFor(1,Shell::HE); Zoom=1.; break;
        case 1721: Capture(TEXT("36b-HE.png")); break;
        case 1733:
            Expect(!War.units[1].Up() && War.units[1].fallen[0].cause==Fall::Blast &&
                War.units[1].fallen[1].cause!=Fall::None,TEXT("HE throws the entire rocket team"));
            Capture(TEXT("37-Blast.png")); break;
        case 1782: Capture(TEXT("37b-Fall.png")); break;
        case 1926:
            Tank.Place(Route(81.),RouteHeading(81.));
            View(EPatrolView::Overhead);
            Boom=BoomDemand=10.5;
            Orbit=.21; Incline=38.; HideUI=true;
            break;
        case 1956: Capture(TEXT("38-Aftermath.png")); break;
        case 1960: PositionFor(3,Shell::HE); break;
        case 2005:
            Expect(!War.units[3].Up() && War.units[3].fallen[0].cause!=Fall::None &&
                War.units[3].fallen[1].cause!=Fall::None,TEXT("gun crew falls away from destroyed 88"));
            Capture(TEXT("39-GunCrew.png")); break;
        case 2010:
        {
            Play(Mission::Contact);
            const Enemy& Target=War.units[0];
            const Vec Axis=Direction(Target.yaw);
            Order.gunner=Tank.Lay(Target.p+Axis*2.957+Axis.Right()*1.26+Vec{0.,0.,.64});
            Tank.gun.bearing=Order.gunner.bearing;
            Tank.gun.elevation=Order.gunner.elevation;
            Orbit=-.29; Incline=18.; Boom=BoomDemand=22.;
            HideUI=true;
            break;
        }
        case 2048: Capture(TEXT("40-OverheadTracer.png")); break;
        case 2050: Capture(TEXT("40b-OverheadTrail.png")); break;
        case 2089:
            Expect((War.units[0].damage&TrackFault)!=0 && War.units[0].hp>90,
                TEXT("shot through the tread disables movement with minor hull damage"));
            View(EPatrolView::Gunner);
            Zoom=4.;
            break;
        case 2113: Capture(TEXT("41-BrokenTrack.png")); break;
        case 2125:
        {
            PositionFor(1,Shell::AP);
            for (auto& Bot:War.units) Bot.gunDisabled=Bot.reload=Bot.decision=55.;
            View(EPatrolView::Commander);
            const Gunner Lay=War.mg.Lay(Tank,War.units[1].AimAt());
            Glance=Lay.bearing;
            GlanceUp=Lay.elevation;
            break;
        }
        case 2185:
            Expect(War.Exposed() && !War.Outside() && !War.mg.Busy(),TEXT("roof gun waits for an open hatch")); break;
        case 2288:
            Expect(War.mg.state==MountState::Mounting && War.Exposed() && Zoom==1. &&
                War.mg.rounds==100 && !War.mark.time,TEXT("spotter mounts exposed without optics, marks or shots"));
            Capture(TEXT("42-Mounting.png")); break;
        case 2354:
            Expect(War.mg.Manned() && War.Outside() && War.mg.rounds==100,TEXT("roof gun ready"));
            Capture(TEXT("43-Fifty.png")); break;
        case 2360: TestKey(PC,EKeys::F,true); break;
        case 2368: Capture(TEXT("44-Burst.png")); break;
        case 2389: TestKey(PC,EKeys::F,false); break;
        case 2395:
            Expect(War.mg.rounds>=95 && War.mg.rounds<98 && Tank.gun.shots==0 && War.units[1].members!=3,
                TEXT("held trigger hits infantry independently of cannon")); break;
        case 2396:
        {
            const Vec At=Land.Ground(War.units[1].p-Direction(Tank.hull.yaw+War.mg.bearing)*3.);
            TestFlags=Scenery.GroundHits();
            ProcessEvent({EventType::MachineGun,At,-1,Tank.hull.yaw+War.mg.bearing,1});
            Expect(Scenery.GroundHits()==TestFlags,TEXT("bullet travels before dirt impact"));
            break;
        }
        case 2408:
            Expect(Scenery.GroundHits()==(TestFlags+1)%160,TEXT("roof .50 leaves a terrain mark"));
            TestFlags=0;
            Capture(TEXT("44b-Dirt.png")); break;
        case 2418:
            Expect(War.mg.state==MountState::Dismounting && War.Outside() && War.mg.closeAfter,
                TEXT("cover request leaves spotter exposed while dismounting"));
            Capture(TEXT("45-Dismount.png")); break;
        case 2461:
            Expect(TestFlags==1,TEXT("switching stations cannot skip dismount"));
            Expect(Mode==EPatrolView::Gunner && !War.mg.Busy() && !War.hatchOpen,
                TEXT("roof gun is released by the end of the climb")); break;
        case 2544:
            Expect(!War.hatch && !War.mg.Busy() && War.commanderAlive,TEXT("hatch closes after dismount"));
            TestReport(true,TEXT("Solo combat, armor, casualties and commander .50 cal"));
            return false;
    }
    return true;
}
