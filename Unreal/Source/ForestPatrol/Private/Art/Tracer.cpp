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

void BeltTrace::Start(Vec from,Vec to,bool tracer)
{
    muzzle=from;
    impact=to;
    bright=tracer;
    age=0.;
    const double length=(impact-muzzle).Length();
    duration=length>.09 ? Clamp(length/865.,.092,.21) : 0.;
}

void BeltTrace::Paint(Mesh& light,Vec camera,double dt)
{
    if (!Showing()) return;
    const Vec path=impact-muzzle;
    const double length=path.Length();
    const Vec axis=path*(1./length);
    const double t=Clamp((age+.009)/duration);
    const double fade=1.-Smooth(duration,duration+.046,age);
    const double along=length*t;
    const Vec head=muzzle+path*t;
    const bool gunner=(camera-muzzle).Length()<3.4;
    const double view=(camera-head).Length();
    const double span=gunner?std::min(along,1.72+along*.96):std::min(along,bright?10.6:5.4);
    const Vec start=head-axis*(span*fade);
    const double intensity=fade*(bright?1.:gunner?.16:.43);
    const auto tint=[&](Color c,double power) {return c|(uint32_t(Clamp(255.*intensity*power,1.,255.))<<24);};
    // Taper toward the moving observer's eye. A narrow saturated core and
    // a larger ember make the path readable in a bright patch of daylight.
    const double size=Clamp(view*(gunner?.00252:.00192),.014,.235);
    const double tail=Clamp((camera-start).Length()/std::max(view,.1),.06,1.);
    const auto ribbon=[&](double radius,Color a,Color b)
    {
        const Vec right=Unit(Cross(camera-head,path))*radius;
        const Vec normal=Unit(camera-head);
        const int n=light.Add(start-right*tail,normal,a,0.,.48);
        light.Add(start+right*tail,normal,a,1.,.48);
        light.Add(head+right,normal,b,1.,.48);
        light.Add(head-right,normal,b,0.,.48);
        light.Face(n,n+1,n+2); light.Face(n,n+2,n+3);
    };
    if (view>.22)
    {
        ribbon(size*3.6,tint(0xfa4406,gunner?.14:.043),tint(0xff600a,.35));
        ribbon(size*1.03,tint(0xff8714,gunner?.76:.15),tint(0xffde84,1.));
        // Looking along the barrel, a large luminous bead on every round
        // can look like a fixed dot. Let the streak carry the motion.
        if (!gunner || bright)
        {
            const double ember=gunner?.6*size:size;
            Glow(light,head,camera,ember*4.32,tint(0xff8012,.41));
            Glow(light,head,camera,ember*2.02,tint(0xffeca5,.99));
            Glow(light,head,camera,ember*.93,tint(0xfffbdd,1.));
        }
    }
    age+=dt;
}
}
