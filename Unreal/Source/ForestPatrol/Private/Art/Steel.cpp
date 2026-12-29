#include "Art/ShermanArt.h"

namespace Patrol::Art
{
constexpr Color Olive = 0x737949, Green = 0x626b40, ArmorGreen = 0x687145, Faded = 0x808351;
constexpr Color Crease = 0x343826, Black = 0x1e211c, Bright = 0x99996a, Steel = 0x464840;
constexpr Color Leather = 0x60402b, Canvas = 0x8c8055, Chalk = 0xe7e0be, Glass = 0x203535;

static void Star(Mesh& m, Vec center, Vec right, Vec up, double radius)
{
    const auto point = [&](double angle, double r) {
        return center + right * (std::cos(angle)*r) + up * (std::sin(angle)*r);
    };
    for (int j = 0; j < 10; ++j)
    {
        const double angle = Pi * (.5+j*.2);
        m.Tri(center, point(angle,radius*(j%2 ? .39 : 1.)), point(angle+Pi*.2,radius*(j%2 ? 1. : .39)), Chalk);
    }
    for (int j = 0; j < 40; ++j)
    {
        const double a = Pi*.05*j, b = Pi*.05*(j+1);
        const double r = radius*1.075;
        if (j%10 == 7) continue;
        m.Quad(point(a,r),point(b,r),point(b,r*.93),point(a,r*.93),Chalk);
    }
}

static void Handle(Mesh& m, Vec a, Vec b, Vec depth, double r, Color color)
{
    m.Tube(a,a+depth,r,color,7);
    m.Tube(a+depth,b+depth,r,color,7);
    m.Tube(b+depth,b,r,color,7);
}

static void Hatch(Mesh& m, Vec p, double radius, bool side=false)
{
    const Vec up{0,0,1};
    m.Tube(p,p+up*.043,radius,Crease,20);
    m.Tube(p+up*.041,p+up*.075,radius*.92,Olive,20,radius*.88);
    Handle(m,p+Vec{.061,-.071,.074},p+Vec{.061,.071,.074},{0,0,.043},.012,Green);
    m.Box(p+Vec{-.066,0,.106},{.117,.189,.069},Green);
    m.Box(p+Vec{-.002,0,.12},{.014,.147,.036},Glass);
    if (side) m.Box(p+Vec{0.,-radius,.054},{.168,.081,.067},ArmorGreen);
    else m.Box(p+Vec{-radius,0,.067},{.081,.191,.079},ArmorGreen);
}

static void Opening(Mesh& m, Vec p, double radius)
{
    // Recessed rubber seal and shadow behind the movable armored cover.
    m.Tube(p,p+Vec{0,0,.021},radius*1.024,Green,24);
    m.Tube(p+Vec{0,0,.021},p+Vec{0,0,.025},radius*.94,Crease,24);
    m.Tube(p+Vec{0,0,.025},p+Vec{0,0,.029},radius*.87,0x090b09,24);
    m.Tube(p+Vec{-.147,-radius,.067},p+Vec{.147,-radius,.067},.032,Green,12);
    for (int i=0;i<24;++i)
    {
        const Vec a=Direction(i*2.*Pi/24.), b=Direction((i+1)*2.*Pi/24.);
        const Vec top=p+Vec{0.,0.,.053};
        m.Quad(p+a*(radius*.995),p+b*(radius*.995),top+b*(radius*.97),top+a*(radius*.97),Green);
        m.Quad(top+a*(radius*.97),top+b*(radius*.97),top+b*(radius*.87),top+a*(radius*.87),ArmorGreen);
        m.Quad(top+a*(radius*.87),top+b*(radius*.87),p+b*(radius*.81),p+a*(radius*.81),Crease);
        if (i%3==0)
        {
            const Vec rivet=top+a*(radius*.92);
            m.Tube(rivet,rivet+Vec{0.,0.,.007},.011,Steel,6);
        }
    }
}

Mesh CrewHatch(double radius)
{
    Mesh m;
    Hatch(m,{0.,radius,-.021},radius,true);
    // Inset and grab bar are visible from the outside once the cover is open.
    m.Tube({0.,radius,-.043},{0.,radius,-.019},radius*.81,ArmorGreen,20);
    Handle(m,{-.089,radius,-.043},{.089,radius,-.043},{0.,0.,-.043},.015,Steel);
    return m;
}

static void Roll(Mesh& m, Vec c, double length, double r, Color color)
{
    const Vec axis{0,1,0};
    m.Tube(c-axis*(length*.5),c+axis*(length*.5),r,color,14);
    for (double s : {-1.,1.})
    {
        const Vec band = c + axis * (s*length*.295);
        m.Tube(band-axis*.027,band+axis*.027,r+.011,Leather,14);
        m.Box(band + Vec{0.,0.,r+.015},{.064,.067,.012},Steel);
        const Vec end = c + axis * (length*.5*s);
        m.Tube(end,end+axis*(s*.024),.89*r,Tint(color,.89),14,.71*r);
        m.Tube(end+axis*(s*.024),end+axis*(s*.032),.43*r,Tint(color,.82),14);
    }
}

static void FuelCan(Mesh& m, Vec p)
{
    m.Box(p,{.187,.329,.399},Green);
    m.Box(p+Vec{0,0,.18},{.199,.341,.039},Faded);
    m.Box(p-Vec{0,0,.177},{.199,.341,.039},Crease);
    Handle(m,p+Vec{0,-.128,.197},p+Vec{0,.046,.197},{0,0,.042},.018,Green);
    for (double side : {-1.,1.})
        m.Beam(p+Vec{-.095,-.124,.137*side},p+Vec{-.095,.124,-.137*side},.021,.021,Olive);
    m.Box(p,{.203,.048,.419},Leather);
}

Mesh BodyMesh()
{
    Mesh m;
    // Cast final-drive housing, sloped glacis and welded upper hull.
    m.Armor({{-2.58,2.41,.95,.438,.205},{-2.78,2.68,.96,.68,.115},
        {-2.79,2.67,.972,1.19,.065}}, Green);
    m.Tube({2.46,-.97,.876},{2.46,.97,.876},.425,ArmorGreen,24);
    m.Armor({{-2.78,2.806,1.281,1.105,.086},{-2.76,2.62,1.285,1.264,.064},
        {-2.646,2.156,1.28,1.69,.08},{-.88,2.089,1.267,1.739,.057}},ArmorGreen,.82,RingX);
    m.Box({2.781,0,1.131},{.126,1.91,.074},Olive);
    for (int i=-8; i<=8; ++i)
        m.Tube({2.781,.111*i,1.154},{2.781,.111*i,1.19},.021,Steel,6);
    m.Tube({.28,0,1.68},{.28,0,1.791},1.084,Crease,36,-1.,false);
    m.Tube({.28,0,1.74},{.28,0,1.797},1.04,Olive,36,-1.,false);
    for (int i=0;i<36;++i)
    {
        const Vec u=Direction(2.*Pi*i/36.),v=Direction(2.*Pi*(i+1)/36.);
        const Vec hub{RingX,0,1.797};
        m.Quad(hub+u*.802,hub+u*1.084,hub+v*1.084,hub+v*.802,Olive);
        m.Quad(hub+u*.802,hub+v*.802,hub+v*.802-Vec{0,0,.072},hub+u*.802-Vec{0,0,.072},Crease);
    }

    // Service deck. The slatted grilles remain legible from the high camera.
    for (double s : {-1.,1.})
    {
        const Vec side{0,s,0};
        m.Box({-.015,1.344*s,1.116},{5.59,.219,.065},Green);
        for (int i = -4; i < 5; ++i)
        {
            m.Box({i*.574,1.46*s,1.116},{.076,.033,.084},Olive);
            m.Tube({i*.574,1.448*s,1.119},{i*.574,1.489*s,1.119},.017,Steel,6);
        }
        m.Box({-1.762,s*.525,1.701},{1.542,.878,.054},Crease);
        for (int i = 0; i < 17; ++i)
        {
            const double x = -2.466+i*.087;
            m.Box({x,s*.526,1.746},{.051,.815,.063},i%3 == 0 ? Green : ArmorGreen);
        }
        for (double x : {-2.497,-2.021,-1.51,-1.037})
        {
            m.Box({x,s*.98,1.738},{.041,.115,.071},Green);
            m.Tube({x,s*.98,1.741},{x,s*.98,1.791},.015,Bright,6);
        }
        for (double x : {-2.433,-1.395})
        {
            m.Tube({x,s*1.119,1.66},{x,s*1.119,1.742},.108,Crease,16);
            m.Tube({x,s*1.119,1.727},{x,s*1.119,1.76},.091,Olive,16);
            m.Box({x,s*1.119,1.765},{.033,.166,.027},Faded);
        }
        // Headlamps with steel brush guards and paired towing eyes.
        const Vec light{2.491,s*1.055,1.516};
        m.Tube(light-Vec{.14,0,0},light,.096,Green,14);
        m.Tube(light,light+Vec{.009,0,0},.079,0xe0c693,14);
        Handle(m,light-side*.137-Vec{0,0,.137},light+side*.137-Vec{0,0,.137},{-.065,0,.276},.015,Green);
        Handle(m,{2.568,.664*s,.561},{2.568,.844*s,.561},{.231,0,-.071},.034,Steel);
        m.Box({-2.754,s*1.067,1.345},{.118,.19,.186},Crease);
        m.Tube({-2.792,s*1.067,1.361},{-2.839,s*1.067,1.361},.052,0xa13921,12);
        m.Box({-2.781,s*.688,.778},{.148,.25,.155},Green);
        Handle(m,{-2.769,.622*s,.757},{-2.769,.76*s,.757},{-.157,0,-.099},.034,Steel);
        Star(m,{.75,1.286*s,1.449},{-s,0,0},{0,0,1},.187);
        if (s<0.) Opening(m,{1.646,s*.563,1.726},.337);
        else Hatch(m,{1.646,s*.563,1.726},.337);
        Handle(m,{1.99,s*.956,1.739},{1.843,s*1.072,1.739},{0,0,.112},.024,Green);
        Handle(m,{-2.32,s*.992,1.727},{-2.141,s*.992,1.727},{0,0,.096},.023,Green);
        // Mud guards over the leading and trailing ends of the track.
        m.Beam({2.701,1.207*s,1.119},{2.935,1.207*s,.973},.5,.05,ArmorGreen);
        m.Beam({-2.695,1.207*s,1.119},{-2.92,1.207*s,.902},.5,.05,Green);
    }
    m.Ellipsoid({2.477,.627,1.43},{.174,.179,.168},Green);
    m.Box({-2.748,0,1.21},{.27,1.474,.316},Crease);
    for (int i = 0; i < 5; ++i) m.Box({-2.889,0,1.108+i*.061},{.053,1.42,.032},Green);
    m.Box({-2.716,0,1.545},{.443,2.043,.063},Green);
    Roll(m,{-2.71,.104,1.74},1.132,.173,Canvas);
    FuelCan(m,{-2.741,-.773,1.831});
    FuelCan(m,{-2.741,.843,1.823});
    for (int i=0; i<5; ++i)
    {
        m.Box({-1.59+.168*i,-1.327,1.391},{.152,.093,.329},Steel);
        m.Box({-1.59+.168*i,-1.385,1.391},{.077,.036,.316},Crease);
    }
    // Shovel and tow cable.
    m.Tube({-2.54,1.329,1.463},{-.67,1.329,1.463},.029,0x80522b,8);
    m.Ellipsoid({-.495,1.329,1.463},{.217,.046,.13},Steel);
    for (double z : {1.27,1.333}) m.Tube({-2.34,1.336,z},{.092,1.336,z},.021,Steel,8);
    return m;
}

Mesh TurretMesh()
{
    Mesh m;
    m.Cast({{0.,.978,.965,.037},{-.053,1.184,1.068,.116},{-.084,1.246,1.129,.274},
        {-.102,1.213,1.102,.658},{-.075,1.135,1.039,.801},{-.054,.994,.923,.897},
        {-.043,.867,.81,.921}}, Olive,36);
    m.Armor({{-1.541,-.589,.744,.338,.135},{-1.52,-.539,.791,.68,.107},
        {-1.404,-.545,.712,.815,.128}},Green);
    m.Box({-1.397,0,.634},{.341,1.592,.133},Green);
    for (double s : {-1.,1.})
    {
        Handle(m,{-.87,s*.771,.694},{-.292,s*1.056,.71},{0,s*.091,.069},.016,Green);
        Handle(m,{.551,s*.878,.748},{.687,s*.791,.722},{0,0,.098},.022,Green);
        m.Box({-1.522,s*.627,.652},{.132,.053,.4},Leather);
        m.Box({-1.591,s*.627,.643},{.032,.079,.074},Steel);
        m.Ellipsoid({-.975,s*.8,.56},{.271,.144,.219},Canvas,12,7,-s*.3);
        m.Box({-1.004,s*.89,.56},{.038,.17,.388},Leather,-s*.3);
    }
    Roll(m,{-1.356,0,.887},1.52,.147,0x77764d);
    constexpr double vision=CupolaHeight-TurretBase;
    // Leave the rim open around the crewman and shade the recessed interior.
    m.Tube({-.331,.362,.89},{-.331,.362,vision+.038},.414,Green,40,-1.,false);
    m.Tube({-.331,.362,.905},{-.331,.362,.956},.445,Crease,40,.432,false);
    const Vec rim={-.331,.362,vision};
    for(int j=0;j<40;++j)
    {
        const double a=2.*Pi*j/40.,b=2.*Pi*(j+1)/40.;
        const auto x=[&](double angle,double rad,double h){return rim+Direction(angle)*rad+Vec{0,0,h};};
        m.Quad(x(a,.343,.043),x(a,.363,.044),x(b,.363,.044),x(b,.343,.043),0x373521);
        m.Quad(x(a,.363,.044),x(a,.414,.038),x(b,.414,.038),x(b,.363,.044),j%3==1?0x757847:0x717744);
        m.Quad(x(a,.336,-.152),x(a,.343,.043),x(b,.343,.043),x(b,.336,-.152),0x1d2117);
        m.Quad(x(a,.414,-.128),x(a,.432,-.126),x(b,.432,-.126),x(b,.414,-.128),0x46442c);
        if(j%4==0)m.Tube(x(a,.37,.043),x(a,.37,.048),.0096,0x706648,6);
    }
    m.Tube({-.331,.362,.933},{-.331,.362,.936},.353,0x0b0c09,40);
    for (int i=0; i<6; ++i)
    {
        const double a = i*2.*Pi/6.;
        const Vec p = Vec{-.331,.362,vision} + Direction(a)*.409;
        m.Box(p,{.041,.269,.077},Crease,a);
        m.Box(p+Direction(a)*.016,{.026,.235,.059},Glass,a);
        m.Box(p+Vec{0,0,.045},{.054,.295,.029},Faded,a);
    }

    m.Tube({-.494,.749,CupolaHinge},{-.167,.749,CupolaHinge},.049,ArmorGreen);
    Opening(m,{-.034,-.477,.902},.324);
    Star(m,{.451,-.035,.924},{0,1,0},{-1,0,0},.312);
    m.Tube({-.781,.739,.736},{-.781,.739,1.041},.067,Green,10);
    m.Tube({-.781,.739,1.033},{-1.062,.747,2.739},.012,Steel,6,.006);
    return m;
}

Mesh Pintle()
{
    Mesh m;
    m.Tube({0,0,-.644},{0,0,-.081},.050,Green,22);
    m.Tube({0,0,-.226},{0,0,-.106},.069,ArmorGreen,20,.066);
    for(double h:{-.234,-.127})
    {
        m.Tube({0,0,h},{0,0,h+.019},.073,Crease,22);
        m.Tube({0,0,h+.014},{0,0,h+.020},.074,Faded,22);
    }
    m.Tube({-.039,.06,-.186},{-.045,.107,-.204},.011,0x424132,10);
    m.Tube({-.049,.084,-.196},{-.137,.124,-.196},.012,Steel,12,.015);
    m.Box({0,0,-.109},{.112,.199,.056},Green);
    for(int s:{-1,1})
    {
        m.Box({0,s*.087,-.052},{.101,.027,.125},Green);
        m.Tube({0,s*.074,0},{0,s*.10,0},.051,Green,18);
        m.Tube({0,s*.10,0},{0,s*.108,0},.033,Crease,16);
        m.Tube({0,s*.106,0},{0,s*.117,0},.022,0x878264,8);
        m.Tube({0,s*.117,0},{0,s*.12,0},.01,Steel,10);
        m.Beam({-.036,s*.094,-.092},{-.111,s*.09,-.074},.017,.018,Green);
    }
    return m;
}

Mesh RoofReceiver()
{
    Mesh m;
    constexpr Color Blue=0x383b38, Lip=0x595c53, Gunmetal=0x292d2b, Oil=0x171a17;
    // Flanges, shoulders and worn edges break up a flat silhouette at hand level.
    m.Box({-.038,0,0},{.531,.125,.132},Blue);
    m.Box({-.032,0,-.005},{.495,.134,.116},Steel);
    m.Box({-.006,0,.072},{.396,.151,.026},Gunmetal);
    m.Box({.008,0,.087},{.329,.134,.009},Blue);
    m.Box({-.235,0,.067},{.085,.128,.019},Gunmetal);
    m.Box({.192,0,.058},{.073,.142,.018},Black);
    m.Tube({.158,-.081,.076},{.158,.081,.076},.015,Lip,14);
    for(double k:{-.065,-.025,.025,.065})m.Tube({.158,k-.011,.076},{.158,k+.011,.076},.017,Blue,14);
    m.Box({-.01,-.211,-.057},{.265,.226,.194},Green);
    m.Box({-.01,-.211,.038},{.272,.24,.022},Faded);
    m.Box({-.01,-.211,-.146},{.268,.233,.013},Crease);
    m.Box({-.145,-.211,-.054},{.015,.171,.048},ArmorGreen);
    Handle(m,{-.148,-.263,-.048},{-.148,-.159,-.048},{-.018,0.,-.01},.007,Crease);
    for(double x:{-.109,.093})
    {
        m.Box({x,-.325,-.055},{.021,.009,.175},ArmorGreen);
        m.Box({x,-.333,.018},{.03,.013,.044},Crease);
        m.Tube({x-.019,-.337,.029},{x+.019,-.337,.029},.007,Lip,10);
    }
    m.Box({-.01,-.193,-.165},{.289,.256,.02},ArmorGreen);
    m.Beam({0.,-.074,-.109},{0.,-.199,-.171},.062,.018,Crease);
    // Linked cartridges emerge through the slot in the ammunition can.
    m.Box({-.045,-.188,.061},{.161,.086,.028},Crease);
    m.Box({-.045,-.184,.078},{.142,.059,.018},Black);
    for (int i=0;i<6;++i)
    {
        const double y=-.186+i*.022;
        const double z=.088+.014*std::sin(i*.98);
        m.Tube({-.107,y,z},{-.034,y,z},.0094,0xa58039,12,.0087);
        m.Tube({-.034,y,z},{-.028,y,z},.0087,0xb89548,10,.0066);
        m.Tube({-.028,y,z},{-.015,y,z},.0066,0xa48039,10);
        m.Tube({-.015,y,z},{.024,y,z},.0063,0x885127,10,.0008);
        m.Tube({-.111,y,z},{-.108,y,z},.0097,0xc29a51,12);
        m.Tube({-.112,y,z},{-.111,y,z},.0033,0x81613a,10);
        for (double x:{-.092,-.058})
        {
            m.Tube({x,y,z},{x+.013,y,z},.0107,Steel,12);
            if (i<5)
                m.Beam({x+.006,y,z},{x+.006,y+.022,.088+.014*std::sin((i+1)*.98)},.012,.012,Black);
        }
    }
    // A matte jacket with staggered recessed dots reads as vented metal at
    // viewing distance. Keep the muzzle position identical to the old asset.
    m.Tube({.207,0,0},{.568,0,0},.043,Gunmetal,28,.039);
    const Vec X{1.,0.,0.};
    for(double k:{.224,.237,.526,.551})
        m.Tube({k,0,0},{k+.014,0,0},k<.5?.05:.046,Blue,24);
    for(int row=0;row<10;++row)
    {
        double phi=row*Pi*.2;
        const Vec Dir{0.,std::cos(phi),std::sin(phi)};
        for(int j=0;j<8;++j)
        {
            double x=.268+.032*j+.016*(row%2);
            Vec c=X*x+Dir*(.043-(x-.207)*.0111);
            m.Tube(c-Dir*.0045,c+Dir*.0007,.0124,Steel,12);
            m.Tube(c-Dir*.003,c+Dir*.0011,.0104,0x090c0b,12);
        }
    }
    m.Tube({.551,0,0},{1.221,0,0},.023,Blue,20,.018);
    m.Tube({1.179,0,0},{1.221,0,0},.023,Gunmetal,18);
    m.Tube({1.213,0,0},{1.222,0,0},.023,Lip,18);
    m.Tube({1.221,0,0},{1.223,0,0},.015,0x090a08,18);
    // Leave a visible opening around the fingers. Keep the grip sockets fixed.
    m.Box({-.297,0,-.006},{.032,.145,.138},Gunmetal);
    m.Tube({-.318,0,-.042},{-.362,0,-.042},.029,Blue,20,.027);
    m.Tube({-.354,0,-.042},{-.363,0,-.042},.024,Oil,20);
    m.Box({-.336,0,.017},{.044,.041,.044},Blue);
    m.Tube({-.36,-.02,.019},{-.36,.02,.019},.017,Steel,12);
    for(int s:{-1,1})
    {
        const double y=s*.091;
        m.Tube({-.356,y,-.097},{-.356,y,.039},.022,Leather,20,.021);
        for(double z:{-.097,.034})
        {
            m.Tube({-.356,y,z},{-.356,y,z+.009},.025,Gunmetal,18);
            m.Tube({-.356,y,z+.009},{-.356,y,z+.011},.025,Lip,18);
        }
        for(double z:{-.102,.052})
        {
            m.Beam({-.296,s*.044,z*.71},{-.354,y,z},.035,.018,Blue);
            m.Tube({-.356,y,z-.01},{-.356,y,z+.01},.024,Gunmetal,16);
            m.Tube({-.356,y,z+.008},{-.356,y,z+.014},.011,Lip,8);
        }
        m.Box({-.027,s*.067,.049},{.49,.006,.008},Lip);
        m.Box({-.016,s*.067,-.054},{.476,.008,.011},Gunmetal);
        m.Box({-.108,s*.068,-.004},{.267,.005,.023},Oil);
        for(int k=0;k<8;++k)
        {
            const double x=-.256+.063*k;
            m.Tube({x,s*.066,.031},{x,s*.071,.031},.0068,Gunmetal,12);
            m.Tube({x,s*.07,.031},{x,s*.073,.031},.0049,Lip,12,.0036);
            if(k<3||k>5)m.Tube({x,s*.066,-.035},{x,s*.071,-.035},.0055,Lip,10);
        }
        m.Box({-.142,s*.057,.119},{.059,.012,.054},Steel);
        m.Box({.538,s*.018,.118},{.033,.006,.136},Black);
    }
    m.Tube({-.191,.066,-.005},{-.191,.139,-.005},.009,Lip,14);
    m.Tube({-.191,.084,-.005},{-.191,.154,-.005},.016,Gunmetal,14,.018);
    m.Tube({-.191,.148,-.005},{-.191,.157,-.005},.019,Blue,14);
    // Open rear leaf and hooded front post. The notch leaves room to see
    // the impact of a burst beyond the end of the barrel.
    m.Box({-.143,0,.132},{.024,.115,.023},Steel);
    // Eye at (-.618,0,.184). The tip sits just below the line through
    // the centre of the group at 55 m, leaving the target visible.
    m.Box({.538,0,.145},{.011,.005,.042},Black);
    m.Box({.538,0,.173},{.011,.0028,.014},Steel);
    m.Box({.538,0,.112},{.04,.043,.033},Black);
    return m;
}

Mesh CommanderHatch()
{
    Mesh m;
    Hatch(m,{0,-.387,-.035},.405);
    m.Tube({-.164,0.,.008},{.164,0.,.008},.056,Crease);
    m.Tube({0.,-.387,-.05},{0.,-.387,-.032},.346,0x8c8c72,24);
    Handle(m,{-.159,-.39,-.05},{.164,-.39,-.05},{0,0,-.057},.016,Steel);
    return m;
}

Mesh Observer()
{
    Mesh m;
    constexpr Color coat=0x857447, helmet=0x636139, trim=0x51412d, skin=0xab7850;
    m.Cast({{0.,.12,.17,0.},{0.,.155,.196,.204},{.016,.165,.228,.369},{.014,.111,.15,.434}},coat,14);
    m.Ellipsoid({.033,0.,.495},{.084,.082,.123},skin);
    m.Ellipsoid({.046,0.,.585},{.109,.104,.149},skin);
    m.Ellipsoid({.022,0.,.692},{.157,.149,.114},helmet,16,7);
    m.Tube({.022,0.,.639},{.022,0.,.68},.179,helmet,16,.154);
    for (int s : {-1,1})
    {
        m.Ellipsoid({.013,.11*s,.586},{.079,.044,.079},trim);
        m.Beam({-.068,.141*s,.192},{.066,.166*s,.411},.072,.052,trim);
        m.Beam({.041,.188*s,.38},{.21,.263*s,.218},.139,.122,coat);
        m.Beam({.21,.263*s,.218},{.269,.108*s,.525},.12,.115,coat);
        m.Ellipsoid({.25,.091*s,.551},{.058,.046,.072},skin,8,5);
        m.Tube({.151,.051*s,.604},{.349,.064*s,.604},.038,Black,12,.053);
        m.Tube({.349,.064*s,.604},{.352,.064*s,.604},.046,Glass,11);
    }
    m.Box({.23,0.,.60},{.067,.114,.048},Black);
    return m;
}

Mesh FallenObserver(double time,int variation)
{
    // All joints live in the raised hatch frame, so the final pose stays
    // with the turret through turns, hills and suspension movement.
    Mesh body;
    constexpr Color coat=0x857447, helmet=0x636139, trim=0x51412d, skin=0xab7850;
    const double drop=Smooth(.07,.73,time), release=Smooth(.03,.43,time);
    const double settle=Smooth(.64,1.02,time);
    const double jolt=std::sin(Pi*Smooth(0.,.21,time));
    const double bounce=.092*std::sin(Pi*settle);
    const double yaw=(variation==1?-1.34:variation==2?.65:-.42)*drop;
    const double bend=(variation==1?1.31:variation==2?1.46:1.22)*drop-.157*jolt-bounce;
    const Vec forward=Direction(yaw,-bend), right=Direction(yaw).Right(), up=Cross(forward,right);
    const Vec hips{.014*drop,0.,.158*drop-.022*settle+.026*jolt};
    const auto joint=[&](double x,double y,double z){ return hips+forward*x+right*y+up*z; };
    body.Tube(joint(0,0,-.11),joint(0,0,.163),.163,coat,12,.191);
    body.Tube(joint(0,0,.14),joint(.014,0,.363),.173,coat,14,.218);
    body.Ellipsoid(joint(.01,0,.351),{.144,.225,.112},coat,12,6,yaw);
    const Vec neck=joint(.028,0,.47);
    const double nod=std::min(1.96,bend+.44*release-.11*jolt);
    const Vec face=Direction(yaw,nod*-1.), crown=Cross(face,right);
    const Vec head=neck+crown*.117+face*.016;
    body.Ellipsoid(neck,{.089,.084,.111},skin);
    body.Ellipsoid(head,{.115,.104,.129},skin,12,7,yaw);
    body.Ellipsoid(head+crown*.101-face*.021,{.15,.144,.126},helmet,15,8,yaw);
    body.Tube(head+crown*.054-face*.019,head+crown*.095-face*.019,.179,helmet,16,.154);
    const double slip=Smooth(.04,.38,time);
    const Vec glasses=joint(.228,0,.598)*(1.-slip)+Vec{.457,-.264,-.044+.054*std::sin(15.*time)*(1.-settle)}*slip;
    const Vec barrel=Direction(yaw-.38*slip,-.31*slip);
    for (double s:{-1.,1.})
    {
        body.Ellipsoid(head+right*(s*.111),{.064,.047,.077},trim);
        body.Beam(joint(-.068,.141*s,.192),joint(.066,.166*s,.411),.072,.052,trim);
        const Vec shoulder=joint(.041,.188*s,.38);
        const double loose=Smooth(s>0.?.115:.026,s>0.?.82:.67,time);
        const Vec elbow=shoulder+forward*(.169*(1.-loose))+right*(.075*s)+
            up*(-.162*(1.-loose))+Vec{.068,s*.123,-.114}*loose;
        const Vec glove=joint(.25,.091*s,.551)*(1.-loose)+
            (elbow+Vec{.224,s*.065,-.107+.042*std::sin(15.*time)*(1.-settle)})*loose;
        body.Beam(shoulder,elbow,.139,.122,coat);
        body.Beam(elbow,glove,.12,.115,coat);
        body.Ellipsoid(elbow,{.074,.077,.077},coat);
        body.Ellipsoid(glove,{.069,.049,.058},skin,8,5);
        const Vec lens=glasses+right*(s*.058);
        body.Tube(lens-barrel*.078,lens+barrel*.122,.038,Black,12,.053);
        body.Tube(lens+barrel*.122,lens+barrel*.125,.046,Glass,12);
        body.Tube(neck+right*(s*.091),lens,.0064,Leather,6);
    }
    body.Box(glasses,{.067,.114,.048},Black,yaw);
    const double stain=Smooth(.03,.23,time);
    if (stain>.001)
    {
        body.Ellipsoid(joint(-.156,-.08,.283),{.032*stain,.092*stain,.052*stain},0x651917,10,6,yaw);
        Random scatter{uint32_t(4137+variation)};
        for (int i=0;i<24;++i)
        {
            const double a=scatter.Range(-2.61,.62);
            const double r=scatter.Range(.014,.038)*stain;
            const Vec dot=Direction(a)*scatter.Range(.319,.386)+Vec{0,0,.099};
            body.Ellipsoid(dot,{1.37*r,r,.006},i%3?0x561815:0x852620,7,3,a);
        }
    }
    return body;
}

Mesh MantletMesh()
{
    Mesh m;
    m.Box({-.041,0,-.043},{.326,1.367,.469},Green);
    m.Tube({.043,-.65,-.036},{.043,.65,-.036},.272,Olive,24);
    m.Tube({.144,0,0},{.403,0,0},.214,Green,24,.17);
    m.Tube({.385,0,0},{.442,0,0},.175,Olive,24);
    for (double y : {-.54,-.35,.35,.54})
        for (double z : {-.146,.09}) m.Tube({.24,y,z},{.313,y,z},.026,Green,6);
    m.Tube({.197,.397,-.012},{.484,.397,-.012},.036,Steel,9);
    m.Tube({.215,-.384,-.014},{.343,-.384,-.014},.057,Crease,12);
    return m;
}

Mesh GunMesh()
{
    Mesh m;
    m.Tube({.049,0,0},{.624,0,0},.137,Green,24,.119);
    m.Tube({.607,0,0},{.684,0,0},.124,Olive,24,.094);
    m.Tube({.677,0,0},{Barrel,0,0},.092,ArmorGreen,24,.066);
    m.Tube({Barrel-.049,0,0},{Barrel,0,0},.07,Green,24);
    m.Tube({Barrel,0,0},{Barrel+.005,0,0},.045,Black,24);
    return m;
}
}
