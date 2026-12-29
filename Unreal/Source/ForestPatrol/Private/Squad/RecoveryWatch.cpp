#include "Squad.h"

namespace Patrol::Ambush
{
void Squad::Guard(int outside)
{
    auto& s=match.state;
    const int now=s.ticks;
    const auto& w=match.war;
    const auto& h=match.tank.hull;
    if (!(w.damage&TrackFault))
    {
        mechanic=-1;
        repairLoss=-1;
        safeAfter=0;
        return;
    }
    if (mechanic>=0 && !s.people[mechanic].Alive())
    {
        // A casualty is a warning, even if nobody saw the attacker.
        // Stop cycling men out of that hatch. Let the gunner cover the
        // damaged side until the threat has been quiet for a full interval.
        repairLoss=now;
        safeAfter=now+1550;
        if (!CheckingHit(now))
        {
            danger=Wrap(h.yaw+w.wear.TrackSide()*Pi*.5);
            searchUntil=now+680;
        }
        nearbyEnemy=-1;
        lookUntil=evadeUntil=-1;
    }
    mechanic=outside;
    if (s.air.Incoming(now) && s.air.SirenAge(now)>=0.)
        safeAfter=std::max(safeAfter,now+s.air.Until(now)+215);
    const int alive=s.Count(false,true);
    const double budget=TrackSeconds+5.1+std::max(0.,FinishRoad-RoadAt(h.position))/5.7;
    if (alive==1 || (!TankSide() && s.Seconds()<budget && (outside<0 || s.feet[s.people[outside].Man()].task!=Task::Repair)))
        escaping=true;
    if (now%10 || escaping) return;

    const bool work=outside>=0;
    const Vec ear=work?w.units[s.people[outside].Man()].p+Vec{0,0,1.13}:h.Point({0.,0.,1.8});
    for (int id=0;id<DefenderCount;++id)
    {
        const auto& f=s.feet[id];
        const auto& enemy=w.units[id];
        // Listen to actual strides, not attempted movement against a tree.
        if (f.travel-lastStep[id]<(f.running?1.33:f.stance==Stance::Prone?.82:.73)) continue;
        lastStep[id]=f.travel;
        if (!enemy.Up() || f.gun>=0 || f.support==Support::Air) continue;
        const Vec source=enemy.p+Vec{0,0,.43}, line=source-ear;
        double radius=f.running?18.:f.stance==Stance::Stand?9.4:f.stance==Stance::Crouch?3.4:1.28;
        if (!work) radius*=w.Outside()?.68:.34;
        if (line.FlatSq()>Square(radius)) continue;
        if (match.land.Trace(ear,source).hit) radius*=.57;
        const double u=Clamp((h.position-ear).Dot(line)/std::max(.01,line.Dot(line)));
        if (work && (ear+line*u-h.position).FlatSq()<Square(1.62)) radius*=.48;
        if (line.FlatSq()>Square(radius)) continue;
        heardFrom=Wrap(std::atan2(line.y,line.x)+dice.Range(-.27,.27));
        heardUntil=now+198;
        safeAfter=std::max(safeAfter,now+382);
        if (!CheckingHit(now))
        {
            danger=heardFrom;
            searchUntil=now+238;
        }
        if (work) lookUntil=now+191;
    }
    if (work)
    {
        for (const auto& sight:contacts)
            if (now-sight.fired<105 || now-sight.seen<105) evadeUntil=now+362;
        if (w.sinceHit<1.25) evadeUntil=now+423;
        if (s.feet[s.people[outside].Man()].shock>.27) evadeUntil=now+387;
    }
}

void Squad::Evacuate()
{
    auto& s=match.state;
    tactic=Tactic::Dismounted;
    for (int slot=0;slot<Capacity;++slot)
    {
        const auto& p=s.people[slot];
        if (slot==human || !p.Alive() || p.Defender() || p.reached || p.next>=0) continue;
        if (p.OnFoot()) Survivor(slot);
        else if (p.station==2 && match.war.mg.Busy()) match.war.TakeCover(match.tank);
        else if (std::abs(match.tank.hull.speed)<GrabSpeed) match.Command(slot,s.revision,Action::Dismount);
    }
}

double Squad::Detour(double road)
{
    const auto& pit=match.land.crater;
    if (!pit.active) return 0.;
    const double at=RoadAt(pit.center), gap=std::abs(at-road);
    if (gap>19. || at<StartRoad || at>FinishRoad) return 0.;
    if (!bypass)
    {
        // Compare smooth deviations from the centreline, including the
        // swept width of the hull, guns and roadblocks. A blocked verge
        // can make going slowly through the bowl the only valid route.
        double best=1.e8;
        for (double shift:{0.,-1.4,1.4,-2.74,2.74,-4.35,4.35,-5.36,5.36})
        {
            double cost=std::abs(shift)*.36;
            for (int n=-18;n<=18;n+=2)
            {
                const Vec q=Lane(at+n)+Direction(RouteHeading(at+n)).Right()*(shift*(1.-Smooth(3.,19.,std::abs(n))));
                cost+=4.*pit.Drag(q);
                if (shift==0.) continue;
                match.land.Nearby(q,6.,[&](int,const Prop& p) {
                    if (p.Solid() && (q-p.base).FlatSq()<Square(2.18+p.radius)) cost+=40.;
                });
                for (int i=FirstGun;i<FirstGun+GunCount;++i)
                    if (contacts[i].identified && (q-contacts[i].point).FlatSq()<Square(3.66)) cost+=40.;
            }
            if (cost<best) { best=cost; bypass=shift==0.?.001:shift; }
        }
    }
    return bypass*(1.-Smooth(3.,19.,gap));
}
}
