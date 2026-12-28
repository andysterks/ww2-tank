#include "Art/Forest.h"

namespace Patrol::Art
{
static double Hash(int x, int y)
{
    uint32_t h = uint32_t(x)*34723931u ^ uint32_t(y)*3759742891u;
    h = (h ^ (h >> 16))*0x7feb352du;
    h = (h ^ (h >> 15))*0x846ca68bu;
    return double(h ^ (h >> 16)) / 4294967296. - .5;
}

static double Noise(double x, double y, double period)
{
    x /= period;
    y /= period;
    const int i = int(std::floor(x)), j = int(std::floor(y));
    const double u = Smooth(0.,1.,x-i), v = Smooth(0.,1.,y-j);
    return (Hash(i,j)*(1.-u)+Hash(i+1,j)*u)*(1.-v) + (Hash(i,j+1)*(1.-u)+Hash(i+1,j+1)*u)*v;
}

static Color Soil(double x, double y)
{
    const double d = RoadDistance(x,y);
    const double grit = Noise(x,y,.45), clods = Noise(x,y,1.55), region = Noise(x,y,5.);
    const double edge = d - GroundTravel.shoulder + .71*grit + 1.31*clods + .65*region;
    const double grass = Smooth(2.,3.7,edge);
    const double tracks = 1.-Smooth(.073,.57,std::abs(d-1.185+clods*.32));
    const double mud = Clamp(.48+region+clods*.81+grit*.51);
    const Color base = Mix(0xb38a5d,0x674931,mud);
    const Color road = Mix(base, Mix(0x825a36,0x402f22,mud), tracks*Clamp(.78+clods));
    const Color dry = Mix(0x888045,0x615031, Smooth(-.3,.44,region+.33*clods));
    const Color moss = Mix(0x758038,0x344927,Smooth(3.,13.,d)+Noise(y,x,8.)*.42);
    const Color wild = Mix(moss,dry,Clamp(.26+Noise(y,x,3.4)+.43*grit));
    return Tint(Mix(road,wild,grass),1.+.33*grit+.21*clods+.15*region);
}

Mesh Terrain(int col, int row,const Crater& crater)
{
    // Include a one-vertex apron when sampling normals, so neighbouring
    // blocks agree exactly at the edges even on banked corners.
    constexpr int N = TileWidth*TerrainSteps;
    constexpr int S = N+3;
    const int x0 = int(MinX) + col*TileWidth;
    const int y0 = int(MinY) + row*TileWidth;
    std::array<double,S*S> heights;
    for (int j=-1; j<=N+1; ++j)
        for (int i=-1; i<=N+1; ++i)
            heights[(j+1)*S+i+1] = TerrainVertex(x0*TerrainSteps+i,y0*TerrainSteps+j,crater).z;
    Mesh mesh;
    mesh.vertices.reserve((N+1)*(N+1));
    mesh.indices.reserve(N*N*6);
    for (int j=0; j<=N; ++j)
    {
        for (int i=0; i<=N; ++i)
        {
            const int k = (j+1)*S+i+1;
            const Vec n = Unit({heights[k-1]-heights[k+1],heights[k-S]-heights[k+S],2./TerrainSteps});
            const double x = x0+i/double(TerrainSteps), y = y0+j/double(TerrainSteps);
            Color soil=Soil(x,y);
            if (crater.active)
            {
                const double d=std::sqrt((Vec{x,y}-crater.center).FlatSq());
                const double flecks=Noise(x,y,.51)+Noise(y,x,1.29)*.33;
                const double r=d+.44*flecks;
                const Color debris=Mix(0x31211b,0x80543c,Smooth(.7,4.48,r));
                soil=Mix(soil,Tint(debris,1.+.68*flecks),1.-Smooth(4.65,6.68,r));
            }
            const int id = mesh.Add({x,y,heights[k]},n,soil,x*.27+y*.045,y*.27-x*.045);
            if (i && j)
            {
                mesh.Face(id-N-2,id-N-1,id);
                mesh.Face(id-N-2,id,id-1);
            }
        }
    }
    return mesh;
}

static void Pine(Feature& model, Random& rng, int variant, bool young)
{
    model.leafType = SurfaceType::Needles;
    Mesh& wood = model.hard;
    Mesh& leaf = model.foliage;
    const double h = young ? 5.5 : 15., r = young ? .115 : .31;
    const double radius = (young ? 1.26 : 2.76)*rng.Range(.96,1.06);
    const Color bark = young ? 0x665037 : 0x503729;
    const Color palette[] = {0x38603b,0x365a3e,0x294f39,0x476335};
    const Color green = palette[variant%4];
    wood.Tube({0,0,-.5},{0,0,h*.985},r*1.11,bark,9,.032);
    if (!young)
    {
        for (int i=0; i<5; ++i)
        {
            const Vec f = Direction(i*2.*Pi/5.);
            wood.Tube({0,0,.93},f*.735+Vec{0,0,-.093},.17,0x473324,5,.088);
        }
        for (int i=0; i<11; ++i)
        {
            const double z = .9+i*.36;
            const Vec end = Direction(rng.Range(0,6.28))*rng.Range(.39,.91);
            wood.Tube({0,0,z},end+Vec{0,0,z+rng.Range(-.37,.25)},.049,bark,5,.008);
        }
    }
    const int tiers = young ? 7 : 12;
    for (int j=0; j<tiers; ++j)
    {
        const double t = double(j)/tiers;
        const double z = h*((young?.24:.295)+t*(young?.73:.69));
        const double span = radius*(1.-.79*t);
        const int count = (young ? 6 : 9) - int(3*t);
        for (int i=0; i<count; ++i)
        {
            const double a = (i+rng.Range(-.18,.18))*2.*Pi/count+j*2.35;
            const Vec f = Direction(a), side = f.Right();
            const Vec anchor = {0.,0.,z+rng.Range(-.19,.16)};
            const double length = span*rng.Range(.86,1.18);
            const double drop = length*(.33-.56*t+rng.Range(-.125,.2));
            const Vec tip = anchor+f*(1.18*length)-Vec{0,0,drop};
            const Vec wide = side*length*.64;
            const Vec mid = anchor+f*(length*.28)+Vec{0,0,.355*length};
            const Color tint = Tint(green,rng.Range(.85,1.21)*(.96+t*.3));
            const Vec normal = f*.57+Vec{0,0,.78};
            // A hanging spray and a second angled spray give each bough
            // depth from the roof camera as well as from the driver's port.
            leaf.Card(anchor-wide,anchor+wide,tip+wide,tip-wide,Tint(tint,.56),Tint(tint,1.21),normal);
            const Vec fan = side*(.52*length)+Vec{0,0,length*(i%2?.34:-.34)};
            const Vec low = tip-Vec{0,0,.34*length};
            leaf.Card(mid-fan,mid+fan,low+fan,low-fan,Tint(tint,.79),tint,normal);
        }
    }
    for (int i=0; i<4; ++i)
    {
        const Vec w = Direction(i*Pi*.25)*(h*.052);
        leaf.Card(Vec{0,0,h*.817}-w,Vec{0,0,h*.817}+w,Vec{0,0,h*1.04}+w,Vec{0,0,h*1.04}-w,
            green,Tint(green,1.36),{0,0,1});
    }
}

static void Cluster(Mesh& leaf, Vec p, double r, Color color, Random& rng, int count)
{
    for (int j=0; j<count; ++j)
    {
        const double a = 2.*Pi*j/count + rng.Range(-.22,.22);
        const Vec out = Direction(a,rng.Range(-.82,.93));
        const Vec center = p+out*(r*.55);
        const Vec w = Direction(a).Right()*(r*rng.Range(.71,1.02));
        const Vec z = Direction(a, rng.Range(.68,2.16))*r;
        const Color tint = Tint(color,rng.Range(.82,1.23));
        leaf.Card(center-w-z,center+w-z,center+w+z,center-w+z,Tint(tint,.72),tint,out+Vec{0,0,.7});
    }
    const Vec w{r*1.1,0,0}, d{0,r*1.1,0};
    leaf.Card(p-w-d,p+w-d,p+w+d,p-w+d,color,Tint(color,1.1),{0,0,1});
}

static void Broadleaf(Feature& model, Random& rng, int variant, bool bush)
{
    Mesh& wood = model.hard;
    const Color colors[] = {0xb47029,0x698343,0xa99b3b,0xd8892c};
    const Color olives[] = {0x4a792c,0x627c29,0x818435,0x485d28};
    const Color c = bush ? olives[variant%4] : colors[variant%4];
    if (bush)
    {
        for (int j=0; j<3; ++j)
            Cluster(model.foliage,Direction(j*2.*Pi/3.)*.45+Vec{0,0,rng.Range(.48,.81)},.725,c,rng,6);
        return;
    }
    const Vec start{0,0,-.55},fork{.24,.12,4.41};
    wood.Tube(start,fork,.42,0x5d4935,9,.25);
    for (int i=0; i<7; ++i)
    {
        const double t = i*2.41;
        const Vec elbow = Direction(t)*rng.Range(.59,1.42)+Vec{0,0,rng.Range(5.1,6.97)};
        const Vec end = Direction(t)*(2.51-.19*i)+Vec{0,0,7.63+i*.57};
        wood.Tube(fork-Vec{0,0,.5},elbow,.187,0x493727,7,.119);
        wood.Tube(elbow,end,.131,0x523825,6,.061);
        const Color tint = Tint(c,.8+i*.053);
        Cluster(model.foliage,end,1.95,tint,rng,10);
        Cluster(model.foliage,(end+elbow)*.5+Direction(t+.75),1.44,Tint(tint,.87),rng,7);
    }
}

Mesh GrassTuft(int variant)
{
    Mesh m;
    Random rng{uint32_t(35678+variant)};
    const Color palette[] = {0x79853c,0x839247,0x857038,0x486632};
    for (int j=0; j<5; ++j)
    {
        const Vec d = Direction(j*2.4+rng.Range(-.23,.23));
        const Vec c = d*rng.Range(0.,.36)-Vec{0,0,.062};
        const Vec w = d.Right()*rng.Range(.32,.598), tip = c+d*.166+Vec{0,0,rng.Range(.32,.663)};
        const Color top = Tint(palette[variant%4],rng.Range(1.01,1.35));
        m.Card(c-w,c+w,tip+w,tip-w,Tint(top,.48),top,d*.32+Vec{0,0,.9});
    }
    return m;
}

Mesh FlowerPatch(int variant)
{
    Random rng{uint32_t(32738+variant)};
    Mesh m;
    for (int i=0; i<11; ++i)
    {
        const Vec b = Direction(i*2.4)*rng.Range(.05,.52);
        const Vec t = b+Vec{rng.Range(-.119,.119),rng.Range(-.11,.11),rng.Range(.19,.37)};
        const Vec w{.021,0,0}, d{0,.019,0};
        m.Tri(b-w-Vec{0,0,.1},b+w-Vec{0,0,.1},t,0x647326);
        m.Quad(t-w-d,t+w-d,t+w+d,t-w+d,variant%2 ? 0xffc736 : 0xefeaca);
    }
    return m;
}
Mesh Pebbles(int variant)
{
    Mesh m;
    Random rng{uint32_t(742862+variant)};
    for (int j=0; j<7; ++j)
    {
        const double r = rng.Range(.033,.137);
        m.Ellipsoid(Direction(j*2.412)*rng.Range(.03,.41),{r,r*.75,r*.42},
            Tint(0x8a7b62,rng.Range(.78,1.1)),5,3,rng.Range(0.,Pi));
    }
    return m;
}

void CoverPositions(std::vector<Vec>& grass, std::vector<Vec>& flowers, std::vector<Vec>& stones)
{
    Random rng{19446988};
    for (int n=0; n<74200; ++n)
    {
        const double x = rng.Range(MinX,MaxX), y = rng.Range(MinY,MaxY);
        const double d = ShoulderDistance(x,y);
        if (d > 2.64+rng.Range(-.25,.72))
        {
            if (d > 9. && rng.Unit() < .56) continue;
            if (rng.Unit() < .054 && d < 8.) flowers.push_back(Surface(x,y));
            else grass.push_back(Surface(x,y));
        }
        else if (rng.Unit() < (d > 2.2 ? .29 : .041)) stones.push_back(Surface(x,y));
    }
}

Mesh Built(Kind kind, int variant);
Feature Scenery(Kind kind, int variant)
{
    Feature out;
    Random rng{uint32_t(1726741+variant*733)};
    switch (kind)
    {
        case Kind::Spruce:
        case Kind::Sapling: Pine(out,rng,variant,kind == Kind::Sapling); break;
        case Kind::Bush:
        case Kind::Beech: Broadleaf(out,rng,variant,kind == Kind::Bush); break;
        case Kind::Rock:
            out.hard.Ellipsoid({0,0,.32},{1.02,.868,1.04},0x635f52,7,5);
            out.hard.Ellipsoid({.327,.46,.21},{.784,.769,.721},0x6d675a,6,5);
            break;
        default: out.hard = Built(kind, variant); break;
    }
    return out;
}
}
