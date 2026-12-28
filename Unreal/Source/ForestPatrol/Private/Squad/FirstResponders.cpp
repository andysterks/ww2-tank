#include "Squad.h"
#include "Art/Forest.h"

namespace Patrol::Ambush
{
// Reserve one helper per casualty. Never take a bandage from the human,
// issue controls for the human, or send a whole squad to the same location.
void Squad::WoundOrders()
{
    auto& s=match.state;
    auto& w=match.war;
    assist={};
    if (!s.Fighting()) return;
    const auto ready=[&](int slot) {
        const auto& p=s.people[slot];
        if (slot==human || !s.Mobile(p)) return false;
        const auto& body=s.feet[p.Man()];
        return !assist[slot] && body.bandage && body.support!=Support::Air;
    };
    // Leave cover to help only when there is a credible route to the
    // casualty. An unprotected rescue can cost both soldiers their lives.
    const auto swept=[&](int helper,Vec location) {
        if (!w.health) return false;
        const auto& mate=defenders[helper];
        const Vec kneeling=location+Vec{0,0,EyeCrouch};
        const auto exposed=[&](Vec point) {
            return (point-kneeling).FlatSq()<Square(85.) && !match.land.Trace(kneeling,point).hit &&
                Art::FoliageView(match.land,point,kneeling)>.39;
        };
        if (s.ticks-reportedAt<350)
        {
            const Vec road=Lane(reportedRoad);
            return exposed(road+Vec{0.,0.,2.65}) || exposed(road+Vec{0.,0.,1.44});
        }
        return s.ticks-mate.lastSeen<1420 &&
            (exposed(mate.threat+Vec{0.,0.,1.22}) || exposed(mate.threat));
    };
    for (int n=0;n<Capacity;++n)
    {
        if (!ready(n)) continue;
        const auto& p=s.people[n];
        const int id=p.Man();
        const auto& f=s.feet[id];
        if (f.Treating()) assist[n]=f.patient+1;
        else if (f.bleed && s.Carer(id)<0)
        {
            if (p.Defender() && f.bleed>800)
            {
                const auto& mate=defenders[id];
                if ((mate.relocating && mate.screened<0) ||
                    (!mate.relocating && !f.Busy() && f.gun<0 && swept(id,w.units[id].p))) continue;
            }
            assist[n]=id+1;
        }
    }
    for (const auto& victim:s.people)
    {
        if (!victim.Alive() || victim.next>=0) continue;
        const int id=victim.Man();
        const auto& f=s.feet[id];
        if (!f.bleed || (f.bandage && !f.down && f.bleed>800) || s.Carer(id)>=0 ||
            std::find(assist.begin(),assist.end(),id+1)!=assist.end()) continue;
        int best=-1;
        double rangeLeft=f.down?std::min(19.,std::max(2.,(f.bleed-LiftTicks)*Step*2.8)):12.;
        for (int n=0;n<Capacity;++n)
        {
            if (!ready(n)) continue;
            const auto& p=s.people[n];
            if (victim.Defender()!=p.Defender() || p.OnFoot()!=victim.OnFoot()) continue;
            const int helper=p.Man();
            const auto& body=s.feet[helper];
            if (body.gun>=0 || body.Busy() || body.bleed || body.shock>.55) continue;
            if (p.Defender() && defenders[helper].relocating) continue;
            if (!p.OnFoot()) { best=n; break; }
            const double d=(w.units[helper].p-w.units[id].p).Length();
            if (d>=rangeLeft) continue;
            if (p.Defender() && d>AidReach && (defenders[helper].seen ||
                swept(helper,w.units[id].p))) continue;
            best=n;
            rangeLeft=d;
        }
        if (best>=0) assist[best]=id+1;
    }
    for (int n=0;n<Capacity;++n)
    {
        if (!assist[n]) continue;
        const int id=assist[n]-1;
        const auto& p=s.people[n];
        const int helper=p.Man();
        auto& f=s.feet[helper];
        if (!p.OnFoot())
        {
            if (p.station==2 && w.hatchOpen && !w.mg.closeAfter)
                match.Command(n,s.revision,Action::Hatch,{-1.});
            Orders action;
            action.aid=true;
            action.driver.brake=true;
            action.shell=match.tank.gun.round;
            action.gunner={match.tank.gun.bearing,match.tank.gun.elevation};
            match.Sample(n,s.revision,action);
            continue;
        }
        Input move;
        move.yaw=f.yaw;
        move.pitch=f.pitch;
        if (f.gun>=0 && !f.Busy()) match.Command(n,s.revision,Action::UseGun);
        else if (id!=helper && s.AidTarget(w,match.land,n)!=id)
        {
            const auto& targetMan=w.units[id];
            if (!f.Busy() && f.stance!=Stance::Stand) match.Command(n,s.revision,Action::Posture,{0.});
            rescueRoutes[n].Follow(match,helper,move,targetMan.p,true);
        }
        else
        {
            if (f.stance==Stance::Stand && !f.Busy()) match.Command(n,s.revision,Action::Posture,{1.});
            move.aid=true;
            rescueRoutes[n].Reset();
        }
        match.Move(n,s.revision,move);
    }
}
}
