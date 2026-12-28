#include "PatrolRuntime.h"

#if WITH_EDITOR
using namespace Patrol;
using namespace Patrol::Ambush;

// Observe a normal match, with the human engineer idle. Only the camera and
// time step are controlled here. All movement, targeting and fire are AI.
bool FPatrolRuntime::RocketCheck()
{
    const int Tick=TestTicks++;
    if (!Tick)
    {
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
        while (Drill->match.state.ticks<2980 && !Drill->match.state.Finished()) Bots->Advance({});
        PracticeEvents();
    }
    const auto& Man=War.units[1];
    const auto& Friend=Bots->defenders[1];
    for (int I=0;I<(Tick%3==0?1:2);++I)
    {
        Bots->Advance({});
        for (const auto& E:Tank.events) if (E.type==EventType::EnemyShot && E.index==1)
        {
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
    Camera(1./60.);
    const double Side=Smooth(130.,254.,Tick)*(1.-Smooth(501.,597.,Tick));
    const Vec Eye=Man.p+Vec{4.4-1.4*Side,-.25-2.31*Side,2.15-.56*Side};
    const Vec Target=Man.p+Vec{-.95,.74-.72*Side,.95};
    Lens.Location=Patrol::View::Cm(Eye);
    Lens.Rotation=Patrol::View::Axis(Target-Eye).Rotation();
    Lens.FOV=Lens.DesiredFOV=58.f;
    if (Tick>=30 && Tick<810 && Tick%2==0)
        Capture(*FString::Printf(TEXT("Withdrawal/Frame-%04d.png"),(Tick-30)/2));
    if (Tick<812) return true;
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
