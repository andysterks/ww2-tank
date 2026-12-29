#include "PatrolRuntime.h"

#if WITH_EDITOR
#include "AudioMixerBlueprintLibrary.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

using namespace Patrol;
using namespace Patrol::Ambush;

// Editor-only inspection of the actual strike, suspension, armor and hatches.
// Use the same moving camera in each case to compare the resulting silhouettes.
bool FPatrolRuntime::BlastCheck(APlayerController& PC)
{
    const auto* Cmd=FCommandLine::Get();
    int Case=0;
    FParse::Value(Cmd,TEXT("StrikeCase="),Case);
    const bool Film=FParse::Param(Cmd,TEXT("ReplayFilm"));
    const bool Audio=FParse::Param(Cmd,TEXT("DeterministicAudio"));
    const int Hz=Audio?30:60;
    const int Frame=(TestTicks++-Hz)*60/Hz;
    const bool OverDeck=Case<4 || Case==5;
    const bool Fatal=Case<4 || Case==6;
    const int Panel=Case<4?Case:0;
    const Art::BlastArmor Quarter{Panel};
    constexpr double Road=62.;
    if (Frame==-60)
    {
        if (auto* Overlay=PC.GetHUD()) Overlay->bShowHUD=false;
        StartPractice(false,false,true,-3);
        Bots=MakeUnique<Ambush::Squad>(Drill->match);
        Bots->Start(8,-3);
        Bots->SkipBriefing();
        Slot=Bots->human;
        Mode=EPatrolView::Overhead;
        HideUI=true;
        auto& S=Drill->match.state;
        Tank.Place(Lane(Road),RouteHeading(Road));
        Tank.gun.bearing=Case==1?1.8:Case==2?-1.58:Case==3?.9*Pi:0.;
        War.health=Fatal?30:MaxHealth;
        S.ticks=DiveTicks-105;
        const Vec Local=Quarter.InQuarter({1.28,OverDeck?-.84:-2.4,0.});
        S.air={Land.Ground(Tank.hull.Point(Local)),0,Tank.hull.yaw};
        PracticeEvents();
    }
    if (Frame==0 && Film && Audio) UAudioMixerBlueprintLibrary::StartRecordingOutput(&PC,10.f);
    auto& Game=Drill->match;
    const int Tick=DiveTicks-105+FMath::Max(Frame,0)*100/60;
    while (Game.state.ticks<Tick && !Game.state.Finished())
    {
        const bool Intact=War.health>0;
        Game.Advance();
        if (Intact && !War.health) CheckTurretHistory(Unit::Sherman,War.wear);
        PracticeEvents();
    }
    if (Game.state.Finished()) Replay.Dismiss();
    Camera(1./Hz);
    const auto Base=Lane(Road);
    const Vec F=Direction(RouteHeading(Road))*(Quarter.Front()?1.:-1.),R=Direction(RouteHeading(Road)).Right()*(-Quarter.Side());
    const double T=Smooth(40.,322.,double(Frame));
    Vec Eye=Base+F*(9.68-2.95*T)+R*(-9.71+1.86*T)+Vec{0,0,2.88+1.51*T};
    Vec Target=Base+F*.49-R*.22+Vec{0,0,.43+.59*(1.-T)};
    double Fov=57.-T;
    if (Frame>=324)
    {
        const double D=Smooth(286.,502.,double(Frame));
        Target=Tank.hull.Point(Quarter.InQuarter({1.29,-.76,1.72}));
        Eye=Target+F*(3.21-1.65*D)+R*(-4.0+.107*D)+Vec{0.,0.,2.61+.265*D};
        Fov=46.;
    }
    // Leave headroom for the roof vent before pushing in on the breach.
    const double Rise=Fatal?Smooth(65.,126.,Frame)*(1.-Smooth(248.,323.,Frame)):0.;
    Eye=Eye+(Eye-Target-Vec{0.,0.,1.91})*(.58*Rise);
    Target.z+=3.04*Rise;
    Fov+=12.7*Rise;
    // A fixed-height view makes the height of the jets and any clipping
    // against the turret or ground easier to judge than an orbit.
    if (FParse::Param(Cmd,TEXT("FireProfile")))
    {
        const double Track=Smooth(0.,488.,Frame);
        Eye=Land.Ground(Base+F*(14.85-.92*Track)-R*(2.78+1.02*Track))+Vec{0.,0.,1.58};
        const double LookUp=Smooth(64.,145.,Frame)*(1.-Smooth(252.,362.,Frame));
        Target=Base+Vec{0.,0.,1.34+2.34*LookUp};
        Fov=48.+28.*LookUp;
        const auto& Fire=Scenery.Cookoffs()[0];
        Fire.flight.Follow(Land,Fire.age,Eye,Target,Fov);
    }
    Lens.Location=Patrol::View::Cm(Eye);
    Lens.Rotation=Patrol::View::Axis(Target-Eye).Rotation();
    Lens.FOV=Lens.DesiredFOV=float(Fov);
    if (Frame==40) Expect(Scenery.ShowsBlast({}),TEXT("Intact before detonation"));
    if (Frame==182 || Frame==442)
    {
        const auto& Fire=Scenery.Cookoffs()[0];
        Expect(Fire.Active()==Fatal && (Fire.Hatch()>1.9)==Fatal,TEXT("Only a destroyed Sherman vents through the hatch"));
        if (Frame==442 && FParse::Param(Cmd,TEXT("ThrowTurret")))
            Expect(Scenery.ShowsTurretLoss(0) && Fire.flight.landing>0. && Fire.flight.landing<Fire.age,
                TEXT("The detached turret has landed"));
        if (Fatal && Frame==182)
            Expect((Fire.roof.p-Tank.hull.position).Length()<3.3 && Fire.roof.axis.z>.45 &&
                Fire.sources[0].axis.Length()>.99,TEXT("Ignition anchored on the settling turret"));
    }
    if (Frame==182 || Frame==442)
    {
        const auto Hit=Art::BlastArmor::From(War.wear,!War.health,Tank.gun.bearing);
        Expect(Land.crater.active && (!War.health)==Fatal && Hit.panel==Panel,TEXT("Correct side and health"));
        Expect(Hit.Torn()==(Fatal && OverDeck) && Scenery.ShowsBlast(Hit),TEXT("Correct plates, hatch and fire"));
    }
    if (Frame>=0 && Frame<486 && Frame%2==0 && (Film || Frame==40 || Frame==72 ||
        Frame==98 || Frame==114 || Frame==174 || Frame==208 || Frame==218 ||
        Frame==226 || Frame==234 || Frame==242 || Frame==252 || Frame==272 || Frame==296 || Frame==316 || Frame==334 || Frame==348 || Frame==368 || Frame==414 || Frame==466))
        Capture(*FString::Printf(TEXT("Replay/Frame-%04d.png"),Frame/2));
    if (Frame==486 && Film && Audio)
        UAudioMixerBlueprintLibrary::StopRecordingOutput(&PC,EAudioRecordingExportType::WavFile,TEXT("Replay"),TEXT(""));
    if (Frame<492) return true;
    TestReport(true,FString::Printf(TEXT("Stuka armor %d, health %d"),Case,War.health));
    return false;
}

// Observe a normal match, with the human engineer idle. Only the camera and
// time step are controlled here. All movement, targeting and fire are AI.
bool FPatrolRuntime::RocketCheck(APlayerController& PC)
{
    const auto* Cmd=FCommandLine::Get();
    const bool Audio=FParse::Param(Cmd,TEXT("DeterministicAudio"));
    const bool Stills=FParse::Param(Cmd,TEXT("SmokeStills"));
    int Angle=0;
    FParse::Value(Cmd,TEXT("SmokeView="),Angle);
    const int Hz=Audio?30:60;
    const int Frame=(TestTicks++-Hz)*60/Hz;
    // Allow enough lead-in and recovery for the longer reload on layout 3.
    constexpr int Start=3170,End=1320;
    if (Frame==-60)
    {
        if (auto* Overlay=PC.GetHUD()) Overlay->bShowHUD=false;
        StartPractice(false,false,true,-2);
        Bots=MakeUnique<Ambush::Squad>(Drill->match);
        Bots->Start(3,-2);
        Bots->SkipBriefing();
        // Attach the observer to the Sherman so the idle engineer's
        // death camera cannot replace the exterior shot. Bots->human
        // remains the engineer throughout the simulation.
        Slot=Drill->match.state.AtRole(0);
        Mode=EPatrolView::Overhead;
        HideUI=true;
        TestStep=0;
        while (Drill->match.state.ticks<Start && !Drill->match.state.Finished()) Bots->Advance({});
        PracticeEvents();
    }
    if (Frame==0 && Audio) UAudioMixerBlueprintLibrary::StartRecordingOutput(&PC,23.f);
    const auto& Man=War.units[1];
    const auto& Friend=Bots->defenders[1];
    while (Drill->match.state.ticks<Start+Frame*100/60 && !Drill->match.state.Finished())
    {
        Bots->Advance({});
        for (const auto& E:Tank.events) if (E.type==EventType::EnemyShot && E.index==1)
        {
            UE_LOG(LogTemp,Display,TEXT("Rocket launch frame %d at simulation tick %d"),Frame/2,Drill->match.state.ticks);
            if (TestStep==0) TestStep=1;
            else if (TestStep==3) TestStep=4;
        }
        PracticeEvents();
        const auto& Body=Raid.feet[1];
        if (TestStep==1 && Body.task==Task::Reload)
        {
            const auto Eye=FootEye(Man,Body);
            Expect((Man.p-Friend.firedFrom).FlatSq()>Square(3.65) && Land.Trace(Eye,Friend.threat).hit &&
                Land.Trace(Eye,Friend.threat+Vec{0,0,1.28}).hit,TEXT("Otto reaches cover before loading"));
            TestStep=2;
        }
        if (TestStep==2 && Body.loaded) TestStep=3;
    }
    Camera(1./Hz);
    const double Side=Smooth(210.,322.,Frame)*(1.-Smooth(745.,910.,Frame));
    Vec Eye=Man.p+Vec{4.4-1.4*Side,-.25-2.31*Side,2.15-.56*Side};
    Vec Target=Man.p+Vec{-.95,.74-.72*Side,.95};
    double Fov=58.;
    const auto& Launch=Raid.smoke[0];
    if (Angle)
    {
        const Vec FiringSpot=Launch.fired>=0?Launch.origin:FootEye(Man,Raid.feet[1]);
        Target=FiringSpot;
        if (Angle==1)
        {
            Eye=Tank.hull.Point({.4,-.15,2.98});
            Fov=28.;
        }
        else
        {
            Eye=Target+Vec{7.63,-2.65,1.73};
            Target=Target+Vec{-.52,.43,.42};
        }
    }
    Lens.Location=Patrol::View::Cm(Eye);
    Lens.Rotation=Patrol::View::Axis(Target-Eye).Rotation();
    Lens.FOV=Lens.DesiredFOV=float(Fov);
    Sound.Listen(true,Eye);
    if (Frame==420) Expect(Launch.Active(Raid.ticks) && (Launch.origin-Man.p).FlatSq()>Square(3.),
        TEXT("smoke stays behind as the shooter withdraws"));
    if (Frame==967) Expect(!Launch.Active(Raid.ticks),TEXT("smoke clears before the next launch"));
    if (Frame>=0 && Frame<End && Frame%2==0 && (!Stills || Frame==120 || Frame==182 ||
        Frame==202 || Frame==226 || Frame==284 || Frame==380 || Frame==604 || Frame==796 || Frame==1214))
        Capture(*FString::Printf(TEXT("Withdrawal/Frame-%04d.png"),Frame/2));
    if (Frame==End && Audio)
        UAudioMixerBlueprintLibrary::StopRecordingOutput(&PC,EAudioRecordingExportType::WavFile,TEXT("Withdrawal"),TEXT(""));
    if (Frame<End+6) return true;
    Expect(TestStep==4,TEXT("AI launcher clears the old position, reloads and fires again"));
    TestReport(true,TEXT("launch and withdrawal"));
    return false;
}

// Same seeded match as TacticsChecks::SecondAmbush. Remove the human
// launcher at 15.5 seconds. Everything else is the normal six-player sim.
// The wide shot compresses the run across the woods. Cut to the Sherman
// approaching the second mine without pausing or issuing any orders.
bool FPatrolRuntime::InterceptCheck()
{
    const int Frame=TestTicks++-30;
    if (Frame==-30)
    {
        StartPractice(false,false,true,-1);
        Bots=MakeUnique<Ambush::Squad>(Drill->match);
        Bots->Start(2,-1);
        Bots->SkipBriefing();
        Slot=Drill->match.state.AtRole(0);
        Mode=EPatrolView::Overhead;
        HideUI=true;
        TestStep=0;
    }
    auto& Game=Drill->match;
    // Capture 30 frames per second with continuous time at each cut.
    const int At=Frame<180?3600+Frame*10/3:Frame<270?4200+(Frame-180)*20/3:
        Frame<414?4800+(Frame-270)*50/3:Frame<702?7200+(Frame-414)*10/3:10160+(Frame-702)*10/3;
    while (Game.state.ticks<At && !Game.state.Finished())
    {
        if (!Game.state.ready && Game.state.ticks==1550 && Game.state.people[Bots->human].Alive())
            Game.Kill(Bots->human);
        Bots->Advance({});
        if (Game.state.ticks==At || (Frame>=0 && At-Game.state.ticks<9)) PracticeEvents();
    }
    const auto& Otto=War.units[1];
    if (Bots->defenders[1].intercepting && RoadAt(Tank.hull.position)<260. && RoadAt(Otto.p)>280.)
        TestStep=1;
    if (TestStep==1 && Raid.mines[1].active) TestStep=2;
    if (TestStep==2 && !Raid.mines[1].active && (War.damage&TrackFault)) TestStep=3;
    Camera(1./60.);
    Vec Eye,Target;
    float Fov=58.f;
    if (Frame<128)
    {
        Eye=Vec{129.56,9.49,3.25};
        Target=Vec{125.96,8.14,2.63};
    }
    else if (Frame<270)
    {
        Eye=Otto.p+Vec{3.74,-1.48,2.07};
        Target=Otto.p+Vec{-.42,.61,1.01};
    }
    else if (Frame<414)
    {
        Eye={116.,15.,155.};
        Target={116.,54.,0.};
        Fov=74.f;
    }
    else if (Frame<702)
    {
        const double Rise=Smooth(414.,564.,Frame);
        Eye=Otto.p+Vec{3.1-.91*Rise,.89,1.86+.58*Rise};
        Target=Otto.p+Vec{-.23,.48,1.04-.47*Rise};
    }
    else
    {
        const double Dolly=Smooth(711.,847.,Frame);
        Eye={67.+1.63*Dolly,104.52,2.48-.85*Dolly};
        Target=Tank.hull.Point({1.1,0.,.89});
        Fov=48.f;
    }
    Lens.Location=Patrol::View::Cm(Eye);
    Lens.Rotation=Patrol::View::Axis(Target-Eye).Rotation();
    Lens.FOV=Lens.DesiredFOV=Fov;
    if (Frame>=0 && Frame<882)
        Capture(*FString::Printf(TEXT("Interception/Frame-%04d.png"),Frame));
    if (Frame<884) return true;
    Expect(TestStep==3,TEXT("Engineer crosses the woods and catches the Sherman with a fresh mine"));
    TestReport(true,TEXT("second ambush"));
    return false;
}

bool FPatrolRuntime::CasualtyCheck()
{
    // Capture the real local camera, including the route from the cupola
    // to the roof. The editor supplies actions at fixed times only.
    const int Tick=TestTicks++;
    constexpr double FrameTime=1./60.;
    const Vec FieldPos=Route(50.);
    const double HeadingAt=RouteHeading(50.);
    const Vec F=Direction(HeadingAt);
    if (Tick==0 || Tick==410 || Tick==680 || Tick==1000 || Tick==1140)
    {
        const int Station=Tick<680?-1:Tick<1000?0:Tick<1140?2:-1;
        StartPractice(false,false,true,Station);
        Bots->Start(42483,Station);
        auto& Game=Drill->match;
        Game.state.ready=1;
        Game.Advance();
        Tank.Place(Route(67.),HeadingAt+Pi);
        if (Station<0)
        {
            auto& Man=War.units[0];
            Man.p=FieldPos;
            Man.yaw=Man.aim=Game.state.feet[0].yaw=FootInput.yaw=HeadingAt;
            Man.elevation=Game.state.feet[0].pitch=FootInput.pitch=-.045;
            Game.state.feet[0].kit=Kit::Rifle;
        }
        if (Tick==1000)
        {
            Game.Command(Slot,Game.state.revision,Action::Hatch);
            for (int I=0;I<103;++I) Game.Advance();
            Game.Command(Slot,Game.state.revision,Action::Mount);
            for (int I=0;I<245;++I) Game.Advance();
            Expect(War.mg.Manned(),TEXT("at the grips before leaving the Sherman"));
        }
        PracticeEvents();
        Camera(0.);
    }
    auto& Game=Drill->match;
    auto& State=Game.state;
    auto& Man=War.units[0];
    if (Tick==60 || Tick==1195)
    {
        const bool Exploded=Tick==1195;
        Man.CasualtyAt(0,Man.p+Vec{0.,0.,.94},F,Exploded);
        Man.hp=Man.members=0;
        Game.Kill(Slot);
    }
    if (Tick==216 || Tick==255)
    {
        const auto* Body=Scenery.RemainsAt(LossIndex);
        Expect(Body && !Body->Fragmented() && DeathView(),TEXT("follow grounded casualty until V"));
        if (Body && Tick==255)
            ProcessEvent({EventType::Blast,Land.Ground(Body->Location()),-1,HeadingAt,int(Burst::ShellHE)});
    }
    if (Tick==320 || Tick==1274)
    {
        const auto* Body=Scenery.RemainsAt(LossIndex);
        Expect(Body && Body->Fragmented() && DeathView(),TEXT("camera stays on airborne head"));
    }
    if (Tick==440) Man.Wound(0,SmallArm::Pistol,HitZone::Arm,6.);
    if (Tick==475) Expect(Soldier().bleed>0 && Soldier().bandage,TEXT("bandage is available"));
    if (Tick==671) Expect(!Soldier().bleed && !Soldier().bandage,TEXT("bandage stops bleeding"));
    if (Tick==709 || Tick==1050) Game.Command(Slot,State.revision,Action::Dismount);
    if (Tick==826 || Tick==926) Game.Command(Slot,State.revision,Action::Hatch);
    if (Tick==821) Expect(OnFoot() && Raid.lids[0].lift>.99,TEXT("front hatch is open"));
    if (Tick==916) Expect(Raid.lids[0].lift<.01,TEXT("manual closure from the front deck"));
    if (Tick==1081) Expect(OnFoot() && Raid.lids[2].lift>.99 && !War.mg.Busy(),TEXT("single control leaves roof gun"));
    if (!Out() && State.people[Slot].OnFoot())
    {
        Ambush::Input Sample{0.,0.,FootInput.yaw,FootInput.pitch};
        Sample.aid=Tick>=482 && Tick<668;
        Game.Move(Slot,State.revision,Sample);
    }
    for (int I=0;I<(Tick%3==0?1:2);++I) Game.Advance();
    PracticeEvents();
    if (!DeathView()) Camera(FrameTime);
    if (Tick>=817 && Tick<1000)
    {
        Tank.gun.bearing=.49*Smooth(841.,932.,Tick);
        const Vec Eye=Tank.hull.Point({4.49,-3.37,4.16});
        Lens.Location=Patrol::View::Cm(Eye);
        Lens.Rotation=Patrol::View::Axis(Tank.hull.Point({1.43,-.18,1.78})-Eye).Rotation();
        Lens.FOV=Lens.DesiredFOV=48.f;
    }
    if (Tick==386) FollowSquad(true);
    if (Tick==401) Expect(SpectatingSquad(),TEXT("V follows a teammate after the fall"));
    if (Tick%2==0 && Tick>=24 && Tick<1430)
        Capture(*FString::Printf(TEXT("Casualty/Frame-%04d.png"),(Tick-24)/2));
    if (Tick>=1432)
    {
        TestReport(true,TEXT("casualty, blast, first aid, driver and roof hatches"));
        return false;
    }
    return true;
}
#endif
