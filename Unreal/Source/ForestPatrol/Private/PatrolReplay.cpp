#include "PatrolRuntime.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

using namespace Patrol;

void FPatrolRuntime::RecordFrame()
{
    if (Page!=EPanel::Game || (Mission!=Mission::Ambush && Mission!=Mission::Patrol)) return;
    // Follow simulation ticks during fast-forward. The display clock also
    // captures aiming before the first shot starts the Patrol mission clock.
    // Pausing must not eat the camera's lead-in.
    const double Time=Drill?Raid.ticks*Step:Clock;
    Replay.Observe(Time,Tank,War,Ambushing?&Raid:nullptr,Land.crater);
}

void FPatrolRuntime::BeginReplay()
{
    if (Playback || Page!=EPanel::Game || !War.Finished() || !Replay.Available()) return;
    auto Shot=MakeUnique<FPlayback>();
    if (!Replay.Begin(Shot->Stage,Land)) return;
    Shot->Before=Lens;
    Scenery.EnterReplay(Shot->Stage);
    Scenery.Hands(nullptr,FTransform::Identity,{});
    Scenery.EnterSeat(Tank,0,-1,false,0.);
    Playback=MoveTemp(Shot);
    Sound.Reset();
    Sound.Mute(Muted);
}

void FPatrolRuntime::EndReplay()
{
    Replay.Dismiss();
    if (!Playback) return;
    Lens=Playback->Before;
    Scenery.LeaveReplay(Land);
    Playback.Reset();
    Sound.Reset();
    Sound.Mute(Muted || SilentCasualty());
}

bool FPatrolRuntime::ReplayInput(APlayerController& PC)
{
    if (Page!=EPanel::Game || !War.Finished() || !Replay.Available()) return false;
    const auto Tap=[&](FKey Key){return PC.WasInputKeyJustPressed(Key);};
    if (Replay.Playing() || Replay.Pending())
    {
        const bool Results=Tap(EKeys::M) || Tap(EKeys::Enter) || Tap(EKeys::Escape);
        if (Results || Tap(EKeys::SpaceBar))
        {
            EndReplay();
            if (Results) DeathTime=DebriefDelay;
            return true;
        }
        if (Replay.Pending() && DeathTime>=Art::FinalReplay::Lead)
        {
            // Let a fresh tank kill finish its main pressure wave in the
            // player's own view before changing to the replay camera.
            bool Venting=false;
            for (const auto& Fire:Scenery.Cookoffs())
                if (Fire.Active() && Fire.age+.42>=DeathTime && Fire.age<Fire.Tail()) Venting=true;
            if (!Venting) BeginReplay();
        }
        // In Ambush the live camera remains under local control during
        // the victory banner, including changing spectated teammates.
        return Replay.Playing() || !Ambushing;
    }
    if (Tap(EKeys::P))
    {
        BeginReplay();
        return true;
    }
    return false;
}

bool FPatrolRuntime::ShowReplay(double Dt)
{
    if (!Playback) return false;
    auto& Shot=*Playback;
    auto& Stage=Shot.Stage;
    auto& Picture=Shot.Frame;
    const double Before=Replay.Position();
    const auto Cues=Replay.Advance(Dt,Stage,Picture);
    if (!Replay.Playing())
    {
        EndReplay();
        return false;
    }
    const double Delta=Replay.Position()-Before;
    const auto& WarView=Picture.battle;
    auto& Vehicle=Shot.Vehicle;
    Vehicle.hull=Picture.hull;
    Vehicle.gun=Picture.gun;
    const auto* State=Picture.raid.active?&Picture.raid:nullptr;
    const auto& Shown=Shot.Landing.Present(Vehicle,Stage.crater,State && State->Finished(),Delta);
    auto CameraView=Replay.Camera(Picture,Stage);
    if (Replay.Story().ejected)
    {
        const auto& Fire=Scenery.Cookoffs()[Replay.Story().subject+1];
        const int Victim=Replay.Story().crushed;
        const Vec* Runner=Victim>=0 && Victim<WarView.count?&WarView.units[Victim].p:nullptr;
        Fire.flight.Follow(Stage,Fire.age,CameraView.eye,CameraView.focus,CameraView.fov,Runner);
    }
    Lens.Location=View::Cm(CameraView.eye);
    Lens.Rotation=View::Axis(CameraView.focus-CameraView.eye).Rotation();
    Lens.FOV=Lens.DesiredFOV=float(CameraView.fov);
    Lens.AspectRatioAxisConstraint=EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV;
    Lens.bConstrainAspectRatio=false;
    auto& Post=Lens.PostProcessSettings;
    Post.WeightedBlendables.Array.Reset();
    Post.VignetteIntensity=.36f;
    Post.ColorSaturation=FVector4(1.,1.,.99,1.06);
    Scenery.FrameSubject(CameraView.focus);
    Sound.Listen(true,CameraView.eye);
    Sound.Dive(State && !State->Finished()?State->air.SirenAge(State->ticks):-1.,false);
    // Replay presentation only. No ProcessEvent, hit tests, notices,
    // awards, input submission or network effects are re-issued here.
    for (const auto& Timed:Cues)
    {
        const auto& E=Timed.event;
        const bool Actor=E.index>=0 && E.index<WarView.count;
        if (E.type!=EventType::Destroyed || !Actor || WarView.units[E.index].kind!=Unit::Rocket)
            Scenery.OnEvent(Stage,Shown,WarView,E);
        const bool Rifle=E.type==EventType::SmallArms;
        const Vec Source=E.type==EventType::MachineGun?WarView.GunMuzzle(Shown,FiredFrom(E.amount)):
            Rifle && Actor?WarView.units[E.index].Breech():E.point;
        const bool SMG=State && Actor && E.index<Ambush::DefenderCount && State->feet[E.index].kit==Ambush::Kit::MP40;
        if ((E.type==EventType::MachineGun || E.type==EventType::Blast) &&
            Sound.Heavy(E,CameraView.eye,Source,false,std::abs(E.point.z-Stage.Elevation(E.point))<.16)) continue;
        if (Rifle || E.type==EventType::Shot || E.type==EventType::EnemyShot ||
            E.type==EventType::Blast || E.type==EventType::Crack)
            Sound.OnFootEvent(Shown,E,CameraView.eye,Source,false,SMG);
        else Sound.OnEvent(Shown,E,false);
    }
    Scenery.Opposition(Stage,WarView,Shown,false,Delta,-1,-1,State);
    Scenery.Update(Stage,Shown,CameraView.eye,true,Delta,State,std::max(0.,Replay.Position()-Picture.time));
    Scenery.Roadblock(State);
    Sound.Update(Shown,false,Delta,!WarView.health,Scenery.Cookoffs(),true);
    return true;
}
