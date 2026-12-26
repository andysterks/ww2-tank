#include "Practice.h"

namespace Patrol::Ambush
{
void Practice::Start(uint32_t layout,int role)
{
    seed=layout ? layout : 1;
    hold=false;
    auto& s=match.state;
    match.Init(seed);
    match.Join();
    crewRole=role==0 || role==2 ? role : -1;
    if (crewRole>=0)
    {
        if (crewRole==2) match.Command(0,s.revision,Action::Choose,{2.});
        match.Command(0,s.revision,Action::Start);
        s.ready=0;
        auto& b=match.war;
        b.outcome=Outcome::Fighting;
        // A crew-only recovery drill on the final stretch. Either repair
        // and board, or leave the immobilised Sherman and finish on foot.
        const double location=343.;
        const double side=role==2 ? 1. : -1.;
        match.tank.Place(Route(location),RouteHeading(location));
        b.damage=TrackFault;
        b.wear.Record({.4,side*TrackHalf,.35},ScarType::Track,false);
        b.units[0].p=Route(location+24.,1.23);
        b.units[0].yaw=b.units[0].aim=Wrap(RouteHeading(location+24.)+Pi);
        return;
    }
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

void Practice::Advance(const Input& movement,const Orders& orders)
{
    auto& s=match.state;
    if (crewRole>=0)
    {
        if (s.people[0].OnFoot()) match.Move(0,s.revision,movement);
        else match.Sample(0,s.revision,orders);
        match.Advance();
        return;
    }
    if (!s.Fighting() || !s.people[Defender].Alive()) return;
    const auto& h=match.tank.hull;
    const int driver=s.AtStation(0);
    const int mechanic=s.people[0].Alive() && s.people[0].OnFoot()?0:
        s.people[Observer].Alive() && s.people[Observer].OnFoot()?Observer:-1;
    if (mechanic>=0)
    {
        const auto& p=s.people[mechanic];
        const auto& man=match.war.units[p.Man()];
        const Vec delta=h.position-man.p;
        Input tools;
        tools.yaw=std::atan2(delta.y,delta.x);
        tools.tool=true;
        match.Move(mechanic,s.revision,tools);
        if (!(match.war.damage&TrackFault)) match.Command(mechanic,s.revision,Action::Transfer,{0.});
    }
    else if (driver<0)
    {
        // An exposed survivor must close up and clear a casualty just as
        // they would online. A driver hit buys time even in practice.
        if (s.Can(Observer,2)) match.Command(Observer,s.revision,Action::Transfer,{0.});
    }
    else
    {
        while (next<int(FinishRoad) && (Lane(next)-h.position).FlatSq()<Square(5.)) ++next;
        const Vec v=Lane(next)-h.position;
        const double steer=Clamp((Wrap(std::atan2(v.y,v.x)-h.yaw)-.14*h.yawRate)*4.7,-1.,1.);
        Orders input;
        if (match.war.damage&TrackFault) match.Command(driver,s.revision,Action::Dismount);
        input.repair=(match.war.damage&EngineFault)!=0;
        input.driver=hold || input.repair || s.ticks<200 ? Driver{0.,0.,true} : Driver{.55,steer};
        match.Sample(driver,s.revision,input);
    }
    match.Move(Defender,s.revision,movement);
    match.Advance();
}
}
