#include "Squad.h"

namespace Patrol::Ambush
{
namespace
{
double Heading(Vec p) { return std::atan2(p.y,p.x); }

// In clearings or a tight player order, look for a low fold in the
// ground with a shot available by raising up from prone.
Vec Nest(const Match& m,Vec center,Vec watch,double radius,Vec avoid)
{
    Vec best=center;
    double score=1.e6;
    const Vec eye{0.,0.,EyeCrouch};
    for (int n=0;n<72;++n)
    {
        const Vec probe=center+Direction(n*2.399963)*std::sqrt(n/72.)*radius;
        const Vec p=m.land.Ground(probe);
        if (!ClearGround(m.land,p,.56) || (p-avoid).FlatSq()<Square(3.6)) continue;
        bool nearGun=false;
        for (int g=FirstGun;g<FirstGun+GunCount;++g)
            if ((p-m.war.units[g].p).FlatSq()<Square(2.45)) nearGun=true;
        if (nearGun) continue;
        const double shoulder=ShoulderDistance(p.x,p.y);
        double cost=(p-center).Length()*.39+std::max(0.,4.5-shoulder)*1.9;
        if (m.land.Trace(p+eye,watch).hit) cost+=17.;
        if (m.land.Trace(p+Vec{0,0,EyeProne},watch).hit) cost-=3.;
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
}

void Squad::Plan(int id,double sector,bool useGun)
{
    auto& mate=defenders[id];
    mate.sector=Clamp(sector,StartRoad,FinishRoad-7.);
    mate.gun=useGun;
    // The two guns can now be on the same side of the bend.
    if (useGun) mate.battery=std::abs(sector-match.war.units[FirstGun+1].road)<
        std::abs(sector-match.war.units[FirstGun].road) ? 1 : 0;
    mate.intercepting=mate.prepareMine=false;
    mate.watch=Lane(mate.sector-(useGun?29.:17.))+Vec{0,0,1.4};
    const double side=dice.Unit()>.5 ? -1. : 1.;
    const Vec origin=mate.ordered?mate.order:Route(mate.sector,side*dice.Range(5.,8.1));
    mate.post={};
    const Vec avoid=defenders[id==1?2:1].position;
    if (useGun) mate.position=ApproachGun(match,mate.GunIndex());
    else if (!FindPost(id,origin,avoid))
        mate.position=Nest(match,origin,mate.watch,mate.ordered?3.8:8.,avoid);
    mate.march.Reset();
    mate.shotsAtPost=0;
    mate.duty=Duty::Moving;
    mate.contact=-1;
    mate.rethink=match.state.Clock();
}

int Squad::Order(Directive directive,Vec point)
{
    auto& s=match.state;
    if (human<0 || TankSide() || !s.Mobile(s.people[human])) return 0;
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
        const bool launcher=!mounted && f.rockets>0;
        const auto open=[&](Vec point) {
            return !match.land.Trace(eye,point).hit && Visibility(eye,point)>=(launcher?.60:.35);
        };
        mate.seen=s.Fighting() && match.war.health && aware && range<98. && open(center);
        if (launcher && mate.seen)
        {
            // A gap just wide enough to see a sliver of steel isn't a
            // reliable shot. Check both sides of the hull from this lean.
            const Vec across=Direction(Heading(center-eye)).Right()*.72;
            mate.seen=open(center-across) && open(center+across);
        }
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
    {
        // If the Sherman destroyed the gun while we were on our way,
        // keep falling back to intercept it, even after losing sight.
        if (mate.intercepting && reportedAt>=0) Intercept(id,reportedRoad);
        else Plan(id,pak.road+18.);
    }
    // Release a fallen leader's hold. The precise location goes stale,
    // but the last known stretch still tells us our post was bypassed.
    // This survives a long wait for orders, aid or a covered reload.
    if (mate.ordered && (human<0 || !s.people[human].Alive())) mate.ordered=false;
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
    const bool nearCover=mate.post.shield>=0 && (man.p-mate.position).FlatSq()<Square(1.6);
    if (f.shock>.54 && !mounted && !f.Busy() && !f.radio && !nearCover)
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
                Visibility(eye,p)<.45) continue;
            infantry=p;
            rifle=true;
            break;
        }
        if (!rifle && !f.rockets && match.war.Exposed() && visible &&
            range<(f.specialty==Specialty::Scout?18.:49.))
        {
            infantry=match.war.CommanderEye(match.tank);
            rifle=!match.land.Trace(eye,infantry).hit && Visibility(eye,infantry)>=.45;
        }
    }
    const bool holding=nearCover && WorkPost(id,input,rifle);
    if (!mounted && Specialist(id,input,visible,rifle,holding))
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
    const bool duck=holding ? now>=mate.post.until : !mounted && mate.shelter>0 && now<mate.shelter && !rifle;
    if (holding && (!shot || duck))
    {
        // Commit the lean or retreat even on ticks without a firing solution.
        match.Move(slot,s.revision,input);
        return;
    }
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
        const bool stable=lined && !f.Busy() && f.ads>.95 && !f.running && f.shock<.49 &&
            !match.land.Trace(eye,aim).hit;
        if (rocket && f.rockets<RocketCount)
        {
            // Any tick spent ducking, moving to cover, losing the lane
            // or being suppressed breaks a follow-up's one-second hold.
            if (stable)
            {
                if (mate.lastAligned+1!=now) mate.lockedSince=now;
                mate.lastAligned=now;
            }
            if (!stable || now-mate.lockedSince+1<100)
            {
                match.Move(slot,s.revision,input);
                return;
            }
        }
        if (stable && !source.inFlight && source.reload<=0. && !f.delay && now-mate.contact>(mounted?143:104) &&
            (mounted || f.kit!=Kit::MP40 || (now-mate.contact-104)%129<53))
        {
            match.Move(slot,s.revision,input);
            const int before=source.shots;
            command(Action::FireFoot);
            if (before!=source.shots)
            {
                ++mate.shotsAtPost;
                mate.shift=now+171;
                // The flash gives away this edge. Duck out of sight before
                // returning fire or slipping away to the next position.
                if (holding && rifle)
                {
                    mate.post.until=-1;
                    mate.post.next=now+218;
                }
                if (!mounted && !rifle)
                {
                    // Leave the firing point at full speed before committing
                    // to the slow reload, including under a hold order.
                    mate.post={};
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
    else if (mounted || (atPost && !duck && mate.post.shield<0))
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
            const Vec goal=mate.prepareMine?mate.trap:mate.position;
            const bool done=mate.march.Follow(match,id,input,goal,true,avoid);
            mate.duty=f.task==Task::Reload ? Duty::Reloading :
                done?Duty::Watching:mate.ordered?Duty::Covering:(mate.gun || mate.intercepting)?Duty::Flanking:Duty::Moving;
            if (done && !mate.prepareMine && (!atPost || mate.post.shield>=0) && now-mate.rethink>260 && !mate.ordered)
                Plan(id,mate.sector+4.,mate.gun);
        }
    }
    match.Move(slot,s.revision,input);
}
}
