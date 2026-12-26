#include "Ambush.h"

namespace Patrol::Ambush
{
bool Match::ExitPoint(int station,Vec& point) const
{
    const double side=(war.damage&TrackFault) && war.wear.TrackSide() ? war.wear.TrackSide() : station==0 ? -1. : 1.;
    const auto& hull=tank.hull;
    const double offset=station==0 ? 1.62 : station==1 ? .33 : -1.33;
    for (double s:{side,-side}) for (double x:{offset,0.,-2.15,2.15})
    {
        const Vec trial=hull.Point({x,s*2.16,.72});
        const Vec landing=Surface(trial.x,trial.y);
        if (!ClearGround(land,landing,.36) || std::abs(landing.z-hull.position.z)>1.25) continue;
        bool blocked=false;
        for (int i=0;i<war.count;++i)
        {
            const auto& other=war.units[i];
            if (i<FirstGun && !other.Up()) continue;
            if ((landing-other.p).FlatSq()<Square(i<FirstGun?.71:1.59)) blocked=true;
        }
        if (blocked) continue;
        point=landing;
        return true;
    }
    return false;
}

void Match::ChangeSeat(int slot)
{
    auto& p=state.people[slot];
    const bool exit=p.next==ExitSeat;
    auto& body=state.feet[p.Man()];
    auto& man=war.units[p.Man()];
    const auto finish=[&]() {
        p.next=-1;
        p.transfer=0.;
        ClearControls(slot);
        ++state.revision;
    };
    if ((exit || p.OnFoot()) && (std::abs(tank.hull.speed)>GrabSpeed ||
        (p.OnFoot() && !AtHull(tank,man.p)))) { finish(); return; }
    p.transfer=std::max(0.,p.transfer-Step);
    if (p.transfer>1.e-7) return;
    if (exit)
    {
        Vec landing;
        if (!ExitPoint(p.station,landing)) { finish(); return; }
        if (p.station==2) { war.hatchOpen=false; war.mark={}; }
        p.station=-1;
        man.p=landing;
        man.hp=body.condition;
        man.members=1;
        man.aim=man.yaw=body.yaw=tank.hull.yaw;
        man.elevation=body.pitch=0.;
        body.stance=Stance::Stand;
        body.support=Support::Ground;
        body.velocity={};
        body.running=false;
        body.ads=body.lean=body.vertical=0.;
        body.delay=.25;
        man.prone=false;
        man.lean=0.;
        man.intent=Maneuver::Hold;
    }
    else
    {
        if (p.OnFoot())
        {
            if (!man.Up()) { Kill(slot); return; }
            body.condition=man.hp;
            man.hp=man.members=0;
            man.drive=man.flash=0.;
        }
        state.bodies&=~(1<<p.next);
        p.station=p.next;
        if (p.station==2)
        {
            war.commanderAlive=true;
            war.hatchOpen=false;
            war.hatch=0.;
        }
    }
    finish();
}

void Match::Wreck()
{
    // A crew member changing interior stations or still climbing out is
    // aboard until the exit completes. Someone climbing in is still outside.
    tank.hull.speed=tank.hull.yawRate=0.;
    for (int i=0;i<Capacity;++i)
    {
        auto& p=state.people[i];
        if (!p.Alive() || p.Defender()) continue;
        if (!p.OnFoot()) Kill(i);
        else if (p.next>=0)
        {
            p.next=-1;
            p.transfer=0.;
            ClearControls(i);
            ++state.revision;
        }
    }
}

void Match::CheckFinish()
{
    const auto atGoal=[](Vec p) { return (p-Route(FinishRoad)).FlatSq()<=Square(FinishRadius); };
    const bool arrived=war.health && atGoal(tank.hull.position);
    for (auto& p:state.people)
        if (p.Alive() && !p.Defender() && (p.OnFoot()?atGoal(war.units[p.Man()].p):arrived)) p.reached=true;
    const int survivors=state.Count(false,true);
    if (!survivors) Finish(war.health?Result::NoCrew:Result::Destroyed);
    else if (state.Arrivals()==survivors) Finish(Result::Reached);
    else if (state.ticks>=RoundTicks) Finish(Result::Time);
}
}
