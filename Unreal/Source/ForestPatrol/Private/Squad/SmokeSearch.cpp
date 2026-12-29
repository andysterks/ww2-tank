#include "Squad.h"
#include "Art/Forest.h"

namespace Patrol::Ambush
{
void Squad::CheckSmoke(bool driver,bool gunner,bool observer)
{
    const auto& s=match.state;
    const auto& w=match.war;
    const auto& t=match.tank;
    const auto& h=t.hull;
    const int now=s.ticks;
    for (const auto& cloud:s.smoke)
    {
        if (cloud.fired<=smokeSearch.fired || now-cloud.fired<24 || now-cloud.fired>=465) continue;
        const auto plume=cloud.Volume((now-cloud.fired)*Step);
        const Vec v=plume.center-h.position;
        const double d=v.Length(), bearing=std::atan2(v.y,v.x);
        if (d<4.5 || d>108.) continue;
        // The plume can rise above a bush even when the operator stays
        // hidden. Trees, buildings and the officer's viewing arc still matter.
        const auto sees=[&](Vec eye,double heading,double halfArc,double reach,double vertical) {
            const Vec cap=plume.center+Vec{0.,0.,.67*plume.height};
            const Vec line=cap-eye;
            if (d>reach || std::abs(Wrap(std::atan2(line.y,line.x)-heading))>halfArc ||
                std::abs(line.z)>vertical*std::sqrt(line.FlatSq())) return false;
            return !match.land.Trace(eye,cap).hit && Visibility(eye,cap)>.34;
        };
        const bool saw=(gunner && sees(t.Pivot(),h.yaw+t.gun.bearing,.43,105.,.39)) ||
            (observer && sees(w.Outside()?w.CommanderEye(t):h.Point({RingX,0.,2.65}),
                h.yaw+scan,w.Outside()?1.56:.96,w.Outside()?108.:85.,.74)) ||
            (driver && sees(h.Point({1.94,-.63,1.69}),h.yaw,28.*Deg,65.,.21));
        if (!saw) continue;

        // Estimate the foot of the visible plume once. Do not read the
        // shooter's identity, feet or velocity, or track the wind as a target.
        const Vec f=Direction(bearing);
        const double phase=cloud.fired*.47;
        const Vec rough=plume.center+f.Right()*(1.15*std::sin(phase))+f*(1.33*std::cos(phase));
        smokeSearch={match.land.Ground(rough)+Vec{0.,0.,.87},cloud.fired,now,-1};
        if (!CheckingHit(now))
        {
            danger=bearing;
            searchUntil=now+340;
        }
    }
}

void Squad::SweepSmoke(Orders& order)
{
    const int now=match.state.ticks;
    const auto& t=match.tank;
    const auto& h=t.hull;
    const auto& w=match.war;
    const auto& cue=smokeSearch;
    if (now-cue.observed<35) return;
    const Vec muzzle=w.GunMuzzle(t,Mount::Coax);
    const Vec to=cue.point-muzzle;
    const double d=to.Length();
    if (d<5. || d>84.) return;
    // One short, imprecise burst at the old firing position. Even if the
    // commander saw the cloud, the muzzle still needs its own clear lane.
    const double bearing=std::atan2(to.y,to.x);
    const double across=cue.burst<0?-.62:Clamp((now-cue.burst)/65.)*1.65-.62;
    const Vec aim=cue.point+Direction(bearing).Right()*across;
    const Vec local=h.Inverse(aim-muzzle);
    const double yaw=Wrap(std::atan2(local.y,local.x)+.009);
    const double pitch=std::atan2(local.z,std::sqrt(local.FlatSq()))+.16/148.;
    order.gunner={yaw,Clamp(pitch,-10.*Deg,25.*Deg)};
    if (now-cue.observed<72 || (cue.burst>=0 && now-cue.burst>=65) ||
        std::abs(Wrap(yaw-t.gun.bearing))>.026 || std::abs(pitch-t.gun.elevation)>.019 ||
        match.land.Trace(muzzle,aim).hit || Art::FoliageView(match.land,muzzle,aim)<.29) return;
    // Suppress only if the cone is clear of dismounted crew.
    for (int i=DefenderCount;i<Capacity;++i)
    {
        const auto& friendMan=w.units[i];
        if (!friendMan.Up()) continue;
        const Vec line=aim-muzzle;
        const double along=Clamp((friendMan.p-muzzle).Dot(line)/line.Dot(line));
        if ((friendMan.p-muzzle-line*along).FlatSq()<Square(1.55)) return;
    }
    if (cue.burst<0) smokeSearch.burst=now;
    order.coax=true;
}
}
