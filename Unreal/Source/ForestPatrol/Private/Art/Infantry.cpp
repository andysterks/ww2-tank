#include "Art/Opposition.h"

namespace Patrol::Art
{
constexpr Color Feldgrau=0x616955, Webbing=0x473a2b, Boot=0x2a2823, Skin=0xb8805a;
constexpr Color Helmet=0x555b45, Wool=0x727762, Pack=0x897b59, Iron=0x414338;

Mesh InfantryPart(Layer piece)
{
    Mesh m;
    if (piece==Layer::Leg)
    {
        m.Beam({0,0,0},{.049,0,-.424},.164,.171,Feldgrau);
        m.Ellipsoid({.046,0,-.417},{.096,.091,.123},Feldgrau);
        m.Beam({.044,0,-.433},{0,0,-.732},.135,.146,Wool);
        m.Tube({0.,0.,-.782},{.024,0.,-.61},.081,Boot,9,.089);
        m.Box({.049,0.,-.794},{.256,.15,.131},Boot);
        m.Box({.059,0.,-.849},{.264,.153,.036},0x1e1e1a);
        return m;
    }
    const bool gunner=piece==Layer::Commander;
    // Upper body around the hip joint, gunner on the left and loader on
    // the right. Both poses share the same animated leg mesh.
    m.Cast({{0.,.147,.2,-.087},{0.,.165,.2,.004},{.012,.117,.164,.177},
        {.036,.144,.218,.431},{.052,.123,.213,.526},{.054,.091,.12,.577}},Feldgrau,10);
    m.Cast({{.008,.144,.194,.143},{.008,.143,.19,.211}},Webbing,10);
    m.Box({.147,0.,.179},{.035,.074,.061},Iron);
    m.Ellipsoid({.061,0.,.568},{.087,.076,.105},Wool);
    m.Ellipsoid({.092,0.,.705},{.112,.101,.144},Skin);
    m.Box({.205,0.,.697},{.028,.047,.036},Skin);
    m.Ellipsoid({.081,0.,.793},{.151,.144,.105},Helmet,14,7);
    m.Tube({.071,0.,.747},{.071,0.,.793},.164,Helmet,14,.142);
    m.Box({-.166,0.,.342},{.143,.292,.326},Pack);
    m.Box({-.238,0.,.417},{.043,.302,.091},Webbing);
    for (double s : {-1.,1.})
    {
        m.Beam({.141,.108*s,.177},{.127,.139*s,.541},.039,.045,Webbing);
        m.Box({.132,.143*s,.19},{.083,.096,.119},Webbing);
        const Vec shoulder{.049,.21*s,.456};
        const Vec elbow{.212,.263*s,.222};
        const Vec hand{gunner ? (s>0. ? .375:.554) : .37,.117*s,gunner ? .449:.31};
        m.Ellipsoid(shoulder,{.091,.082,.098},Wool,8,5);
        m.Beam(shoulder,elbow,.124,.135,Feldgrau);
        m.Beam(elbow,hand,.104,.114,Wool);
        m.Ellipsoid(hand,{.061,.058,.066},Skin,8,5);
    }
    if (gunner)
    {
        const Vec p{-.647,.17,.541},q{.914,.17,.541};
        m.Tube(p,q,.069,0x807b4d,12);
        for (double x : {-.579,-.266,.119,.611,.874})
            m.Tube({x,.17,.541},{x+.049,.17,.541},.084,Iron,12);
        m.Tube(q,q+Vec{.01,0.,0.},.059,Boot);
        m.Box({.341,.128,.555},{.037,.357,.35},0x87814e);
        m.Box({.356,.054,.62},{.026,.102,.073},Boot);
        m.Box({.376,.16,.431},{.062,.048,.164},Iron);
        m.Box({.554,.158,.457},{.051,.068,.167},Webbing);
    }
    else
    {
        m.Tube({-.051,-.251,.204},{.676,.177,.39},.036,Iron,8);
        m.Beam({-.051,-.251,.204},{.381,.004,.321},.064,.078,0x684b31);
        m.Tube({-.233,.101,.037},{-.224,.101,.668},.063,Helmet,9);
    }
    return m;
}

Mesh TankerPart(Layer piece)
{
    Mesh m;
    constexpr Color khaki=0x948256, brown=0x60452e, canvas=0x756340;
    const bool wrench=piece==Layer::Mechanic, smg=piece==Layer::Captain;
    m.Cast({{0.,.123,.183,-.05},{0.,.167,.192,.093},{0.,.139,.191,.224},
        {.031,.15,.215,.458},{.052,.098,.165,.545}},khaki,12);
    m.Tube({0,0,.102},{0,0,.157},.193,brown,12);
    m.Ellipsoid({.056,0.,.557},{.083,.087,.116},canvas);
    m.Ellipsoid({.103,0.,.679},{.123,.104,.149},Skin);
    m.Ellipsoid({.067,0.,.764},{.144,.142,.134},brown,14,7);
    m.Beam({.182,-.097,.736},{.182,.097,.736},.042,.065,Boot);
    for (double s:{-1.,1.})
    {
        m.Ellipsoid({.074,s*.116,.664},{.069,.048,.107},brown);
        m.Box({.216,s*.05,.737},{.017,.068,.04},0x565b52);
        m.Box({.103,s*.156,.148},{.132,.078,.134},canvas);
        const Vec start{.036,s*.193,.449};
        const Vec hand=wrench?Vec{.409,s*.117,.182}:Vec{smg && s<0.?.512:.388,s*.047,.403};
        const Vec elbow{.167,s*.238,.234};
        m.Ellipsoid(start,{.089,.079,.093},khaki);
        m.Beam(start,elbow,.143,.14,khaki);
        m.Beam(elbow,hand,.129,.132,khaki);
        m.Ellipsoid(hand,{.058,.054,.061},brown);
    }
    if (wrench)
    {
        m.Tube({.419,-.17,.173},{.419,.21,.173},.026,Iron);
        m.Tube({.359,-.113,.173},{.49,-.113,.173},.059,Iron);
    }
    else
    {
        m.Box({.445,0.,.493},{smg?.363:.217,.055,.065},Iron);
        m.Beam({.405,0.,.493},{.371,0.,.382},.051,.043,brown);
        if (smg)
        {
            m.Beam({.105,.157,.475},{.281,0.,.493},.054,.082,brown);
            m.Box({.493,0.,.368},{.06,.041,.223},Boot);
            m.Tube({.59,0.,.493},{.854,0.,.493},.021,Iron,10);
            m.Box({.616,0.,.441},{.165,.061,.048},brown);
        }
    }
    return m;
}

void Wheels(const Enemy& e, Formation& rig, Pose root);

void Assemble(const Enemy& e, Formation& rig)
{
    for (auto& part:rig) part.clear();
    auto add=[&](Layer id,Pose p) { rig[int(id)].push_back(p); };
    const bool gun=FieldGun(e.kind);
    const bool squad=e.kind==Patrol::Unit::Rocket;
    const bool wreck=!e.Up();
    const auto& spec=Stats(e.kind);
    const Vec f=Direction(e.yaw);
    auto ground=[&](Vec p) { return Height(p.x,p.y); };
    const double pitch=std::atan((ground(e.p+f*1.88)-ground(e.p-f*1.88))/3.76);
    const Vec center=e.p-Vec{0,0,wreck ? .125 : 0.};
    const Pose root{center,e.yaw,pitch};
    if (!squad)
    {
        add(wreck?Layer::BurntHull:Layer::Hull,root);
        if (!gun) Wheels(e,rig,root);
        const Vec turret=center+Vec{0,0,gun?0.:spec.bodyHeight};
        add(wreck?Layer::BurntTurret:Layer::Turret,{turret,e.aim,wreck ? -.172 : pitch*.32,wreck ? .116 : 0.});
        const Vec socket=e.Breech()-Direction(e.aim,e.elevation)*e.recoil;
        add(Layer::Barrel,{socket-Vec{0,0,wreck?.345:0.},e.aim,wreck ? -.261 : e.elevation});
        if (!gun) return;
    }
    if (wreck) return;
    if (gun && !e.members) return;
    for (int i=0;i<2;++i)
    {
        if (squad && !(e.members&(1<<i))) continue;
        if (gun && e.fallen[i].cause!=Fall::None) continue;
        const Vec pos=e.Soldier(i);
        const auto coat=e.tanker?(e.working?Layer::Mechanic:e.captain?Layer::Captain:Layer::Tanker):
            squad && !e.rifle && (i==0 || !(e.members&1))?Layer::Commander:Layer::Loader;
        const bool crouch=gun || e.Low();
        const bool moving=std::abs(e.drive)>.13;
        const double cycle=e.travelled*4.85+1.79*i;
        if (e.player && e.prone)
        {
            const Vec waist=pos-f*.51+Vec{0,0,.236};
            add(coat,{waist,e.aim,-1.338,0.});
            for (double s:{-1.,1.})
                add(Layer::Leg,{waist+f.Right()*(s*.105),e.aim-.195*s,-1.392+s*.05*std::sin(cycle),0.});
            continue;
        }
        const double hop=moving ? std::abs(std::sin(cycle))*.116 : 0.;
        const Vec hip=(e.player?pos:Surface(pos.x,pos.y))+Vec{0,0,(crouch?.453:.866)+hop};
        const double lean=crouch ? -.283 : moving ? -.182 : -.026;
        add(coat,{hip,e.aim,lean,e.lean*1.38});
        for (double s : {-1.,1.})
        {
            const double swing=crouch ? .61*s : moving ? .688*std::sin(cycle)*s : .099*s;
            add(Layer::Leg,{hip+Direction(e.aim).Right()*(s*.098),e.aim,swing,-s*.081,crouch ? .677 : 1.});
        }
    }
}
}
