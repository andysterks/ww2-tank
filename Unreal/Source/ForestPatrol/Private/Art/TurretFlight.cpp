#include "Art/TurretFlight.h"
#include "Simulation/Ambush.h"
#include "Art/Opposition.h"

namespace Patrol::Art
{
uint32_t TurretFlight::Select(Patrol::Unit type,const Wear& wear)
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
    // One in ten eligible knockout histories. This is a visual tuning
    // parameter, not an estimate of wartime loss rates.
    return key%10u==0u ? key|1u : 0u;
}

namespace
{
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
    return Unit({land.Elevation(p-dx)-land.Elevation(p+dx),
                 land.Elevation(p-dy)-land.Elevation(p+dy),2.*r});
}

// Sample the rendered steel in local space. Keep the muzzle separate so
// a long barrel cannot hide the front of the casting in the support set.
struct TurretGeometry
{
    std::vector<Vec> supports,detail;
};

TurretGeometry TurretSupports(Patrol::Unit type)
{
    const bool allied=type==Patrol::Unit::Sherman;
    const auto& spec=Stats(type);
    const auto shell=allied?MakePart(Part::Turret):EnemyShape(type,Layer::BurntTurret);
    const auto gun=allied?MakePart(Part::Gun):EnemyShape(type,Layer::BurntBarrel);
    const double pitch=allied?-10.*Deg:-.005;
    const TurretFlight::Frame breech{
        {allied?PivotX:1.03,0.,allied?BoreHeight-TurretBase:.42*(spec.height-spec.bodyHeight)},
        Direction(0.,pitch),Direction(0.,pitch+Pi/2.)};
    std::vector<Vec> metal,barrel,points;
    // Flexible aerials and hinged doors cannot support several tons.
    for (const auto& v:shell.vertices)
        if (!allied || v.z<1.4) metal.push_back(v.Point());
    if (allied)
    {
        const auto mantlet=MakePart(Part::Mantlet);
        for (const auto& v:mantlet.vertices) metal.push_back(breech.Point(v.Point()));
    }
    Mesh seat,basket;
    TurretFlight::BuildRings(type,seat,basket);
    for (const auto& v:basket.vertices) metal.push_back(v.Point());
    for (const auto& v:gun.vertices) barrel.push_back(breech.Point(v.Point()));
    const auto support=[&](const std::vector<Vec>& part,Vec axis)
    {
        Vec point;
        double best=-1.e6;
        for (const auto& v:part)
        {
            const double projection=axis.Dot(v);
            if (projection>best) { best=projection; point=v; }
        }
        for (Vec p:points) if ((point-p).Length()<.045) return;
        points.push_back(point);
    };
    for (int i=0;i<16;++i)
    {
        const double a=2.*Pi*i/16.;
        for (double pitchAngle:{-1.36,-.85,-.35,0.,.35,.85,1.36})
            support(metal,Direction(a,pitchAngle));
        if (i%2==0) support(barrel,{1.,std::cos(a),std::sin(a)});
    }
    metal.insert(metal.end(),barrel.begin(),barrel.end());
    std::sort(metal.begin(),metal.end(),[](Vec a,Vec b)
    {
        if (a.x!=b.x) return a.x<b.x;
        if (a.y!=b.y) return a.y<b.y;
        return a.z<b.z;
    });
    metal.erase(std::unique(metal.begin(),metal.end(),[](Vec a,Vec b)
    {
        return a.x==b.x && a.y==b.y && a.z==b.z;
    }),metal.end());
    return {std::move(points),std::move(metal)};
}

template<Patrol::Unit Type> const TurretGeometry& Casting()
{
    static const TurretGeometry shape=TurretSupports(Type);
    return shape;
}

const TurretGeometry& SteelFor(Patrol::Unit type)
{
    using Model=Patrol::Unit;
    switch (type)
    {
        case Model::Sherman: return Casting<Model::Sherman>();
        case Model::Tiger: return Casting<Model::Tiger>();
        case Model::Panther: return Casting<Model::Panther>();
        case Model::Luchs: return Casting<Model::Luchs>();
        default: return Casting<Model::Panzer>();
    }
}
}

void TurretFlight::Prepare(Patrol::Unit type,const Wear& wear,const Field& land,Frame mounted,double age)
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
    const auto& shape=SteelFor(type);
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
            const Vec axis=Unit(angular);
            const auto spin=[&](Vec v)
            {
                return v*std::cos(angle)+Cross(axis,v)*std::sin(angle)+axis*(axis.Dot(v)*(1.-std::cos(angle)));
            };
            pose.z=Unit(spin(pose.z));
            pose.x=Unit(Cross(Cross(pose.z,spin(pose.x)),pose.z));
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

TurretFlight::Frame TurretFlight::At(double age) const
{
    if (path.empty()) return {};
    const double index=Clamp((age-Release)/StepTime,0.,double(path.size()-1));
    const size_t i=size_t(index);
    if (i+1>=path.size()) return path.back();
    const double t=index-double(i);
    const auto& a=path[i];
    const auto& b=path[i+1];
    const Vec z=Unit(a.z*(1.-t)+b.z*t);
    const Vec x=Unit(Cross(Cross(z,a.x*(1.-t)+b.x*t),z));
    return {a.p*(1.-t)+b.p*t,x,z};
}

void TurretFlight::Follow(const Field& land,double age,Vec& eye,Vec& focus,double& fov) const
{
    if (path.empty() || age<=Release) return;
    const Vec start=path.front().p;
    const Vec end=path.back().Point({0,0,.42});
    const Vec along=Unit({end.x-start.x,end.y-start.y,0});
    const Vec travel=end-start;
    const double pan=Smooth(Release,Release+.83,age);
    const double descend=Smooth(Release+.76,landing+.42,age);
    const double finish=Smooth(landing,ReplayTail,age);

    // Keep both halves in shot. Ease the camera a little to the side
    // for a throw straight down the lens, then settle on the torn ring
    // and the resting turret together, without following the roll.
    const Vec towards=Unit({eye.x-start.x,eye.y-start.y,0});
    const Vec across=along.Right()*(towards.Dot(along.Right())<0.?-1.:1.);
    const Vec side=Unit(towards+across*(.18+.68*Square(towards.Dot(along))));
    const Vec middle=start+travel*.45;
    const Vec ahead=At(age+.15).Point({.12,0,.43});
    const Vec aim=start+(ahead-start)*.57+Vec{0,0,.25+1.15*(1.-descend)};
    const Vec view=middle+side*(15.35-1.94*finish)+Vec{0,0,2.06+2.91*descend};
    focus=focus+(aim-focus)*pan;
    eye=eye+(view-eye)*Smooth(Release,landing+.23,age);
    fov+=(69.-12.7*descend-fov)*pan;
    eye.z=std::max(eye.z,land.Elevation(eye)+.71);
    for (double t:{.24,.50,.74})
    {
        const auto p=eye+(focus-eye)*t;
        eye.z+=std::max(0.,(land.Elevation(p)+.26-p.z)/(1.-t));
    }
}

void TurretFlight::BuildRings(Patrol::Unit type,Mesh& seat,Mesh& basket)
{
    const bool allied=type==Patrol::Unit::Sherman;
    const double r=allied?1.035:.297*Stats(type).width;
    const double z=allied?.101:.021;
    // Soot-black aperture, scorched race and a few raised sections of
    // sheared metal. The mating race travels on the underside of the casting.
    const Vec lip{0,0,z};
    for (int j=0;j<40;++j)
    {
        const Vec a=Direction(2.*Pi*j/40.),b=Direction(2.*Pi*(j+1)/40.);
        const Vec u=lip+a*r*.767,v=lip+b*r*.767;
        seat.Quad(u,lip+a*r,lip+b*r,v,0x231d18);
        seat.Quad(u,v,v-Vec{0,0,.139},u-Vec{0,0,.139},0x140f0d);
        if (j%4==1)
            seat.Beam(u-Vec{0,0,.078},u*.79-Vec{0,0,.336},.079,.044,0x332a20);
    }
    seat.Beam({-.58,-.46,-.32},{.6,.39,-.29},.069,.076,0x241b16);
    seat.Beam({-.64,-.06,-.36},{-.39,.54,-.23},.038,.07,0x43362a);
    basket.Tube({0,0,-.132},{0,0,.126},r*.875,0x302a24,40,r*.95);
    basket.Tube({0,0,-.142},{0,0,-.128},r*.675,0x0e0d0b,32);
    Random rng{9134};
    for (int i=0;i<40;++i)
    {
        const double a=2.*Pi*i/40;
        const Vec u=Direction(a),v=u.Right(),p=u*(r*.91)+Vec{0,0,z};
        const double bend=i%13<3?rng.Range(.045,.167):rng.Range(.0,.022);
        seat.Box(p+Vec{0,0,.022+bend*.5},{.156,r*.145,.043+bend},i%4?0x504339:0x392b24,a);
        if (i%2==0)
            seat.Tube(p+Vec{0,0,bend+.039},p+Vec{0,0,bend+.063},.027,0x74624c,6);
        if (i%7==0)
            seat.Beam(p,p+u*.07+v*.14+Vec{0,0,bend+.16},.043,.084,0x514237);
        if (i%11!=0)
            basket.Box(u*(.81*r)+Vec{0,0,-.15},{.086,.067,.074},i%3?0x433930:0x605248,a);
    }
    for (double s:{-1.,1.})
        basket.Beam({-.61*r,.27*r*s,-.167},{.61*r,.27*r*s,-.167},.075,.055,0x483d34);
    basket.Tube({0,0,-.23},{0,0,-.135},.215,0x29251e,16);
}
}
