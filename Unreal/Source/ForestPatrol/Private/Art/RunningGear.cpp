#include "Art/ShermanArt.h"

namespace Patrol::Art
{
constexpr Color Tyre = 0x292a24, Metal = 0x565244, Rim = 0x78785a, Hub = 0x626749;
constexpr Color Tread = 0x484338, Shine = 0x888377, Dark = 0x39382e;

static Mesh Wheel(bool driven, bool idler)
{
    Mesh m;
    const double r = driven ? .345 : idler ? .296 : .256;
    auto disc = [&](double y, double half, double radius, Color color, int n = 24) {
        m.Tube({0, y-half, 0}, {0, y+half, 0}, radius, color, n);
    };
    disc(0,.165,r*.43,Dark);
    for (int side : {-1,1})
    {
        const double y = side * .117;
        disc(y,.055,r,driven ? Metal : Tyre);
        disc(y,.059,r * .838, Rim);
        disc(y,.062,r * .757, Dark);
        disc(y,.066,r * .409, Hub);
        disc(y + side*.06,.022,r * .266, Rim, 14);
        disc(y + side*.08,.015,r * .15, Hub, 12);
        for (int i = 0; i < 6; ++i)
        {
            const double a = i * Pi / 3.;
            const Vec axis{std::cos(a),0.,std::sin(a)};
            m.Beam(axis*(r*.32) + Vec{0,y+side*.065,0},axis*(r*.79) + Vec{0,y+side*.065,0},.028,.062, Hub);
            const Vec bolt = axis*(r*.305) + Vec{0,y+side*.074,0};
            m.Tube(bolt,bolt+Vec{0,side*.014,0},.014,Shine,6);
        }
        if (driven)
        {
            for (int i = 0; i < 13; ++i)
            {
                const double a = i * 2. * Pi / 13.;
                const Vec edge{std::cos(a),0.,std::sin(a)};
                m.Beam(edge*.33+Vec{0,y,0}, edge*.387+Vec{0,y,0},.093,.061,Shine);
            }
        }
    }
    return m;
}

static Mesh Bogie()
{
    Mesh m;
    m.Box({0,0,.51},{.68,.27,.335},Dark);
    m.Box({0,0,.704},{.86,.38,.1},Hub);
    m.Tube({.24,-.098,.852},{.24,.098,.852},.121,Tyre);
    for (int side : {-1,1})
    {
        const double y = side * .196;
        m.Tube({.24,0,.852},{.24,y*.66,.852},.068,Rim);
        m.Beam({-.064,y*.63,.695},{.252,y*.63,.852},.06,.093,Hub);
        for (double sign : {-1.,1.})
        {
            m.Beam({.38*sign,y,.331},{.15*sign,y,.59},.067,.096,Hub);
            m.Tube({.38*sign,y*.9,.331},{.38*sign,y*1.24,.331},.061,Rim,12);
            m.Box({.258*sign,y,.55},{.116,.095,.26},Hub);
            for (int j = 0; j < 4; ++j)
            {
                const double z = .49+j*.05;
                m.Tube({.106*sign,y*.75,z},{.106*sign,y*.75,z+.041},.096-.006*j,Metal,8);
            }
        }
        m.Box({0,y,.434},{.68,.084,.137},Rim);
        m.Box({0,y,.516},{.55,.094,.048},Hub);
        for (double x : {-.27,-.18,0.,.18,.27})
            m.Tube({x,y,.433},{x,y*1.27,.433},.022,Shine,6);
    }
    return m;
}

static Mesh Shoe()
{
    Mesh m;
    m.Box({0.,0.,0.},{.136,.377,.061},Tread);
    m.Box({0.,0.,-.033},{.117,.31,.016},Dark);
    m.Box({0.,0.,.053},{.073,.046,.092},Metal);
    for (int side : {-1,1})
    {
        m.Beam({-.048,side*.164,-.052},{.028,0.,-.052},.031,.025,Metal);
        m.Box({0.,side*.186,0},{.151,.052,.074},Metal);
        m.Tube({.055,side*.202,.001},{.055,side*.222,.001},.022,Shine,6);
    }
    return m;
}

// Arc length, not a per-frame UV offset. Every shoe, wheel and drive
// sprocket uses the same odometer for its side of the hull.
static void Track(const Chassis& body, int side, std::vector<Pose>& poses)
{
    std::array<Vec, 40> points{};
    std::array<double, 40> lengths{};
    int count = 0;
    const double y = side ? TrackHalf : -TrackHalf;
    auto add = [&](double x, double z) {
        points[count] = {x,y,z};
        if (count) lengths[count] = lengths[count-1] + (points[count] - points[count-1]).Length();
        ++count;
    };
    for (int i = 0; i < 6; ++i) add(WheelX[i], .061 + body.wheels[side*6+i]);
    add(2.086,.117 + body.wheels[side*6+5]*.83);
    for (int j = 0; j <= 10; ++j)
    {
        const double t = -.77 + (Pi*.5+.77)*j/10.;
        add(2.456+std::cos(t)*.379,.638+std::sin(t)*.379);
    }
    for (int j = 2; j >= 0; --j)
    {
        const double x = 1.525*(j-1)+.24;
        add(x,1.017 + .17*(body.wheels[side*6+2*j]+body.wheels[side*6+2*j+1]));
        add(x-.71,.983);
    }
    for (int j = 0; j <= 10; ++j)
    {
        const double t = Pi*.5 + (Pi*.5+.78)*j/10.;
        add(-2.488+std::cos(t)*.333,.666+std::sin(t)*.333);
    }
    add(-2.115, .128+body.wheels[side*6]*.79);
    add(points[0].x,points[0].z);
    const double total = lengths[count-1];
    auto point = [&](double s) {
        s -= std::floor(s/total)*total;
        int i = 1;
        while (i < count-1 && lengths[i] < s) ++i;
        return points[i-1] + (points[i]-points[i-1])*((s-lengths[i-1])/(lengths[i]-lengths[i-1]));
    };
    // Only the fractional phase matters because the links are identical.
    // Reducing it modulo one pitch prevents suspension travel shifting the chain.
    const double phase = std::fmod(body.tracks[side],PitchLink)/PitchLink;
    for (int i = 0; i < ShoeCount; ++i)
    {
        const double s = (i - phase) * total / ShoeCount;
        const Vec tangent = point(s+.065) - point(s-.065);
        poses.push_back({point(s), 0., std::atan2(tangent.z,tangent.x)});
    }
}

Mesh BodyMesh();
Mesh TurretMesh();
Mesh MantletMesh();
Mesh GunMesh();

Mesh MakePart(Part part)
{
    switch (part)
    {
        case Part::Body: return BodyMesh();
        case Part::Turret: return TurretMesh();
        case Part::Mantlet: return MantletMesh();
        case Part::Gun: return GunMesh();
        case Part::Bogie: return Bogie();
        case Part::Wheel: return Wheel(false, false);
        case Part::Sprocket: return Wheel(true, false);
        case Part::Idler: return Wheel(false, true);
        case Part::Shoe: return Shoe();
        case Part::BowGun:
        {
            Mesh m;
            m.Tube({.07,0,0},{BowAim::Length,0,0},.026,0x343733,10);
            m.Tube({.462,0,0},{.501,0,0},.031,0x494b44,10);
            m.Tube({BowAim::Length,0,0},{BowAim::Length+.001,0,0},.014,0x141513,9);
            return m;
        }
        default: return {};
    }
}

const Sherman& CraterLanding::Present(const Sherman& tank,const Crater& crater,bool endedInPit,double dt)
{
    if (!endedInPit || !crater.active || !previous ||
        (tank.hull.position-crater.center).FlatSq()>=Square(Crater::Radius+3.) ||
        (tank.hull.position-display.hull.position).FlatSq()>Square(1.))
    {
        display.hull=tank.hull;
        previous=true;
        lag=0.;
        return tank;
    }
    // Use the last drawn height and spring rates with the final horizontal
    // position. Network frames may arrive several physics ticks apart.
    auto& h=display.hull;
    h.position.x=tank.hull.position.x;
    h.position.y=tank.hull.position.y;
    h.yaw=tank.hull.yaw;
    h.speed=h.yawRate=0.;
    h.ride.value=h.position.z;
    display.gun=tank.gun;
    lag+=std::min(.25,dt);
    while (lag>=Step)
    {
        display.SettleInCrater(crater);
        lag-=Step;
    }
    return display;
}

void Animate(const Sherman& tank, Rig& rig,double slump)
{
    for (auto& batch : rig) batch.clear();
    const Chassis& body = tank.hull;
    for (int side = 0; side < 2; ++side)
    {
        const double y = side ? TrackHalf : -TrackHalf;
        const double distance = body.tracks[side];
        for (int i = 0; i < 6; ++i)
        {
            const double h = body.wheels[side*6+i];
            rig[int(Part::Wheel)].push_back({{WheelX[i],y,.346+h},0.,-distance/.256});
            if (!(i%2))
            {
                const double a = body.wheels[side*6+i+1];
                const double tilt = std::atan2(a-h,.76);
                rig[int(Part::Bogie)].push_back({{.5*(WheelX[i]+WheelX[i+1])+.331*std::sin(tilt),y,.5*(a+h)},0.,tilt});
            }
        }
        rig[int(Part::Sprocket)].push_back({{2.456,y,.638},0.,-distance/.357});
        rig[int(Part::Idler)].push_back({{-2.488,y,.666},0.,-distance/.295});
        Track(body, side, rig[int(Part::Shoe)]);
    }
    rig[int(Part::Body)].push_back({{}});
    rig[int(Part::BowGun)].push_back({BowAim::Socket,body.sight.Bearing(),body.sight.Elevation()});
    rig[int(Part::Turret)].push_back({{RingX, 0., RingHeight}, tank.gun.bearing});
    const Vec pivot = Vec{RingX,0.,BoreHeight} + Direction(tank.gun.bearing) * PivotX;
    // The gun loses support and sinks to its lower stop. No change to
    // the authoritative aim, which may still own a shell in flight.
    const double drop=Smooth(0.,.86,slump);
    const double angle=tank.gun.elevation+(-10.*Deg-tank.gun.elevation)*drop;
    const Vec axis = Direction(tank.gun.bearing,angle);
    rig[int(Part::Mantlet)].push_back({pivot,tank.gun.bearing,angle});
    rig[int(Part::Gun)].push_back({pivot-axis*(tank.gun.recoil*(1.-drop)),tank.gun.bearing,angle});
}
}
