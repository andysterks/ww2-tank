#include "Forest.h"

namespace Patrol::Art
{
namespace
{
// This is optical concealment only. Trace still owns projectile collision.
// Evaluate the actual two-sided cards of the four rendered plant variants.
// Faded edges transmit more light than a central hit. Several overlapping
// layers close the gaps that a single ray through the collision box misses.
Vec Cross3(Vec a,Vec b)
{
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}

struct Leaf
{
    Vec a,b,c,d;
    static double Triangle(Vec start,Vec end,Vec u,Vec v)
    {
        const Vec n=Cross3(u,v);
        const double s=start.Dot(n), t=end.Dot(n);
        if (s*t>0. || std::abs(s-t)<1.e-10) return 0.;
        const Vec p=start+(end-start)*(s/(s-t));
        const double uu=Cross3(p,v).Dot(n), vv=Cross3(u,p).Dot(n), area=n.Dot(n);
        if (uu<0. || vv<0. || uu+vv>area) return 0.;
        // u is the card edge, v the diagonal, shared with the other triangle.
        return .48+.52*Smooth(0.,.19,std::min(vv,area-uu-vv)/area);
    }
    double Weight(Vec start,Vec end) const
    {
        const double left=Triangle(start-a,end-a,b-a,c-a);
        if (left>0.) return left;
        return Triangle(start-a,end-a,d-a,c-a);
    }
};

struct Plant
{
    double radius=0., low=1000., high=-1000.;
    std::vector<Leaf> leaves;
    void Build(const Mesh& m)
    {
        for (const auto& v:m.vertices)
        {
            const Vec p=v.Point();
            radius=std::max(radius,std::sqrt(p.FlatSq()));
            low=std::min(low,p.z);
            high=std::max(high,p.z);
        }
        const auto& v=m.vertices;
        for (size_t i=0;i+3<v.size();i+=4)
            leaves.push_back({v[i].Point(),v[i+1].Point(),v[i+2].Point(),v[i+3].Point()});
    }
    double Pass(Vec a,Vec b,Vec base,double yaw,double scale,double opacity) const
    {
        const Vec ray=b-a;
        const Vec relative=base-a;
        const double u=Clamp((relative.x*ray.x+relative.y*ray.y)/std::max(.00001,ray.FlatSq()));
        if ((ray*u-relative).FlatSq()>Square(radius*scale) ||
            std::min(a.z,b.z)>base.z+high*scale || std::max(a.z,b.z)<base.z+low*scale) return 1.;
        const Vec forward=Direction(yaw);
        const auto local=[&](Vec p) {
            const Vec w=p-base;
            return Vec{w.Dot(forward),w.Dot(forward.Right()),w.z}*(1./scale);
        };
        const Vec start=local(a),end=local(b);
        double pass=1.;
        for (const auto& leaf:leaves)
        {
            pass*=1.-opacity*leaf.Weight(start,end);
            if (pass<.06) return 0.;
        }
        return pass;
    }
};

struct ForestLayers
{
    Plant plants[4][4], tufts[4];
    struct Tuft { Vec p; double yaw, scale; int variant; };
    static constexpr int Cols=78, Rows=48;
    std::vector<std::vector<Tuft>> cells;
    static int Col(double x) { return std::clamp(int((x-MinX)/4.),0,Cols-1); }
    static int Row(double y) { return std::clamp(int((y-MinY)/4.),0,Rows-1); }

    ForestLayers() : cells(Cols*Rows)
    {
        for (int i=0;i<4;++i)
        {
            for (Kind kind:{Kind::Spruce,Kind::Beech,Kind::Sapling,Kind::Bush})
                plants[int(kind)][i].Build(Scenery(kind,i).foliage);
            tufts[i].Build(GrassTuft(i));
        }
        // Same placements, orientation and scale as Scene::Populate.
        std::vector<Vec> grass,flowers,stones;
        CoverPositions(grass,flowers,stones);
        Random random{CoverSeed};
        for (int variant=0;variant<4;++variant)
            for (size_t n=variant;n<grass.size();n+=4)
            {
                const Vec p=grass[n];
                cells[Row(p.y)*Cols+Col(p.x)].push_back({p,random.Range(0.,2.*Pi),random.Range(.48,1.18),variant});
            }
    }
};

const ForestLayers& Layers()
{
    static const ForestLayers forest;
    return forest;
}
}

double FoliageView(const Field& land,Vec eye,Vec sample)
{
    const auto& layers=Layers();
    const Vec line=sample-eye;
    const double span=std::sqrt(line.FlatSq());
    double pass=1.;
    land.Nearby((eye+sample)*.5,span*.5+7.,[&](int i,const Prop& prop) {
        if (pass<.06 || (!prop.Tree() && prop.kind!=Kind::Bush)) return;
        const bool bush=prop.kind==Kind::Bush;
        const bool shortPlant=bush || prop.kind==Kind::Sapling;
        if ((prop.base-eye).FlatSq()>Square(shortPlant?84.:170.)) return;
        pass*=layers.plants[int(prop.kind)][i%4].Pass(eye,sample,prop.base,prop.yaw,prop.scale,bush?.71:.56);
    });
    // The grass closest to a prone target hides the outline. It never
    // shields a standing torso or acts as bulletproof cover.
    if (pass<.06 || span>61. || sample.z-land.Elevation(sample)>.83) return pass;
    const Vec nearPoint=sample-line*std::min(1.,4./std::max(.01,span));
    const int left=layers.Col(std::min(sample.x,nearPoint.x)-1.);
    const int right=layers.Col(std::max(sample.x,nearPoint.x)+1.);
    const int first=layers.Row(std::min(sample.y,nearPoint.y)-1.);
    const int last=layers.Row(std::max(sample.y,nearPoint.y)+1.);
    for (int y=first;y<=last;++y)
        for (int x=left;x<=right;++x)
            for (const auto& tuft:layers.cells[y*layers.Cols+x])
            {
                if (land.crater.active && (tuft.p-land.crater.center).FlatSq()<=Square(5.63)) continue;
                pass*=layers.tufts[tuft.variant].Pass(nearPoint,sample,tuft.p,tuft.yaw,tuft.scale,.39);
                if (pass<.06) return 0.;
            }
    return pass;
}
}
