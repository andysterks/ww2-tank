#pragma once

#include "CoreMinimal.h"
#include "Simulation/Sherman.h"
#include "Art/Cookoff.h"

class APatrolTank;
class UAudioComponent;

namespace Patrol::View
{
enum class Cue : int { Engine, Tracks, Servo, Birds, Breeze, Cannon, Impact, Burst, Wood, Case, Reload, Clank,
    Crash, Ring, Rifle, Pull, Step1, Step2, Step3, RifleNear, Cycle, GunNear, Climb,
    MP40, Siren, EngineWorld, TracksWorld, RifleFar, DistantStep1, DistantStep2, DistantStep3, Report, MP40Far,
    Fifty1, Fifty2, Fifty3, Fifty4, Fifty5, Fifty6, Dirt1, Dirt2, Dirt3, HE1, HE2, HE3,
    Bow1, Bow2, Bow3, Bow4, Coax1, Coax2, Coax3, Coax4, Steel1, Steel2, Steel3, Steel4, Steel5,
    Cookoff, CookoffBlast, CookoffCrack, CookoffSnap, CookoffLid, Cookfire, Blowoff, Count };

class Soundscape
{
public:
    void Start(APatrolTank& Owner);
    void Update(const Sherman& Tank, bool Inside, double Delta,bool Wreck,
                std::span<const Art::Cookoff> Fires,bool Slow=false);
    void OnEvent(const Sherman& Tank, const Event& What, bool Inside);
    void OnFootEvent(const Sherman& Tank, const Event& What, Vec Ear, Vec Source, bool OwnShot,bool SMG=false);
    bool Heavy(const Event& What,Vec Ear,Vec Muzzle,bool Cabin,bool Soil);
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
    // Independent flight times keep the next round from cancelling the previous impact.
    struct Arrival
    {
        Cue clip{};
        Vec at;
        double delay=0.;
        float gain=0.f,pitch=1.f,cutoff=0.f;
    };
    Arrival arrivals[20]{};
    int shots=0,impacts=0,bursts=0,bowShots=0,coaxShots=0,steelShots=0;
    void Armor(const Event& What,Vec Ear,bool Cabin,double Flight=0.);
    void Schedule(Cue Clip,Vec At,double Delay,double Gain,double Pitch,bool Cabin);
    void Arrive(const Arrival& A);
    double CaseDelay = 0., BurstDelay = 0., ImpactGain = 0., CrackDelay = 0., RingTime=0.;
    double DuckTime=0.;
    bool Quiet = false;
    bool SirenPlaying=false;
    int BurningVehicle=-1;
    bool Outside = false;
    Vec Position;
    void Play(Cue Id, float Gain, float Pitch = 1.f);
};
}
