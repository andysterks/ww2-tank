#include "Squad.h"

namespace Patrol::Ambush
{
void Squad::Start(uint32_t seed)
{
    match.Init(seed);
    for (int i=1;i<Capacity;++i) match.Join();
    auto& s=match.state;
    match.Command(s.host,s.revision,Action::Start);
    dice.seed=s.seed^0x6d467441u;
    // Spawn together for the offline briefing. Leave the first gun for
    // the player and put both teammates a short run from the trail.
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
}

void Squad::SkipBriefing()
{
    if (match.state.Briefing()) match.state.ready=DeployTicks;
}

void Squad::Advance(const Input& input)
{
    auto& s=match.state;
    if (s.Finished()) return;
    match.tank.events.clear();
    if (!s.Briefing())
    {
        match.Move(Human,s.revision,input);
        for (int i=1;i<DefenderCount;++i)
        {
            if (match.war.units[i].Up()) Defend(i);
            else friends[i-1].duty=Duty::Down;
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
