#pragma once

#include "CoreMinimal.h"
#include "Simulation/Sherman.h"

class APatrolTank;
class UAudioComponent;

namespace Patrol::View
{
enum class Cue : int { Engine, Tracks, Servo, Birds, Breeze, Cannon, Impact, Burst, Wood, Case, Reload, Clank,
    Crash, Ring, Rifle, Fifty, Pull, Step1, Step2, Step3, RifleNear, Cycle, GunNear, Climb, Cookoff,
    MP40, Siren, EngineWorld, TracksWorld, RifleFar, DistantStep1, DistantStep2, DistantStep3, Report, MP40Far, Count };

class Soundscape
{
public:
    void Start(APatrolTank& Owner);
    void Update(const Sherman& Tank, bool Inside, double Delta,bool Wreck=false);
    void OnEvent(const Sherman& Tank, const Event& What, bool Inside);
    void OnFootEvent(const Sherman& Tank, const Event& What, Vec Ear, Vec Source, bool OwnShot,bool SMG=false);
    void Dive(double Age,bool Interior);
    void NearMiss(double Strength);
    void Listen(bool Infantry,Vec Eyes);
    void Exert() { Play(Cue::Pull,.94f); }
    void Rustle() { Play(Cue::Clank,.22f,.69f); }
    void Vault() { Play(Cue::Climb,.81f); }
    void Walk(int StepNumber,double Speed,Vec At,double Distance=0.);
    void Mute(bool Value);
    void Reset();
    void Stop();
private:
    UAudioComponent* Clips[int(Cue::Count)]{};
    double CaseDelay = 0., BurstDelay = 0., ImpactGain = 0., CrackDelay = 0., RingTime=0.;
    double DuckTime=0., Secondary=0., BurnGain=0.;
    bool Quiet = false;
    bool SirenPlaying=false;
    bool Outside = false;
    Vec Position;
    void Play(Cue Id, float Gain, float Pitch = 1.f);
};
}
