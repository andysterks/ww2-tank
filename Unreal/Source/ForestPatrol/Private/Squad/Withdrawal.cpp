#include "Squad.h"

namespace Patrol::Ambush
{
namespace
{
// Require the launcher to be masked from both the hull and a higher
// turret sight. Prefer hard cover nearby over a distant patch of leaves.
double Screen(const Field& land,Vec p,Vec threat,double height)
{
    const Vec eye=p+Vec{0.,0.,height};
    double score=0.;
    for (double level:{0.,1.28})
    {
        const auto hit=land.Trace(eye,threat+Vec{0.,0.,level});
        if (!hit.hit) return 0.;
        const bool solid=hit.index<0 || land.objects[hit.index].Solid();
        score+=solid?3.:1.;
        if ((hit.point-p).FlatSq()<Square(4.5)) score+=1.35;
    }
    return score;
}

Vec Fallback(const Match& m,const Teammate& mate,Vec here)
{
    const Vec away=Direction(std::atan2(here.y-mate.threat.y,here.x-mate.threat.x));
    const Vec side=away.Right();
    Vec best=here;
    double score=-1.e6;
    for (int n=0;n<128;++n)
    {
        const double range=2.8+9.6*std::sqrt(n/128.);
        const Vec dir=Direction(n*2.399963);
        const Vec candidate=here+dir*range;
        if (dir.Dot(away)<-.41 || (candidate-mate.firedFrom).FlatSq()<Square(4.4) ||
            (candidate-mate.threat).FlatSq()<Square(5.4)) continue;
        const Vec p=m.land.Ground(candidate);
        if (!ClearGround(m.land,p,.59)) continue;
        bool clear=true;
        for (int k=1;k<7 && clear;++k)
            clear=ClearGround(m.land,here+(p-here)*(k/7.),.35);
        const double screen=Screen(m.land,p,mate.threat,EyeCrouch);
        // A short, direct dash is worth more than a long search for ideal cover.
        const double shelter=screen?11.+screen:Screen(m.land,p,mate.threat,EyeProne)?8.:0.;
        const double value=shelter+(clear?3.3:0.)+std::abs(dir.Dot(side))*1.65-range*.56
            -1.4*std::max(0.,4.1-ShoulderDistance(p.x,p.y));
        if (value>score) { best=p; score=value; }
    }
    return best;
}
// Look out from a different edge of the cover after reloading. Only the
// last sighting informs this choice. Once the tank passes, normal sector
// movement resumes even if it never comes back into view here.
bool NewAngle(const Match& m,Teammate& mate,Vec here)
{
    if (mate.gun || (mate.threat-here).FlatSq()>Square(43.)) return false;
    const Vec toward=Direction(std::atan2(mate.threat.y-here.y,mate.threat.x-here.x));
    double best=-1.e6;
    for (int i=0;i<100;++i)
    {
        const Vec p=m.land.Ground(here+Direction(i*2.399963)*(1.55+7.3*std::sqrt(i/100.)));
        const Vec delta=p-here;
        if ((p-mate.firedFrom).FlatSq()<Square(4.3) || (p-mate.threat).FlatSq()>Square(35.6) ||
            (mate.ordered && (p-mate.order).FlatSq()>Square(4.)) ||
            ShoulderDistance(p.x,p.y)<3.8 || !ClearGround(m.land,p,.58) ||
            m.land.Trace(p+Vec{0.,0.,EyeCrouch},mate.threat).hit) continue;
        // Don't deliberately cross the previous firing point or the road.
        bool clear=true;
        double cover=0.;
        for (int k=1;k<6;++k)
        {
            const Vec q=m.land.Ground(here+delta*(k/6.));
            if (!ClearGround(m.land,q,.38) || ShoulderDistance(q.x,q.y)<3.35 ||
                (q-mate.firedFrom).FlatSq()<Square(2.85)) { clear=false; break; }
            if (m.land.Trace(q+Vec{0.,0.,EyeCrouch},mate.threat).hit) cover+=.63;
        }
        if (!clear) continue;
        const double score=cover+.42*std::abs(delta.Dot(toward.Right()))-.74*delta.Length();
        if (score>best) { best=score; mate.position=p; }
    }
    return best>-1.e6;
}
}

void Squad::MoveWounded(int id)
{
    // WoundOrders takes over as soon as there is a safe place to stop.
    auto& mate=defenders[id];
    const auto& s=match.state;
    const int slot=s.AtRole(id+DefenderCount);
    auto& foot=s.feet[id];
    const Vec here=match.war.units[id].p;
    if (s.ticks>=mate.seek || (mate.hide-here).FlatSq()<Square(.74))
    {
        Teammate refuge;
        refuge.threat=mate.threat;
        refuge.firedFrom=here;
        if (s.ticks-reportedAt<350) refuge.threat=Lane(reportedRoad)+Vec{0.,0.,1.44};
        mate.hide=Fallback(match,refuge,here);
        mate.march.Reset();
        mate.seek=s.ticks+145;
    }
    Input input;
    input.yaw=foot.yaw;
    if (foot.stance!=Stance::Stand) match.Command(slot,s.revision,Action::Posture,{0.});
    mate.march.Follow(match,id,input,mate.hide,true);
    mate.duty=Duty::Flanking;
    match.Move(slot,s.revision,input);
}

bool Squad::WithdrawLauncher(int id)
{
    auto& mate=defenders[id];
    auto& s=match.state;
    const int now=s.Clock(),slot=s.AtRole(id+DefenderCount);
    auto& f=s.feet[id];
    const Vec here=match.war.units[id].p;
    if (!match.war.health || (f.loaded && !f.Busy()) || (f.rockets==0 && now-mate.withdraw>180))
    {
        mate.relocating=false;
        mate.march.Reset();
        mate.shift=now;
        mate.contact=now;
        // A hold order still owns the sector. Find another angle in it.
        if (match.war.health && f.loaded && NewAngle(match,mate,here))
        {
            mate.watch=mate.threat;
            mate.shift=now+425;
        }
        else if (mate.ordered) Plan(id,mate.sector);
        return false;
    }
    const auto giveOrder=[&](Action a,int n=0) { match.Command(slot,s.revision,a,{double(n)}); };
    const auto posture=[&](Stance a) { if (f.stance!=a && !f.Busy()) giveOrder(Action::Posture,int(a)); };
    Input input;
    input.yaw=f.yaw;
    input.pitch=f.pitch;
    const bool moved=(here-mate.firedFrom).FlatSq()>Square(3.65);
    // Look back before committing to the reload. A visible turret crest
    // can give away a moving tank even if the lower hull is hidden. Never
    // update the last sighting from a position completely behind cover.
    if (moved)
    {
        const Vec eye=FootEye(match.war.units[id],f);
        const Vec hull=match.tank.hull.Point({0.,0.,1.43});
        const Vec delta=hull-eye;
        if (delta.FlatSq()<Square(98.) && delta.Dot(Direction(f.yaw))>.28*std::sqrt(delta.FlatSq()))
        {
            const Vec crest=match.tank.hull.Point({0.,0.,2.71});
            if (!match.land.Trace(eye,hull).hit && Visibility(eye,hull)>.35) mate.threat=hull;
            else if (!match.land.Trace(eye,crest).hit && Visibility(eye,crest)>.35) mate.threat=crest-Vec{0.,0.,1.28};
        }
    }
    const bool sheltered=moved && Screen(match.land,here,mate.threat,EyeCrouch)>0.;
    const bool crawl=moved && !sheltered && Screen(match.land,here,mate.threat,EyeProne)>0.;
    // Losing sight by turning away is never evidence of cover.
    const bool secure=(sheltered || crawl) && f.shock<.46;
    if (!secure)
    {
        mate.screened=-1;
        if (f.task==Task::Reload) giveOrder(Action::Equip,int(f.Personal()));
        if (now>=mate.seek || (here-mate.hide).FlatSq()<Square(.72))
        {
            mate.hide=Fallback(match,mate,here);
            mate.march.Reset();
            mate.seek=now+180;
        }
        posture(Stance::Stand);
        if (mate.march.Follow(match,id,input,mate.hide,true)) mate.seek=std::min(mate.seek,now+24);
        mate.duty=Duty::Flanking;
    }
    else
    {
        const Vec delta=mate.threat-here;
        const double turn=Wrap(std::atan2(delta.y,delta.x)-f.yaw);
        if (f.task==Task::Reload && !Screen(match.land,here,mate.threat,f.EyeHeight()))
        {
            giveOrder(Action::Equip,int(f.Personal()));
            mate.screened=-1;
        }
        posture(sheltered?Stance::Crouch:Stance::Prone);
        const bool settled=std::abs(turn)<.81 && f.stance!=Stance::Stand &&
            Screen(match.land,here,mate.threat,f.EyeHeight())>0.;
        if (!settled) mate.screened=-1;
        else if (mate.screened<0) mate.screened=now;
        input.yaw=Wrap(f.yaw+Clamp(turn,-.047,.047));
        input.pitch=Approach(f.pitch,0.,.022);
        if (!f.Busy() && f.rockets && mate.screened>=0 && now-mate.screened>=32 && f.velocity.Length()<.27)
        {
            if (f.kit!=Kit::Launcher) giveOrder(Action::Equip,int(Kit::Launcher));
            else giveOrder(Action::Reload);
        }
        mate.duty=f.task==Task::Reload?Duty::Reloading:Duty::Covering;
    }
    match.Move(slot,s.revision,input);
    return true;
}
}
