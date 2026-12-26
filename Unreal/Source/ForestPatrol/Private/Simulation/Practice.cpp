#include "Practice.h"

namespace Patrol::Ambush
{
void Practice::Start(uint32_t layout)
{
    seed=layout ? layout : 1;
    hold=false;
    auto& s=match.state;
    match.Init(seed);
    match.Join();
    match.Join();
    match.Command(Observer,s.revision,Action::Choose,{2.});
    match.Command(0,s.revision,Action::Start);
    auto& war=match.war;
    auto& tank=match.tank;
    auto& man=war.units[0];
    auto& body=s.feet[0];
    auto& gun=war.units[FirstGun];

    // Start with a visible target just up the road, without making the
    // player wait for the drive from the multiplayer starting line.
    const auto clear=[&](Vec from,Vec to)
    {
        if (match.land.Trace(from,to).hit) return false;
        const Vec d=to-from;
        bool visible=true;
        // A line to the centre can just graze a low branch. Keep a clear
        // window around it so the player can actually see the target.
        match.land.Nearby(from+d*.5,d.Length()*.5+5.,[&](int,const Prop& prop)
        {
            const double radius=prop.kind==Kind::Spruce?3.1:prop.kind==Kind::Sapling?1.85:
                prop.kind==Kind::Bush?1.23:0.;
            if (!radius) return;
            const double t=Clamp((prop.base-from).Dot(d)/d.Dot(d));
            if ((from+d*t-prop.base).FlatSq()<Square(prop.scale*radius+.1+1.17*t)) visible=false;
        });
        return visible;
    };
    double start=gun.road-29.;
    for (double gap=39.;gap>=25.;gap-=1.)
    {
        const Vec target=Route(gun.road-gap)+Vec{0,0,1.65};
        if (clear(FootEye(man,body),target) && clear(gun.Breech(),target) &&
            !match.land.Trace(GunEye(gun),target).hit)
        {
            start=gun.road-gap;
            break;
        }
    }
    tank.Place(Route(start),RouteHeading(start));
    tank.gun.round=Shell::HE;
    next=int(start)+1;
    const Vec delta=tank.hull.Point({0,0,1.61})-FootEye(man,body);
    body.yaw=man.yaw=man.aim=std::atan2(delta.y,delta.x);
    body.pitch=man.elevation=std::atan2(delta.z,std::sqrt(delta.FlatSq()));
    s.ready=0;
    war.outcome=Outcome::Fighting;
    // The open hatch makes the rifle useful. The target never fires back.
    match.Command(Observer,s.revision,Action::Hatch);
}

void Practice::Advance(const Input& movement)
{
    auto& s=match.state;
    if (!s.Fighting() || !s.people[Defender].Alive()) return;
    const auto& h=match.tank.hull;
    const int driver=s.AtStation(0);
    if (driver<0)
    {
        // An exposed survivor must close up and clear a casualty just as
        // they would online. A driver hit buys time even in practice.
        if (s.Can(Observer,2)) match.Command(Observer,s.revision,Action::Transfer,{0.});
    }
    else
    {
        while (next<int(FinishRoad) && (Route(next)-h.position).FlatSq()<Square(5.)) ++next;
        const Vec v=Route(next)-h.position;
        const double steer=Clamp((Wrap(std::atan2(v.y,v.x)-h.yaw)-.14*h.yawRate)*4.7,-1.,1.);
        Orders input;
        input.repair=(match.war.damage&(TrackFault|EngineFault))!=0;
        input.driver=hold || input.repair || s.ticks<200 ? Driver{0.,0.,true} : Driver{.55,steer};
        match.Sample(driver,s.revision,input);
    }
    match.Move(Defender,s.revision,movement);
    match.Advance();
}
}
