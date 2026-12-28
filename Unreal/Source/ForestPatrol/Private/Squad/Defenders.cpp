#include "Squad.h"
#include "Art/Forest.h"

namespace Patrol::Ambush
{
namespace
{
double Heading(Vec p) { return std::atan2(p.y,p.x); }

// Find somewhere the launcher can actually see out of from a kneel.
// A nearby screened fallback is useful, solid cover more so than leaves.
Vec Nest(const Match& m,Vec center,Vec watch,double radius,Vec avoid)
{
    Vec best=center;
    double score=1.e6;
    const Vec forward=Direction(Heading(watch-center)), right=forward.Right();
    const Vec eye{0.,0.,EyeCrouch};
    for (int n=0;n<72;++n)
    {
        const Vec probe=center+Direction(n*2.399963)*std::sqrt(n/72.)*radius;
        const Vec p=Surface(probe.x,probe.y);
        if (!ClearGround(m.land,p,.56) || (p-avoid).FlatSq()<Square(3.6)) continue;
        bool nearGun=false;
        for (int g=FirstGun;g<FirstGun+GunCount;++g)
            if ((p-m.war.units[g].p).FlatSq()<Square(2.45)) nearGun=true;
        if (nearGun) continue;
        const double shoulder=ShoulderDistance(p.x,p.y);
        double cost=(p-center).Length()*.39+std::max(0.,4.5-shoulder)*1.9;
        if (m.land.Trace(p+eye,watch).hit) cost+=17.;
        for (double side:{-1.,1.})
        {
            const Vec cover=p+right*(side*1.87)+eye;
            const auto hidden=m.land.Trace(cover,watch);
            if (hidden.hit && (hidden.point-cover).FlatSq()<Square(5.))
                cost-=hidden.index>=0 && m.land.objects[hidden.index].Solid()?3.2:1.63;
        }
        if (cost<score) { score=cost; best=p; }
    }
    return best;
}
Vec ApproachGun(const Match& m,int emplacement)
{
    const auto& gun=m.war.units[FirstGun+emplacement];
    for (int n=0;n<32;++n)
    {
        const Vec q=gun.p+Direction(gun.aim+Pi+(n%2 ? 1. : -1.)*.098*n)*2.42;
        const Vec p=Surface(q.x,q.y);
        if (ClearGround(m.land,p,.55) && !m.land.Trace(p+Vec{0,0,1.1},gun.Breech()).hit) return p;
    }
    return gun.p-Direction(gun.aim)*2.45;
}

// A long view over the approach gives the radio operator time to send a
// report and pull back. Seek a clear kneeling sight line and low concealment.
Vec Lookout(const Match& m,double road,Vec fallback)
{
    Vec best=fallback;
    double lowest=1.e5;
    for (int n=0;n<136;++n)
    {
        const Vec p=Route(road-7.+(n%17),((n/17)%2 ? -1.:1.)*(3.38+.97*(n/34)));
        if (!ClearGround(m.land,p,.53)) continue;
        double cost=std::abs(n%17-7)*.12;
        bool inside=false;
        m.land.Nearby(p,4.,[&](int,const Prop& prop) {
            if ((p-prop.base).FlatSq()<Square(prop.radius+.85)) inside=true;
        });
        if (inside) continue;
        for (double dist:{22.,38.,56.,69.})
        {
            const Vec watch=Lane(road-dist)+Vec{0,0,1.45};
            for (double u:{-.7,0.,.7})
                if (m.land.Trace(p+Vec{0,u,EyeCrouch},watch).hit) cost+=7.;
            if (!m.land.Trace(p+Vec{0,0,.36},watch).hit) cost+=.46;
        }
        // A lookout is only useful if the radio operator can get away.
        // Prefer a short exit into trees on this bank over crossing the road.
        const Vec away=Route(road-7.+(n%17),0.);
        const Vec back=Direction(Heading(p-away));
        const Vec approach=Lane(road-42.)+Vec{0.,0.,2.62};
        double retreat=8.;
        for (double angle:{-.81,-.4,0.,.4,.81})
        {
            const Vec line=back*std::cos(angle)+back.Right()*std::sin(angle);
            for (int step=1;step<=7;++step)
            {
                const Vec q=m.land.Ground(p+line*step);
                if (!ClearGround(m.land,q,.38)) break;
                if (m.land.Trace(q+Vec{0.,0.,1.43},approach).hit)
                {
                    retreat=std::min(retreat,.68*step);
                    break;
                }
            }
        }
        cost+=retreat;
        if (cost<lowest) { best=p; lowest=cost; }
    }
    return best;
}
}

void Squad::Plan(int id,double sector,bool useGun)
{
    auto& mate=defenders[id];
    mate.sector=Clamp(sector,StartRoad,FinishRoad-7.);
    mate.gun=useGun;
    mate.intercepting=mate.prepareMine=false;
    mate.watch=Lane(mate.sector-(useGun?29.:17.))+Vec{0,0,1.4};
    const double side=dice.Unit()>.5 ? -1. : 1.;
    const Vec origin=mate.ordered?mate.order:Route(mate.sector,side*dice.Range(5.,8.1));
    mate.position=useGun?ApproachGun(match,mate.GunIndex()):
        Nest(match,origin,mate.watch,mate.ordered?3.8:8.,defenders[id==1?2:1].position);
    if (!mate.ordered && !useGun && !match.state.air.Spent() &&
        match.state.feet[id].specialty==Specialty::Scout) mate.position=Lookout(match,mate.sector,mate.position);
    mate.march.Reset();
    mate.shotsAtPost=0;
    mate.duty=Duty::Moving;
    mate.contact=-1;
    mate.rethink=match.state.Clock();
}

int Squad::Order(Directive directive,Vec point)
{
    auto& s=match.state;
    if (TankSide() || !s.Mobile(s.people[human])) return 0;
    // A high or outward look near the boundary can miss the ground.
    // Keep the search for cover on playable terrain.
    point=Surface(Clamp(point.x,MinX+3.,MaxX-3.),Clamp(point.y,MinY+3.,MaxY-3.));
    const int first=(match.war.units[1].p-point).FlatSq()<(match.war.units[2].p-point).FlatSq()?1:2;
    const double road=RoadAt(match.war.units[0].p);
    int assigned=0;
    for (int id:{first,3-first})
    {
        if (!match.war.units[id].Up()) continue;
        auto& mate=defenders[id];
        mate.ordered=directive==Directive::Cover;
        if (mate.ordered)
        {
            mate.plantUntil=mate.radioUntil=-1;
            mate.order=point;
            Plan(id,RoadAt(point));
            return id;
        }
        const auto& gun=match.war.units[FirstGun+1];
        const bool back=directive==Directive::FallBack;
        const double next=back ? std::max(road+63.,mate.sector+35.) : road+40.;
        const bool defendGun=id==2 && gun.Up() && next<gun.road+12.;
        Plan(id,defendGun ? gun.road : next+(id==2?33.:0.),defendGun);
        ++assigned;
    }
    return assigned;
}

void Squad::Defend(int id)
{
    auto& mate=defenders[id];
    auto& s=match.state;
    const int slot=s.AtRole(DefenderCount+id);
    auto& f=s.feet[id];
    const auto& man=match.war.units[id];
    const auto& hull=match.tank.hull;
    const int now=s.Clock();
    const auto command=[&](Action action,int value=0) { match.Command(slot,s.revision,action,{double(value)}); };
    const auto posture=[&](Stance stance) {
        if (f.stance!=stance && !f.Busy()) command(Action::Posture,int(stance));
    };
    Input input;
    input.yaw=f.yaw;
    input.pitch=f.pitch;
    const auto face=[&](Vec v) {
        input.yaw=Wrap(f.yaw+Clamp(Wrap(Heading(v)-f.yaw),-.045,.045));
        input.pitch=Approach(f.pitch,Clamp(std::atan2(v.z,std::sqrt(v.FlatSq())),-1.27,1.27),.026);
    };
    const int emplacement=f.gun>=0?f.gun:mate.GunIndex();
    const auto& pak=match.war.units[FirstGun+emplacement];
    const bool mounted=f.gun>=0;
    const Vec eye=mounted ? pak.Breech() : FootEye(man,f);
    const Vec center=hull.Point({0.,0.,1.43});
    const double range=(center-eye).Length();
    const bool atPost=(mate.position-man.p).FlatSq()<Square(mate.gun?.55:1.16);
    if (now%10==id)
    {
        if (!mate.seen && !mate.ordered && s.Marked()) mate.watch=s.spot+Vec{0,0,1.2};
        // An engine can draw attention up close, but only a clear line
        // from the soldier's own eyes can supply a firing solution.
        const bool aware=range<37. || std::abs(Wrap(Heading(center-eye)-f.yaw))<1.28;
        mate.seen=s.Fighting() && match.war.health && aware && range<98. && !match.land.Trace(eye,center).hit;
        if (mate.seen)
        {
            if (now-mate.lastSeen>45) mate.contact=now;
            mate.lastSeen=now;
            mate.threat=center;
            mate.watch=center;
        }
    }
    const bool visible=mate.seen && match.war.health;
    if (mate.relocating && WithdrawLauncher(id)) return;
    if (!mounted && !f.Busy() && f.bleed>800 && f.bandage && s.Carer(id)<0)
    {
        MoveWounded(id);
        return;
    }
    if (mate.gun && (!pak.Up() || (s.Gunner(emplacement)>=0 && s.Gunner(emplacement)!=id)))
        Plan(id,pak.road+18.);
    // Release a fallen leader's hold. The precise location goes stale,
    // but the last known stretch still tells us our post was bypassed.
    // This survives a long wait for orders, aid or a covered reload.
    if (mate.ordered && !s.people[human].Alive()) mate.ordered=false;
    const bool passed=reportedAt>=0 && reportedRoad>mate.sector+6.;
    // Once a rifleman has fired on exposed crew, the tank normally
    // buttons up. Get ahead via the trail while there is still time to
    // man a gun or lay a mine, instead of racing it around the bend.
    const bool breakContact=!mounted && !mate.gun && !mate.intercepting && !f.rockets &&
        mate.sector<FirstGate && now-reportedAt<950 && reportedRoad<FirstGate &&
        mate.shotsAtPost && now>=mate.shift && !match.war.Exposed() && !(match.war.damage&TrackFault);
    // The first operator may have been lost en route. A surviving
    // rifleman nearby can take over a free emplacement before the tank
    // reaches it, after completing any mine placement already under way.
    const auto& farGun=match.war.units[FirstGun+1];
    const bool reinforce=mate.intercepting && !mate.gun && !mounted && !f.Busy() &&
        mate.plantUntil<0 && !mate.prepareMine && now-reportedAt<650 &&
        (man.p-farGun.p).FlatSq()<Square(36.) && SecondGunFree(id,reportedRoad);
    if (s.Fighting() && match.war.health && (passed || breakContact || reinforce) && mate.sector<FinishRoad-10. &&
        !mate.ordered && f.radio<=0.)
        Intercept(id,reportedRoad);
    else if (!mate.ordered && now>mate.rethink+160 && mate.sector<FinishRoad-10. &&
        !mounted && mate.shotsAtPost && now>=mate.shift)
    {
        const double road=visible ? RoadAt(hull.position) : mate.sector;
        const auto& other=defenders[id==1?2:1];
        const double advance=std::abs(other.sector-road)<60. ? 75. : 47.;
        Plan(id,std::max(mate.sector+23.,road+advance));
        mate.duty=Duty::Flanking;
    }
    if (mounted && (!mate.gun || mate.GunIndex()!=f.gun || !match.war.health))
    {
        if (!f.Busy()) command(Action::UseGun);
        match.Move(slot,s.revision,input);
        return;
    }
    if (mate.gun && !mounted && !f.Busy() && mate.plantUntil==-1 && s.NearGun(match.war,id)==mate.GunIndex())
    {
        command(Action::UseGun);
        if (f.task==Task::Mount) mate.duty=Duty::Gun;
    }
    if (f.task==Task::Mount || f.task==Task::Leave)
    {
        match.Move(slot,s.revision,input);
        return;
    }
    if (f.shock>.54 && !mounted && !f.Busy() && !f.radio)
    {
        // Drop behind cover, keep the last sighting, wait for a gap.
        posture(Stance::Prone);
        mate.duty=Duty::Covering;
        mate.shelter=now+85;
        match.Move(slot,s.revision,input);
        return;
    }
    // Switch to a rifle for dismounted crew and exposed repairmen. A
    // mechanic is only a target if actually visible beyond the hull.
    Vec infantry{};
    bool rifle=false;
    if (!mounted && s.Fighting() && (now%10==id || Firearm(f.kit)))
    {
        for (int j=DefenderCount;j<Capacity;++j)
        {
            const Enemy& crew=match.war.units[j];
            if (!crew.Up() || (crew.p-eye).FlatSq()>Square(f.specialty==Specialty::Scout?33.:54.)) continue;
            const Vec p=crew.p+Vec{0,0,crew.Low()?.78:1.13};
            const Vec v=p-eye;
            const double t=Clamp((hull.position-eye).Dot(v)/std::max(1.,v.Dot(v)));
            if ((eye+v*t-hull.position).FlatSq()<Square(1.83) ||
                std::abs(Wrap(Heading(v)-f.yaw))>1.52 || match.land.Trace(eye,p).hit ||
                Art::FoliageView(match.land,eye,p)<.45) continue;
            infantry=p;
            rifle=true;
            break;
        }
        if (!rifle && !f.rockets && match.war.Exposed() && visible &&
            range<(f.specialty==Specialty::Scout?24.:49.))
        {
            infantry=match.war.CommanderEye(match.tank);
            rifle=!match.land.Trace(eye,infantry).hit && Art::FoliageView(match.land,eye,infantry)>=.45;
        }
    }
    if (!mounted && Specialist(id,input,visible,rifle))
    {
        match.Move(slot,s.revision,input);
        return;
    }
    if (!mounted && !f.Busy() && (rifle || visible))
    {
        const Kit want=rifle||!f.rockets?f.Personal():Kit::Launcher;
        if (f.kit!=want) command(Action::Equip,int(want));
        if (f.kit==Kit::Launcher ? !f.loaded : !f.rounds) command(Action::Reload);
    }

    const bool inArc=!mounted || std::abs(Wrap(Heading(center-eye)-pak.yaw))<.887;
    const bool rocket=!mounted && !rifle && f.kit==Kit::Launcher && f.rockets;
    // Cross the area the enemy last saw without stopping there to aim.
    // A specific player hold order takes precedence at the assigned post.
    const bool exposed=rocket && mate.withdraw>=0 && !atPost && (man.p-mate.firedFrom).FlatSq()<Square(3.65);
    const bool shot=(rifle && Firearm(f.kit)) || (visible && !exposed && inArc && range>5.3 &&
        (mounted ? range<77. : rocket && range<36.));
    const bool duck=!mounted && mate.shelter>0 && now<mate.shelter && !rifle;
    if (shot && !duck && (mounted || !mate.gun || range<19.))
    {
        posture(Stance::Crouch);
        const double travel=range/(mounted?800.:98.);
        const double lead=mounted?.96:.81;
        const Vec aim=rifle ? infantry : center+hull.Forward()*(hull.speed*travel*lead)+Vec{0.,0.,4.905*travel*travel};
        const Vec v=aim-eye;
        face(v);
        input.aiming=true;
        input.steady=f.ads>.91;
        mate.duty=f.task==Task::Reload || (mounted && pak.reload>.0)?Duty::Reloading:Duty::Aiming;
        const auto& source=mounted?pak:man;
        const double pitch=std::atan2(v.z,std::sqrt(v.FlatSq()));
        const bool lined=std::abs(Wrap(Heading(v)-f.yaw))<(rifle?.008:.018) &&
                         std::abs(pitch-f.pitch)<(rifle?.007:.012);
        if (lined && !f.Busy() && f.ads>.95 && !f.running && !source.inFlight && source.reload<=0. &&
            !f.delay && now-mate.contact>(mounted?143:104) && f.shock<.49 && !match.land.Trace(eye,aim).hit &&
            (mounted || f.kit!=Kit::MP40 || (now-mate.contact-104)%129<53))
        {
            match.Move(slot,s.revision,input);
            const int before=source.shots;
            command(Action::FireFoot);
            if (before!=source.shots)
            {
                ++mate.shotsAtPost;
                mate.shift=now+171;
                if (!mounted && !rifle)
                {
                    // Leave the firing point at full speed before committing
                    // to the slow reload, including under a hold order.
                    mate.relocating=true;
                    mate.firedFrom=man.p;
                    mate.threat=center;
                    mate.withdraw=now;
                    mate.seek=mate.screened=-1;
                    mate.shelter=-1;
                    mate.march.Reset();
                }
            }
        }
    }
    else if (mounted || (atPost && !duck))
    {
        // Keep a low silhouette until the engine is close. Raising the
        // launcher takes real time and can give away the position.
        posture(!mounted && !mate.gun && range>39. && !mate.shotsAtPost ? Stance::Prone : Stance::Crouch);
        face(mate.watch-eye);
        mate.duty=mounted?Duty::Gun:mate.ordered?Duty::Covering:Duty::Watching;
    }
    else
    {
        if (duck && !mate.ordered)
        {
            posture(Stance::Crouch);
            face(mate.watch-eye);
            input.side=id==1?-1.:1.;
            input.forward=-.57;
            mate.duty=Duty::Reloading;
        }
        else
        {
            posture(Stance::Stand);
            const Vec* avoid=(mate.gun || mate.intercepting) && now-mate.lastSeen<850?&mate.threat:nullptr;
            const bool done=mate.march.Follow(match,id,input,mate.position,true,avoid);
            mate.duty=f.task==Task::Reload ? Duty::Reloading :
                done?Duty::Watching:mate.ordered?Duty::Covering:(mate.gun || mate.intercepting)?Duty::Flanking:Duty::Moving;
            if (done && !atPost && now-mate.rethink>260 && !mate.ordered)
                Plan(id,mate.sector+4.,mate.gun);
        }
    }
    match.Move(slot,s.revision,input);
}
}
