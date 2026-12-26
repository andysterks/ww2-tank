#include "PatrolRuntime.h"

using namespace Patrol;
using namespace Patrol::Ambush;

void FPatrolRuntime::StartPractice(bool Repeat,bool NextRole)
{
    if (Online || Remote) return;
    const uint32 Seed=Repeat && Drill ? Drill->seed : FPlatformTime::Cycles();
    const int PreviousRole=Drill?Drill->crewRole:-1;
    const int Role=NextRole?(PreviousRole<0?0:PreviousRole==0?2:-1):PreviousRole;
    Drill.Reset();
    Ambushing=true;
    Slot=Role<0?Practice::Defender:0;
    Raid={};
    Play(Mission::Ambush);
    Drill=MakeUnique<Practice>(Land,Tank,War);
    Drill->Start(Seed,Role);
    Raid=Drill->match.state;
    ChooseCamera();
    const auto& Body=Soldier();
    FootInput={0.,0.,Body.yaw,Body.pitch};
    StanceEye=Body.EyeHeight();
    Heading=Tank.hull.yaw;
    Order.shell=Tank.gun.round;
    Order.gunner={Tank.gun.bearing,Tank.gun.elevation};
    Camera(0.);
    PracticeEvents();
}

void FPatrolRuntime::PracticeEvents()
{
    const bool Died=!Out() && Drill->match.state.people[Slot].dead;
    const int Previous=Soldier().gun;
    const auto Before=Player();
    Raid=Drill->match.state;
    const bool Change=Before.next!=Player().next || Before.station!=Player().station;
    if (Change)
    {
        Order={};
        Order.shell=Tank.gun.round;
        Order.gunner={Tank.gun.bearing,Tank.gun.elevation};
        SeatStart=NetTime;
        SeatOffset=Raid.Progress(Player());
        Exerted=false;
        Chart=false;
        ChooseCamera();
        FootInput={};
        StanceEye=Soldier().EyeHeight();
        StepsAt=Stride=Soldier().travel;
    }
    for (const Event& What:Tank.events) ProcessEvent(What);
    Tank.events.clear();
    if (OnFoot() && (Change || Previous!=Soldier().gun))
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
        Drill->Advance(FootInput,Order);
        PracticeEvents();
        Accumulator-=Step;
    }
}
