#include "Art/Impact.h"
#include "Art/BlastArmor.h"

namespace Patrol::Art
{
namespace
{
struct Triangle
{
    Vec a,b,c;
    Vec Normal() const { return Unit(Cross(b-a,c-a)); }
    Vec Nearest(Vec p) const
    {
        const Vec n=Normal();
        const Vec on=p-n*(p-a).Dot(n);
        if (Cross(b-a,on-a).Dot(n)>=0. && Cross(c-b,on-b).Dot(n)>=0. && Cross(a-c,on-c).Dot(n)>=0.) return on;
        Vec best=a;
        auto edge=[&](Vec u, Vec v) {
            const Vec d=v-u;
            const Vec q=u+d*Clamp((p-u).Dot(d)/std::max(.0000001,d.Dot(d)));
            if ((p-q).Dot(p-q)<(p-best).Dot(p-best)) best=q;
        };
        edge(a,b); edge(b,c); edge(c,a);
        return best;
    }
};

// Pattern in plate coordinates. A blackened spray, radial spall, a bright
// scraped edge and a recessed dark centre read differently at each zoom.
struct Burn
{
    Vec center,normal,u,v,outward;
    ScarType type;
    double reach;
    Color Shade(Vec p,Color paint) const
    {
        const Vec d=p-center;
        const double x=d.Dot(u),y=d.Dot(v),z=d.Dot(normal);
        const double a=std::atan2(y,x);
        const double grain=std::sin(x*72.+y*35.)*std::cos(y*89.-x*43.);
        const double edge=1.+.106*std::sin(7.*a)+.071*std::cos(13.*a)+.18*grain;
        const bool glance=type==ScarType::Spall;
        const double r=std::sqrt(Square(x)+Square(glance?4.2*y-.62*x:y)+.52*z*z)/edge;
        const double soot=1.-Smooth(reach*.26,reach,r);
        const Color scale=Mix(0x18130f,0x473425,.36+grain*.37+.28*std::sin(a*16.));
        Color result=Mix(paint,scale,soot*.93);
        if (type==ScarType::Scorch)
        {
            // Broken streaks of bare steel around the charred centre.
            const double fleck=Smooth(.46,.97,grain)*Smooth(.17,.34,r)*(1.-Smooth(.44,.67,r));
            return Mix(result,0x88735d,fleck*.41);
        }
        if (type==ScarType::Track) return result;
        if (glance) return Mix(result,0xb8b3a7,(1.-Smooth(.065,.31,r))*(.76+.23*grain));
        if (r<.113) return 0x090908;
        if (r<.18) return Mix(0x472617,0xd3aa74,.49+.33*std::sin(7.*a)+grain*.27);
        if (r<.39 && std::sin(a*19.+.55*grain)>.83)
            return Mix(result,0xc4b38e,1.-Smooth(.18,.39,r));
        return result;
    }

};

// Tessellate each region only once. Drawing a separate coplanar patch per
// hit makes the scars flicker, and the newest stain can hide an older hole.
struct LayerOfSoot
{
    std::array<Burn,Wear::Capacity> burns{};
    int count=0;
    void Coat(Mesh& out,const Triangle& t,std::array<Color,3> paint,int depth=0) const
    {
        const Vec face=t.Normal();
        double dist=1.e6;
        int active=0;
        for (int i=0;i<count;++i)
        {
            const Burn& b=burns[i];
            if (face.Dot(b.outward)<-.16) continue;
            const double d=(t.Nearest(b.center)-b.center).Length();
            if (d>b.reach*1.12) continue;
            dist=std::min(dist,d);
            active|=1<<i;
        }
        if (!active) return;
        const double detail=dist<.225 ? .034 : dist<.45 ? .068 : .119;
        const Vec ab=t.b-t.a,bc=t.c-t.b,ca=t.a-t.c;
        const double longest=std::max({ab.Dot(ab),bc.Dot(bc),ca.Dot(ca)});
        if (depth<18 && longest>detail*detail)
        {
            // Bisect the longest edge, especially on narrow fenders. A
            // four-way subdivision over-tessellates long thin triangles.
            const int i=longest==ab.Dot(ab)?0:longest==bc.Dot(bc)?1:2;
            const Triangle f=i==0 ? t : i==1 ? Triangle{t.b,t.c,t.a} : Triangle{t.c,t.a,t.b};
            const Vec m=(f.a+f.b)*.5;
            // Match the base mesh's colour gradient at the edge of the
            // scorch. One flat colour leaves triangular seams on a wreck.
            const Color a=paint[i],b=paint[(i+1)%3],c=paint[(i+2)%3];
            const Color mid=Mix(a,b,.5);
            Coat(out,{f.a,m,f.c},{a,mid,c},depth+1);
            Coat(out,{m,f.b,f.c},{mid,b,c},depth+1);
            return;
        }
        const int index=int(out.vertices.size());
        int vertex=0;
        for (Vec p : {t.a,t.b,t.c})
        {
            Color color=paint[vertex++];
            int nearest=-1;
            double radius=1.e6;
            for (int i=0;i<count;++i) if (active&(1<<i))
            {
                const Burn& b=burns[i];
                if (b.type!=ScarType::Breach) color=b.Shade(p,color);
                else
                {
                    const double d=(b.center-p).Length();
                    if (d<radius) { nearest=i; radius=d; }
                }
            }
            if (nearest>=0) color=burns[nearest].Shade(p,color);
            out.Add(p+face*.004,face,color);
        }
        out.Face(index,index+1,index+2);
    }
};
}

// A burnt-out vehicle loses paint on moving parts as well as on the
// cast hull. Keep exposed edges cooler and patchy, with oxide and soot
// accumulating around the engine deck, mudguards and turret ring.
void BurnFinish(Mesh& mesh,Part part)
{
    const bool running=part==Part::Shoe || part==Part::Wheel || part==Part::Bogie ||
        part==Part::Sprocket || part==Part::Idler;
    for (auto& v:mesh.vertices)
    {
        const Vec p=v.Point(),n=v.Normal();
        const double mottling=std::sin(p.x*5.7+p.z*2.1)*std::sin(p.y*9.3-p.z*4.)+
            .46*std::sin(p.x*19.-p.y*13.+p.z*21.);
        const double hot=part==Part::Body ? Smooth(.27,1.38,-p.x) : part==Part::Turret?.8:.47;
        const double oxide=Clamp(.37+.37*mottling+.2*n.z);
        const Color stain=Mix(0x191b1a,0x674632,oxide);
        const double chip=Clamp(.20+.14*mottling+.1*n.z+(running?.11:0.)-.12*hot,.035,.54);
        v.color=Tint(Mix(stain,v.color,chip),.8+.16*std::sin(29.*p.x+p.y*17.)+.15*n.z);
        if (part!=Part::Body) continue;
        // Buckle the thin overhanging guards and lift the slats covering
        // the engine. The heavy armor and turret mounts keep their shape.
        if (std::abs(p.y)>1.29 && p.z<1.19)
        {
            const double fold=Smooth(1.28,1.48,std::abs(p.y));
            v.z+=float(fold*(.084+.11*std::sin(2.6*p.x+1.7*p.y)));
        }
        if (p.x< -1.04 && p.x> -2.55 && std::abs(p.y)<.96 && p.z>1.708)
            v.z+=float(Smooth(1.12,2.41,-p.x)*(.106+.082*std::sin(11.*p.x)));
    }
}

DamageSkin Damage(Patrol::Unit model,const Wear& wear,bool turret,bool wreck)
{
    DamageSkin result;
    const bool player=model==Patrol::Unit::Sherman;
    bool hit=false;
    for (int j=0;j<wear.count;++j) hit|=wear.spots[j].turret==turret;
    if (!hit && !wreck) return result;
    const auto blast=player ? BlastArmor::From(wear,wreck,0.) : BlastArmor{};
    if (blast.Torn()) return result; // No overlay spanning the missing steel.
    Mesh surface=player ? MakePart(turret?Part::Turret:Part::Body) :
        EnemyShape(model,turret ? Layer::Turret : Layer::Hull);
    if (blast.Bent() && !turret) BuckleGuard(surface,blast.panel);
    if (wreck && player)
    {
        // The running gear and plates already use the burnt meshes.
        // Project the original impact scars on that same geometry.
        if (!hit) return result;
        BurnFinish(surface,turret?Part::Turret:Part::Body);
    }
    else if (wreck)
    {
        for (auto& vert:surface.vertices)
        {
            vert.color=Mix(0x211914,vert.color,.14+.075*std::sin(vert.x*14.+vert.y*6.));
            const Vec p=vert.Point()+vert.Normal()*.006;
            vert.x=float(p.x); vert.y=float(p.y); vert.z=float(p.z);
        }
        result.surface=std::move(surface);
        return result;
    }
    const Profile& spec=Stats(model);
    LayerOfSoot layer;
    const auto triangle=[&](size_t j) {
        return Triangle{surface.vertices[surface.indices[j]].Point(),surface.vertices[surface.indices[j+1]].Point(),
            surface.vertices[surface.indices[j+2]].Point()};
    };
    for (int k=0;k<wear.count;++k)
    {
        const Scar& s=wear.spots[k];
        if (s.turret!=turret) continue;
        const double px=s.p.x/(spec.length*(turret?.219:.5)),py=s.p.y/(spec.width*(turret?.363:.5));
        Vec outward=std::abs(px)>std::abs(py) ? Vec{std::copysign(1.,px),0.,0.} : Vec{0.,std::copysign(1.,py),0.};
        if (s.p.z>(turret?spec.height-spec.bodyHeight:spec.bodyHeight)-.018 &&
            std::max(std::abs(px),std::abs(py))<.95) outward={0.,0.,1.};
        if (FieldGun(model)) outward={1.,0.,0.};
        double best=1.e6;
        Burn b{};
        b.type=s.type;
        b.reach=s.type==ScarType::Breach ? .84 : s.type==ScarType::Scorch ? (blast.Bent()?1.43:player?.94:.66) : .5;
        // The gameplay collision volume is coarser than the armor. Find
        // the nearest outward-facing triangle before scorching its neighbors.
        for (size_t j=0;j<surface.indices.size();j+=3)
        {
            const Triangle face=triangle(j);
            const Vec n=face.Normal();
            if (n.Dot(outward)<.29) continue;
            const Vec near=face.Nearest(s.p);
            const double score=(near-s.p).Length()+.092*(1.-n.Dot(outward));
            if (score<best) { best=score; b.center=near; b.normal=n; }
        }
        if (best>1.78) continue;
        b.outward=outward;
        b.u=std::abs(b.normal.z)>.93 ? Unit(Cross({0.,1.,0.},b.normal)) : Unit(b.normal.Right());
        b.v=Cross(b.normal,b.u);
        bool duplicate=false;
        for (int i=0;i<layer.count;++i)
            if (layer.burns[i].type==b.type && (layer.burns[i].center-b.center).Length()<.09) duplicate=true;
        if (duplicate) continue;
        layer.burns[layer.count++]=b;
        if (s.type!=ScarType::Breach) continue;
        result.vent=b.center+b.normal*.07;
        result.breached=true;
        const Vec c=b.center+b.normal*.017;
        Random rng{uint32_t(7157+k*199)};
        for (int j=0;j<21;++j)
        {
            const double a=2.*Pi*j/21.;
            const Vec ray=b.u*std::cos(a)+b.v*std::sin(a);
            const Vec rim=c+ray*rng.Range(.12,.17);
            const Vec tangent=Cross(b.normal,ray);
            const Vec apex=c+ray*rng.Range(.088,.139)+b.normal*rng.Range(.021,.083);
            result.surface.Tri(c,c+(ray-tangent*.157)*.127,c+(ray+tangent*.157)*.127,0x0a0909);
            result.surface.Tri(rim-tangent*.026,rim+tangent*.026,apex,
                Mix(0x493527,0xb9a47e,rng.Unit()));
            result.surface.Tri(apex,rim+tangent*.024,c+ray*.077,0x311d13);
        }
    }
    const auto paint=[&](size_t i){ return surface.vertices[surface.indices[i]].color; };
    for (size_t j=0;j<surface.indices.size();j+=3)
        layer.Coat(result.surface,triangle(j),{paint(j),paint(j+1),paint(j+2)});
    return result;
}
}
