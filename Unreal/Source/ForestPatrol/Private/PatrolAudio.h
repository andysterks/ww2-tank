#pragma once

#include "CoreMinimal.h"
#include "Simulation/Sherman.h"

class APatrolTank;
class UAudioComponent;

namespace Patrol::View
{
enum class Cue : int { Engine, Tracks, Servo, Birds, Breeze, Cannon, Impact, Burst, Wood, Case, Reload, Clank,
    Crash, Ring, Rifle, Fifty, Count };

class Soundscape
{
public:
    void Start(APatrolTank& Owner);
    void Update(const Sherman& Tank, bool Inside, double Delta);
    void OnEvent(const Sherman& Tank, const Event& What, bool Inside);
    void Mute(bool Value);
    void Reset();
    void Stop();
private:
    UAudioComponent* Clips[int(Cue::Count)]{};
    double CaseDelay = 0., BurstDelay = 0., ImpactGain = 0., CrackDelay = 0., RingTime=0.;
    bool Quiet = false;
    void Play(Cue Id, float Gain, float Pitch = 1.f);
};
}
