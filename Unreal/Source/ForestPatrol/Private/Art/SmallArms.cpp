#include "Art/AmbushArt.h"

namespace Patrol::Art
{
namespace Arms
{
constexpr Color Black=0x1f2421, Ring=0x504f3e, Sight=0x262923, Edge=0x898772;
constexpr Color Green=0x797449, Tan=0xa4935b, Olive=0x615f39, Walnut=0x724925;
constexpr Color Gunmetal=0x424843, Bolt=0x606663, Brass=0xc19a54;

void SightPost(Mesh& m,Vec p,double h,double r)
{
    m.Tube(p-Vec{0,0,h},p-Vec{0,0,.007},r,Sight,8);
    m.Tube(p-Vec{0,0,.007},p,r,Sight,8,.00069);
    m.Box(p-Vec{.0009,0,.0036},{.001,.0009,.0044},0xcbb783);
}

void Launcher(Mesh& m)
{
    // Sheet-steel shield with a real cut-through vision slot. The tube
    // lies to the shooter's right, below both open iron sights.
    const Vec center{0.,.109,-.086};
    auto collar=[&](double x,double w,double r,Color c)
    {
        m.Tube(center+Vec{x},center+Vec{x+w},r,c,24);
    };
    collar(-.55,1.56,.053,Green);
    for (double x:{-.495,-.24,-.06,.148,.31,.528,.736,.959})
    {
        collar(x,.018,.0584,Ring);
        collar(x+.001,.002,.0592,Edge);
        m.Box(center+Vec{x,.0,.056},{.023,.012,.019},Olive);
    }
    collar(.984,.037,.061,Olive);
    collar(1.021,.006,.059,Edge);
    collar(1.027,.001,.047,Black);
    // Heat guard, hinge, conduit and wooden grips.
    m.Tube({-.26,.064,-.12},{.82,.064,-.12},.009,Ring,8);
    m.Tube({.17,.10,-.113},{.176,.117,-.278},.027,Walnut,10,.031);
    m.Box({.195,.11,-.157},{.154,.052,.056},Ring);
    m.Box({.21,.11,-.208},{.066,.024,.008},Gunmetal);
    m.Tube({.463,.102,-.122},{.494,.098,-.243},.023,Walnut,10,.032);
    m.Box({.318,.116,-.139},{.19,.047,.038},Olive);
    m.Box({.10,.092,-.028},{.12,.028,.024},Olive);
    m.Box({.118,.093,-.011},{.056,.024,.01},Edge);
    // The sight frame consists of four flanged plates, never a solid
    // sheet behind a painted-on sight.
    auto plate=[&](double l,double r,double b,double t,Color c,double x=.49,double thick=.009)
    {
        m.Box({x,(l+r)*.5,(t+b)*.5},{thick,r-l,t-b},c);
    };
    plate(-.154,.23,.075,.121,Tan);
    plate(-.154,.23,-.226,-.061,Green);
    plate(-.154,-.087,-.061,.075,Tan);
    plate(.087,.23,-.061,.075,Tan);
    for (double edge:{-.154,.23}) plate(edge-.003,edge+.003,-.22,.121,Olive,.482,.017);
    for (double edge:{-.226,.121}) plate(-.154,.23,edge-.003,edge+.003,Olive,.482,.018);
    for (double side:{-1.,1.})
    {
        const double v=side*.089;
        plate(v-.005,v+.005,-.071,.082,Ring,.481,.013);
        for (double h:{-.07,.081}) plate(-.092,.092,h-.005,h+.005,Ring,.482,.012);
        for (double h:{-.055,.066})
        {
            plate(v-.013,v+.013,h-.01,h+.01,Olive,.478,.009);
            m.Tube({.466,v,h},{.476,v,h},.0047,Edge,6);
        }
    }
    for (double y:{-.135,.211}) for (double z:{-.208,-.118,-.013,.102})
    {
        m.Tube({.479,y,z},{.487,y,z},.006,Olive,7);
        m.Tube({.475,y,z},{.482,y,z},.0037,Edge,6);
    }
    m.Box({.482,-.041,-.17},{.016,.151,.042},Olive);
    m.Box({.467,-.039,-.169},{.018,.076,.015},Edge);
    for (int i=0;i<9;++i)
        m.Box({.483,-.114+i*.007,-.108},{.004,.003,.016},0xc6b681);
    m.Beam({.71,.074,-.063},{.71,0,-.056},.017,.022,Gunmetal);
    m.Box({.71,0,-.046},{.018,.066,.013},Gunmetal);
    SightPost(m,{.71,0,.0005},.04,.0028);
    for (double s:{-1.,1.})
    {
        m.Box({.71,.031*s,-.021},{.009,.003,.044},Sight);
        for (int i=0;i<3;++i) m.Box({.708,s*.026,-.01*(i+1)},{.004,i==1?.014:.01,.0014},Black);
    }
    m.Beam({.242,.083,-.061},{.242,0,-.042},.019,.019,Olive);
    m.Box({.242,0,-.027},{.014,.031,.022},Black);
    for (double s:{-1.,1.}) m.Beam({.244,.014*s,-.022},{.244,.0068*s,-.001},.005,.008,Black);
}

void Rifle(Mesh& m)
{
    // Oiled walnut handguard, blued steel receiver and open V-notch.
    m.Beam({-.142,0,-.164},{.192,0,-.098},.061,.122,Walnut);
    m.Beam({.087,0,-.108},{.335,0,-.068},.052,.058,0x80502e);
    m.Beam({.236,0,-.068},{.831,0,-.057},.055,.052,Walnut);
    m.Tube({.385,0,-.039},{.818,0,-.039},.027,0x885934,14,.021);
    m.Tube({.331,0,-.038},{.996,0,-.038},.013,Gunmetal,16,.01);
    for (double s:{-1.,1.})
        for (int i=0;i<6;++i) m.Beam({.312+.064*i,s*.0276,-.069+.004*std::sin(i)},
            {.405+.062*i,s*.0276,-.068+.005*std::sin(i+.8)},.0009,.0013,0x5b3824);
    m.Tube({.18,0,-.042},{.418,0,-.04},.022,Black,14);
    m.Tube({.198,0,-.04},{.383,0,-.04},.018,Bolt,12);
    m.Box({.338,0,-.068},{.134,.062,.035},Gunmetal);
    m.Box({.333,0,-.097},{.093,.048,.035},Black);
    m.Beam({.258,0,-.089},{.246,0,-.117},.006,.008,Gunmetal);
    for (double x:{.222,.285}) m.Box({x,0,-.11},{.008,.013,.04},Black);
    m.Box({.253,0,-.13},{.066,.013,.009},Black);
    for (double x:{.374,.628,.798,.828})
    {
        m.Tube({x,0,-.046},{x+.019,0,-.046},.031,Gunmetal,12);
        m.Box({x+.009,0,-.081},{.023,.052,.015},Black);
        m.Tube({x+.01,-.032,-.074},{x+.01,.032,-.074},.005,Edge,8);
    }
    m.Box({.345,0,-.022},{.121,.033,.016},Black);
    m.Box({.32,0,-.015},{.039,.037,.014},Gunmetal);
    for (int i=0;i<7;++i) m.Box({.346+i*.008,0,-.012},{.002,.024,.002},Edge);
    for (double s:{-1.,1.})
    {
        m.Beam({.298,.013*s,-.0035},{.298,.0021*s,-.006},.008,.006,Black);
        m.Box({.308,s*.015,-.013},{.029,.006,.018},Black);
    }
    m.Box({.914,0,-.023},{.041,.021,.017},Gunmetal);
    SightPost(m,{.914,0,.0006},.016,.0024);
    for (int i=0;i<18;++i)
    {
        const auto point=[](int n){ const double a=(-.22+1.44*n/18.)*Pi;
            return Vec{.914,std::cos(a)*.018,.018*std::sin(a)-.0065}; };
        m.Tube(point(i),point(i+1),.0012,Black,6);
    }
    m.Tube({.755,0,-.073},{.959,0,-.073},.0046,Gunmetal,8);
    m.Tube({.627,-.034,-.06},{.627,.034,-.06},.0046,Edge,8);
    m.Beam({.62,-.038,-.061},{.29,-.063,-.17},.016,.006,0x533923);
    m.Beam({.29,-.063,-.17},{-.018,-.034,-.152},.016,.006,0x533923);
}

void Mine(Mesh& m,bool covered)
{
    m.Tube({0,0,-.045},{0,0,.026},.158,Olive,24,.157);
    m.Tube({0,0,.022},{0,0,.038},.159,Green,24,.144);
    m.Tube({0,0,.036},{0,0,.041},.133,Ring,24);
    m.Tube({0,0,.041},{0,0,.048},.123,Green,24,.106);
    m.Tube({0,0,.048},{0,0,.055},.04,Olive,16);
    m.Tube({0,0,.055},{0,0,.061},.03,Gunmetal,10);
    m.Box({0,0,.061},{.039,.006,.004},Black);
    for (int i=0;i<9;++i)
    {
        const Vec p=Direction(i*2.*Pi/9.)*.137;
        m.Tube(p+Vec{0,0,.038},p+Vec{0,0,.041},.0053,Ring,6);
    }
    if (covered)
    {
        Random r{329};
        for (int i=0;i<26;++i)
        {
            const Vec p=Direction(i*2.*Pi/26.)*r.Range(.098,.177);
            m.Ellipsoid(p+Vec{0,0,.029},{.059,.037,r.Range(.012,.036)},Tint(0x775c39,r.Range(.73,1.19)),6,4,r.Range(0.,Pi));
        }
    }
    else
    {
        for (int i=0;i<5;++i)
            m.Box({-.073,.018-i*.009,.049},{.014,.004,.001},0xddc37d);
        for (double s:{-1.,1.}) m.Box({.171,s*.045,0},{.055,.011,.013},Ring);
        m.Box({.193,0,0},{.012,.104,.014},Edge);
    }
}
void USWeapon(Mesh& m,bool automatic)
{
    const double rear=automatic?.208:.442, front=automatic?.762:.653;
    const double width=automatic?.058:.038;
    const double tall=automatic?.061:.036;
    const double end=automatic?.513:.662;
    m.Box({(rear+end)*.5,0.,-.016-tall*.5},{end-rear,width,tall},Gunmetal);
    m.Box({(rear+end)*.5,0.,-.015},{end-rear,.75*width,.009},Bolt);
    for (double s:{-1.,1.})
    {
        m.Box({rear+.017,s*.011,-.0045},{.012,.01,.014},Black);
        m.Box({rear+.014,s*.011,.002},{.014,.01,.002},Edge);
        for (int i=0;i<8;++i)
            m.Box({rear+.043+i*.004,s*(width*.5+.0004),-.032},{.002,.002,.024},Black);
    }
    SightPost(m,{front,0.,0.},automatic?.052:.019,automatic?.0036:.0027);
    const double grip=automatic?.288:.492;
    m.Beam({grip,0.,-.046},{grip-.043,0.,-.177},.043,.059,Walnut);
    m.Box({grip+.041,0.,-.104},{.073,.014,.009},Gunmetal);
    m.Beam({grip+.069,0.,-.105},{grip+.078,0.,-.046},.009,.013,Black);
    m.Tube({grip+.043,0.,-.059},{grip+.036,0.,-.091},.0045,Bolt,8);
    for (double s:{-1.,1.}) for (int i=0;i<2;++i)
        m.Tube({grip-.026*i,s*.02,-.083-i*.069},{grip-.026*i,s*.023,-.083-i*.069},.0045,Black,8);
    if (automatic)
    {
        m.Beam({.231,0.,-.074},{-.082,0.,-.165},.064,.083,Walnut);
        m.Tube({.48,0.,-.044},{.791,0.,-.044},.016,Black,14);
        m.Tube({.753,0.,-.044},{.815,0.,-.044},.021,Gunmetal,14);
        m.Box({.586,0.,-.082},{.19,.053,.054},Walnut);
        m.Box({.418,0.,-.168},{.056,.039,.228},Black);
        m.Box({.417,0.,-.277},{.062,.044,.015},Bolt);
        m.Tube({.294,.025,-.051},{.294,.064,-.051},.009,Bolt,8);
        m.Box({.345,.029,-.035},{.084,.005,.027},Black);
        for (int i=0;i<8;++i) m.Tube({.504+.011*i,0.,-.044},{.509+.011*i,0.,-.044},.023,Gunmetal,12);
    }
    else
    {
        m.Box({.56,0.,-.059},{.179,.032,.019},Black);
        m.Box({.561,0.,-.018},{.052,.027,.012},Black);
        m.Tube({.535,0.,-.018},{.589,0.,-.018},.009,Bolt,10);
        m.Box({.455,0.,-.179},{.067,.041,.011},Black);
        m.Box({.425,0.,-.049},{.025,.018,.022},Bolt);
        m.Box({.487,-.022,-.054},{.059,.009,.008},Bolt);
    }
}
void MP40(Mesh& m)
{
    // A blued tubular receiver, folding wire stock and long, straight
    // magazine keep the silhouette distinct from the wooden Thompson.
    constexpr Color steel=0x343d39, worn=0x68736b, bakelite=0x4d3727;
    const auto barrel=[&](double a,double b,double r,Color c) {
        m.Tube({a,0.,-.054},{b,0.,-.054},r,c,18);
    };
    barrel(.168,.508,.028,steel);
    barrel(.146,.177,.031,Black);
    barrel(.185,.193,.029,worn);
    barrel(.482,.552,.024,Black);
    barrel(.545,.743,.014,steel);
    barrel(.731,.751,.0175,Black);
    barrel(.752,.768,.014,worn);
    barrel(.768,.769,.009,Black);
    m.Box({.639,0.,-.072},{.181,.011,.012},Bolt);
    m.Box({.328,0.,-.09},{.246,.049,.034},bakelite);
    m.Box({.427,0.,-.102},{.057,.045,.101},steel);
    m.Beam({.429,0.,-.141},{.418,0.,-.334},.036,.043,Black);
    m.Box({.418,0.,-.334},{.049,.039,.01},steel);
    m.Box({.307,0.,-.127},{.078,.013,.007},Black);
    m.Beam({.343,0.,-.127},{.347,0.,-.09},.008,.008,Black);
    m.Tube({.308,0.,-.09},{.298,0.,-.119},.004,worn,7);
    m.Beam({.274,0.,-.079},{.244,0.,-.187},.041,.052,bakelite);
    m.Tube({.222,-.034,-.084},{.222,.034,-.084},.027,Black,16);
    m.Tube({.364,-.024,-.059},{.364,-.064,-.055},.009,Black,12);
    m.Box({.362,-.027,-.052},{.119,.005,.008},Black);
    for (double side:{-1.,1.})
    {
        m.Tube({.222,side*.029,-.089},{-.073,side*.022,-.127},.008,steel);
        m.Beam({-.073,side*.022,-.127},{-.089,side*.022,-.204},.01,.012,steel);
        m.Box({.238,side*.012,-.012},{.014,.014,.029},Black);
        m.Box({.241,side*.012,.002},{.014,.014,.002},worn);
        m.Box({.294,side*.024,-.036},{.14,.006,.012},steel);
        for (int i=0;i<7;++i) m.Box({.497+i*.005,.022*side,-.055},{.002,.003,.017},worn);
        for (int i=0;i<8;++i) m.Box({.422,side*.0185,-.184-.016*i},{.004,.001,.008},steel);
    }
    m.Box({.238,0.,-.022},{.018,.035,.026},steel);
    m.Box({.708,0.,-.032},{.042,.026,.024},Black);
    SightPost(m,{.708,0.,0.},.034,.0034);
    m.Tube({.702,0.,-.002},{.715,0.,-.002},.021,Black,24,.021,false);
    for (int i=0;i<24;++i)
    {
        const double a=i*Pi/12.,b=(i+1)*Pi/12.;
        m.Tube({.702,.021*std::sin(a),-.002+.021*std::cos(a)},
               {.702,.021*std::sin(b),-.002+.021*std::cos(b)},.0018,steel,6);
    }
}
Vec Rotate(Vec p,const Pose& pose)
{
    const Vec f=Direction(pose.yaw,pose.pitch), r=Direction(pose.yaw).Right(), u=Cross(f,r);
    return pose.p+(f*p.x+r*(p.y*std::cos(pose.roll)+p.z*std::sin(pose.roll))+
        u*(p.z*std::cos(pose.roll)-p.y*std::sin(pose.roll)))*pose.scale;
}
}

Mesh Equipment(Ambush::Kit item)
{
    Mesh m;
    if (item==Ambush::Kit::Launcher) Arms::Launcher(m);
    else if (item==Ambush::Kit::Rifle) Arms::Rifle(m);
    else if (item==Ambush::Kit::MP40) Arms::MP40(m);
    else if (Ambush::Firearm(item)) Arms::USWeapon(m,item==Ambush::Kit::Thompson);
    else Arms::Mine(m,false);
    return m;
}
Mesh BuriedMine()
{
    Mesh m;
    Arms::Mine(m,true);
    return m;
}

void Glove(Mesh& m,Vec elbow,Vec hand,double side,bool grasp,Color sleeve)
{
    const Vec axis=Unit(hand-elbow);
    const Vec wrist=hand-axis*.085;
    const Vec up{0,0,1};
    constexpr Color hide=0x654933, palm=0x523b2a, seam=0x907359;
    // A folded wool cuff and a tapered leather gauntlet. Thumb and
    // knuckles wrap around the handle on the inside of each hand.
    m.Tube(elbow,wrist,.087,sleeve,12,.056);
    for (int i=0;i<4;++i)
    {
        const double t=.22+.162*i;
        const Vec p=elbow+(wrist-elbow)*t+Vec{0.,side*.003*std::sin(i*1.6),.003*std::cos(i)};
        m.Tube(p,p+axis*.025,.091-.007*i,Tint(sleeve,1.06),12,.081-.006*i);
    }
    m.Tube(wrist-axis*.047,wrist-axis*.003,.069,Tint(sleeve,.73),12,.061);
    m.Tube(wrist-axis*.003,wrist+axis*.023,.057,palm,12,.042);
    m.Tube(wrist+axis*.003,wrist+axis*.007,.056,hide,12);
    m.Tube(wrist+axis*.018,hand,.04,hide,10,.045);
    m.Ellipsoid(hand,{.057,.043,.049},hide,12,7,side*-.27);
    const Vec inner{0,-side,0};
    for (int i=0;i<4;++i)
    {
        const Vec knuckle=hand+Vec{.029+.003*std::sin(i),-.01*side,.033-.021*i};
        const Vec joint=knuckle+Vec{.021,-side*.028,.001};
        const Vec tip=joint+(grasp?Vec{-.014,-side*.022,-.002}:Vec{.029,-side*.011,-.005});
        m.Tube(knuckle-axis*.023,joint,.0125,hide,7,.0114);
        m.Ellipsoid(joint,{.012,.013,.012},hide,7,4);
        m.Tube(joint,tip,.0114,palm,7,.009);
        m.Ellipsoid(tip,{.01,.01,.009},palm,7,4);
        m.Beam(knuckle-inner*.017-axis*.04,knuckle-inner*.016,.0025,.0025,seam);
    }
    const Vec root=hand+up*.021+inner*.012;
    const Vec joint=root+inner*.031+up*.016;
    const Vec tip=joint+inner*.018+Vec{.03,0,-.005};
    m.Tube(root,joint,.022,hide,9,.017);
    m.Tube(joint,tip,.017,hide,9,.014);
    m.Ellipsoid(tip,{.014,.014,.014},palm,8,5);
}

Pose Carry(const Ambush::Foot& b,const Handling& h)
{
    using namespace Ambush;
    const bool tube=b.kit==Kit::Launcher;
    const bool mine=b.kit==Kit::Mine;
    const double motion=Clamp(b.velocity.Length()/3.2);
    const double lower=b.running ? motion : 0.;
    const double blend=1.-h.aim;
    const double phase=h.phase;
    const double t=b.Busy()?Clamp(1.-b.remaining/b.Duration()):0.;
    const double lowering=b.task==Task::Equip ? 1.-Smooth(.05,.97,t) :
        b.task==Task::Leave ? 1.-Smooth(.15,1.,t) : b.task==Task::Mount ? Smooth(.03,.75,t) : 0.;
    const double reload=b.task==Task::Reload ? Smooth(0.,.25,t)*(1.-Smooth(.72,1.,t)) : 0.;
    const double plant=b.task==Task::Plant ? Smooth(.05,.91,t) : 0.;
    const double reset=mine?Smooth(0.,.57,b.delay):0.;
    const double kick=h.kick<=0.?0.:std::exp(-h.kick*7.1)*std::sin(std::min(Pi,h.kick*20.));
    const double x=(mine?.409:.021)-.041*lower-(Automatic(b.kit)?.044:.093)*kick-.063*reload+plant*.16;
    const double y=(mine?.012:tube?.184:.167)+.016*motion*std::sin(phase)-.059*lower-h.yaw*.24;
    const double z=(mine?-.161:tube?-.151:-.139)+.013*motion*std::sin(phase*2.)+.004*std::sin(h.time*3.)-
        .027*lower-.099*reload-(.315*lowering+plant*.26+reset*.25)-h.pitch*.139;
    const double pitch=(mine?-.29:tube?-.085:.018)-lower*.42-.54*lowering-h.pitch*.56+reload*(tube?.12:.38);
    const double yaw=(mine?0.:-.165)+lower*(tube?-.36:-.68)+reload*(tube?-.64:.125)-h.yaw*.58;
    const double roll=(mine?.06:.084)+lower*.32-.089*b.lean+motion*.022*std::cos(phase)+reload*(tube?-.58:.67);
    return {{x,y*blend,z*blend},yaw*blend,pitch*blend+(Automatic(b.kit)?.041:.088)*kick,roll*blend};
}

Mesh Operate(const Ambush::Foot& b,const Handling& h,const Pose& gear)
{
    using namespace Ambush;
    Mesh m;
    const auto point=[&](Vec p) { return Arms::Rotate(p,gear); };
    const bool tube=b.kit==Kit::Launcher, mine=b.kit==Kit::Mine;
    const bool reload=b.task==Task::Reload;
    const double t=b.Busy()?Clamp(1.-b.remaining/b.Duration()):0.;
    if (b.Treating())
    {
        // Follow the authoritative hold, so ending treatment early lowers
        // the hands without finishing the wrap or consuming the dressing.
        const double u=h.care, raise=Smooth(0.,.13,u)*(1.-Smooth(.88,1.,u));
        const double pull=Smooth(.19,.72,u), beat=std::sin(4.*Pi*pull);
        const double press=Smooth(.52,.8,u)-Smooth(.81,.95,u);
        const Vec center{.412+.089*double(h.helping),-.012,-.452+.311*raise-.062*double(h.helping)};
        const Vec brace=center+Vec{.064,.048,-.012};
        const Vec pad=center+Vec{0.,0.,.053};
        const Color cloth=0xc9bd98, band=0xded4b9;
        const Color wool=b.kit==Kit::Pistol || b.kit==Kit::Thompson?0x726843:0x586051;
        Glove(m,{.056,-.296,-.306},brace,-1.,true,wool);
        const Vec hand=pad+Vec{-.028+.046*beat,.102+.105*(1.-pull)-.059*press,.024+.027*std::abs(beat)};
        const Vec roll=hand+Vec{.018,-.051,-.011};
        Glove(m,{.03,.292,-.301},hand,1.,true,wool);
        m.Box(pad,{.112,.111,.031},cloth,-.14);
        m.Box(pad+Vec{.006,0.,.017},{.096,.089,.012},band,-.1);
        m.Tube(roll-Vec{.045,0.,0.},roll+Vec{.045,0.,0.},.034-.009*pull,cloth,14);
        m.Tube(roll-Vec{.046,0.,0.},roll-Vec{.045,0.,0.},.014,0x70674d,12);
        const Vec a=pad+Vec{0.,.013,.022}, d=roll+Vec{0.,0.,.022};
        const Vec across{.038,0.,0.};
        m.Quad(a-across,d-across,d+across,a+across,band);
        m.Quad(a-across,a+across,d+across,d-across,band);
        return m;
    }
    if (b.task==Task::Climb)
    {
        for (double s:{-1.,1.})
        {
            const double f=Clamp(t+(s<0.?.037:-.045));
            const double lift=Smooth(0.,.24,f)*(1.-Smooth(.54,.965,f));
            const double reach=Smooth(0.,.32,f)*(1.-Smooth(.33,.84,f));
            const Vec hand{.275+.265*reach,s*(.168+.069*lift),-.383+.362*lift};
            Glove(m,{-.018,s*.276,-.374+.195*reach},hand,s,f>.17 && f<.78,0x676445);
        }
        return m;
    }
    if (b.task==Task::Repair)
    {
        // A track wrench rocks around the pin while the other hand braces.
        const double stroke=(TrackSeconds-b.remaining)*2.*Pi/.77;
        const double angle=.53+.51*std::cos(stroke);
        const Vec pin{.557,.008,-.115};
        const Vec end=pin+Vec{-.105,.271*std::cos(angle),-.271*std::sin(angle)};
        m.Tube(pin,end,.016,Arms::Bolt,12);
        m.Tube(pin+Vec{-.046,0,0},pin+Vec{.042,0,0},.046,Arms::Gunmetal,12);
        m.Tube(pin+Vec{-.057,0,0},pin+Vec{-.046,0,0},.033,Arms::Edge,6);
        m.Tube(end+(pin-end)*.27,end,.024,Arms::Black,10);
        Glove(m,{.017,.273,-.38},end,1.,true,0x726843);
        Glove(m,{.044,-.26,-.338},pin+Vec{-.026,-.072,-.054},-1.,true,0x726843);
        return m;
    }
    const double reach=reload ? Smooth(.14,.37,t)*(1.-Smooth(.69,.91,t)) : 0.;
    const double cycle=b.kit==Kit::Rifle && h.kick>0. ? Smooth(.18,.47,h.kick)*(1.-Smooth(.56,.97,h.kick)) : 0.;
    const double bolt=std::max(cycle,reach);
    if (b.kit==Kit::Rifle)
    {
        const Vec root{.245-.079*bolt,.009,-.04};
        const Vec handle=root+Vec{.008,.077,-.042+.068*bolt};
        m.Tube(point(root),point(root+Vec{.119,0,0}),.015,Arms::Bolt,12);
        m.Tube(point(root),point(handle),.007,Arms::Bolt,10);
        m.Ellipsoid(point(handle),{.017,.017,.017},Arms::Black,10,6);
        m.Tube(point(root-Vec{.031,0,0}),point(root),.016,Arms::Gunmetal,12);
        if (reload && t>.26 && t<.72)
        {
            const double down=Smooth(.38,.71,t);
            const Vec clip={.317,0,.15-.164*down};
            m.Tube(point(clip),point(clip+Vec{0,0,.068}),.009,Arms::Gunmetal,8);
            for (int i=0;i<5;++i)
            {
                const Vec a=clip+Vec{-.008,0,i*.014};
                m.Tube(point(a),point(a+Vec{.055}),.0066,Arms::Brass,8);
                m.Tube(point(a+Vec{.055}),point(a+Vec{.073}),.0046,0x976449,8,.0009);
            }
        }
    }
    if (tube && reload && t>.26 && t<.76)
    {
        const Vec p={.26+.13*std::sin(t*Pi),-.248,-.37+.42*reach};
        m.Tube(point(p),point(p+Vec{0,0,.27}),.032,Arms::Olive,12);
        m.Tube(point(p+Vec{0,0,.27}),point(p+Vec{0,0,.34}),.041,Arms::Tan,12,.025);
        m.Tube(point(p+Vec{0,0,.34}),point(p+Vec{0,0,.37}),.025,Arms::Ring,12,.008);
    }
    for (double s:{-1.,1.})
    {
        const bool right=s>0.;
        Vec local=mine ? Vec{-.048,s*.154,-.012} : tube ? (right?Vec{.164,.143,-.184}:Vec{.472,.07,-.192}) :
            (right?Vec{.197,.034,-.108}:Vec{.539,-.031,-.082});
        if (!right && tube) local=local+(Vec{.37,-.279,-.107}-local)*reach;
        if (b.kit==Kit::Pistol || Automatic(b.kit))
        {
            const bool pistol=b.kit==Kit::Pistol;
            local=pistol?Vec{right?.436:.454,right?.025:-.041,right?-.115:-.139}:
                (right?Vec{.248,.027,-.124}:Vec{.59,-.033,-.11});
            if (b.kit==Kit::MP40 && !right) local={.428,-.03,-.13};
            if (!right)
            {
                const Vec charger{pistol?.455:.42,-.036,(pistol?-.157:-.239)-.169*std::sin(Pi*reach)};
                local=local+(charger-local)*reach;
                if (reload && t>.16 && t<.81)
                    m.Beam(point(local),point(local+Vec{0,0,.113}),.038,.044,Arms::Black);
            }
        }
        if (right && b.kit==Kit::Rifle)
        {
            local=local+(Vec{.236-.077*cycle,.12,-.029}-local)*cycle;
            local=local+(Vec{.316,.061,.145-Smooth(.41,.71,t)*.14}-local)*reach;
        }
        const Vec hand=point(local);
        const Vec elbow{.036,s*.266+(mine?0.:.051),-.323};
        Glove(m,elbow,hand,s,true,b.kit==Kit::Pistol || b.kit==Kit::Thompson?0x726843:0x586051);
    }
    return m;
}
}
