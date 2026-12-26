#include "PatrolRuntime.h"

using namespace Patrol;
using namespace Patrol::Ambush;

void FPatrolRuntime::StartPractice(bool Repeat)
{
    if (Online || Remote) return;
    const uint32 Seed=Repeat && Drill ? Drill->seed : FPlatformTime::Cycles();
    Drill.Reset();
    Ambushing=true;
    Slot=Practice::Defender;
    Raid={};
    Play(Mission::Ambush);
    Drill=MakeUnique<Practice>(Land,Tank,War);
    Drill->Start(Seed);
    Raid=Drill->match.state;
    ChooseCamera();
    const auto& Body=Soldier();
    FootInput={0.,0.,Body.yaw,Body.pitch};
    StanceEye=Body.EyeHeight();
    Heading=Tank.hull.yaw;
    Camera(0.);
    PracticeEvents();
}

void FPatrolRuntime::PracticeEvents()
{
    const bool Died=!Out() && Drill->match.state.people[Slot].dead;
    const int Previous=Soldier().gun;
    Raid=Drill->match.state;
    for (const Event& What:Tank.events) ProcessEvent(What);
    Tank.events.clear();
    if (Previous!=Soldier().gun)
    {
        const auto& Body=Soldier();
        const auto& Weapon=War.units[Body.gun>=0?FirstGun+Body.gun:Player().Man()];
        FootInput.yaw=Weapon.aim;
        FootInput.pitch=Weapon.elevation;
        TurnLag=LiftLag=0.;
    }
    if (Died || Raid.Finished())
    {
        Chart=false;
        Menu=0;
        Sound.Mute(Muted || Out());
    }
}

void FPatrolRuntime::PracticeFrame(double Dt)
{
    if (Out() || Raid.Finished()) return;
    Clock+=Dt;
    Accumulator+=Dt;
    while (Accumulator+1.e-9>=Step && !Out() && !Raid.Finished())
    {
        Drill->Advance(FootInput);
        PracticeEvents();
        Accumulator-=Step;
    }
}
