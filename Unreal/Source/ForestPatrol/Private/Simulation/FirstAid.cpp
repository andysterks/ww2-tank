#include "Ambush.h"

namespace Patrol::Ambush
{
int State::Carer(int man) const
{
    for (int i=0;i<Capacity;++i) if (feet[i].patient==man) return i;
    return -1;
}

int State::AidTarget(const Battle& war,const Field& land,int slot) const
{
    if (!Fighting() || slot<0 || slot>=Capacity) return -1;
    const auto& p=people[slot];
    if (!Mobile(p)) return -1;
    const int id=p.Man();
    const auto& f=feet[id];
    if (!f.bandage || f.gun>=0 || f.Busy() || (p.OnFoot() && f.support==Support::Air)) return -1;
    const auto eligible=[&](int i) {
        const int other=Carer(i);
        return feet[i].bleed>0 && (other<0 || other==id);
    };
    // Once the hold starts, never spend its progress on a different person.
    if (eligible(id) && (!f.Treating() || f.patient==id)) return id;
    int best=-1;
    double reach=AidReach;
    for (const auto& a:people)
    {
        if (!a.Alive() || a.Defender()!=p.Defender() || p.OnFoot()!=a.OnFoot() || a.next>=0) continue;
        const int i=a.Man();
        if (id==i || !eligible(i) || (f.Treating() && i!=f.patient)) continue;
        const auto& other=feet[i];
        if (best>=0 && feet[best].down && !other.down) continue;
        if (!p.OnFoot()) { best=i; continue; }
        const Vec from=war.units[id].p,to=war.units[i].p;
        const double gap=(from-to).Length();
        if (gap>AidReach || (best>=0 && other.down==feet[best].down && gap>=reach) ||
            other.support==Support::Air || land.Trace(from+Vec{0,0,.68},to+Vec{0,0,.51}).hit) continue;
        best=i;
        reach=gap;
    }
    return best;
}

void Match::ObserveWound(int slot)
{
    auto& p=state.people[slot];
    if (!p.Alive()) return;
    const int i=p.Man();
    auto& f=state.feet[i];
    auto& man=war.units[i];
    if (p.OnFoot() && !man.Up()) { Kill(slot); return; }
    if (!p.OnFoot() && (p.station!=2 || !war.commanderAlive)) return;
    const int hp=p.OnFoot()?man.hp:war.commanderCondition;
    const bool fallen=p.OnFoot() && man.down;
    if (hp<f.condition || (fallen && !f.down))
    {
        if (!f.bleed) f.bleed=BleedTicks;
        f.StopAid();
        if (const int helper=state.Carer(i);helper>=0) state.feet[helper].StopAid();
        if (f.task==Task::Repair) { f.task=Task::None; f.remaining=0.; man.working=false; }
        if (fallen)
        {
            f.down=true;
            f.bleed=std::min(f.bleed,RescueTicks);
            f.task=Task::None;
            f.gun=f.target=-1;
            f.stance=Stance::Prone;
            f.running=man.working=false;
            f.remaining=f.ads=f.lean=f.radio=0.;
            f.velocity={};
            p.next=-1;
            p.transfer=0.;
            ClearControls(slot);
        }
    }
    f.condition=hp;
}

void Match::StepWounds()
{
    for (int slot=0;slot<Capacity;++slot) ObserveWound(slot);
    if (state.Finished()) return;
    for (int slot=0;slot<Capacity;++slot)
    {
        const auto& p=state.people[slot];
        if (!p.Alive()) continue;
        const int i=p.Man();
        auto& f=state.feet[i];
        const auto& c=controls[slot];
        const auto& u=c.foot;
        const bool helping=state.Clock()-c.received<44 && (p.OnFoot() ?
            u.aid && !u.use && !u.aiming && !u.tool && std::abs(u.forward)+std::abs(u.side)<.04 &&
            f.velocity.Length()<.25 && !f.running : c.tank.aid);
        const int target=helping?state.AidTarget(war,land,slot):-1;
        if (target<0) { f.StopAid(); continue; }
        auto& other=state.feet[target];
        const int patient=state.AtRole((target+DefenderCount)%Capacity);
        if (patient<0 || (state.people[patient].OnFoot() && other.velocity.Length()>.32))
        {
            f.StopAid();
            continue;
        }
        f.patient=target;
        if (++f.care<other.TreatmentTime()) continue;
        f.StopAid();
        f.bandage=false;
        other.bleed=0;
        // Stabilising never refills health, ammunition or the patient's kit.
        // A rescued soldier remains prone and vulnerable to the next hit.
        if (other.down)
        {
            auto& man=war.units[target];
            other.down=man.down=false;
            other.condition=man.hp=4;
            other.delay=.85;
            ClearControls(patient);
        }
    }
    for (int slot=0;slot<Capacity;++slot)
    {
        const auto& p=state.people[slot];
        if (!p.Alive()) continue;
        auto& f=state.feet[p.Man()];
        if (!f.bleed) continue;
        bool possible=!f.down;
        if (f.down)
            for (const auto& a:state.people)
                if (a.Alive() && a.Defender()==p.Defender() && !state.feet[a.Man()].down &&
                    state.feet[a.Man()].bandage) possible=true;
        if (!possible || !--f.bleed)
        {
            if (!p.OnFoot() && p.station==2 && war.Exposed())
                tank.events.push_back({EventType::CommanderLost,war.CommanderEye(tank),-1,tank.hull.yaw,0});
            Kill(slot);
        }
    }
}
}
