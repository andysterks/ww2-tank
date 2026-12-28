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
        Bots->Start(Seed,Role);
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
    if (SpectatingSquad()) FollowSquad();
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
        Sound.Mute(Muted || SilentCasualty());
    }
}

void FPatrolRuntime::FollowSquad(bool Cycle)
{
    // Follow an infantryman while anyone on our side is alive. Once both
    // are down, watch the Sherman finish or a surviving tanker on foot.
    const int Old=FollowMan;
    int Next=-1;
    if (Player().Defender())
    {
        const int Preferred=Old==2?2:1;
        for (int Id:{Preferred,3-Preferred})
            if (War.units[Id].Up() && (Next<0 || Cycle)) Next=Id;
    }
    if (!Player().Defender())
    {
        // A tanker may follow only surviving US crew. Negative values
        // index the three sights. A positive value follows a man outside.
        int Views[3]{}, Count=0, Current=-1;
        for (const auto& P:Raid.people)
        {
            if (!P.Alive() || P.Defender()) continue;
            const int Id=P.OnFoot()?P.Man():-1-P.station;
            if (Old==Id) Current=Count;
            Views[Count++]=Id;
        }
        if (Count) Next=Views[Current<0?0:(Current+int(Cycle))%Count];
    }
    else if (Next<0)
    {
        for (const auto& P:Raid.people)
            if (!P.Defender() && P.Alive() && P.OnFoot() && !P.reached) { Next=P.Man(); break; }
    }
    const EPatrolView Target=Next<0?EPatrolView(-Next):EPatrolView::Foot;
    if (Target==EPatrolView::Commander && Bots)
        Glance=Bots->LookDirection();
    if (Next==Old && Mode==Target) return;
    FollowMan=Next;
    if (Player().Defender() && ((Old>0 && Old<DefenderCount) || LostTime==0.) &&
        (Next<0 || Next>=DefenderCount)) FastForward=true;
    View(Target);
    TurnLag=LiftLag=KickTime=Flash=0.;
    if (Next>0)
    {
        StanceEye=EyeBody().EyeHeight();
        AimBlend=EyeBody().ads;
        StepsAt=Stride=EyeBody().travel;
    }
    Sound.Mute(Muted || SilentCasualty());
}

void FPatrolRuntime::PracticeFrame(double Dt)
{
    if ((Out() && !Bots) || Raid.Finished()) return;
    Clock+=Dt;
    Accumulator+=Dt*(SpectatingSquad() && FastForward?4.:1.);
    while (Accumulator+1.e-9>=Step && (!Out() || Bots) && !Raid.Finished())
    {
        if (Bots) Bots->Advance(Out()?Ambush::Input{}:FootInput,Order);
        else Drill->Advance(FootInput,Order);
        PracticeEvents();
        Accumulator-=Step;
    }
}
