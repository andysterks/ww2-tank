#include "PatrolRuntime.h"

#if WITH_EDITOR
#include "AudioMixerBlueprintLibrary.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ShaderCompiler.h"

using namespace Patrol;
using namespace Patrol::Ambush;

// Exercise the rare branch with a real finishing hit. Vary only a
// pre-existing scratch in this editor fixture. No override in gameplay.
void FPatrolRuntime::CheckTurretHistory(Unit Type,Wear& Hits)
{
    const auto* Cmd=FCommandLine::Get();
    const bool Throw=FParse::Param(Cmd,TEXT("ThrowTurret"));
    if (!Throw && !FParse::Param(Cmd,TEXT("KeepTurret"))) return;
    int Variant=0;
    FParse::Value(Cmd,TEXT("FlightVariant="),Variant);
    for (int I=-200;I<200;++I)
    {
        Wear Candidate;
        Candidate.Record({I*.01,1.24,1.34},ScarType::Spall,false);
        for (int J=0;J<Hits.count;++J)
        {
            const auto& Mark=Hits.spots[J];
            Candidate.Record(Mark.p,Mark.type,Mark.turret);
        }
        if ((Art::TurretFlight::Select(Type,Candidate)!=0)==Throw && Variant--<=0)
        {
            Hits=Candidate;
            return;
        }
    }
    Expect(false,TEXT("A qualifying impact history exists for this fixture"));
}

// End-to-end editor check. The simulation fires the weapon or drives over
// the line. The regular recorder, camera, HUD and controls own playback.
bool FPatrolRuntime::ReplayCheck(APlayerController& PC)
{
    if (!TestTicks && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return true;
    const int T=TestTicks++;
    int Case=0, Seed=8;
    FParse::Value(FCommandLine::Get(),TEXT("ReplayCase="),Case);
    FParse::Value(FCommandLine::Get(),TEXT("ReplaySeed="),Seed);
    const bool Crossing=Case==1, Dive=Case==2, Runner=Case==3, Rifle=Case==4;
    const bool WalkUnder=Case==7;
    const bool Dismounted=Runner || Rifle, PatrolEnd=Case==5, Crush=Case==6 || WalkUnder;
    if (T==0 && PatrolEnd)
    {
        Ambushing=false;
        Play(Mission::Patrol);
        auto& Panzer=War.units[0];
        for (int I=1; I<War.count; ++I) War.units[I].hp=War.units[I].members=0;
        Panzer.hp=1;
        Panzer.reload=18.;
        Panzer.decision=20.;
        for (int I=0; I<690 && !War.Finished(); ++I)
        {
            Order.gunner=Tank.Lay(Panzer.AimAt());
            Order.gunner.fire=I==467;
            Advance(Step);
            if (!Panzer.hp) CheckTurretHistory(Panzer.kind,Panzer.wear);
            RecordFrame();
        }
        Expect(War.outcome==Outcome::Won && Replay.Available(),TEXT("Patrol recorded the final AP shot"));
        if (!Replay.Available())
        {
            TestReport(false,FString::Printf(TEXT("Patrol shots %d hp %d remaining %d outcome %d t %.2f frames %d page %d mode %d session %d"),
                Tank.gun.shots,Panzer.hp,War.Remaining(),int(War.outcome),War.elapsed,int(Replay.Count()),int(Page),int(Mission),int(Online)));
            return false;
        }
        TestStamp=Raid.ticks;
        TestStep=TestFlags=0;
    }
    else if (T==0)
    {
        StartPractice();
        Drill->Start(Seed,Dismounted || Crush?0:-1);
        auto& S=Drill->match.state;
        Slot=Crossing || Runner?0:Practice::Defender;
        if (Crush)
        {
            // Place an escaped driver in the path of a reproducible toss.
            // Only the fixture sees the future. The match still has to
            // detect a real impact, kill the last survivor and end the run.
            int Road=62;
            FParse::Value(FCommandLine::Get(),TEXT("ImpactRoad="),Road);
            Tank.Place(Route(Road),RouteHeading(Road));
            War.wear={};
            War.damage=0;
            War.health=15;
            War.units[0].p=Route(Road-18.);
            S.people[0].station=-1;
            auto& Last=War.units[DefenderCount];
            Last.hp=S.feet[DefenderCount].condition;
            Last.members=1;
            S.feet[DefenderCount].support=Support::Ground;
            const Vec Hit=Tank.hull.Point({-2.81,.12,1.32}),Velocity=Tank.hull.Forward()*110.;
            auto Trial=MakeUnique<Battle>(War);
            Sherman Target=Tank;
            Trial->Incoming(Target,Trial->units[0],Hit,Velocity);
            CheckTurretHistory(Unit::Sherman,Trial->wear);
            Art::TurretFlight Toss;
            Toss.Prepare(Unit::Sherman,Trial->wear,Land,TurretPath::Mount(Tank),TurretPath::Release);
            if (Trial->health || Toss.path.empty())
            {
                TestReport(false,TEXT("Crush test requires a throwing knockout"));
                return false;
            }
            War.wear.Record(Trial->wear.spots[0].p,ScarType::Spall,false);
            Last.p=Land.Ground(Toss.At(Toss.landing+.18).Point({.08,0.,.425}));
            const auto Face=Tank.hull.position-Last.p;
            Last.aim=Last.yaw=S.feet[DefenderCount].yaw=std::atan2(Face.y,Face.x);
            if (WalkUnder)
            {
                // Everyone aboard dies on impact. The winning defender
                // stays under the falling turret in the local walkaround.
                War.units[0].p=Last.p;
                S.feet[0].yaw=Last.aim;
                Last.hp=Last.members=0;
                S.people[0].station=0;
            }
            Raid=S;
            ChooseCamera();
            for (int I=0;I<940 && !S.Finished();++I)
            {
                if (I==116)
                {
                    const auto Response=War.Incoming(Tank,War.units[0],Hit,Velocity);
                    Tank.events.push_back({EventType::Blast,Hit,0,Tank.hull.yaw,int(Response)});
                    PracticeEvents();
                }
                Drill->match.Advance();
                PracticeEvents();
            }
            if (!WalkUnder) Expect(Last.fallen[0].cause==Fall::Crushed && S.people[0].dead && S.people[1].Alive(),
                TEXT("Turret crushes the dismounted driver and spares the defender"));
        }
        else if (Dismounted)
        {
            S.people[0].station=-1;
            auto& Last=War.units[DefenderCount];
            Last.hp=S.feet[DefenderCount].condition;
            Last.members=1;
            Last.p=Lane(Runner?367.:356.);
            Last.aim=Last.yaw=S.feet[DefenderCount].yaw=RouteHeading(367.);
            S.feet[0].kit=Kit::Rifle;
            War.units[0].rifle=true;
            War.units[0].p=Route(371.,-2.55);
            S.ticks=11000;
        }
        else if (Crossing)
        {
            Tank.Place(Lane(363.),RouteHeading(363.));
            Drill->next=365;
            S.ticks=900;
        }
        else if (Dive)
        {
            Tank.Place(Lane(62.),RouteHeading(62.));
            S.ticks=DiveTicks-495;
            S.air={Land.Ground(Tank.hull.Point({1.28,-.84,0.})),0,Tank.hull.yaw};
            Drill->hold=true;
            War.health=30;
        }
        else
        {
            War.health=15;
            S.ticks=0;
        }
        Raid=S;
        ChooseCamera();
        // Fast-forward the prelude. Each cue follows the normal path into
        // the ring buffer. No fabricated replay shots or camera transforms.
        for (int I=0; I<1430 && !Crush && !S.Finished(); ++I)
        {
            if (Dismounted)
            {
                const auto& Last=War.units[DefenderCount];
                const Vec ToGoal=Lane(FinishRoad)-Last.p;
                Ambush::Input Run;
                Run.yaw=std::atan2(ToGoal.y,ToGoal.x);
                Run.forward=Runner?1.:.25;
                Run.sprint=Runner;
                if (Rifle)
                {
                    const Vec Sight=FootEye(Last,S.feet[DefenderCount])-FootEye(War.units[0],S.feet[0]);
                    Ambush::Input Look;
                    Look.yaw=std::atan2(Sight.y,Sight.x)+.4*(1.-Smooth(161.,400.,I));
                    Look.pitch=std::atan2(Sight.z,std::sqrt(Sight.FlatSq()));
                    Look.aiming=I>245;
                    Look.steady=I>375;
                    Drill->match.Move(Practice::Defender,S.revision,Look);
                    if (I==475) Drill->match.Command(Practice::Defender,S.revision,Action::FireFoot);
                }
                Drill->Advance(Run);
                PracticeEvents();
                continue;
            }
            auto& Body=S.feet[0];
            auto& SoldierView=War.units[0];
            const Vec Target=Tank.hull.Point({2.02,-.09,1.378});
            const auto Delta=Target-FootEye(SoldierView,Body);
            Ambush::Input Aim;
            Aim.yaw=std::atan2(Delta.y,Delta.x)-.32*(1.-Smooth(226.,438.,I));
            Aim.pitch=std::atan2(Delta.z,std::sqrt(Delta.FlatSq()))+.012;
            Aim.aiming=I>280;
            Aim.steady=I>393;
            if (!Crossing && !Dive && I==470)
            {
                Drill->match.Move(Practice::Defender,S.revision,Aim);
                Drill->match.Command(Practice::Defender,S.revision,Action::FireFoot);
                PracticeEvents();
            }
            const bool Intact=War.health>0;
            Drill->Advance(Aim);
            if (Intact && !War.health) CheckTurretHistory(Unit::Sherman,War.wear);
            PracticeEvents();
        }
        Expect(S.Finished() && Replay.Available(),TEXT("Match ended with a playable history"));
        Expect(S.result==(Crossing || Runner?Result::Reached:Rifle?Result::NoCrew:Result::Destroyed),TEXT("Expected ending"));
        if (!Replay.Available())
        {
            TestReport(false,FString::Printf(TEXT("case %d ticks %d shots %d hp %d"),Case,S.ticks,War.units[0].shots,War.health));
            return false;
        }
        TestStamp=Raid.ticks;
        TestStep=TestFlags=0;
    }
    // Test the displayed meshes and fire, not just the replay's state.
    if (Dive && T>2)
    {
        const auto Hit=Art::BlastArmor::From(War.wear,true,Tank.gun.bearing);
        if (T==5) Expect(Hit.Torn() && Scenery.ShowsBlast(Hit),TEXT("Live strike ruptures the deck"));
        if (Replay.Playing() && TestFlags==4)
            Expect(Scenery.ShowsBlast({}),TEXT("Rewind removes the hole and its light"));
        if (Replay.Playing() && Replay.Progress()>.91 && Replay.Progress()<.93)
            Expect(Scenery.ShowsBlast(Hit),TEXT("Impact restores the same torn plates"));
        if (TestStep>1 && T-TestStep==23)
            Expect(Scenery.ShowsBlast(Hit),TEXT("Skipping the replay restores the wreck"));
        if (TestStep>1 && T-TestStep==29)
            Expect(Scenery.ShowsBlast({}),TEXT("Restart restores the intact tank"));
    }
    const bool CaptureFilm=FParse::Param(FCommandLine::Get(),TEXT("ReplayFilm"));
    const bool OfflineAudio=FParse::Param(FCommandLine::Get(),TEXT("DeterministicAudio"));
    const bool Audio=CaptureFilm && OfflineAudio;
    const int Frequency=OfflineAudio?30:60;
    const bool ArmorKill=!Crossing && !Dismounted;
    const auto& Fire=Scenery.Cookoffs()[PatrolEnd?1:0];
    const bool Thrown=Replay.Story().ejected;
    if (Thrown && Fire.age>4.85 && Fire.previous<=4.85)
        Expect(Scenery.ShowsTurretLoss(PatrolEnd?1:0),TEXT("The cast turret and gun follow the same path onto the ground"));
    if (ArmorKill && !TestStep && T==Frequency*2)
        Expect(Fire.Active() && Fire.Hatch()>1.9,TEXT("Hatch opens before automatic replay"));
    if (ArmorKill && Replay.Playing() && TestFlags==4)
        Expect(!Fire.Active() && Fire.Hatch()==0.,TEXT("Intact turret during rewind"));
    if (ArmorKill && Replay.Playing() && TestFlags%Frequency==0 && Replay.Progress()>.9)
        Expect(Fire.age>2. && Fire.Hatch()>1.9,TEXT("Replay repeats the ammunition cook-off"));
    if (!TestStep && Replay.Playing())
    {
        if (Audio) UAudioMixerBlueprintLibrary::StartRecordingOutput(&PC,16.f);
        const double Lead=Thrown?Art::TurretFlight::ReplayTail:ArmorKill?Art::Cookoff::ReplayTail:Art::FinalReplay::Lead;
        if (FParse::Param(FCommandLine::Get(),TEXT("ThrowTurret")))
            Expect(Thrown,TEXT("The rare turret loss is present in the recorded knockout"));
        Expect(std::abs(double(T)/Frequency-Lead)<.15,TEXT("The original hit is visible before the replay"));
        Expect(!Crossing || Replay.Story().finish==Art::FinalReplay::Finish::Checkpoint,TEXT("Follow the crossing tank"));
        Expect(!Dive || Replay.Story().strike,TEXT("Identify the air strike"));
        Expect(Crossing || Dive || Runner || PatrolEnd || Crush || Replay.Story().shooter==0,TEXT("Find the final shooter"));
        if (WalkUnder)
            Expect(Thrown && Roam.Crushed && Out() && Player().Alive() && War.units[0].Up() &&
                Raid.result==Result::Destroyed && Replay.Story().crushed<0,
                TEXT("Post-match fall leaves the win and replay untouched"));
        else if (Crush)
            Expect(Thrown && Replay.Story().crushed==DefenderCount,TEXT("Rewind to the launch that killed the driver"));
        Expect(!PatrolEnd || (Replay.Story().shooter==-1 && Replay.Story().subject==0),TEXT("Patrol follows the Sherman's target"));
        Expect(!Runner || Replay.Story().finish==Art::FinalReplay::Finish::Runner,TEXT("Follow the surviving runner"));
        Expect(!Rifle || (Replay.Story().finish==Art::FinalReplay::Finish::Infantry && Replay.Story().gunfire),
            TEXT("Follow the rifle shot"));
        TestStep=1;
    }
    if (TestStep==1)
    {
        if (Replay.Playing())
        {
            const int N=TestFlags++;
            const int Skip=Frequency/30;
            // The largest jet falls between the one-second snapshots.
            const bool Peak=ArmorKill && Fire.age>2.57 && Fire.age<2.81 && (N/Skip)%6==0;
            if (N%Skip==0 && (CaptureFilm || N%Frequency==0 || Peak || (Thrown && Fire.age>=2.27 && N%(Frequency/5)==0)))
                Capture(*FString::Printf(TEXT("Replay/Frame-%04d.png"),N/Skip));
        }
        else
        {
            if (Audio) UAudioMixerBlueprintLibrary::StopRecordingOutput(&PC,EAudioRecordingExportType::WavFile,TEXT("Replay"),TEXT(""));
            if (ArmorKill)
                Expect(Fire.age>=Fire.Tail() && Fire.age<Fire.Tail()+.32 && Fire.flight.Loose(Fire.age)==Thrown,
                    TEXT("Return to the original wreck after the main burst or landing"));
            Expect(TestFlags>=Frequency*5 && TestFlags<Frequency*(Thrown?16:10),TEXT("Moderately slowed playback with a short tail"));
            Expect(Raid.ticks==TestStamp && !Playback && WatchingFinish()==!PatrolEnd,TEXT("Correct post-match screen restored"));
            if (!PatrolEnd) TestKey(PC,EKeys::M,true);
            TestStep=T;
        }
    }
    if (TestStep>1)
    {
        const int N=T-TestStep;
        if (N==1 && !PatrolEnd) TestKey(PC,EKeys::M,false);
        if (N==4)
        {
            Expect(!WatchingFinish(),TEXT("M opens results"));
            Capture(TEXT("Replay/Result.png"));
        }
        if (N==10) TestKey(PC,EKeys::P,true);
        if (N==11) TestKey(PC,EKeys::P,false);
        if (N==14)
        {
            Expect(Replay.Playing(),TEXT("P plays the same ending again"));
        }
        if (N==19) TestKey(PC,EKeys::SpaceBar,true);
        if (N==20) TestKey(PC,EKeys::SpaceBar,false);
        if (N==23)
        {
            if (ArmorKill) Expect(Fire.age>=Fire.Tail() && Fire.Hatch()>1.9,TEXT("Skip preserves the open hatch"));
            Expect(!Replay.Playing() && !Playback && !WatchingFinish() && Raid.ticks==TestStamp,
                TEXT("Space skips without starting another round"));
            const auto Items=Buttons();
            Expect(Items.Num()==3 && Items.Last().Label.Contains(TEXT("Replay")),TEXT("A results button offers another viewing"));
            Activate(PC,Items.Num()-1);
            Expect(Replay.Playing(),TEXT("Results button plays the ending"));
        }
        if (N==26)
        {
            if (PatrolEnd) Reset();
            else StartPractice(true);
            Expect(!Replay.Available() && !Replay.Playing(),TEXT("No stale replay on restart"));
        }
        if (N==30)
        {
            TestReport(true,FString::Printf(TEXT("case %d playback %d frames"),Case,TestFlags));
            return false;
        }
    }
    if (T<Frequency*23+35) return true;
    TestReport(false,TEXT("Replay timeout"));
    return false;
}
#endif
