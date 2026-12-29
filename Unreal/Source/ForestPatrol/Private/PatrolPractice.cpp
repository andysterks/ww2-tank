#include "PatrolRuntime.h"

using namespace Patrol;
using namespace Patrol::Ambush;

void FPatrolRuntime::StartPractice(bool Repeat,bool NextRole,bool WithSquad,int Station)
{
    if (Online || Remote) return;
    const bool TeamGame=WithSquad || Bots.IsValid();
    if (!TeamGame && !AdminBuild && !(AmbushChecking && TestRole==TEXT("Squad"))) return;
    const uint32 Seed=Repeat && Drill ? Drill->seed : FPlatformTime::Cycles();
    const int PreviousRole=Drill?Drill->crewRole:-1;
    const int Role=WithSquad?Station:NextRole?(PreviousRole<0?0:PreviousRole==0?2:-1):(Drill?PreviousRole:Station);
    Bots.Reset();
    Drill.Reset();
    Ambushing=true;
    Slot=Role<0?Practice::Defender:0;
    Raid={};
    Play(Mission::Ambush);
    Drill=MakeUnique<Practice>(Land,Tank,War);
    if (TeamGame)
    {
        Drill->seed=Seed;
        Drill->crewRole=Role;
        Bots=MakeUnique<Ambush::Squad>(Drill->match);
        Bots->Start(Seed,Role,AmbushChecking?0u:FPlatformTime::Cycles());
        Slot=Bots->human;
    }
    else Drill->Start(Seed,Role);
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
    const bool Brief=Raid.Briefing(),Deploy=Raid.Deploying();
    Raid=Drill->match.state;
    if ((Brief && !Raid.Briefing()) || (Deploy && !Raid.Deploying())) Chart=false;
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
    if (Died) StartLoss();
    if (SpectatingSquad()) FollowSquad();
    for (const Event& What:Tank.events) ProcessEvent(What);
    Tank.events.clear();
    RecordFrame();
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
        Sound.Mute(Muted || SilentCasualty());
    }
}

int FPatrolRuntime::NextAlly() const
{
    if (!Out()) return -1;
    const int start=FollowSlot>=0?FollowSlot:Slot;
    for (int step=1;step<=Ambush::Capacity;++step)
    {
        const int candidate=(start+step)%Ambush::Capacity;
        const auto& ally=Raid.people[candidate];
        if (candidate!=Slot && ally.Alive() && ally.Defender()==Player().Defender() &&
            !Raid.feet[ally.Man()].down) return candidate;
    }
    return -1;
}

void FPatrolRuntime::FollowSquad(bool Cycle)
{
    // Spectating is always opt-in and stays with the chosen person when
    // they board, change seats or dismount. No opposing views or orders.
    if (!Out()) return;
    if (Cycle) FollowSlot=NextAlly();
    if (FollowSlot<0) return;
    const auto& Ally=Raid.people[FollowSlot];
    if (!Ally.Alive() || Ally.Defender()!=Player().Defender() || Raid.feet[Ally.Man()].down)
    {
        FollowSlot=FollowMan=-1;
        Mode=Player().OnFoot()?EPatrolView::Foot:EPatrolView(Player().station+1);
        // Cut straight back to the resting view. A smoothed flight from a
        // distant spectator target could reveal the intervening terrain.
        FallCamera(1.);
        return;
    }
    const int Next=Ally.OnFoot()?Ally.Man():-1-Ally.station;
    const auto Target=Next<0?EPatrolView(-Next):EPatrolView::Foot;
    if (Next!=FollowMan || Mode!=Target)
    {
        FollowMan=Next;
        View(Target);
        TurnLag=LiftLag=KickTime=Flash=0.;
        if (Next>=0)
        {
            StanceEye=EyeBody().EyeHeight();
            AimBlend=EyeBody().ads;
            StepsAt=Stride=EyeBody().travel;
        }
    }
    if (Target==EPatrolView::Commander && Bots) Glance=Bots->LookDirection();
    Sound.Mute(Muted || SilentCasualty());
}

void FPatrolRuntime::PracticeFrame(double Dt)
{
    if ((Out() && !Bots) || Raid.Finished()) return;
    Clock+=Dt;
    Accumulator+=Dt*(Out() && Bots && FastForward?4.:1.);
    while (Accumulator+1.e-9>=Step && (!Out() || Bots) && !Raid.Finished())
    {
        if (Bots) Bots->Advance(Out()?Ambush::Input{}:FootInput,Order);
        else Drill->Advance(FootInput,Order);
        PracticeEvents();
        Accumulator-=Step;
    }
}
