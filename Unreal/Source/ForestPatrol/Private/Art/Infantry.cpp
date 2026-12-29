#include "Art/Opposition.h"
#include "Art/AmbushArt.h"

namespace Patrol::Art
{
constexpr Color Feldgrau=0x616955, Webbing=0x473a2b, Boot=0x2a2823, Skin=0xb8805a;
constexpr Color Helmet=0x555b45, Wool=0x727762, Pack=0x897b59, Iron=0x414338;

static void FieldGlasses(Mesh& m,Vec eye)
{
    m.Box(eye+Vec{.066,0.,0.},{.066,.106,.03},Boot);
    for (double sign:{-1.,1.})
    {
        const Vec p=eye+Vec{0.,sign*.036,0.};
        m.Tube(p,p+Vec{.06,0.,0.},.021,Boot,12);
        m.Tube(p+Vec{.04,0.,0.},p+Vec{.131,0.,0.},.028,Iron,12,.034);
        m.Tube(p+Vec{.125,0.,0.},p+Vec{.144,0.,0.},.036,Boot,12);
        m.Tube(p+Vec{.144,0.,0.},p+Vec{.146,0.,0.},.027,0x436366,12);
    }
}

// The elbow and knee contact points are authored in metres, relative to
// the ground under the eye. The head and weapon stay level when prone.
static Mesh LowPosture(Layer piece)
{
    Mesh m;
    if (piece>=Layer::CrawlLeg)
    {
        const bool flat=piece==Layer::CrawlLeg, lead=piece==Layer::KneelingFront;
        const Vec knee=flat?Vec{-.385,0.,-.087}:lead?Vec{.349,0.,-.037}:Vec{.14,0.,-.352};
        const Vec ankle=flat?Vec{-.731,0.,-.044}:lead?Vec{.366,0.,-.33}:Vec{-.237,0.,-.323};
        const Vec toe=flat?Vec{-.829,0.,-.13}:lead?Vec{.532,0.,-.383}:Vec{-.352,0.,-.384};
        m.Tube({},knee,.115,Feldgrau,12,.088);
        m.Ellipsoid(knee,{.096,.094,.097},Feldgrau);
        m.Tube(knee,ankle,.087,Wool,11,.064);
        const Vec cuff=ankle+(knee-ankle)*.47;
        m.Tube(cuff,ankle,.084,Boot,12,.071);
        m.Tube(cuff,cuff+(ankle-cuff)*.1,.089,Webbing,12);
        m.Ellipsoid(ankle,{.094,.076,.082},Boot);
        m.Tube(ankle,toe,.078,Boot,11,.064);
        m.Ellipsoid(toe,{.075,.076,.061},Boot);
        m.Beam({ankle.x,0.,toe.z-.05},toe-Vec{0.,0.,.05},.128,.023,0x1a1a18);
        return m;
    }
    const bool tube=piece==Layer::ProneLauncher, us=piece==Layer::PronePistol || piece==Layer::ProneThompson;
    const bool pistol=piece==Layer::PronePistol;
    const bool glasses=piece==Layer::ProneBinoculars;
    const Color cloth=us?0x948256:Feldgrau, cap=us?0x60452e:Helmet;
    const Vec hip{-.576,0.,.186}, chest{-.195,0.,.263};
    m.Ellipsoid(hip,{.183,.209,.135},cloth,14,8);
    m.Tube(hip,chest,.149,cloth,14,.171);
    m.Tube({-.489,0.,.201},{-.427,0.,.213},.166,Webbing,12,.166);
    m.Ellipsoid(chest,{.169,.225,.151},cloth,14,8);
    m.Tube(chest,{-.052,0.,.353},.11,cloth,11,.086);
    m.Ellipsoid({-.006,0.,.371},{.106,.102,.127},Skin,14,8);
    m.Ellipsoid({.094,0.,.365},{.021,.019,.029},Skin);
    m.Ellipsoid({-.027,0.,.451},{.144,.141,.102},cap,16,9);
    if (!us)
    {
        m.Tube({-.029,0.,.417},{-.031,0.,.462},.158,Helmet,16,.14);
        m.Ellipsoid({-.373,0.,.412},{.169,.176,.086},Pack,14,7);
        m.Box({-.369,0.,.438},{.261,.27,.086},Pack);
        for (double s:{-1.,1.})
            m.Beam({-.524,.093*s,.455},{-.217,.093*s,.504},.031,.025,Webbing);
    }
    for (double s:{-1.,1.})
    {
        m.Ellipsoid({.087,s*.041,.395},{.012,.016,.009},Boot);
        m.Ellipsoid({-.021,s*.099,.374},{.038,.024,.053},us?cap:Skin);
        const Vec shoulder{-.191,s*.178,.262}, elbow{.024,s*.254,.079};
        const Vec hand=glasses?Vec{.183,.093*s,.376}:tube?Vec{s>0.?.252:.307,s>0.?.222:-.131,.165}:
            Vec{pistol?.344:s>0.?.204:.384,s>0.?.109:.049,.271};
        m.Ellipsoid(shoulder,{.112,.082,.092},cloth);
        m.Tube(shoulder,elbow,.09,cloth,12,.071);
        m.Ellipsoid(elbow,{.085,.074,.075},cloth);
        m.Tube(elbow,hand,.074,cloth,11,.049);
        m.Ellipsoid(hand,{.063,.052,.052},us?cap:Skin);
        m.Beam({-.515,.11*s,.294},{-.155,.152*s,.375},.032,.021,Webbing);
    }
    if (glasses) FieldGlasses(m,{.103,0.,.397});
    else if (piece==Layer::ProneScout) m.Append(Equipment(Ambush::Kit::MP40),{-.055,.076,.386},0.,.98);
    else if (tube)
    {
        // A launcher cannot fire from prone. Rest it beside the forearm.
        m.Tube({-.779,.316,.178},{.782,.316,.178},.069,0x807b4d,14);
        for (double x:{-.74,-.461,.061,.503,.735})
            m.Tube({x,.316,.178},{x+.046,.316,.178},.081,Iron,12);
        m.Box({.425,.322,.182},{.036,.337,.337},0x87814e);
        m.Box({.447,.237,.243},{.014,.085,.043},Boot);
        m.Beam({.248,.277,.181},{.248,.18,.139},.047,.045,Webbing);
    }
    else
    {
        const double length=pistol?.49:us?.704:.973;
        if (!pistol) m.Beam({-.09,.126,.34},{.509,.086,.334},.061,.081,0x67462f);
        m.Beam({.185,.105,.328},{.398,.092,.343},.046,.058,Iron);
        m.Tube({.354,.092,.347},{length,.053,.344},.021,Iron,10);
        if (piece==Layer::ProneThompson) m.Box({.299,.088,.219},{.064,.042,.212},Boot);
    }
    return m;
}

Mesh InfantryPart(Layer piece)
{
    if (piece>=Layer::ProneLauncher) return LowPosture(piece);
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
    const bool glasses=piece==Layer::Binoculars, scout=piece==Layer::Scout;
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
        const Vec elbow=glasses?Vec{.289,.267*s,.438}:Vec{.212,.263*s,scout?.317:.222};
        const Vec hand=glasses?Vec{.268,.089*s,.696}:
            scout?Vec{s>0.?.317:.462,s>0.?.116:.037,s>0.?.427:.456}:
            Vec{gunner ? (s>0. ? .375:.554) : .37,.117*s,gunner ? .449:.31};
        m.Ellipsoid(shoulder,{.091,.082,.098},Wool,8,5);
        m.Beam(shoulder,elbow,.124,.135,Feldgrau);
        m.Beam(elbow,hand,.104,.114,Wool);
        m.Ellipsoid(hand,{.061,.058,.066},Skin,8,5);
    }
    if (glasses)
    {
        FieldGlasses(m,{.206,0.,.724});
    }
    else if (scout)
    {
        m.Append(Equipment(Ambush::Kit::MP40),{.054,.079,.562});
        for (double side:{-1.,1.}) for (int i=0;i<3;++i)
            m.Box({.168-.03*i,side*(.075+.043*i),.2},{.064,.041,.19},Pack);
    }
    else if (gunner)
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

void Assemble(const Enemy& e, Formation& rig,bool includePeople)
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
        if (wreck && !gun)
        {
            // The damaged mantlet follows the ring down. Stop the tube
            // against the deck, including when aimed across a slope.
            const double deck=pitch*std::cos(e.aim-e.yaw);
            const double tilt=deck-.064;
            add(Layer::BurntTurret,{turret,e.aim,tilt,.081});
            const Vec trunnion=turret+Direction(e.aim,tilt)*1.03+Vec{0.,0.,.42*(spec.height-spec.bodyHeight)};
            add(Layer::BurntBarrel,{trunnion,e.aim,deck-.069});
        }
        else
        {
            add(wreck?Layer::BurntTurret:Layer::Turret,{turret,e.aim,wreck ? -.172 : pitch*.32,wreck ? .116 : 0.});
            const Vec socket=e.Breech()-Direction(e.aim,e.elevation)*e.recoil;
            add(Layer::Barrel,{socket-Vec{0,0,wreck?.345:0.},e.aim,wreck ? -.261 : e.elevation});
        }
        if (!gun) return;
    }
    if (wreck || !includePeople) return;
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
            const auto pose=e.tanker?(e.captain?Layer::ProneThompson:Layer::PronePistol):
                e.rifle?Layer::ProneRifle:Layer::ProneLauncher;
            const double grade=Clamp(std::atan((ground(pos)-ground(pos-f*1.32))/1.32),-.42,.42);
            const Vec waist=pos-Direction(e.aim,grade)*.576+Vec{0,0,.186};
            add(pose,{pos,e.aim,grade,0.});
            for (double s:{-1.,1.})
                add(Layer::CrawlLeg,{waist+f.Right()*(s*.102),e.aim-s*(.16+.081*std::sin(cycle*s)),grade,0.});
            continue;
        }
        const double hop=moving ? std::abs(std::sin(cycle))*.116 : 0.;
        const Vec hip=(e.player?pos:Surface(pos.x,pos.y))+Vec{0,0,(crouch?.453:.866)+hop};
        const double lean=crouch ? -.283 : moving ? -.182 : -.026;
        add(coat,{hip,e.aim,lean,e.lean*1.38});
        if (e.player && crouch)
        {
            const double move=moving?.17*std::sin(cycle):0.;
            add(Layer::KneelingFront,{hip-f.Right()*.118,e.aim-.18,move});
            add(Layer::KneelingRear,{hip+f.Right()*.121,e.aim+.33,-move});
            continue;
        }
        for (double s : {-1.,1.})
        {
            const double swing=crouch ? .61*s : moving ? .688*std::sin(cycle)*s : .099*s;
            add(Layer::Leg,{hip+Direction(e.aim).Right()*(s*.098),e.aim,swing,-s*.081,crouch ? .677 : 1.});
        }
    }
}
}
