#include "Art/AmbushArt.h"

namespace Patrol::Art
{
namespace
{
constexpr Color Fir=0x394430, Green=0x536047, Shade=0x252f26, Blue=0x93a5a3, Edge=0x687361;
constexpr Color Rubber=0x212523, Golden=0xbfa54e, Canopy=0x3a5657;

// A tapered aerofoil between wing stations with a distinct leading edge,
// underside, narrow trailing flap and a different colour on the upper skin.
void Foil(Mesh& m,Vec a,Vec b,double root,double tip,double lift,Color upper)
{
    Vec along=Unit(b-a);
    Vec normal=Unit(Cross({1,0,0},along));
    if (normal.z<0.) normal=normal*(-1.);
    const Vec ra=a+Vec{root*.43}, rb=b+Vec{tip*.43};
    const Vec la=a-Vec{root*.57}, lb=b-Vec{tip*.57};
    const Vec hi=a+normal*lift, ho=b+normal*(lift*.68);
    const Vec under=normal*(-.066);
    auto panel=[&](Vec i,Vec j,Vec k,Vec l,Color paint) {
        if (along.y>0.) m.Quad(i,j,k,l,paint);
        else m.Quad(l,k,j,i,paint);
    };
    panel(ra,rb,ho,hi,upper);
    panel(hi,ho,lb,la,Tint(upper,.81));
    panel(ra,ra+under,rb+under,rb,Edge);
    panel(ra+under,la+under,lb+under,rb+under,Blue);
    panel(la,lb,lb+under,la+under,Shade);
    m.Tri(rb,lb,ho,upper);
    m.Tri(ho,lb,rb,upper);
    m.Beam(la+under*2.,lb+under*2.,.124,.064,Shade);
}

void Insignia(Mesh& m,Vec p,double size)
{
    for (double s:{-1.,1.})
    {
        m.Box(p+Vec{0.,s*size*.5,0.},{1.29*size,.012,size*.42},0xc8c6ac);
        m.Box(p+Vec{0.,s*size*.5,0.},{.42*size,.012,1.29*size},0xc8c6ac);
        m.Box(p+Vec{0.,s*(size*.5+.009),0.},{1.29*size,.012,size*.237},Rubber);
        m.Box(p+Vec{0.,s*(size*.5+.009),0.},{.237*size,.012,1.29*size},Rubber);
    }
}
}

Mesh DiveBomber()
{
    Mesh m;
    m.Tube({-5.62,0.,.28},{-1.9,0.,0.},.17,Fir,18,.562);
    m.Tube({-1.9,0.,0.},{1.52,0.,0.},.562,Green,18,.713);
    m.Tube({1.52,0.,0.},{3.74,0.,.026},.713,Fir,18,.494);
    m.Tube({3.74,0.,.026},{3.94,0.,.026},.494,Golden,18,.45);
    m.Tube({3.94,0.,.026},{4.25,0.,.026},.45,Shade,18,.076);
    m.Ellipsoid({2.42,0.,-.514},{1.034,.446,.33},Green,12,7);
    m.Box({3.103,0.,-.521},{.112,.683,.338},Rubber);
    for (int i=0;i<8;++i) m.Box({3.167,.079*i-.277,-.523},{.045,.016,.316},Edge);
    m.Ellipsoid({-.262,0.,.578},{1.682,.455,.604},Canopy,20,11);
    for (double x:{-1.51,-.89,-.21,.474,1.008})
    {
        const double r=std::sqrt(1.-Square((x+.262)/1.689));
        for (int i=0;i<10;++i)
        {
            auto p=[&](double theta) { return Vec{x,r*.466*std::cos(theta),.578+.611*r*std::sin(theta)}; };
            m.Tube(p(i*Pi/10.),p((i+1)*Pi/10.),.035,Fir,6);
        }
    }
    m.Beam({-.97,0.,1.059},{-1.09,0.,1.73},.036,.047,Shade);
    m.Tube({-1.09,0.,1.73},{-5.46,0.,1.91},.009,Rubber,5);
    m.Beam({-1.62,0.,.828},{-2.621,0.,1.237},.054,.055,Rubber);
    Insignia(m,{-2.56,0.,.083},1.);
    for (double sign:{-1.,1.})
    {
        Foil(m,{.72,sign*.27,-.128},{.84,sign*2.13,-.77},3.28,2.91,.284,Green);
        Foil(m,{.84,sign*2.13,-.77},{.434,sign*4.39,-.41},2.91,2.44,.184,Fir);
        Foil(m,{.434,sign*4.39,-.41},{-.292,sign*6.87,.029},2.44,1.39,.14,Green);
        Foil(m,{-.292,sign*6.87,.029},{-.423,sign*7.42,.138},1.39,.48,.083,Fir);
        m.Beam({1.439,sign*2.18,-1.012},{1.14,sign*4.46,-.648},.168,.066,Shade);
        m.Tube({1.41,sign*3.1,-.516},{2.57,sign*3.1,-.516},.044,Shade);
        for (int i=0;i<6;++i)
            m.Tube({2.+.202*i,sign*.5,.21},{1.87+.202*i,sign*.69,.247},.095,Shade,9,.065);
        // Fixed, faired gear below the inverted gull wing.
        m.Beam({.84,sign*2.13,-.74},{1.229,sign*2.13,-1.93},.318,.515,Green);
        m.Ellipsoid({1.17,sign*2.13,-1.857},{.758,.26,.478},Fir,14,9);
        m.Tube({1.259,sign*1.965,-1.95},{1.259,sign*2.295,-1.95},.445,Rubber,18);
        m.Beam({1.077,sign*2.13,-1.24},{1.687,sign*2.13,-1.24},.119,.12,Shade);
        Foil(m,{-4.33,sign*.042,.376},{-4.75,sign*2.68,.522},1.84,.64,.083,Green);
        m.Beam({-4.681,0.,.167},{-4.55,sign*1.62,.471},.066,.06,Blue);
        const double s=sign*.079;
        m.Quad({-5.74,s,.31},{-3.39,s,.31},{-4.944,s,1.961},{-5.46,s,2.03},Fir);
        m.Quad({-5.46,s,2.03},{-4.944,s,1.961},{-3.39,s,.31},{-5.74,s,.31},Fir);
    }
    m.Tube({-4.81,0.,.16},{-4.992,0.,-.45},.065,Shade);
    m.Tube({-4.992,-.1,-.45},{-4.992,.1,-.45},.226,Rubber,11);
    return m;
}

Mesh Propeller()
{
    Mesh m;
    for (int i=0;i<3;++i)
    {
        const double a=i*Pi*2./3.;
        const Vec blade{0.,std::cos(a),std::sin(a)};
        m.Beam(blade*.23,blade*1.641,.085,.173,Rubber);
        m.Beam(blade*1.645,blade*1.764,.069,.143,Golden);
    }
    return m;
}

Mesh AirBomb()
{
    Mesh m;
    m.Ellipsoid({.18,0.,0.},{.82,.224,.224},Shade,14,9);
    m.Tube({-.81,0.,0.},{-.27,0.,0.},.092,Green,12,.18);
    m.Box({-.698,0.,0.},{.33,.604,.03},Fir);
    m.Box({-.698,0.,0.},{.33,.03,.604},Fir);
    return m;
}

AirPose Dive(const Ambush::AirSupport& raid,double seconds)
{
    // Seconds are relative to impact. At release the bomb inherits the
    // dive velocity and falls on a ballistic arc while the pilot pulls up.
    const double yaw=Wrap(raid.bearing+Pi-.35);
    const Vec axis=Direction(yaw);
    constexpr double release=-1.28, speed=64., drop=40.;
    const double t=seconds-release, u=Clamp(t,0.,2.16);
    const double base=-drop*release+4.905*Square(release)+1.1;
    const double climb=14.8*Square(u)+(std::max(0.,t-2.16)*2.16*29.6);
    const double altitude=base-drop*t+climb;
    const double pitch=std::atan2(-drop+29.6*u,speed);
    const Vec line=raid.target+axis*(speed*seconds);
    Pose plane{line+Vec{0.,0.,altitude},yaw,pitch,-.56*Smooth(.1,2.8,seconds)};
    Pose bomb{line+Vec{0.,0.,t<0.?altitude-1.1:-drop*seconds+4.905*(Square(release)-Square(t))},
        yaw,std::atan2(-drop-9.81*std::max(0.,t),speed)};
    return {plane,bomb,t>=0.};
}

Mesh Rubble(const Crater& crater)
{
    Mesh m;
    Random random{0x617aca41};
    for (int i=0;i<173;++i)
    {
        const double a=random.Range(0.,2.*Pi),r=random.Range(3.32,6.99);
        Vec p=crater.center+Direction(a)*r;
        const double rock=random.Range(.035,.29);
        p.z=Height(p.x,p.y)+crater.Offset(p)-rock*.087;
        m.Ellipsoid(p,{rock,rock*random.Range(.71,1.78),rock*random.Range(.36,.94)},
            Tint(i%3?0x62422a:0x473d32,random.Range(.66,1.43)),6,4,a);
    }
    return m;
}
}
