#include "Art/Spatter.h"
#include "Art/Forest.h"
#include "Art/ShermanArt.h"

namespace Patrol::Art
{
namespace
{
// Clip each wedge to the actual triangles in plan view. Interpolating the
// face vertices keeps every stain on the surface across seams and slopes.
static void StainFace(Mesh& mesh,Vec a,Vec b,Vec c,Vec origin,Vec left,Vec right,Color color)
{
    const Vec edges[]={origin,left,right,origin};
    Vec poly[2][6]={{a,b,c}};
    int count=3;
    for (int i=0;i<3;++i)
    {
        const Vec inward=(edges[i+1]-edges[i]).Right();
        const Vec* src=poly[i%2];
        Vec* dst=poly[1-i%2];
        int n=0;
        Vec last=src[count-1];
        double before=(last-edges[i]).Dot(inward);
        for (int j=0;j<count;++j)
        {
            const Vec next=src[j];
            const double after=(next-edges[i]).Dot(inward);
            if ((before<0.)!=(after<0.))
                dst[n++]=last+(next-last)*(before/(before-after));
            if (after>=0.) dst[n++]=next;
            last=next;
            before=after;
        }
        if (n<3) return;
        count=n;
    }
    const Vec* p=poly[1];
    for (int i=2;i<count;++i)
        if (Cross(p[i-1]-p[0],p[i]-p[0]).z>1.e-7)
            mesh.Tri(p[0],p[i-1],p[i],color);
}

struct Stain
{
    Vec center,rim[28];
    int count;
    Color color;
    Vec lo,hi;
    Stain(Vec p,Color tint,int n=13) : center(p),count(n),color(tint),lo(p),hi(p) {}
    void Edge(int i,Vec v)
    {
        rim[i]=v;
        lo.x=std::min(lo.x,v.x); lo.y=std::min(lo.y,v.y);
        hi.x=std::max(hi.x,v.x); hi.y=std::max(hi.y,v.y);
    }
    void Face(Mesh& out,Vec a,Vec b,Vec c) const
    {
        for (int i=0;i<count;++i) StainFace(out,a,b,c,center,rim[i],rim[(i+1)%count],color);
    }
    void Soil(Mesh& out,const Crater& crater,double bias) const
    {
        const auto grid=[](double x) { return int(std::floor(x*TerrainSteps)); };
        const auto vertex=[&](int x,int y) { return TerrainVertex(x,y,crater)+Vec{0.,0.,bias}; };
        for (int y=grid(lo.y);y<=grid(hi.y);++y) for (int x=grid(lo.x);x<=grid(hi.x);++x)
        {
            const Vec a=vertex(x,y),b=vertex(x+1,y),c=vertex(x+1,y+1),d=vertex(x,y+1);
            Face(out,a,b,c);
            Face(out,a,c,d);
        }
    }
};

// A small asymmetric splash narrows and stretches along the direction of travel.
Stain Splash(Vec p,double radius,double yaw,Color color)
{
    Stain mark(p,color);
    const Vec axis=Direction(yaw);
    for (int i=0;i<mark.count;++i)
    {
        const double a=i*2.*Pi/mark.count;
        const double amount=radius*(1.+.164*std::sin(6.*a+yaw)+.114*std::cos(3.*a-yaw));
        const double t=std::cos(a);
        mark.Edge(i,p+(axis*(t+.53*Square(std::max(0.,t)))+axis.Right()*(.69*std::sin(a)))*amount);
    }
    return mark;
}
}

void BloodPool(Mesh& mesh,Vec center,Vec slope,double reach,double spin,const Crater& crater)
{
    Stain mark(center,0x601510,28);
    for (int i=0;i<mark.count;++i)
    {
        const double a=2.*Pi*i/mark.count;
        const Vec dir{std::cos(a),.73*std::sin(a),0.};
        const double radius=reach*(1.+.105*std::cos(7.*a+spin)+.069*std::sin(3.*a-spin));
        mark.Edge(i,center+dir*(radius*(1.+.83*dir.Dot(slope))));
    }
    mark.Soil(mesh,crater,.004);
}

Mesh HatchSpatter(double localBearing,bool blast)
{
    // The initial splash stays with the rotating steel. Project each cluster
    // onto the cupola lip, periscopes and curved roof in turret coordinates.
    // Discard underside faces and the radio aerial above the impact. The
    // usable triangles don't change when the turret moves.
    struct Plate { Vec a,b,c,low,high; };
    static const auto roof=[] {
        const Mesh steel=MakePart(Part::Turret);
        std::vector<Plate> deck;
        for (size_t k=0;k<steel.indices.size();k+=3)
        {
            const auto point=[&](int ix){ return steel.vertices[steel.indices[k+ix]].Point(); };
            const Vec a=point(0),b=point(1),c=point(2);
            const Vec high{std::max({a.x,b.x,c.x}),std::max({a.y,b.y,c.y}),std::max({a.z,b.z,c.z})};
            if (high.z<.77 || high.z>CupolaHinge+.052) continue;
            const Vec normal=Unit(Cross(b-a,c-a));
            if (normal.z<.27) continue;
            const Vec bias=normal*.006;
            const Vec low{std::min({a.x,b.x,c.x}),std::min({a.y,b.y,c.y}),std::min({a.z,b.z,c.z})};
            deck.push_back({a+bias,b+bias,c+bias,low+bias,high+bias});
        }
        return deck;
    }();
    Mesh stains;
    Random rng{blast?9301u:3411u};
    const Vec pivot{CupolaPivot.x,CupolaPivot.y,0.};
    for (int i=0;i<(blast?38:18);++i)
    {
        const double yaw=localBearing+rng.Range(-1.,1.)*(blast || i%3==0 ? Pi : .83);
        const Vec axis=Direction(yaw);
        const bool lip=i%3==0;
        const Vec root=pivot+axis*(lip?.379:rng.Range(.456,blast?1.13:.86));
        const double radius=lip?rng.Range(.022,.042):rng.Range(.027,blast?.096:.066);
        for (int j=0;j<4;++j)
        {
            const Vec p=j?root+axis*rng.Range(.02,.15)+axis.Right()*rng.Range(-.069,.069):root;
            if ((p-pivot).FlatSq()<Square(.35)) continue;
            const Stain stain=Splash(p,radius*(j?rng.Range(.16,.51):1.),yaw,
                Tint(0x97120d,rng.Range(.68,1.09)));
            for (const Plate& face:roof)
            {
                if (face.high.x<stain.lo.x || face.low.x>stain.hi.x ||
                    face.high.y<stain.lo.y || face.low.y>stain.hi.y ||
                    (lip && face.high.z<CupolaHeight-TurretBase)) continue;
                stain.Face(stains,face.a,face.b,face.c);
            }
        }
    }
    return stains;
}

void Spatter::Spray(Vec hit,double bearing,bool blast,uint32_t seed,Vec inherited)
{
    Random rng{seed|1u};
    // Several broken jets, each with a few slower trailing drops. Explosive
    // impacts throw spray past the initial flash in a much wider arc.
    for (int i=0;i<(blast?23:9);++i)
    {
        const double angle=bearing+rng.Range(-1.,1.)*(blast?Pi:.7)+(i%4==1?Pi:0.);
        const double speed=rng.Range(blast?3.05:1.17,blast?7.54:3.7);
        const double rise=rng.Range(blast?-.57:-1.24,blast?4.48:1.96);
        for (int j=0;j<4 && flying.size()<192;++j)
        {
            const Vec v=Direction(angle+rng.Range(-.12,.12))*(speed*(1.-.14*j))+
                Vec{0.,0.,rise+rng.Range(-.46,.46)};
            const double radius=rng.Range(.011,blast?.035:.026)*(1.-.16*j);
            flying.push_back({hit,v+inherited,radius,-j*.012-(blast?rng.Range(.026,.139):0.),
                Tint(0xbe140d,rng.Range(.68,1.1))});
        }
    }
}

bool Spatter::Advance(double dt,const Crater& crater)
{
    bool dirty=!spots.empty() && (pit.active!=crater.active || (pit.center-crater.center).FlatSq()>1.e-8);
    pit=crater;
    const auto gap=[&](Vec p){ return p.z-Height(p.x,p.y)-pit.Offset(p); };
    for (size_t i=flying.size();i>0;--i)
    {
        auto& drop=flying[i-1];
        drop.age+=dt;
        const double step=std::min(dt,drop.age);
        if (step<=0.) continue;
        const Vec old=drop.p;
        drop.p=old+drop.v*step-Vec{0.,0.,4.905*step*step};
        drop.v.z-=9.81*step;
        const double after=gap(drop.p);
        if (after>0.) continue;
        const double before=gap(old);
        const Vec contact=old+(drop.p-old)*Clamp(before/std::max(1.e-8,before-after));
        const Spot spot{contact,drop.radius*1.52,std::atan2(drop.v.y,drop.v.x),Tint(drop.color,.62)};
        if (spots.size()<256) spots.push_back(spot);
        else { spots[cursor]=spot; cursor=(cursor+1)%spots.size(); }
        drop=flying.back();
        flying.pop_back();
        dirty=true;
    }
    return dirty;
}

void Spatter::DrawAir(Mesh& mist,Vec camera) const
{
    // A soft edge and a short trail along the projected velocity keep
    // individual drops readable at range without sharp polygons up close.
    for (const auto& drop:flying)
    {
        if (drop.age<=0.) continue;
        const Vec eye=camera-drop.p,n=Unit(eye);
        const Vec across=Cross(n,drop.v);
        const Vec side=across.Dot(across)>1.e-8?Unit(across):Unit(n.Right());
        const Vec axis=Cross(side,n);
        const double r=drop.radius*(.34+.51*Smooth(1.8,7.2,eye.Length()));
        const double streak=std::min(r*4.,drop.v.Dot(axis)*.011);
        const Color tint=Tint(drop.color,.84);
        const auto spray=[&](Vec p,double width,double length,Color base,Color tip) {
            const Vec x=side*width,y=axis*length;
            mist.Card(p-x-y,p+x-y,p+x+y,p-x+y,base|tint,tip|tint,n);
        };
        const Vec center=drop.p-axis*(streak*.5);
        spray(center,r*1.26,r*1.5+streak,0x46000000,0xfc000000);
        spray(drop.p,r,r*1.2,0xe6000000,0xf9000000);
        if (drop.age<.37)
        {
            // Fine spray disperses before the heavier drops come down.
            const Color opacity=Color(1.+71.*Square(1.-drop.age/.37))<<24;
            spray(center-axis*streak,drop.radius*3.62,drop.radius*5.36+streak,opacity,opacity);
            const double spread=std::min(.125,drop.age*.6);
            const double drift=std::sin(drop.radius*2519.)*spread;
            spray(center+side*drift-axis*spread,r*.57,r*.94,0xa7000000,0xd5000000);
            spray(center-side*(drift*.71)-axis*(spread*.51),r*.45,r*.62,0x97000000,0xc5000000);
        }
    }
}

Mesh Spatter::Ground() const
{
    Mesh out;
    for (const Spot& spot:spots)
    {
        Splash(spot.p,spot.radius,spot.yaw,spot.color).Soil(out,pit,.005);
        if (spot.radius<.027) continue;
        // Two smaller satellites break up the edge of a heavy drop.
        for (double s:{-1.,1.})
        {
            const Vec p=spot.p+Direction(spot.yaw+s*.86)*(spot.radius*(1.99+.38*s));
            Splash(p,spot.radius*(.28+.073*s),spot.yaw+s*.86,spot.color).Soil(out,pit,.005);
        }
    }
    return out;
}
}
