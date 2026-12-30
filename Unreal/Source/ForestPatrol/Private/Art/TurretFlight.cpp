#include "Art/TurretFlight.h"
#include "Art/Opposition.h"

namespace Patrol::Art
{
namespace
{
using Shape=TurretSteel::Shape;
using Facet=TurretSteel::Facet;

// Keep the procedural order. Consecutive triangles usually form one
// fitting or plate. Cache their bounds in the moving turret's own frame.
void Include(Shape& out,const Mesh& mesh,TurretPath::Frame local={},bool aerial=false)
{
    for (size_t base=0;base<mesh.indices.size();base+=48)
    {
        Vec lo{100.,100.,100.},hi{-100.,-100.,-100.};
        const size_t first=out.triangles.size();
        const auto point=[&](size_t i){return local.Point(mesh.vertices[mesh.indices[i]].Point());};
        for (size_t i=base;i<std::min(base+48,mesh.indices.size());i+=3)
        {
            const Vec a=point(i),b=point(i+1),c=point(i+2);
            if (aerial && std::max({a.z,b.z,c.z})>1.4) continue;
            for (const auto p:{a,b,c})
            {
                lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
                hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
            }
            out.triangles.push_back({Facet::Point(a),Facet::Point(b),Facet::Point(c)});
        }
        if (first!=out.triangles.size())
            out.batches.push_back({(lo+hi)*.5,(hi-lo)*.5,first,out.triangles.size()});
    }
}

// Sample the rendered steel separately for terrain support. A long barrel
// must not hide the front of the casting in the support set.
Shape TurretSupports(Patrol::Unit type)
{
    const bool allied=type==Patrol::Unit::Sherman;
    const auto& spec=Stats(type);
    const auto shell=allied?TurretMesh():WreckSteel(type,false);
    const auto gun=allied?GunMesh():WreckSteel(type,true);
    const double pitch=allied?-10.*Deg:-.005;
    const TurretFlight::Frame breech{
        {allied?PivotX:1.03,0.,allied?BoreHeight-TurretBase:.42*(spec.height-spec.bodyHeight)},
        Direction(0.,pitch),Direction(0.,pitch+Pi/2.)};
    Shape shape;
    Include(shape,shell,{},allied);
    Include(shape,gun,breech);
    std::vector<Vec> metal,barrel,points;
    // Flexible aerials and hinged doors cannot support several tons.
    for (const auto& v:shell.vertices)
        if (!allied || v.z<1.4) metal.push_back(v.Point());
    if (allied)
    {
        const auto mantlet=MantletMesh();
        Include(shape,mantlet,breech);
        for (const auto& v:mantlet.vertices) metal.push_back(breech.Point(v.Point()));
    }
    Mesh seat,basket;
    TurretFlight::BuildRings(type,seat,basket);
    Include(shape,basket);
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
    shape.supports=std::move(points);
    shape.detail=std::move(metal);
    return shape;
}

template<Patrol::Unit Type> const Shape& Casting()
{
    static const Shape shape=TurretSupports(Type);
    return shape;
}

}

const Shape& SteelFor(Patrol::Unit type)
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

void TurretFlight::Follow(const Field& land,double age,Vec& eye,Vec& focus,double& fov,const Vec* casualty) const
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
    if (casualty)
    {
        // Keep the runner's feet in frame under the rising turret, then
        // push in gently on the point of contact as the turret comes down.
        const double lead=Smooth(Release,Release+.72,age);
        const double close=Smooth(landing-1.,landing+.26,age);
        const Vec target=*casualty+Vec{0.,0.,.88+.66*(1.-close)};
        focus=focus+(target-focus)*(.175*lead+.435*close);
        fov-=10.8*close;
    }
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

const Patrol::TurretSteel::Shape& Patrol::TurretSteel::For(Patrol::Unit type)
{
    return Patrol::Art::SteelFor(type);
}
