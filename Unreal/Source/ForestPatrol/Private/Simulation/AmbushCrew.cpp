#include "Ambush.h"

namespace Patrol::Ambush
{
Hatch StationHatch(const Sherman& tank,int station)
{
    if (station==0) return {{1.646,-.563,1.739},{1.646,-.563,DeckHeight},0.,.337/.507};
    const Vec axis=Direction(tank.gun.bearing);
    const Vec hole=station==2?CupolaPivot:Vec{-.034,-.477,TurretBase+.902};
    const Vec center=Vec{RingX}+axis*hole.x+axis.Right()*hole.y;
    return {center+Vec{0.,0.,hole.z+(station==2?.043:.019)},center+Vec{0.,0.,RoofHeight},
        tank.gun.bearing,(station==2?.405:.324)/.507};
}

int State::NearbyLid(const Sherman& tank,Vec pos) const
{
    const Vec at=tank.hull.Inverse(pos-tank.hull.position);
    int best=-1;
    double nearest=Square(1.85);
    for (int i=0;i<3;++i)
    {
        if (Busy(i) || Blocked(i)) continue;
        const Vec p=StationHatch(tank,i).rim;
        const double ds=(p-at).FlatSq();
        // The front lid is reachable from alongside the hull. Turret
        // hatches require a foothold on the vehicle.
        if (p.z-at.z>2.15 || at.z-p.z>.98 || ds>nearest) continue;
        best=i;
        nearest=ds;
    }
    return best;
}

void Match::StepLids()
{
    for (int i=0;i<3;++i)
    {
        auto& lid=state.lids[i];
        const int slot=state.AtStation(i);
        if (i==2 && slot>=0 && state.people[slot].next!=ExitSeat)
        {
            lid.open=war.hatchOpen;
            lid.lift=Approach(lid.lift,war.hatch,Step/LidSeconds);
            continue;
        }
        lid.lift=Approach(lid.lift,lid.open?1.:0.,Step/LidSeconds);
    }
}

bool Match::ExitPoint(int station,Vec& point) const
{
    point=tank.hull.Point(StationHatch(tank,station).landing);
    if (!ClearGround(land,point,.2)) return false;
    for (int i=0;i<FirstGun;++i)
        if (war.units[i].Up() && (point-war.units[i].p).Length()<.56) return false;
    return true;
}

Input ReachTrack(const Sherman& tank,const Battle& battle,const Enemy& man,const Foot& body)
{
    Input tools;
    const auto& h=tank.hull;
    const Vec here=h.Inverse(man.p-h.position);
    const double side=battle.wear.TrackSide();
    tools.yaw=Wrap(h.yaw-side*Pi*.5);
    tools.pitch=-.49;
    if (body.Riding() || body.support==Support::Air)
    {
        tools.yaw=Wrap(h.yaw+side*Pi*.5);
        tools.forward=here.y*side<1.91?1.:0.;
    }
    else if (battle.BesideTrack(tank,man.p)) tools.tool=true;
    else
    {
        const Vec toward=h.Point({.94,side*2.14,.0})-man.p;
        tools.yaw=std::atan2(toward.y,toward.x);
        tools.forward=1.;
    }
    return tools;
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
        const auto hatch=StationHatch(tank,p.station);
        auto& lid=state.lids[p.station];
        lid.open=true;
        lid.lift=1.;
        if (p.station==2) { war.hatchOpen=false; war.hatch=0.; war.mark={}; }
        p.station=-1;
        man.p=landing;
        man.hp=body.condition;
        man.members=1;
        man.aim=man.yaw=body.yaw=Wrap(tank.hull.yaw+hatch.bearing);
        man.elevation=body.pitch=-.29;
        body.stance=Stance::Crouch;
        body.anchor=hatch.landing;
        body.support=body.anchor.z>2.?Support::Roof:Support::Deck;
        body.velocity={};
        body.running=false;
        body.ads=body.lean=body.vertical=0.;
        body.delay=.25;
        man.prone=false;
        man.lean=0.;
        man.intent=Maneuver::Crouched;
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
        state.lids[p.next].open=false;
        state.bodies&=~(1<<p.next);
        p.station=p.next;
        if (p.station==2)
        {
            war.commanderAlive=true;
            war.commanderCondition=body.condition;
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
        if (p.Alive() && !p.Defender() && !state.feet[p.Man()].down && (p.OnFoot()?atGoal(war.units[p.Man()].p):arrived)) p.reached=true;
    const int survivors=state.Count(false,true);
    if (!survivors) Finish(war.health?Result::NoCrew:Result::Destroyed);
    else if (state.Arrivals()==survivors) Finish(Result::Reached);
    else if (state.ticks>=RoundTicks) Finish(Result::Time);
}
}
