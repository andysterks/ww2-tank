#include "Art/BlastArmor.h"
#include "Simulation/Ambush.h"

namespace Patrol::Art
{
BlastArmor BlastArmor::From(const Wear& wear,bool wreck,double turretYaw)
{
    // The Sherman's non-turret scorch is recorded once by StepDive. Its
    // plate and height are preserved in snapshots, including on reconnect
    // and in the replay buffer. Do not infer a hit from crater proximity.
    for (int i=wear.count-1;i>=0;--i)
    {
        const auto& mark=wear.spots[i];
        if (!mark.BucklesGuard()) continue;
        BlastArmor hit;
        hit.panel=(mark.p.x<0.?2:0)+(mark.p.y>0.?1:0);
        if (wreck && mark.p.z>=Ambush::DeckHeight-.005)
        {
            const Vec gap=hit.InQuarter({1.427,-.858,0.})-Vec{RingX,0.,0.};
            const double local=Wrap(std::atan2(gap.y,gap.x)-turretYaw);
            hit.crown=(int(std::round(local*Sectors/(2.*Pi)))+Sectors)%Sectors;
        }
        return hit;
    }
    return {};
}

void BuckleGuard(Mesh& model,int quarter)
{
    const BlastArmor hit{quarter};
    for (auto& v:model.vertices)
    {
        const Vec p=hit.InQuarter(v.Point());
        if (p.x<.38 || p.y> -1.19 || p.z>1.3) continue;
        // A shorter blast can shear the mudguard loose. The outer lip
        // lifts clear of the running track, the inner bolts stay attached.
        const double fold=Smooth(1.22,1.46,-p.y)*Smooth(.41,1.68,p.x);
        const double wave=std::sin(4.56*p.x+.43*p.y);
        v.z+=float(fold*(.193+.12*wave));
        v.y+=float(hit.Side()*fold*(.092-.08*wave));
        v.x-=float((hit.Front()?1.:-1.)*.084*fold);
        v.color=Mix(v.color, wave<-.68?0x725344:0x302a23,fold*.89);
    }
    // The long sheet has only four corners. Crease a shorter torn flap
    // between the ribs and expose the pale broken edge above the shoes.
    const Vec a=hit.InQuarter({.92,-1.25,1.16}), b=hit.InQuarter({1.864,-1.26,1.175});
    const Vec c=hit.InQuarter({1.76,-1.54,1.41}), d=hit.InQuarter({1.21,-1.59,1.26});
    const Vec e=hit.InQuarter({1.435,-1.64,1.46});
    const auto sheet=[&](Vec x,Vec y,Vec z,Color tint)
    {
        model.Tri(x,y,z,tint);
        model.Tri(z,y,x,Tint(tint,.73));
    };
    sheet(a,b,c,0x42372d);
    sheet(a,c,d,0x625446);
    sheet(c,e,d,0x594637);
    model.Beam(c,e,.018,.015,0xb6a185);
    model.Beam(e,d,.022,.01,0x8f7b68);
}

namespace
{
// Work in a single front-left cutting space. Transform the original parts
// into it, preserving their handed details, then restore the local frames.
struct CutVertex
{
    Vec p, n;
    Color tint;
};
inline CutVertex LerpV(CutVertex a,CutVertex b,double t)
{
    return {a.p+(b.p-a.p)*t, Unit(a.n+(b.n-a.n)*t),Mix(a.tint,b.tint,t)};
}
inline Vec Proj(Vec p,Vec radii)
{
    return {p.x/radii.x,p.y/radii.y,p.z/radii.z};
}
inline double Oscillate(Vec p)
{
    return std::sin(p.x*27.+p.z*24.-p.y*7.3)*std::sin(p.y*29.-p.x*11.+p.z*13.)+
        .43*std::sin(p.x*43.+p.z*27.+p.y*44.);
}
struct Breach
{
    Mesh result;
    bool crown;
    Vec shift, center, axes;
    explicit Breach(bool turret):crown(turret)
    {
        shift=crown?Vec{RingX,0.,TurretBase}:Vec{};
        center=crown?Vec{1.36,-.909,1.864}:Vec{1.427,-.858,1.814};
        axes=crown?Vec{.785,.604,.606}:Vec{.932,.758,.684};
    }
    double Distance(Vec p) const
    {
        const Vec v=Proj(p-center,axes);
        return v.Length()-1.+.078*std::sin(7.3*v.x+4.1*v.z-2.*v.y)
            +.047*std::sin(15.*v.y+6.*v.x-11.*v.z)+.051*Oscillate(p);
    }
    CutVertex Buckle(CutVertex a,double d) const
    {
        Vec& p=a.p;
        const Vec before=p;
        const double wave=Oscillate(p);
        const double crush=1.-Smooth(-.14,.72,d);
        const double roll=1.-Smooth(-.06,.15,d);
        const double warp=std::sin(6.*p.x-3.*p.y+4.*p.z)+.25*wave;
        const double tear=.54+.46*std::sin(21.*p.x-11.*p.y-10.*p.z);
        const Vec dir=Unit(Vec{.06,.72,-1.08});
        if(crown)
        {
            p=p+Vec{-.10,.06,-.064}*crush+Unit(center-p)*(-.024*roll*wave);
            p=p+Vec{.025,-.012,.054}*(warp*crush);
        }
        else
        {
            p=p+dir*(crush*(.23-.067*warp));
            p=p+Vec{.045,-.063,.071}*(roll*warp)+Vec{.013,-.025,.025}*(roll*wave);
            p.z-=.095*Smooth(.17,.91,std::abs(before.y))*crush;
        }
        // Black primer, a heat stain and the freshly exposed torn edge.
        const double charred=1.-Smooth(.035,.69,d+.082*wave);
        const double bare=1.-Smooth(.01,.089+.034*tear,d);
        const double flake=Clamp(wave*.35+.54);
        const Color oxide=Mix(0x201a19,0x594237,flake);
        a.tint=Mix(a.tint, Mix(oxide,0x121517,1.-Smooth(.09,.44,d)),charred);
        a.tint=Mix(a.tint,Mix(0x5b5143,0xbdb6a4,flake),bare*(.61+.31*tear));
        return a;
    }
    void SurfaceTriangle(CutVertex a,CutVertex b,CutVertex c)
    {
        const Vec normal=Cross(b.p-a.p,c.p-a.p);
        if(normal.Dot(normal)<1.e-16)return;
        const auto V=[&](CutVertex q)
        {
            const double w=1.-Smooth(.01,.77,Distance(q.p));
            const Vec n=Unit(q.n*(1.-w)+Unit(normal)*w);
            result.Add(q.p-shift,n,q.tint,q.p.x*2.5+q.p.y*2.25,q.p.z*2.2+q.p.y*1.45);
        };
        const int base=static_cast<int>(result.vertices.size());
        V(a); V(b); V(c);
        result.Face(base,base+1,base+2);
    }
    void Jamb(Vec a,Vec b)
    {
        const auto Inside=[&](Vec p)
        {
            const double vari=Oscillate(p);
            const auto across=Unit(center-p);
            const Vec depth=crown?Vec{-.076,.073,.044}:
                Vec{-.011,.037+.026*Smooth(-1.,-1.29,p.y),-.076};
            return p+depth*(1.+.092*vari)+across*.024;
        };
        const Vec ai=Inside(a)-shift,bi=Inside(b)-shift;
        const Color steel=Mix(0x75624b,0xe2d7be,Clamp(.5+.43*Oscillate((a+b)*.5)));
        a=a-shift; b=b-shift;
        result.Quad(a,b,bi,ai,steel);
        result.Quad(ai,bi,b,a,steel);
        const Vec deep=crown?Vec{-.195,.19,.076}:Vec{-.035,.137,-.204};
        result.Quad(ai,bi,bi+deep,ai+deep,0x292220);
        result.Quad(ai+deep,bi+deep,bi,ai,0x322925);
    }
    void Trim(CutVertex a,CutVertex b,CutVertex c)
    {
        CutVertex v[3]={a,b,c};
        double dist[3]={Distance(a.p),Distance(b.p),Distance(c.p)};
        CutVertex keep[5]{};
        Vec rim[2]{};
        int count=0, cuts=0;
        for(int i=0;i<3;++i)
        {
            const int j=(i+1)%3;
            if(dist[i]>=0.) keep[count++]=Buckle(v[i],dist[i]);
            if((dist[i]<0.)==(dist[j]<0.))continue;
            const auto point=Buckle(LerpV(v[i],v[j],dist[i]/(dist[i]-dist[j])),0.);
            rim[cuts++]=point.p;
            keep[count++]=point;
        }
        for(int i=2;i<count;++i) SurfaceTriangle(keep[0],keep[i-1],keep[i]);
        if(cuts==2 && (rim[0]-rim[1]).Length()>.0001) Jamb(rim[0],rim[1]);
    }
    void Divide(CutVertex a,CutVertex b,CutVertex c,int depth=0)
    {
        const Vec mid=(a.p+b.p+c.p)*(1./3.);
        const double bound=std::max({(a.p-mid).Length(),(b.p-mid).Length(),(c.p-mid).Length()});
        const double d=Proj(mid-center,axes).Length();
        if(d-bound/.60>1.94) {SurfaceTriangle(a,b,c);return;}
        if(d+bound/.60<.77)return;
        // Spend the small triangles on the ragged lip. Engine grilles
        // and the adjacent sloped plates only need the broader warp.
        const double L=d<1.14?.066:d<1.41?.113:d<1.6?.18:.31;
        const double ab=(a.p-b.p).Length(),bc=(b.p-c.p).Length(),ca=(c.p-a.p).Length();
        if(depth>=19 || std::max({ab,bc,ca})<L){Trim(a,b,c);return;}
        if(bc>ab && bc>=ca){Divide(b,c,a,depth);return;}
        if(ca>ab && ca>bc){Divide(c,a,b,depth);return;}
        const auto m=LerpV(a,b,.5);
        Divide(a,m,c,depth+1); Divide(m,b,c,depth+1);
    }
    void Carve(Mesh& model)
    {
        result.vertices.reserve(model.indices.size()*2);
        result.indices.reserve(model.indices.size()*2);
        const auto V=[&](int k){const auto& v=model.vertices[k];return CutVertex{v.Point()+shift,v.Normal(),v.color};};
        for(size_t i=0;i<model.indices.size();i+=3)
            Divide(V(model.indices[i]),V(model.indices[i+1]),V(model.indices[i+2]));
        Interior();
        std::swap(model,result);
    }
    void Fold(Vec a,Vec b,Vec c,Vec d,Vec through,Color shade,Color edge=0xada393)
    {
        a=a-shift;b=b-shift;c=c-shift;d=d-shift;
        result.Quad(a,b,c,d,shade);
        result.Quad(d+through,c+through,b+through,a+through,Tint(shade,.74));
        const std::array<Vec,4> ring={a,b,c,d};
        for(int i=0;i<4;++i)
        {
            const Vec f=ring[i],t=ring[(i+1)%4];
            result.Quad(t,f,f+through,t+through,Tint(edge,i==2?1.:.58));
        }
    }
    void Interior()
    {
        if(crown)
        {
            // Exposed lower casting and the dark interior of the mantlet.
            result.Ellipsoid({.478,-.412,.463},{.55,.401,.398},0x161514,16,10);
            result.Tube({.295,-.715,.18},{.837,-.408,.41},.072,0x292622,9);
            result.Tube({.295,-.715,.18},{.364,-.685,.214},.094,0x614131,9);
            return;
        }
        // Deep shadow with a few mechanical forms set well below the torn lip.
        result.Box({1.465,-.44,1.108},{1.715,1.16,.12},0x121111);
        result.Box({1.327,-.046,1.374},{1.68,.085,.576},0x161413);
        result.Box({.671,-.578,1.319},{.124,1.065,.441},0x131413);
        result.Box({2.146,-.661,1.292},{.089,1.12,.287},0x17191a);
        result.Beam({1.96,-.224,1.244},{1.495,-1.09,1.153},.117,.16,0x3a3029);
        result.Tube({1.906,-.17,1.181},{1.906,-1.115,1.19},.093,0x332f2d,13);
        for(int i=0;i<3;++i)
        {
            const double x=.992+.123*i;
            result.Tube({x,-.734,1.172},{x+.16,-.31,1.381},.04,0x3e352e,9);
            result.Tube({x,-.734,1.172},{x+.012,-.704,1.187},.052,0x655042,9);
        }
        // Part of a folded sponson, curled back instead of radiating regular spikes.
        Fold({.447,-1.233,1.614},{.572,-1.29,1.243},{.91,-1.446,1.202},{.811,-1.586,1.571},{.016,.054,.01},0x584c42);
        Fold({.447,-1.233,1.614},{.811,-1.586,1.571},{.676,-1.497,1.796},{.415,-1.252,1.742},{.008,.018,-.041},0x655345);
        Fold({2.263,-1.228,1.544},{2.343,-.764,1.49},{2.106,-.693,1.718},{2.083,-1.083,1.792},{.043,0,-.042},0x624f3e);
        Fold({2.083,-1.083,1.792},{2.106,-.693,1.718},{2.011,-.598,1.791},{2.158,-1.024,1.898},{.031,0,-.034},0x433932);
        Fold({2.291,-1.263,1.253},{2.336,-1.254,1.583},{2.018,-1.427,1.523},{1.869,-1.533,1.228},{0,.046,-.002},0x352e2a);
        // Broken lengths of pipe disappear into the interior.
        auto tube=[&](Vec a,Vec b,double rad,Color tint){result.Tube(a,b,rad,tint,9);};
        tube({.782,-1.331,1.422},{.97,-1.282,1.318},.027,0x78624a);
        tube({.97,-1.282,1.318},{1.136,-1.22,1.329},.029,0x816544);
        tube({1.136,-1.22,1.329},{1.166,-1.209,1.313},.035,0xb69a76);
        tube({1.955,-.522,1.209},{1.754,-.483,1.37},.017,0x726453);
        tube({1.754,-.483,1.37},{1.682,-.455,1.402},.02,0x655346);
        // The blasted guard hooks over the damaged track.
        Fold({1.714,-1.216,1.091},{1.856,-1.65,1.024},{2.075,-1.622,1.211},{2.183,-1.225,1.083},{.004,0,-.038},0x574332,0x968367);
    }
};
}

void TearCasting(Mesh& burnt,Part part,int variant)
{
    if (part!=Part::Body && part!=Part::Turret) return;
    const bool turret=part==Part::Turret;
    const BlastArmor hit{variant};
    const double angle=std::atan2(-.909,1.36-RingX)-variant*2.*Pi/BlastArmor::Sectors;
    const auto transform=[&](double yaw)
    {
        const Vec xAxis=Direction(yaw),yAxis=xAxis.Right();
        const auto turn=[&](Vec p)
        {
            return turret ? xAxis*p.x+yAxis*p.y+Vec{0.,0.,p.z} : hit.InQuarter(p);
        };
        for (auto& v:burnt.vertices)
        {
            const Vec p=turn(v.Point()),n=turn(v.Normal());
            v.x=float(p.x); v.y=float(p.y); v.z=float(p.z);
            v.nx=float(n.x); v.ny=float(n.y); v.nz=float(n.z);
        }
        if (!turret && hit.Front()==(hit.Side()>0))
            for (size_t i=0;i<burnt.indices.size();i+=3) std::swap(burnt.indices[i+1],burnt.indices[i+2]);
    };
    transform(angle);
    Breach(turret).Carve(burnt);
    transform(-angle);
}
}
