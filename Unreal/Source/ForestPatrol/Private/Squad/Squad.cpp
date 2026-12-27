#include "Squad.h"

namespace Patrol::Ambush
{
void Squad::Start(uint32_t seed,int station)
{
    match.Init(seed);
    for (int i=1;i<Capacity;++i) match.Join();
    auto& s=match.state;
    match.Command(s.host,s.revision,Action::Start);
    human=s.AtRole(station>=0 && station<3?station:3);
    // Preserve pawn identities, radio orders and planning positions when
    // choosing a different specialist. Otto takes the launcher if needed.
    const auto duty=TankSide() || station==-2?Specialty::Engineer:
        station==-3?Specialty::Scout:Specialty::AntiTank;
    match.Assign(0,duty);
    match.Assign(1,duty==Specialty::AntiTank?Specialty::Engineer:Specialty::AntiTank);
    match.Assign(2,duty==Specialty::Scout?Specialty::Engineer:Specialty::Scout);
    dice.seed=s.seed^0x6d467441u;
    // The first defender starts by the near gun. The other two are
    // a short run from the trail.
    const double first=match.war.units[FirstGun].road;
    for (int i=1;i<DefenderCount;++i)
    {
        auto& man=match.war.units[i];
        for (int n=0;n<42;++n)
        {
            const Vec p=Route(first+6.*i+dice.Range(-1.9,1.9),dice.Range(1.65,4.4)*(i==1 ? -1. : 1.));
            if (!ClearGround(match.land,p,.54)) continue;
            man.p=p;
            break;
        }
        man.yaw=man.aim=s.feet[i].yaw=Wrap(RouteHeading(first)+Pi);
        man.elevation=s.feet[i].pitch=0.;
    }
    Plan(1,std::max(first+27.,dice.Range(116.,135.)));
    Plan(2,match.war.units[FirstGun+1].road,true);
    if (TankSide()) Plan(0,first,true);
    for (int id=TankSide()?0:1;id<DefenderCount;++id)
    {
        auto& mate=defenders[id];
        if (s.feet[id].specialty==Specialty::Engineer)
        {
            const double road=first+(id==0?-6.:id==1?16.:19.);
            mate.trap=Route(road,(id==1?-1.:1.)*TrackHalf);
            mate.plantUntil=215;
        }
        // A scout needs a line of sight long before the far gun. Watch
        // the approach from cover, then retire to that emplacement.
        if (s.feet[id].specialty==Specialty::Scout) Plan(id,first-17.);
    }
}

void Squad::SkipBriefing()
{
    if (match.state.Briefing()) match.state.ready=DeployTicks;
}

bool Squad::OrderDriver()
{
    const auto& s=match.state;
    const auto& player=s.people[human];
    if (!TankSide() || !s.Mobile(player) || player.OnFoot() || player.station==0 ||
        !s.Can(s.AtStation(0),0)) return false;
    hold=!hold;
    backing=reverseUntil=-1;
    stalled=s.ticks;
    return true;
}

void Squad::Advance(const Input& input,const Orders& orders)
{
    auto& s=match.state;
    if (s.Finished()) return;
    match.tank.events.clear();
    if (!s.Briefing())
    {
        if (s.people[human].OnFoot()) match.Move(human,s.revision,input);
        else match.Sample(human,s.revision,orders);
        for (int i=TankSide()?0:1;i<DefenderCount;++i)
        {
            if (match.war.units[i].Up()) Defend(i);
            else defenders[i].duty=Duty::Down;
        }
        if (s.Fighting()) DriveCrew();
    }
    // Match::Advance starts a fresh event list. Preserve commands that
    // generated sound or a muzzle flash before that simulation step.
    auto& events=match.tank.events;
    std::vector<Event> commands;
    if (!events.empty()) commands.swap(events);
    match.Advance();
    if (!commands.empty()) events.insert(events.begin(),commands.begin(),commands.end());
    for (const auto& e:events)
        if (e.type==EventType::Wounded || e.type==EventType::Deflect)
        {
            danger=e.direction;
            attack=s.ticks;
            searchUntil=attack+360;
        }
}
}
