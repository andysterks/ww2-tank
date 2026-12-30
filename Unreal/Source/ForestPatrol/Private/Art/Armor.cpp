#include "Art/Opposition.h"
#include "Art/Cookoff.h"

namespace Patrol::Art
{
using Model=Patrol::Unit;
constexpr Color Sand=0xaca270, Bone=0xe5dcb8, Carbon=0x242720, Rubber=0x34352f, Link=0x534d42;
constexpr Color Camouflage=0x716e42, Umber=0x83583e, Drab=0x575d40, Trim=0xc1ae73, Bare=0x666353;
static Color Paint(Model type)
{
    return type==Model::Panzer ? 0xa99e72 : type==Model::Tiger ? 0xa99769 :
        type==Model::Panther ? 0x989664 : type==Model::Luchs ? 0x808761 : 0x89845c;
}

static void Balken(Mesh& mesh, Vec p, int sign, double r)
{
    // A white outline against a black central cross, kept proud of the plate.
    for (int i=0; i<2; ++i)
    {
        const double width=i ? .28 : .55;
        const Vec pos=p+Vec{0.,sign*.006*i,0.};
        mesh.Box(pos,{r*2.,.009,r*width},i?Carbon:Bone);
        mesh.Box(pos,{r*width,.009,r*2.},i?Carbon:Bone);
    }
}
static void Patch(Mesh& mesh, Vec p, double sx, double sz, int side, Color color, int seed)
{
    const Vec a=p+Vec{-.51*sx,0.,-.31*sz};
    const Vec b=p+Vec{.31*sx,0.,-.5*sz};
    const Vec c=p+Vec{.52*sx,0.,.23*sz};
    const Vec d=p+Vec{(seed%2 ? -.12 : .16)*sx,0.,.5*sz};
    const Vec e=p+Vec{-.62*sx,0.,.24*sz};
    if (side>0) { mesh.Quad(a,e,c,b,color); mesh.Tri(e,d,c,color); }
    else { mesh.Quad(a,b,c,e,color); mesh.Tri(e,c,d,color); }
}
static Mesh Vehicle(Model type)
{
    const auto& spec=Stats(type);
    const bool cat=type==Model::Panther, tiger=type==Model::Tiger, small=type==Model::Luchs;
    const double l=.5*spec.length,w=.5*spec.width,h=spec.bodyHeight;
    const Color paint=Paint(type);
    const double glacis=cat ? 1.14 : small ? .57 : tiger ? .49 : .56;
    const double nose=l-glacis;
    const double deck=cat ? .76 : tiger ? .839 : .797;
    const double tread=TrackWidth(type);
    const double st=small ? .89 : 1.06;
    Mesh m;
    m.Armor({{-l+.35,l-.32,w-tread-.06,.35,.09},{-l+.15,l-.04,w-tread,.83,.08},
        {-l+.2,l-.12,w-tread,st,.08}},Tint(paint,.67));
    m.Armor({{-l+.18,l-.07,w*.9,st-.105,.13},{-l+.21,nose,deck*w,h-.041,.143},
        {-l+.27,nose-.024,deck*w,h,.143}},paint,spec.width*.23);
    // Differential housing, inspection panels, headlamps, hull gun and driver's port.
    const double dz=(h-st+.1);
    const double tilt=std::atan2(dz,glacis-.07);
    for (int side : {-1,1})
    {
        const double y=side*w;
        m.Box({.03,y*.85,st-.035},{l*1.98,w*.29,.052},paint);
        m.Box({.03,y*.987,st-.079},{l*1.99,.061,.135},Tint(paint,.82));
        m.Box({l-.09,y*.834,st-.175},{.125,w*.318,.24},Tint(paint,.84));
        m.Box({-l+.12,y*.834,st-.264},{.085,w*.318,.42},Tint(paint,.69));
        for (int i=0;i<7;++i)
        {
            const double x=(i-3)*l*.304;
            m.Box({x,y*.909,st+.013},{.05,w*.182,.044},Bare);
            m.Tube({x,y*.71,h-.16},{x,y*.981,st-.03},.022,Bare,6);
        }
        const Vec hook{l-.06,y*.53,.73};
        m.Box(hook,{.197,.09,.183},Bare);
        m.Tube(hook+Vec{.05,-.085,0},hook+Vec{.05,.085,0},.047,Carbon,10);
        m.Box({-l+.28,y*.4,h+.02},{.205,w*.44,.046},Carbon);
        for (int j=0;j<10;++j)
        {
            m.Box({-l+.45+j*.102,y*.397,h+.019},{.078,w*.56,.04},j%2 ? Bare : Drab);
            m.Box({-l+.44+j*.102,y*.397,h+.038},{.042,w*.55,.023},paint);
        }
        m.Box({nose-.34,y*.364,h+.022},{.48,.458,.053},Tint(paint,.82));
        m.Box({nose-.16,y*.364,h+.074},{.138,.242,.108},Tint(paint,.92));
        m.Box({nose-.088,y*.364,h+.087},{.012,.171,.051},Carbon);
        const Vec pos{l-.311,y*.821,st+.141};
        m.Tube(pos-Vec{.141,0.,0.},pos,.098,Drab,13);
        m.Tube(pos,pos+Vec{.014,0.,0.},.077,Bone,13);
        m.Box(pos+Vec{.019,0.,.038},{.041,.158,.084},paint);
        // Individual plates and retainers on the track guards.
        const int rows=small ? 4 : 6;
        const double width=(2.*l-.49)/rows;
        for (int j=0;j<rows;++j)
        {
            const double x=-l+.265+width*(j+.5);
            const double z=type==Model::Panzer ? .84 : st-.061;
            const double height=type==Model::Panzer ? .789 : .393;
            const double yy=y*.993;
            if (type==Model::Panzer && j==1 && side>0) continue;
            m.Box({x,yy,z},{width-.025,.055,height},Tint(paint,j%2 ? .94 : 1.03));
            Patch(m,{x,yy+side*.029,z},width*.77,height*.97,side,j%2 ? Camouflage : Umber,j);
            for (double edge : {-.37,.37})
                m.Box({x+width*edge,yy+side*.033,z+height*.385},{.046,.028,.079},Bare);
            if (j==rows/2-1) Balken(m,{x,yy+side*.043,z},side,std::min(.195,height*.43));
        }
        if (!small)
        {
            const Vec pipe{-l+.067,y*.48,1.17};
            m.Tube(pipe-Vec{0.,0.,.41},pipe+Vec{0.,0.,.37},.108,Umber);
            m.Tube(pipe+Vec{0.,0.,.31},pipe+Vec{-.12,0.,.47},.069,Carbon);
            for (int i=0;i<3;++i)
                m.Box({-l+.12,y*.48,.92+.24*i},{.229,.275,.048},Drab);
        }
    }
    const Vec center{nose+glacis*.42,0.,st+dz*.535};
    const Vec top{-std::cos(tilt),0.,std::sin(tilt)};
    const Vec normal{std::sin(tilt),0.,std::cos(tilt)};
    for (int i=-5;i<=5;++i)
    {
        const Vec c=center+Vec{0.,i*w*.122,0.};
        m.Tube(c+top*(dz*.335),c+top*(dz*.335)+normal*.024,.026,Bare,6);
    }
    const Vec gun=center+Vec{0.,w*.412,0.};
    m.Ellipsoid(gun,{.217,.206,.209},Drab,16,9);
    m.Tube(gun,gun+Vec{.48,0.,0.},.032,Carbon,9);
    const Vec slit=center+Vec{0.,-w*.412,.051};
    m.Box(slit,{.167,.54,.184},Tint(paint,.72));
    m.Box(slit+Vec{.09,0.,0.},{.044,.39,.054},Carbon);
    // Field spares carried on the nose.
    for (int j=-4;j<=4;++j)
    {
        const Vec pos=center-top*(dz*.269)+Vec{0.,j*.157,0.};
        m.Beam(pos-top*.123,pos+top*.123,.146,.086,Link);
        m.Beam(pos-top*.077+normal*.048,pos+top*.082+normal*.048,.087,.032,Bare);
    }
    m.Tube({-l+.61,-w*.68,h},{-l+.58,-w*.7,h+1.58},.013,Carbon,6,.006);
    return m;
}

static Mesh Cupola(Model type,bool wreck)
{
    const auto& spec=Stats(type);
    const bool tiger=type==Model::Tiger, cat=type==Model::Panther, small=type==Model::Luchs;
    const double h=spec.height-spec.bodyHeight;
    const double w=spec.width*(tiger?.358:small?.34:.333);
    const double l=spec.length*(tiger?.196:small?.204:.207);
    const Color paint=Paint(type);
    Mesh m;
    m.Tube({0,0,-.034},{0,0,.124},w*.83,Carbon,28);
    if (tiger)
        m.Cast({{-.2,l,1.07,.063},{-.2,l+.084,w,.125},{-.2,l+.074,w,h-.099},{-.2,l,w-.06,h}},paint,32);
    else
        m.Armor({{-l,l*.76,w,.075,.245},{-l,l*.76,w,h*.29,.212},
            {-l*.91,l*.637,w*(cat ? .77 : .84),h-.052,.19},
            {-l*.89,l*.625,w*(cat ? .745 : .82),h,.182}},paint);
    const Vec mantlet{.894,0.,.42*h};
    if (cat)
    {
        m.Tube(mantlet-Vec{0.,.857,0.},mantlet+Vec{0.,.857,0.},.402,Tint(paint,.94),22);
        m.Box(mantlet+Vec{.12,0.,-.33},{.42,1.67,.128},paint);
    }
    else
    {
        m.Box(mantlet,{.41,w*1.56,h*.68},Tint(paint,.94));
        for (double side : {-1.,1.})
        {
            m.Box(mantlet+Vec{.068,w*.67*side,0.},{.341,.158,h*.73},Tint(paint,.84));
            for (int j=-1;j<=1;++j)
            {
                const Vec p=mantlet+Vec{.241,w*.67*side,j*h*.24};
                m.Tube(p,p+Vec{.037,0.,0.},.032,Bare,7);
            }
        }
    }
    m.Tube(mantlet+Vec{.15,.37,.08},mantlet+Vec{.575,.37,.08},.036,Carbon,9);
    const Vec hatch=Cookoff::Roof(type)-Vec{0.,0.,.194};
    m.Tube(hatch,hatch+Vec{0.,0.,.196},.313,Tint(paint,.89),20,.306);
    if (wreck)
    {
        m.Tube(hatch+Vec{0.,0.,.196},hatch+Vec{0.,0.,.20},.263,0x0c0906,20);
        m.Tube(hatch+Vec{-.11,-.3,.21},hatch+Vec{.11,-.3,.21},.031,Carbon,10);
    }
    else m.Tube(hatch+Vec{0.,0.,.189},hatch+Vec{0.,0.,.26},.306,paint,20,.284);
    for (int j=0;j<8;++j)
    {
        const double a=j*Pi*.25;
        m.Box(hatch+Direction(a)*.306+Vec{0.,0.,.117},{.034,.147,.07},Carbon,a);
    }
    m.Box({-.295,w*.38,h+.03},{.539,.499,.062},Tint(paint,.87));
    m.Box({-.295,w*.38,h+.084},{.156,.034,.071},Bare);
    m.Tube({.16,-.09,h},{.16,-.09,h+.079},.149,Drab,16,.131);
    m.Box({-l-.139,0.,h*.52},{.478,1.49,h*.54},Tint(paint,.91));
    m.Box({-l-.149,0.,h*.804},{.491,1.51,.049},paint);
    for (int side : {-1,1})
    {
        const Vec tab{-.36,w*side,h*.49};
        // Stand-off plate and latches, individual shadowed slits.
        m.Box(tab,{l*1.296,.062,h*.79},paint);
        for (int j=-1;j<=1;++j)
            Patch(m,tab+Vec{.48*j,.032*side,0.},.427,h*(j ? .74 : .53),side,j?Camouflage:Umber,j);
        Balken(m,tab+Vec{0.,.042*side,0.},side,h*.242);
        for (double x : {-.84,.201})
            m.Box({x,side*w,h*.862},{.061,.119,.117},Bare);
        for (int k=-1;k<=1;++k)
        {
            const Vec c{.578,side*(w*.81+k*.079),h*.617};
            m.Tube(c,c+Vec{.134,side*.092,.21},.046,Drab,9);
        }
    }
    return m;
}

static Mesh Cannon(Model kind)
{
    Mesh m;
    Enemy b;
    b.kind=kind;
    const double l=b.Muzzle().x-b.Breech().x;
    const bool small=kind==Model::Luchs;
    const double r=small ? .044 : kind==Model::Pak38 ? .051 : kind==Model::Gun88 ? .087 : kind==Model::Tiger ? .091 : .078;
    const Color color=Paint(kind);
    m.Tube({-.13,0,0},{.337,0,0},r*2.76,Drab,18,r*2.42);
    m.Tube({.295,0,0},{l*.395,0,0},r*1.51,color,16,r*1.33);
    m.Tube({l*.38,0,0},{l-.068,0,0},r*1.29,color,16,r);
    for (int i=0;i<4;++i)
        m.Tube({l*(.22+.182*i),0,0},{l*(.289+.182*i),0,0},r*(i<1?1.48:1.31),i%2?Camouflage:Umber,16);
    if (!small)
    {
        m.Tube({l-.31,0,0},{l-.23,0,0},1.29*r,Bare,16,1.66*r);
        m.Tube({l-.23,0,0},{l-.036,0,0},1.66*r,Drab,16,1.47*r);
        for (int j=0;j<2;++j) m.Box({l-.174+j*.086,0.,0.},{.051,3.2*r,1.31*r},Carbon);
    }
    m.Tube({l-.061,0,0},{l,0,0},r*1.33,Bare,16);
    m.Tube({l,0,0},{l+.003,0,0},r*.78,0x141617,16);
    return m;
}

static Mesh LightCarriage(bool shield)
{
    Mesh m;
    if (shield)
    {
        m.Box({-.26,0.,.934},{.86,.296,.249},Bare);
        m.Box({-.674,0.,.921},{.137,.318,.243},Drab);
        m.Tube({-.34,.19,.894},{-.34,.247,.894},.127,Carbon,16);
        m.Tube({-.34,.235,.894},{-.34,.287,.894},.047,Bare,10);
        m.Box({-.244,-.251,1.124},{.257,.089,.086},Carbon);
        m.Tube({-.442,-.251,1.124},{-.36,-.251,1.124},.059,Carbon,10);
        // Two spaced shields with swept outer edges and an opening at the trunnions.
        for (double x:{.239,.312})
        {
            m.Box({x,0.,.535},{.023,1.68,.257},Sand);
            m.Box({x,0.,1.264},{.023,1.356,.178},Sand);
            for (double s:{-1.,1.})
            {
                m.Box({x,s*.423,.928},{.023,.516,.557},Sand);
                m.Box({x-.048,s*.787,.89},{.023,.252,.64},Drab,-s*.427);
            }
        }
        for (double s:{-1.,1.})
        {
            m.Beam({-.387,s*.24,.541},{.239,s*.64,1.173},.044,.043,Drab);
            m.Beam({.333,s*.652,.512},{.333,s*.652,1.291},.036,.035,Trim);
            for (int j=0;j<5;++j) m.Box({.355,s*.651,.577+.166*j},{.019,.04,.034},Bare);
        }
        m.Tube({-.145,0.,.78},{.946,0.,.78},.075,Drab,12);
        return m;
    }
    m.Tube({0.,-.832,.413},{0.,.832,.413},.085,Bare,12);
    m.Tube({0.,0.,.371},{0.,0.,.759},.286,Drab,14,.176);
    for (double s:{-1.,1.})
    {
        const Vec end{-2.385,s*1.053,.13};
        m.Tube({0.,s*.266,.475},end,.111,Drab,12,.088);
        m.Beam({-.207,s*.323,.548},{-1.347,s*.712,.376},.068,.043,Sand);
        m.Box(end,{.297,.314,.227},Bare,-s*.337);
        const Vec c{.058,s*.789,.406};
        m.Tube(c-Vec{0,.102,0},c+Vec{0,.102,0},.406,Rubber,24);
        m.Tube(c,c+Vec{0,s*.116,0},.313,Sand,22,.276);
        m.Tube(c,c+Vec{0,s*.142,0},.228,Drab,18,.166);
        m.Tube(c,c+Vec{0,s*.175,0},.081,Bare,12);
        for (int k=0;k<8;++k)
        {
            const double phi=Pi*k*.25;
            const Vec stud=c+Vec{.136*std::cos(phi),s*.143,.136*std::sin(phi)};
            m.Tube(stud,stud+Vec{0,s*.021,0},.016,Trim,6);
        }
    }
    return m;
}
static Mesh Carriage()
{
    Mesh m;
    for (int s : {-1,1})
    {
        m.Beam({0.,s*.37,.57},{-3.33,s*1.39,.129},.218,.238,Drab);
        m.Box({-3.33,s*1.39,.13},{.389,.395,.237},Bare,s*.29);
        m.Tube({-.42,s*.531,.49},{-1.77,s*.884,.496},.059,Sand,10);
        const Vec p{.089,s*.963,.532};
        m.Tube(p-Vec{0.,.157,0.},p+Vec{0.,.157,0.},.53,Rubber,22);
        m.Tube(p,p+Vec{0.,s*.167,0.},.389,Sand,22);
        m.Tube(p,p+Vec{0.,s*.239,0.},.119,Drab,12);
        for (int i=0;i<19;++i)
        {
            const double a=i*2.*Pi/19.;
            const Vec off{.529*std::cos(a),0.,.529*std::sin(a)};
            m.Beam(p+off-Vec{0.,.14,0.},p+off+Vec{0.,.14,0.},.057,.036,Rubber);
        }
    }
    m.Tube({0.,-1.,.51},{0.,1.,.51},.114,Bare,12);
    m.Tube({0.,0.,.447},{0.,0.,1.043},.374,Drab,16,.296);
    return m;
}
static Mesh Shield()
{
    Mesh m;
    m.Box({-.32,0.,1.23},{1.18,.438,.39},Bare);
    m.Box({.2,0.,.778},{.097,2.422,.619},Sand);
    m.Box({.28,0.,1.693},{.115,2.31,.235},Sand);
    for (int s : {-1,1})
    {
        m.Box({.324,s*.693,1.37},{.096,.977,.821},Sand);
        m.Box({.387,s*1.102,1.34},{.061,.059,.872},Camouflage);
        m.Box({.389,s*.41,1.36},{.051,.038,.82},Bare);
        for (int i=0;i<6;++i) m.Box({.422,s*.41,1.02+.132*i},{.018,.052,.031},Link);
        m.Beam({-.843,s*.436,.687},{.267,s*.871,1.48},.061,.071,Drab);
    }
    m.Tube({-.023,0.,1.01},{1.29,0.,1.01},.116,Drab,14);
    m.Tube({-.02,0.,1.473},{1.19,0.,1.473},.109,Bare,14);
    m.Tube({-.596,-.41,1.24},{-.596,-.36,1.24},.191,Carbon,12);
    m.Box({-.071,-.456,1.536},{.311,.129,.166},Bare);
    return m;
}

static double WheelRadius(Model type)
{
    return type==Model::Panzer ? .26 : type==Model::Luchs ? .319 : .396;
}
static Mesh Wheel(Model type)
{
    Mesh m;
    const double r=WheelRadius(type), t=TrackWidth(type);
    m.Tube({0.,-t*.397,0.},{0.,t*.397,0.},r,Rubber,16);
    for (int side : {-1,1})
    {
        const Vec p{0.,side*t*.4,0.};
        m.Tube(p,p+Vec{0.,side*.027,0.},r*.846,Paint(type),16,r*.779);
        m.Tube(p,p+Vec{0.,side*.064,0.},r*.32,Drab,10);
        for (int j=0;j<6;++j)
        {
            const double a=j*Pi/3.;
            const Vec q=p+Vec{r*.536*std::cos(a),side*.023,r*.536*std::sin(a)};
            m.Tube(q,q+Vec{0.,side*.017,0.},r*.107,Bare,6);
        }
    }
    return m;
}

Mesh InfantryPart(Layer piece);
Mesh WreckSteel(Model kind,bool barrel)
{
    return barrel ? Cannon(kind) : Cupola(kind,true);
}

Mesh EnemyShape(Model kind, Layer piece)
{
    if (piece>=Layer::ProneLauncher) return kind==Model::Rocket?InfantryPart(piece):Mesh{};
    if (piece>=Layer::Tanker) return kind==Model::Rocket?TankerPart(piece):Mesh{};
    if (piece==Layer::Scout || piece==Layer::Binoculars) return kind==Model::Rocket?InfantryPart(piece):Mesh{};
    if (piece==Layer::Commander || piece==Layer::Loader || piece==Layer::Leg)
        return kind==Model::Rocket || (kind==Model::Gun88 && piece!=Layer::Commander) ? InfantryPart(piece) : Mesh{};
    if (kind==Model::Rocket) return {};
    const bool gun=FieldGun(kind);
    if (piece==Layer::BurntLid)
    {
        Mesh lid;
        if (!gun)
        {
            lid.Tube({0.,.3,-.021},{0.,.3,.05},.306,0x372c20,20,.284);
            lid.Tube({0.,.3,-.036},{0.,.3,-.019},.232,0x171512,20);
            lid.Beam({-.088,.41,-.06},{.088,.41,-.06},.031,.037,0x493b2e);
        }
        return lid;
    }
    const auto part=[&](bool body) {
        if (kind==Model::Pak38) return LightCarriage(!body);
        return body ? (gun ? Carriage() : Vehicle(kind)) : (gun ? Shield() : Cupola(kind,piece==Layer::BurntTurret));
    };
    if (piece==Layer::BurntBarrel && gun) return {};
    if (piece==Layer::BurntHull || piece==Layer::BurntTurret || piece==Layer::BurntBarrel)
    {
        const bool body=piece==Layer::BurntHull;
        Mesh remnant=body || gun ? part(body) : WreckSteel(kind,piece==Layer::BurntBarrel);
        for (auto& v : remnant.vertices)
        {
            const double patch=.5+.24*std::sin(v.x*8.3+v.y*4.4)+.18*std::cos(v.z*7.5-v.x*5.12);
            const Color soot=Mix(0x271e17,0x5c4a39,patch);
            v.color=Mix(soot,v.color,body ? .10+.23*Smooth(-1.2,2.1,v.x) : .12);
        }
        if (body && !gun)
        {
            const double x=Stats(kind).length*-.34,z=Stats(kind).bodyHeight;
            remnant.Ellipsoid({x,0.,z+.047},{.563,.416,.071},0x211a15,12,4);
            for (int i=0; i<9; ++i)
            {
                const double a=i*2.*Pi/9.;
                const Vec p{x+.377*std::cos(a),.32*std::sin(a),z+.09};
                remnant.Beam(p,p+Vec{.11*std::cos(a),.11*std::sin(a),.142+.071*std::cos(2.*a)},.129,.044,0x41291c);
                remnant.Box(p,{.106,.085,.041},i%2?0xcb501a:0xe49226);
            }
        }
        return remnant;
    }
    if (piece==Layer::Hull) return part(true);
    if (piece==Layer::Turret) return part(false);
    if (piece==Layer::Barrel) return Cannon(kind);
    if (gun) return {};
    if (piece==Layer::Disc) return Wheel(kind);
    Mesh shape;
    if (piece==Layer::Link)
    {
        const double width=TrackWidth(kind);
        shape.Box({},{.154,width,.064},Link);
        shape.Box({0.,0.,-.037},{.046,width+.023,.052},Bare);
        shape.Box({0.,0.,.046},{.063,.056,.082},Rubber);
    }
    return shape;
}

void Wheels(const Enemy& e, Formation& rig, Pose root)
{
    const auto& spec=Stats(e.kind);
    const double r=WheelRadius(e.kind), x=spec.length*.5-.456;
    const double trackR=e.kind==Model::Luchs ? .392 : .466;
    const double w=(spec.width-TrackWidth(e.kind))*.5;
    const int count=e.kind==Model::Panzer ? 8 : e.kind==Model::Luchs ? 5 : 8;
    const double path=4.*x+2.*Pi*trackR;
    const int plates=int(path/.151+.5);
    const Vec f=Direction(e.yaw,root.pitch);
    for (int side : {-1,1})
    {
        const Vec base=root.p+Direction(e.yaw).Right()*(side*w);
        for (int i=-1;i<=count;++i)
        {
            const bool end=i==-1 || i==count;
            const double u=end ? (i<0 ? -x : x) : (i*2./(count-1)-1.)*(x-.553);
            const double radius=end ? trackR*.748 : r;
            const Vec p=base+f*u+Vec{0.,0.,end ? trackR+.051 : r+.061};
            rig[int(Layer::Disc)].push_back({p,e.yaw,-e.travelled/radius,0.,radius/r});
        }
        for (int i=0;i<plates;++i)
        {
            const double d=std::fmod(i*path/plates-e.travelled+path*24.,path);
            double u=0.,z=0.,a=0.;
            if (d<2.*x) u=d-x;
            else if (d<2.*x+Pi*trackR)
            {
                a=(d-2.*x)/trackR;
                u=x+trackR*std::sin(a);
                z=trackR*(1.-std::cos(a));
            }
            else if (d<4.*x+Pi*trackR)
            {
                a=Pi; u=x-(d-2.*x-Pi*trackR); z=2.*trackR;
            }
            else
            {
                a=Pi+(d-4.*x-Pi*trackR)/trackR;
                u=-x+trackR*std::sin(a);
                z=trackR*(1.-std::cos(a));
            }
            const double drop=(e.damage&TrackFault) && side==e.wear.TrackSide() ?
                Smooth(x-1.6,x,u)*Smooth(.11,trackR*1.34,z) : 0.;
            rig[int(Layer::Link)].push_back({base+f*u+Vec{0.,0.,z+.059-drop*.51}
                +Direction(e.yaw).Right()*(side*drop*.23),e.yaw,root.pitch+a,drop*side*.66});
        }
    }
}
}
