#include "Art/Impact.h"

namespace Patrol::Art
{
void Flight::Fire(Vec origin, bool bullet)
{
    muzzle=head=origin;
    thin=bullet;
    active=true;
    idle=tail=0.;
}

void Flight::Visit(Vec point,bool end)
{
    if (!active) return;
    if ((point-head).Length()>.001 || end)
    {
        head=point;
        idle=0.;
        tail=thin ? .063 : .118;
    }
    if (end) active=false;
}

void Flight::Age(double dt)
{
    idle+=dt;
    tail=std::max(0.,tail-dt);
    if (idle>.22) active=false;
}

void Streak(Mesh& m,Vec a,Vec b,Vec camera,double r,Color start,Color end)
{
    const Vec ray=b-a, eye=Unit(camera-b);
    const Vec side=Unit(Cross(eye,ray))*r;
    // Centre-sample the soft mask across a tapered ribbon to give streaks
    // a crisp hot leading edge, including when the camera is nearly axial.
    const int n=m.Add(a-side*.34,eye,start,0.,.52);
    m.Add(a+side*.34,eye,start,1.,.52);
    m.Add(b+side,eye,end,1.,.52);
    m.Add(b-side,eye,end,0.,.52);
    m.Face(n,n+1,n+2); m.Face(n,n+2,n+3);
}

void Glow(Mesh& m,Vec p,Vec camera,double r,Color tint)
{
    const Vec normal=Unit(camera-p);
    const Vec x=Unit(normal.Right())*r, y=Cross(normal,x);
    m.Card(p-x-y,p+x-y,p+x+y,p-x+y,tint,tint,normal);
}

void Flight::Paint(Mesh& light,Vec camera) const
{
    const double opacity=Clamp(tail/(thin?.063:.118));
    const Vec travel=head-muzzle, dir=Unit(travel);
    const double length=travel.Length(), distance=(camera-head).Length();
    if (opacity<=0. || length<.05 || distance<.28) return;
    // Crop at both the actual muzzle and the impact. In the gun sight the
    // camera is near the tail, so taper by distance to avoid a screen flare.
    const bool axial=!thin && std::abs(dir.Dot(Unit(camera-head)))>.993;
    const double span=std::min(length,(thin?8.:axial?24.:15.5)*(.45+.55*opacity));
    const Vec a=head-dir*span;
    const double size=Clamp(distance*.0017,.031,.123)*(thin?.54:1.);
    const auto color=[&](Color c,double strength) {
        return c | (uint32_t(Clamp(255.*strength*opacity,1.,255.))<<24);
    };
    const Color hot=thin ? 0xffb04d : 0xffde89;
    const double taper=Clamp((camera-a).Length()*.112,.22,1.);
    Streak(light,a,head,camera,size*3.8*taper,color(0xff580a,.017),color(0xff700c,.23));
    Streak(light,a,head,camera,size*1.15*taper,color(0xff720d,axial?.41:.16),color(hot,.94));
    const double body=std::min(span,.89+size*3.);
    Streak(light,head-dir*body,head,camera,size*1.52,color(hot,.73),color(0xffffdc,.98));
    Glow(light,head,camera,size*3.55,color(0xff8418,.38));
    Glow(light,head,camera,size*(axial?2.18:1.88),color(0xfff4bf,.97));
}
}
