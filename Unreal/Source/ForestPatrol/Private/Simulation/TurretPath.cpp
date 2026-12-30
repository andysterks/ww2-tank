#include "TurretPath.h"
#include "Ambush.h"

namespace Patrol
{
uint32_t TurretPath::Select(Patrol::Unit type,const Wear& wear)
{
    if (!wear.count || type==Patrol::Unit::Rocket || FieldGun(type)) return 0;
    int last=wear.count-1;
    const Scar& hit=wear.spots[last];
    if (hit.type!=ScarType::Breach)
    {
        // A fatal direct dive records a deck strike and can also leave
        // a second mark on the turret. A scorched guard alone won't do.
        if (type!=Patrol::Unit::Sherman || hit.type!=ScarType::Scorch) return 0;
        if (last && hit.turret) --last;
        const Scar& deck=wear.spots[last];
        if (!deck.BucklesGuard() || deck.p.z<Ambush::DeckHeight-.005) return 0;
    }

    uint32_t key=2166136261u;
    auto mix=[&](int value){ key=(key^uint32_t(value))*16777619u; };
    mix(int(type));
    for (int i=0;i<wear.count;++i)
    {
        const auto& mark=wear.spots[i];
        mix(int(mark.type)*2+int(mark.turret));
        for (double v:{mark.p.x,mark.p.y,mark.p.z}) mix(int(std::round(v*100.)));
    }
    key^=key>>16; key*=0x7feb352du;
    key^=key>>15; key*=0x846ca68bu;
    key^=key>>16;
    // One in ten eligible knockout histories. This is a gameplay tuning
    // parameter, not an estimate of wartime loss rates.
    return key%10u==0u ? key|1u : 0u;
}

namespace
{
Vec Cross(Vec a,Vec b)
{
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}

Vec Normal(Vec v) { return v*(1./std::max(v.Length(),1.e-9)); }

Vec ThrowDirection(const Field& land,Vec origin,Vec barrel,Random& rng,double range)
{
    // Bias to one side of the gun. Check the flight corridor and the
    // landing footprint so a forest wreck doesn't fling steel into a house.
    const double yaw=std::atan2(barrel.y,barrel.x);
    const double first=yaw+(rng.Unit()<.5?-1.:1.)*rng.Range(.91,1.94);
    double best=-1.e9;
    Vec choice;
    for (int i=0;i<16;++i)
    {
        const Vec dir=Direction(first+i*(2.*Pi/16.));
        double score=dir.Dot(Direction(first))-.42*std::abs(dir.Dot(barrel));
        land.Nearby(origin,range+7.,[&](int,const Prop& item)
        {
            if (!item.Solid()) return;
            const Vec offset=item.base-origin;
            const double t=Clamp(offset.Dot(dir),item.Tree()?1.4:range*.83,range+.85);
            const double gap=std::sqrt((offset-dir*t).FlatSq())-item.radius;
            score-=7.*Clamp(1.75-gap,0.,3.)+.18*Clamp(3.5-gap,0.,2.);
        });
        if (score>best) { best=score; choice=dir; }
    }
    return choice;
}

Vec GroundAxis(const Field& land,Vec p)
{
    constexpr double r=.08;
    const Vec dx{r,0,0},dy{0,r,0};
    return Normal({land.Elevation(p-dx)-land.Elevation(p+dx),
                 land.Elevation(p-dy)-land.Elevation(p+dy),2.*r});
}

}

TurretPath::Frame TurretPath::Mount(const Sherman& tank)
{
    const auto& h=tank.hull;
    return {h.Point({RingX,0.,TurretBase}),h.Local(Direction(tank.gun.bearing)),h.Up()};
}

TurretPath::Frame TurretPath::Mount(const Enemy& wreck)
{
    const Vec f=Direction(wreck.yaw)*1.88;
    const double slope=std::atan((Height(wreck.p.x+f.x,wreck.p.y+f.y)-Height(wreck.p.x-f.x,wreck.p.y-f.y))/3.76);
    const double tilt=slope*std::cos(wreck.aim-wreck.yaw)-.064;
    const Vec up=Direction(wreck.aim,tilt+Pi*.5)*std::cos(.081)+Direction(wreck.aim).Right()*std::sin(.081);
    return {wreck.p+Vec{0,0,Stats(wreck.kind).bodyHeight-.125},Direction(wreck.aim,tilt),up};
}

void TurretPath::Prepare(Patrol::Unit type,const Wear& wear,const Field& land,Frame mounted,double age)
{
    const uint32_t pick=Select(type,wear);
    if (pick!=seed || age<Release)
    {
        seed=pick;
        path.clear();
        landing=-1.;
    }
    if (!seed || !path.empty()) return;
    // Prepare the shared steel geometry before the pressure flash.
    const auto& shape=TurretSteel::For(type);
    if (age<Release) return;

    // Bake just once at fixed intervals. Playback, 4x time and a late
    // first sighting can all sample exactly the same arc without ticking it.
    Random rng{seed};
    const double speed=rng.Range(3.55,4.45),up=rng.Range(8.6,10.25);
    const Vec dir=ThrowDirection(land,mounted.p,mounted.x,rng,speed*(up*.204+.16));
    const Vec mass{.08,0.,.425};
    Vec centre=mounted.Point(mass);
    Vec velocity=dir*speed+Vec{0,0,up};
    const double roll=Cross(mounted.x,dir).z>0.?-1.:1.;
    Vec angular=mounted.x*(roll*rng.Range(1.09,1.78))+Vec{0,0,rng.Range(-.72,.72)}
        +Cross(mounted.z,mounted.x)*rng.Range(-.21,.18);
    Frame pose=mounted;
    constexpr int steps=600;
    path.reserve(steps+1);
    path.push_back(pose);
    for (int k=1;k<=steps;++k)
    {
        centre=centre+velocity*StepTime-Vec{0,0,.5*9.81*Square(StepTime)};
        velocity.z-=9.81*StepTime;
        const double angle=angular.Length()*StepTime;
        if (angle>1.e-8)
        {
            const Vec axis=Normal(angular);
            const auto spin=[&](Vec v)
            {
                return v*std::cos(angle)+Cross(axis,v)*std::sin(angle)+axis*(axis.Dot(v)*(1.-std::cos(angle)));
            };
            pose.z=Normal(spin(pose.z));
            pose.x=Normal(Cross(Cross(pose.z,spin(pose.x)),pose.z));
        }
        pose.p=centre-pose.Rotate(mass);
        double depth=-1.e6;
        Vec contact;
        for (Vec v:shape.supports)
        {
            const Vec p=pose.Point(v);
            const double error=land.Elevation(p)-p.z;
            if (error>depth) { depth=error; contact=p; }
        }
        if (depth>=0.)
        {
            const bool first=landing<0.;
            if (first)
            {
                landing=Release+k*StepTime;
                strike=land.Ground(contact);
            }
            // Off-centre contact redirects the tumble. A long barrel can
            // take the first knock before the heavy casting hits the dirt.
            const Vec n=GroundAxis(land,contact);
            const Vec r=contact-centre;
            const Vec lever=Cross(r,n);
            constexpr double inverseInertia=1.24;
            const Vec v=velocity+Cross(angular,r);
            const double normalSpeed=v.Dot(n);
            if (normalSpeed<0.)
            {
                const double j=-(first?1.19:1.07)*normalSpeed/(1.+inverseInertia*lever.Dot(lever));
                const Vec slip=v-n*normalSpeed;
                const Vec impulse=n*j-slip*std::min(.33,.51*j/std::max(slip.Length(),.01));
                velocity=velocity+impulse;
                angular=angular+Cross(r,impulse)*inverseInertia;
            }
            centre.z+=depth;
            pose.p.z+=depth;
            // After the first rebounds the casting digs into the soil.
            // Apply rolling resistance only in contact, never in flight.
            const double grip=1.-.75*Smooth(.58,1.31,Release+k*StepTime-landing);
            velocity=velocity*((first?.86:.944)*grip);
            angular=angular*((first?.78:.91)*grip);
        }
        path.push_back(pose);
        if (depth>=0. && landing>0. && Release+k*StepTime>landing+.36 &&
            velocity.Length()<.075 && angular.Length()<.072) break;
    }

    // An uneven bank can reach the middle of a plate between the outer
    // support points. Find that contact on the full mesh at rest. Enforce
    // it along the baked descent so there is no pop on the last frame.
    const auto seat=[&](const Frame& rest)
    {
        double deepest=.018;
        Vec pad;
        for (Vec v:shape.detail)
        {
            const Vec p=rest.Point(v);
            const double d=land.Elevation(p)-p.z;
            if (d>deepest) { deepest=d; pad=v; }
        }
        if (deepest<=.018) return;
        for (size_t i=1;i<path.size();++i)
        {
            const Vec p=path[i].Point(pad);
            path[i].p.z+=std::max(0.,land.Elevation(p)-p.z-.018);
        }
    };
    seat(path.back());
    if (path.size()*StepTime>ReplayTail-Release) seat(At(ReplayTail));
}

TurretPath::Frame TurretPath::At(double age) const
{
    if (path.empty()) return {};
    const double index=Clamp((age-Release)/StepTime,0.,double(path.size()-1));
    const size_t i=size_t(index);
    if (i+1>=path.size()) return path.back();
    const double t=index-double(i);
    const auto& a=path[i];
    const auto& b=path[i+1];
    const Vec z=Normal(a.z*(1.-t)+b.z*t);
    const Vec x=Normal(Cross(Cross(z,a.x*(1.-t)+b.x*t),z));
    return {a.p*(1.-t)+b.p*t,x,z};
}

namespace
{
Vec Extent(Vec a)
{
    return {std::abs(a.x),std::abs(a.y),std::abs(a.z)};
}

// Separating-axis test in the soldier's local frame. Axes need no
// normalization. A degenerate edge contributes no separation.
bool Touches(Vec a,Vec b,Vec c,Vec h)
{
    const auto gap=[&](Vec axis)
    {
        const double radius=Extent(axis).Dot(h);
        const double u=a.Dot(axis),v=b.Dot(axis),w=c.Dot(axis);
        return (u>radius && v>radius && w>radius) || (u< -radius && v< -radius && w< -radius);
    };
    if (gap({1,0,0}) || gap({0,1,0}) || gap({0,0,1}) || gap(Cross(b-a,c-a))) return false;
    for (Vec e:{b-a,c-b,a-c})
        if (gap({0,e.z,-e.y}) || gap({-e.z,0,e.x}) || gap({e.y,-e.x,0})) return false;
    return true;
}
}

bool TurretPath::Strikes(Unit type,double age,const Box& body,Vec& impulse) const
{
    if (path.empty() || age<Release || age>End()) return false;
    const Frame now=At(age);
    const Vec offset=body.center-now.p;
    if (offset.Dot(offset)>Square(6.5)) return false;
    const Frame before=At(age-Step);
    const auto local=[&](Vec v){return Vec{v.Dot(now.x),v.Dot(now.Right()),v.Dot(now.z)};};
    const Vec center=local(offset);
    // Evaluate the velocity near the contact. The muzzle can still swing
    // fast after the basket has struck the ground. Resting steel is safe.
    const Vec travel=body.center-before.Point(center);
    if (travel.Dot(travel)<Square(.65*Step)) return false;
    const Vec x=local(body.forward),y=local(body.forward.Right()),z=local({0,0,1});
    const Vec reach=Extent(x)*body.half.x+Extent(y)*body.half.y+Extent(z)*body.half.z;
    const auto point=[&](const TurretSteel::Facet::Point& p)
    {
        const Vec v=p.Get()-center;
        return Vec{v.Dot(x),v.Dot(y),v.Dot(z)};
    };
    const auto& steel=TurretSteel::For(type);
    for (const auto& batch:steel.batches)
    {
        const Vec delta=Extent(batch.center-center),limit=reach+batch.half;
        if (delta.x>limit.x || delta.y>limit.y || delta.z>limit.z) continue;
        for (size_t i=batch.begin;i<batch.end;++i)
        {
            const auto& face=steel.triangles[i];
            if (Touches(point(face.a),point(face.b),point(face.c),body.half))
            {
                impulse=travel;
                return true;
            }
        }
    }
    return false;
}
}
