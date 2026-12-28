#include "Squad.h"

namespace Patrol::Ambush
{
bool Squad::Specialist(int id,Input& input,bool visible,bool infantry)
{
    auto& s=match.state;
    auto& f=s.feet[id];
    auto& mate=defenders[id];
    const int now=s.Clock(), slot=s.AtRole(id+3);
    const auto& man=match.war.units[id];
    const auto command=[&](Action a,int v=0) { match.Command(slot,s.revision,a,{double(v)}); };
    const auto equip=[&](Kit k) { if (k!=f.kit) command(Action::Equip,int(k)); };
    const auto face=[&](Vec to) {
        const Vec v=to-FootEye(man,f);
        input.yaw=Wrap(f.yaw+Clamp(Wrap(std::atan2(v.y,v.x)-f.yaw),-.053,.053));
        input.pitch=Approach(f.pitch,Clamp(std::atan2(v.z,std::sqrt(v.FlatSq())),-1.27,1.27),.026);
    };
    if (s.launcher.rounds && !infantry && !mate.ordered && !f.Busy() && !mate.gun && !f.radio &&
        (s.launcher.p-man.p).FlatSq()<Square(visible?3.:15.))
    {
        if (s.Pickup(match.war,id)) command(Action::Salvage);
        else mate.march.Follow(match,id,input,s.launcher.p,true);
        return true;
    }
    if (mate.prepareMine && (mate.trap-man.p).FlatSq()<Square(13.))
    {
        mate.prepareMine=false;
        if (!visible && !infantry && (!s.Fighting() || now-reportedAt>600 || reportedRoad<mate.sector-32.))
        {
            mate.laid=s.used;
            mate.plantUntil=now+1030;
        }
    }
    if (f.specialty==Specialty::Engineer && mate.plantUntil!=-1)
    {
        if (visible || infantry || mate.ordered || now>=mate.plantUntil || s.used>mate.laid ||
            !CanPlant(match.land,s,mate.trap))
        {
            mate.plantUntil=-1;
            mate.march.Reset();
            equip(f.Personal());
        }
        else
        {
            equip(Kit::Mine);
            mate.duty=Duty::Moving;
            const double dist=std::sqrt((man.p-mate.trap).FlatSq());
            if (dist>1.83)
            {
                mate.march.Follow(match,id,input,mate.trap,true);
                return true;
            }
            face(mate.trap);
            if (f.stance!=Stance::Crouch) command(Action::Posture,int(Stance::Crouch));
            if (dist>1.02) input.forward=.42;
            else if (dist<.62) input.forward=-.38;
            else if ((MinePoint(man)-mate.trap).FlatSq()<Square(.27))
            {
                input.use=true;
                mate.duty=Duty::Aiming;
            }
            return true;
        }
    }
    if (f.specialty!=Specialty::Scout) return false;
    if (f.radio>0.)
    {
        input.tool=true;
        return true;
    }
    if (s.air.Spent() || infantry || !match.war.health)
    {
        if (mate.radioUntil!=-1)
        {
            mate.radioUntil=-1;
            if (!mate.ordered && id==2 && s.air.Spent()) Intercept(id,std::max(reportedRoad,mate.sector-15.));
        }
        if (f.kit==Kit::Glasses) equip(f.Personal());
        return false;
    }
    if (!visible && mate.radioUntil==-1 && !mate.gun && !mate.ordered &&
        (mate.position-man.p).FlatSq()<Square(1.6))
    {
        equip(Kit::Glasses);
        if (f.stance!=Stance::Crouch) command(Action::Posture,int(Stance::Crouch));
        const Vec shift=mate.position-man.p;
        if (shift.FlatSq()>Square(.1) && match.land.Trace(FootEye(man,f),mate.watch).hit)
        {
            face(mate.position);
            if (std::abs(Wrap(std::atan2(shift.y,shift.x)-f.yaw))<.4) input.forward=.82;
            return true;
        }
        face(mate.watch);
        mate.duty=Duty::Watching;
        return true;
    }
    if (visible && mate.radioUntil==-1 && now-mate.contact>18 && !mate.gun)
    {
        const auto& h=match.tank.hull;
        // Estimate where a moving tank will be. Never see it through a
        // bush, update a committed strike, or call directly onto a friend.
        const Vec eye=FootEye(man,f);
        const double road=RoadAt(h.position);
        // Lead a moving Sherman for the full call. If the bend hides
        // the predicted location, choose a visible stretch in between.
        const double lead=Clamp(h.speed,0.,4.5)*StrikeTicks*Step;
        Vec here=h.Point({0.,0.,1.25});
        for (double fraction:{1.,.75,.5,.25})
        {
            const Vec point=Lane(std::min(road+lead*fraction,FinishRoad-2.));
            if ((point-man.p).FlatSq()<Square(17.) || (point-eye).Length()>155. ||
                match.land.Trace(eye,point+Vec{0,0,.27}).hit) continue;
            here=point;
            break;
        }
        if ((here-man.p).FlatSq()>Square(13.))
        {
            mate.strike=here;
            mate.radioUntil=now+420;
        }
    }
    if (mate.radioUntil==-1) return false;
    if (now>mate.radioUntil)
    {
        mate.radioUntil=-1;
        equip(f.Personal());
        return false;
    }
    equip(Kit::Glasses);
    mate.duty=Duty::Watching;
    face(mate.strike);
    if (f.Optics() && f.ads>.94)
    {
        const auto aim=ScoutSight(match.land,match.tank,man,f);
        if (!aim.hit || (aim.point-mate.strike).FlatSq()>Square(7.))
        {
            if (visible && !f.radio) mate.strike=match.tank.hull.Point({0.,0.,1.26});
            return true;
        }
        for (int i=0;i<DefenderCount;++i)
            if (match.war.units[i].Up() && (match.war.units[i].p-aim.point).FlatSq()<Square(9.)) return true;
        if (!s.Marked() && visible) command(Action::FireFoot);
        input.tool=true;
    }
    return true;
}
}
