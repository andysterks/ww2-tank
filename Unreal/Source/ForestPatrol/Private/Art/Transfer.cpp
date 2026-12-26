#include "Art/AmbushArt.h"

namespace Patrol::Art
{
namespace Bay
{
constexpr Color Wall=0xa69e83, Shade=0x636658, Olive=0x58573c, Steel=0x383c35,
    Dark=0x272821, Rubber=0x181814, Metal=0x777766, Leather=0x59412b, Khaki=0x86734c,
    Cloth=0x97825a, Strap=0x504630, Bronze=0xb98338, Glint=0xd5b76d;
void Dial(Mesh& m,Vec p,double r,double angle)
{
    m.Tube(p,p-Vec{.042},r*1.11,Steel,18);
    m.Tube(p-Vec{.042},p-Vec{.058},r,Metal,18);
    m.Tube(p-Vec{.058},p-Vec{.059},r*.888,Rubber,18);
    const auto At=[&](double a,double len) { return p+Vec{-.063,r*std::sin(a)*len,r*std::cos(a)*len}; };
    for (int i=0;i<=14;++i)
        m.Beam(At(-2.32+i*.33,.80),At(-2.32+i*.33,i%2?.69:.57),.003,.003,i<12?Wall:0xe67148);
    m.Beam(At(angle,-.17),At(angle,.75),.004,.005,Glint);
    m.Tube(p-Vec{.061},p-Vec{.068},.009,Metal,8);
}
void Seat(Mesh& m,int job)
{
    // Seat pan, narrow padded backrest, rail and exposed return springs.
    m.Tube({1.06,0,.038},{1.06,0,.403},.074,Steel,14);
    m.Tube({1.06,0,.06},{1.06,0,.23},.095,Olive,14);
    m.Box({1.085,0,.419},{.458,.474,.078},Steel);
    m.Ellipsoid({1.09,0,.47},{.252,.248,.065},Leather,18,8);
    m.Box({.847,0,.635},{.049,.379,.171},Leather);
    m.Box({.817,0,.634},{.019,.323,.142},Olive);
    for (double s:{-1.,1.})
    {
        m.Tube({.849,s*.165,.43},{.802,s*.165,.72},.014,Metal,10);
        for (int i=0;i<6;++i)
            m.Tube({1.,s*.18,.27+i*.018},{1.,s*.18,.28+i*.018},.026,Metal,8);
        m.Box({1.23,s*.236,.475},{.153,.041,.036},Steel);
        m.Tube({1.193,s*.55,.663},{1.234,s*.55,1.187},.033,Olive,10);
        m.Tube({1.234,s*.55,1.169},{.864,s*.55,1.108},.022,Metal,10);
        m.Tube({.864,s*.55,1.108},{.864,s*.55,.85},.027,Dark,10);
        if (job==0)
        {
            m.Tube({1.49,.268*s,.11},{1.338,.268*s,.862},.018,Steel);
            m.Tube({1.338,.268*s,.849},{1.325,.268*s,.993},.026,Rubber);
            m.Box({1.47,s*.14,.09},{.144,.103,.079},Metal);
        }
    }
}
void Casualty(Mesh& m,Vec pelvis,Vec chest,double t,double turn)
{
    const Vec across=Direction(turn).Right();
    const Vec spine=Unit(chest-pelvis);
    const Vec front=Unit(Cross(across,spine));
    const Vec shoulders=chest+spine*.074;
    const Vec mid=pelvis+(chest-pelvis)*.5;
    const double release=Smooth(.58,.89,t);
    const double pull=Smooth(.25,.72,t);
    const double sag=.033*std::sin(t*Pi*6.)*std::sin(t*Pi);
    // The harness follows the spine. The head, elbows, wrists and boots
    // lag the pull by different amounts before meeting the floor.
    m.Ellipsoid(pelvis,{.142,.209,.121},Olive,14,7,turn);
    m.Tube(pelvis,mid,.154,Khaki,14,.169);
    m.Tube(mid,chest,.167,Cloth,14,.186);
    m.Tube(chest-across*.168,chest+across*.168,.137,Cloth,14,.138);
    m.Tube(pelvis+spine*.056,pelvis+spine*.126,.166,Strap,14,.168);
    m.Tube(chest,shoulders+spine*.118,.102,Leather,10,.069);
    m.Tube(shoulders+spine*.022,shoulders+spine*.078,.127,Khaki,12,.121);
    const Vec neck=shoulders+spine*.085;
    const Vec head=neck+front*(.065+.086*pull)+spine*.077+across*(-.057-.042*release)+Vec{0,0,sag-.053*pull};
    m.Ellipsoid(head,{.114,.094,.137},0x9e704c,14,8,turn);
    m.Ellipsoid(head-front*.036+Vec{0,0,.036},{.118,.112,.137},Leather,16,9,turn);
    m.Ellipsoid(head-front*.014+Vec{0,0,.075},{.143,.133,.106},Khaki,18,8,turn);
    m.Tube(head-front*.023+Vec{0,0,.046},head-front*.017+Vec{0,0,.067},.138,Strap,18,.142);
    m.Beam(head-front*.159+Vec{0,0,.024},head-front*.129+Vec{0,0,.134},.024,.017,Leather);
    for (double s:{-1.,1.})
    {
        const Vec ear=head+across*(s*.117)-front*.012;
        m.Tube(ear,ear+across*(s*.024),.072,Rubber,14);
        m.Tube(ear+across*(s*.024),ear+across*(s*.037),.053,Olive,14,.044);
        m.Tube(ear+across*(s*.037),ear+across*(s*.041),.019,Metal,10);
        m.Tube(ear+across*(s*.027),head+across*(s*.088)+Vec{0,0,.136},.012,Steel,8);
        const Vec shoulder=chest+across*(s*.191);
        const Vec hip=pelvis+across*(s*.111);
        const Vec strap=chest+across*(s*.15)-front*.14;
        m.Beam(pelvis+across*(s*.065)-front*.154,strap,.045,.02,Strap);
        m.Beam(strap,shoulders+across*(s*.147)-front*.1,.045,.019,Strap);
        m.Beam(shoulders+across*(s*.147)-front*.1,shoulders+across*(s*.147)+front*.102,.045,.016,Strap);
        const Vec buckle=strap-spine*.09-front*.012;
        m.Box(buckle,{.016,.062,.041},Bronze,turn);
        m.Box(buckle-front*.009,{.008,.049,.023},Strap,turn);
        m.Ellipsoid(shoulder,{.092,.082,.111},Cloth,10,6,turn);
        const Vec elbow=shoulder+front*(.063+.09*pull)+across*(s*(.093-.045*release))+Vec{0,0,-.272+s*sag};
        Vec wrist=elbow+front*(.249-.15*release)-across*(s*.062)+Vec{0,0,-.08-.17*release};
        wrist.z=std::max(wrist.z,.082);
        m.Tube(shoulder,elbow,.084,Cloth,10,.071);
        m.Tube(elbow,wrist,.073,Khaki,10,.052);
        m.Ellipsoid(elbow,{.075,.077,.077},Khaki,9,5);
        m.Ellipsoid(wrist,{.074,.055,.062},Leather,9,5);
        const double slide=Smooth(.36+.04*s,.87,t);
        const Vec knee=hip+Vec{.362-.107*release,.041*s+.16*slide,-.083+.088*slide};
        const Vec foot=knee+Vec{.096+.208*slide,.008*s+.031*slide,std::max(-.394,.09-knee.z)};
        m.Tube(hip,knee,.107,Olive,10,.089);
        m.Ellipsoid(knee,{.09,.082,.096},Olive,10,6);
        m.Tube(knee,foot,.083,Khaki,10,.056);
        m.Tube(foot,foot+(knee-foot)*.47,.069,Leather,10,.078);
        m.Ellipsoid(foot+Vec{.068,0,-.012},{.148,.071,.064},Leather,10,5,s*.19);
        m.Box(foot+Vec{.073,0,-.063},{.253,.129,.023},Rubber,s*.18);
    }
    m.Beam(chest-across*.14-front*.143,chest+across*.14-front*.143,.031,.029,Strap);
}
}

Mesh Compartment(int seat)
{
    using namespace Bay;
    Mesh m;
    m.Box({.66,0,-.084},{3.1,2.46,.169},Steel);
    m.Box({.66,0,1.866},{3.1,2.46,.129},Shade);
    m.Box({1.99,0,.89},{.12,2.46,1.846},Wall);
    m.Box({-.714,0,.89},{.12,2.46,1.846},Shade);
    for (int i=0;i<19;++i)
        m.Box({-.32+i*.119,0,.011},{.052,2.29,.019},0x46493d);
    for (double s:{-1.,1.})
    {
        m.Box({.66,1.21*s,.89},{3.1,.14,1.84},Wall);
        m.Box({.93,1.134*s,.402},{1.99,.096,.78},Olive);
        for (int i=0;i<7;++i)
        {
            const double x=.09+i*.295;
            m.Box({x,1.116*s,1.09},{.033,.051,1.412},Shade);
            for (int j=0;j<4;++j)
                m.Tube({x,1.103*s,.826+j*.246},{x,1.075*s,.826+j*.246},.019,Metal,7);
        }
        m.Box({1.833,.557*s,1.352},{.226,.265,.565},Shade);
        m.Box({1.67,.557*s,1.43},{.14,.279,.19},Steel);
        m.Box({1.596,.557*s,1.434},{.012,.195,.093},0x596a61);
        for (int j=0;j<4;++j)
        {
            const double z=1.245+j*.044;
            m.Tube({.22,1.023*s,z},{1.759,1.023*s,z},.016,Steel,9);
            m.Tube({1.759,1.023*s,z},{1.883,.722*s,z-.24},.016,Steel,9);
        }
    }
    // Recessed radio, dials and control levers.
    m.Box({1.807,-.557,.884},{.249,.708,.391},Olive);
    m.Box({1.662,-.557,.884},{.047,.669,.355},0x30372d);
    for (int i=0;i<3;++i)
    {
        const double y=-.802+.231*i;
        Dial(m,{1.63,y,.94},.082,1.4-i*.86);
        for (double s:{-1.,1.})
            m.Tube({1.63,y+s*.045,.774},{1.565,y+s*.045,.774},.023,Metal,9);
    }
    for (int i=0;i<12;++i)
    {
        const double a=i*Pi/12.;
        m.Tube({1.532,.729+.219*std::cos(a),.826+.21*std::sin(a)},
            {1.536,.729+.219*std::cos(a+Pi/12.),.826+.21*std::sin(a+Pi/12.)},.016,Steel,8);
    }
    for (int i=0;i<7;++i)
    {
        const double x=.617+i*.17;
        m.Tube({x,.934,.089},{x,.934,.626},.066,Bronze,12,.058);
        m.Tube({x,.934,.614},{x,.934,.645},.062,Glint,12);
        m.Tube({x,.934,.644},{x,.934,.792},.046,Steel,12,.032);
        m.Tube({x,.934,.792},{x,.934,.854},.032,Khaki,12,.005);
    }
    for (double h:{.194,.54}) m.Box({1.13,.854,h},{1.292,.023,.035},Olive);
    if (seat==1)
    {
        m.Box({1.612,.105,1.107},{.631,.441,.411},Shade);
        m.Box({1.286,.105,1.107},{.042,.399,.352},Steel);
        m.Tube({1.537,-.218,1.318},{1.098,-.218,1.318},.059,Metal,16);
        m.Tube({1.152,-.218,1.318},{1.076,-.218,1.318},.074,Rubber,16);
        m.Tube({1.076,-.218,1.318},{1.073,-.218,1.318},.048,0x53665a,16);
    }
    else if (seat==2)
    {
        for (int i=0;i<16;++i)
        {
            auto point=[](int index){return Vec{1.062,0,1.564}+Direction(index*Pi/8.)*.547;};
            m.Beam(point(i),point(i+1),.097,.186,Olive);
        }
        m.Box({1.583,0,1.39},{.13,.36,.191},Steel);
        m.Box({1.512,0,1.399},{.015,.265,.115},0x6a827a);
    }
    else
    {
        m.Box({1.816,0,1.363},{.443,.47,.42},Olive);
        m.Box({1.574,0,1.25},{.055,.414,.151},Rubber);
        m.Box({1.542,0,1.25},{.009,.37,.108},0x7c9084);
    }
    Seat(m,seat);
    return m;
}

Mesh ChangeStation(int seat,bool blocked,double progress)
{
    Mesh m;
    const double t=Clamp(progress);
    const double pull=Smooth(.195,.643,t);
    const double heave=std::sin(Pi*pull);
    const double drop=Smooth(.569,.814,t);
    const double drag=Smooth(.318,.807,t);
    const double turn=.16+.55*pull;
    const Vec pelvis{1.052-.481*drag,-.027-.534*drag,.597+.094*heave-.42*drop};
    const Vec chest{1.171-.465*pull-.226*drop,-.067-.566*pull,.923+.147*heave-.612*drop};
    if (blocked) Bay::Casualty(m,pelvis,chest,t,turn);
    for (double s:{-1.,1.})
    {
        const double reach=Smooth(.021,.195+s*.019,t)*(1.-Smooth(.667+.04*s,.84,t));
        const Vec rest{.26,s*.197,.681};
        const Vec grip=chest+Vec{-.162,.15*s,.017};
        const double grab=Smooth(.01,.42,t)*(1.-Smooth(.59,.97,t));
        const Vec rail{.82,.535*s,.979-.032*s+.014*seat};
        const Vec hand=blocked ? rest+(grip-rest)*reach : rest+(rail-rest)*grab;
        const Vec elbow=hand+Vec{-.395,.112*s,-.225};
        const Vec shoulder={-.127,.314*s,.812};
        m.Tube(shoulder,elbow,.101,Bay::Khaki,10,.091);
        Glove(m,elbow,hand,s,blocked ? reach>.62 : grab>.43,Bay::Cloth);
    }
    return m;
}
}
