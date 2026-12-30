#include "Battle.h"

namespace Patrol
{
// Armour is in mm, angles in degrees from vertical. These are discrete plate
// zones for play at short range. HP, reloads and patrol speeds are tuning.
const Profile& Stats(Unit type)
{
    static constexpr Profile profiles[] = {
        {5.92,2.90,1.73,2.57,108,34,122,4.0,3.8,{80,30,20},{10,0,10},{50,30,30}},
        { .5, .48,1.33,1.77, 26,31,175,5.4,3.2,{ 0, 0, 0},{ 0,0, 0},{ 0, 0, 0}},
        {3.2,2.46,1.16,1.79, 48,104,210,5.6,0.,{10,0,0},{ 0,0, 0},{10, 0, 0}},
        {4.63,2.48,1.51,2.17,50,14,43,2.7,5.2,{30,20,20},{14,0,10},{30,20,20}},
        {6.87,3.27,1.85,2.79,137,44,155,4.3,3.6,{80,50,40},{55,0,30},{100,45,45}},
        {6.32,3.56,1.82,2.86,164,57,156,5.2,3.,{100,80,80},{10,0,9},{100,80,80}},
        {5.85,2.85,1.77,2.78,MaxHealth,86,112,LoadSeconds,6.,{64,38,38},{47,0,10},{76,51,51}},
        {2.55,1.86,.91,1.38,38,34,89,4.4,0.,{8,0,0},{0,0,0},{8,0,0}}
    };
    return profiles[static_cast<int>(type)];
}

ShotStrength StrengthAt(Unit gun,double travel)
{
    const auto& spec=Stats(gun);
    if (gun==Unit::Rocket) return {spec.penetration,spec.power};
    // Game balance over the short forest sight lines. Lighter projectiles
    // shed more speed. Hull damage follows retained energy, while the
    // ability to defeat an angled plate changes more gradually.
    const double loss=gun==Unit::Luchs?.00265:gun==Unit::Pak38?.0022:gun==Unit::Sherman?.00155:
        gun==Unit::Panzer?.00139:gun==Unit::Panther?.00117:.00102;
    const double energy=Clamp(1.09*std::exp(-loss*std::max(0.,travel)),.53,1.09);
    return {int(std::round(spec.penetration*std::sqrt(energy))),int(std::round(spec.power*energy))};
}

Penetration ArmorTest(Unit type, double facing, Vec incoming, bool turret, int penetration, Vec strike)
{
    const Profile& spec = Stats(type);
    const Vec dir = Direction(facing);
    const double x = -dir.Dot(incoming), y = -dir.Right().Dot(incoming);
    const double sx=strike.x/(spec.length*(turret ? .219 : .5));
    const double sy=strike.y/(spec.width*(turret ? .363 : .5));
    // Resolve the face actually touched. A shallow hit can strike the side
    // even when the shell is traveling almost parallel to the hull.
    const bool edge=std::max(std::abs(sx),std::abs(sy))>.96;
    const bool flank=edge ? std::abs(sy)>std::abs(sx) : std::abs(y)>std::abs(x);
    const Plate side = flank ? Plate::Side : (edge ? sx : x)>0. ? Plate::Front : Plate::Rear;
    const int i = static_cast<int>(side);
    const double slope = turret ? 0. : spec.slope[i]*Deg;
    const double norm = (std::abs(flank?y:x)*std::cos(slope)-incoming.z*std::sin(slope))
        /std::max(.001,incoming.Length());
    const double plate = (turret ? spec.turret[i] : spec.hull[i])/Clamp(norm,.05,1.);
    return {side,plate,penetration>=plate};
}

static bool OnTrack(Unit kind, Vec local)
{
    const double center=kind==Unit::Sherman ? TrackHalf : (Stats(kind).width-TrackWidth(kind))*.5;
    return local.z<(kind==Unit::Luchs ? .85 : 1.01) &&
        std::abs(std::abs(local.y)-center)<TrackWidth(kind)*.5+.039;
}

Vec Route(double s, double offset)
{
    constexpr double turn = Pi*46., loop = 316.+2.*turn;
    s = std::fmod(s+35.,loop);
    if (s<0.) s+=loop;
    s-=35.;
    double x = s, y = offset;
    if (s>281.+turn)
    {
        const double a = (s-281.-turn)/46.+Pi*.5;
        x = -35.+(46.-offset)*std::cos(a);
        y = 46.+(46.-offset)*std::sin(a);
    }
    else if (s>123.+turn)
    {
        x = 246.+turn-s;
        y = 92.-offset;
    }
    else if (s>123.)
    {
        const double a = (s-123.)/46.-Pi*.5;
        x = 123.+(46.-offset)*std::cos(a);
        y = 46.+(46.-offset)*std::sin(a);
    }
    return Surface(x,y+Bend(x));
}
double RouteHeading(double s)
{
    const Vec v = Route(s+1.)-Route(s-1.);
    return std::atan2(v.y,v.x);
}

Vec Enemy::Soldier(int slot) const
{
    if (player) return p;
    const Vec side = Direction(aim).Right();
    const Vec pos = kind==Unit::Gun88 ? p-Direction(aim)*1.14+side*(slot ? .751 : -.751)
        : p + side*(slot ? .69 : -.69);
    return Surface(pos.x,pos.y);
}
void Enemy::CasualtyAt(int slot, Vec hit, Vec incoming, bool he, bool overrun)
{
    const Vec pos=Soldier(slot), from=pos-hit;
    const Vec axis=(he && from.FlatSq()>.093) ? from : incoming;
    const double distance=(from+Vec{0,0,Low() || kind==Unit::Gun88 ? .62 : .94}).Length();
    // Use the wire precision on the host too. Every peer starts the fall
    // with the same pose, support height and direction even on a late join.
    const auto angle=[](double v) { return std::round(Wrap(v)/Deg)*Deg; };
    const Vec place=Surface(std::round(pos.x*100.)*.01,std::round(pos.y*100.)*.01);
    const bool tube=kind==Unit::Rocket && !rifle && (slot==0 || (!(members&1) && fallen[0].age>0.));
    fallen[slot]={place,angle(aim),angle(std::atan2(axis.y,axis.x)),overrun ? Fall::Crushed :
        !he ? Fall::Shot : distance<1.98 ? Fall::Blast : Fall::Thrown,0.,tube,Low() || kind==Unit::Gun88};
}
Vec Enemy::AimAt() const
{
    if (kind==Unit::Rocket) return Soldier((members&1) ? 0 : 1)+Vec{0,0,Low() ? .61 : 1.07};
    return p + Vec{0,0,FieldGun(kind) ? (kind==Unit::Pak38 ? .94 : 1.21) : Stats(kind).bodyHeight-.31};
}
Vec Enemy::Breech() const
{
    if (player) return p+Direction(aim).Right()*lean+Vec{0,0,(prone ? .405 : Low() ? 1.014 : 1.595)-std::abs(lean)*.14};
    if (kind==Unit::Rocket) return Soldier((members&1) ? 0 : 1)+Vec{0,0,Low() ? .84 : 1.43};
    if (kind==Unit::Gun88) return p+Vec{0,0,1.24};
    if (kind==Unit::Pak38) return p+Vec{0,0,.94};
    const Profile& spec = Stats(kind);
    return p+Vec{0,0,spec.bodyHeight+.42*(spec.height-spec.bodyHeight)}+Direction(aim)*1.03;
}
Vec Enemy::Muzzle() const
{
    const double length = kind==Unit::Rocket ? .88 : kind==Unit::Gun88 ? 4.76 : kind==Unit::Luchs ? 1.13 :
        kind==Unit::Pak38 ? 2.85 : kind==Unit::Panzer ? 2.97 : 4.04;
    return Breech()+Direction(aim,elevation)*(length-recoil);
}

int Battle::Remaining() const
{
    int left = 0;
    for (int i=0; i<count; ++i) left+=units[i].Up();
    return left;
}
int Battle::Closest(Vec p) const
{
    int pick=-1;
    double distance=1.e9;
    for (int i=0; i<count; ++i)
    {
        const double d = (p-units[i].p).FlatSq();
        if (units[i].Up() && d<distance) { pick=i; distance=d; }
    }
    return pick;
}

void Battle::Start(Field& world, Sherman& tank, Mission choice)
{
    world.crater={};
    *this = Battle{};
    mission = choice;
    for (Prop& prop : world.objects)
        prop.broken=prop.barricade ? mission!=Mission::Ambush :
            (mission==Mission::Ambush && prop.footpath) || (Active() && prop.kind==Kind::Target);
    tank.Place();
    if (!Active() || choice==Mission::Ambush) return;
    tank.gun.round=Shell::AP;
    auto spawn = [&](Unit kind, double road, double offset, double rotation = 0.) {
        Enemy& bot = units[count++];
        bot.kind=kind;
        bot.p=bot.firingPoint=bot.goal=Route(road,offset);
        bot.origin=bot.road=road;
        bot.offset=offset;
        bot.yaw=bot.aim=Wrap(RouteHeading(road)+Pi+rotation);
        bot.hp=Stats(kind).hp;
        bot.members=kind==Unit::Rocket || kind==Unit::Gun88 ? 3 : 0;
        bot.reload=kind==Unit::Panzer ? 4.3 : 1.25;
        bot.decision=kind==Unit::Panzer ? .55 : 1.8;
    };
    spawn(Unit::Panzer,38.,-1.56,.12);
    if (choice==Mission::Patrol)
    {
        spawn(Unit::Rocket,86.,2.3);
        spawn(Unit::Luchs,155.,-1.42);
        spawn(Unit::Gun88,252.,1.32);
        spawn(Unit::Panther,333.,-1.62);
        spawn(Unit::Rocket,418.,-2.2);
        spawn(Unit::Tiger,503.,1.63);
    }
    const Gunner first = tank.Lay(units[0].AimAt());
    tank.gun.bearing=first.bearing;
    tank.gun.elevation=first.elevation;
}

// Intersect finite sweeps with oriented boxes, keeping the earliest entry
// across terrain, foliage, individual soldiers, hulls and rotating turrets.
static bool CutBox(Vec a, Vec v, Vec base, double yaw, double len, double width,
                   double bottom, double top, double& nearest)
{
    const Vec delta = a-base, axis = Direction(yaw);
    double start=0., end=nearest;
    auto cut = [&](double x, double dx, double lo, double hi) {
        if (std::abs(dx)<1.e-9) return x>=lo && x<=hi;
        double p=(lo-x)/dx, q=(hi-x)/dx;
        if (q<p) std::swap(p,q);
        start=std::max(start,p);
        end=std::min(end,q);
        return start<=end;
    };
    if (!cut(delta.z,v.z,bottom,top) || !cut(delta.Dot(axis),v.Dot(axis),-len,len) ||
        !cut(delta.Dot(axis.Right()),v.Dot(axis.Right()),-width,width)) return false;
    nearest=start;
    return true;
}

Contact Battle::Trace(const Field& world, Vec from, Vec to, std::span<const int> ignored, bool bullet,int shooter) const
{
    Contact hit=world.Trace(from,to,ignored);
    const Vec v=to-from;
    double nearest=hit.hit ? (hit.point-from).Length()/std::max(.00001,v.Length()) : 1.;
    for (int i=0; i<count; ++i)
    {
        if (i==shooter) continue;
        const Enemy& bot=units[i];
        const Profile& spec=Stats(bot.kind);
        auto box=[&](int part, Vec p, double yaw, double l, double w, double z0, double z1,
                     HitZone zone=HitZone::Chest) {
            if (CutBox(from,v,p,yaw,l,w,z0,z1,nearest)) hit={from+v*nearest,-1,true,i,part,zone};
        };
        if (bot.kind==Unit::Rocket)
        {
            for (int j=0; j<2; ++j) if (bot.members&(1<<j))
            {
                const Vec pos=bot.Soldier(j);
                if (bullet)
                {
                    // A prone soldier's long axis runs along the ground.
                    // Aim and lean move the upper hit volumes with the pose.
                    const Vec f=Direction(bot.aim),right=f.Right();
                    if (bot.prone)
                    {
                        box(j,pos-f*.905,bot.aim,.405,.221,0.,.255,HitZone::Leg);
                        box(j,pos-f*.205,bot.aim,.322,.184,.04,.414);
                        for (double side:{-.231,.231})
                            box(j,pos+right*side,bot.aim,.305,.064,.043,.348,HitZone::Arm);
                        box(j,pos+f*.199,bot.aim,.155,.136,.257,.55,HitZone::Head);
                    }
                    else
                    {
                        const double hip=bot.Low()?.45:.812,neck=bot.Low()?.88:1.52;
                        const Vec shoulder=pos+right*(bot.lean*.61);
                        box(j,pos,bot.aim,bot.Low()?.28:.172,.195,0.,hip,HitZone::Leg);
                        box(j,shoulder,bot.aim,.184,.164,hip,neck);
                        for (double side:{-.216,.216})
                            box(j,shoulder+right*side,bot.aim,.176,.053,hip,neck-.038,HitZone::Arm);
                        box(j,pos+right*bot.lean,bot.aim,.143,.139,neck,neck+.25,HitZone::Head);
                    }
                    continue;
                }
                if (bot.prone)
                {
                    box(j,pos-Direction(bot.aim)*.52,bot.aim,.79,.23,0.,.42);
                    box(j,pos+Direction(bot.aim)*.22,bot.aim,.16,.15,.29,.55);
                    continue;
                }
                const double height=bot.Low() ? 1.13 : 1.77;
                const Vec lean=Direction(bot.aim).Right()*bot.lean;
                box(j,pos+lean*.47,bot.aim,.19,.235,0.,height-.25);
                box(j,pos+lean,bot.aim,.14,.14,height-.25,height);
            }
        }
        else if (bot.kind==Unit::Pak38)
        {
            box(0,bot.p,bot.yaw,1.03,.92,.11,.56);
            box(0,bot.p,bot.aim,.79,.23,.47,bot.Up() ? 1.04 : .72);
            if (bot.Up()) box(1,bot.p+Direction(bot.aim)*.28,bot.aim,.14,.92,.47,1.38);
        }
        else if (bot.kind==Unit::Gun88)
        {
            // The heavy carriage stops rounds. A smaller breech leaves the two
            // kneeling men exposed to enfilade fire, behind the frontal shield.
            if (bullet && bot.Up())
            {
                box(0,bot.p,bot.aim,1.48,1.13,.16,.52);
                box(0,bot.p,bot.aim,1.14,.38,.46,1.31);
                for (int j=0;j<2;++j) if (bot.members&(1<<j))
                {
                    const auto pos=bot.Soldier(j);
                    box(j+2,pos,bot.aim,.23,.243,.28,.52,HitZone::Leg);
                    box(j+2,pos,bot.aim,.21,.163,.52,.98);
                    for (double side:{-.213,.213})
                        box(j+2,pos+Direction(bot.aim).Right()*side,bot.aim,.187,.051,.52,.954,HitZone::Arm);
                    box(j+2,pos,bot.aim,.143,.139,.98,1.23,HitZone::Head);
                }
            }
            else box(0,bot.p,bot.aim,1.48,1.13,.16,bot.Up()? 1.31 : .84);
            if (bot.Up()) box(1,bot.p+Direction(bot.aim)*.32,bot.aim,.15,1.18,.58,1.83);
        }
        else
        {
            box(0,bot.p,bot.yaw,spec.length*.5,spec.width*.5,.09,spec.bodyHeight);
            box(1,bot.p,bot.aim,spec.length*.219,spec.width*.363,spec.bodyHeight,spec.height);
        }
    }
    return hit;
}

Contact Battle::Predict(const Field& world, const Sherman& tank) const
{
    Vec p=tank.Pivot();
    const Vec muzzle=tank.Muzzle(), velocity=tank.Axis()*MuzzleSpeed;
    for (int i=1; i<=32; ++i)
    {
        const double t=Step*2.*i;
        const Vec q=muzzle+velocity*t-Vec{0,0,4.905*t*t};
        const Contact hit=Trace(world,p,q);
        if (hit.hit) return hit;
        p=q;
    }
    return {p};
}
Contact Battle::Observe(const Field& world, Vec eye, Vec dir, std::span<const int> ignored) const
{
    // Bound sight and trace in small sections to avoid a map-wide query.
    const Vec unit=dir*(1./std::max(.001,dir.Length()));
    for (int i=1; i<=18; ++i)
    {
        const Contact hit=Trace(world,eye+unit*(10.*(i-1)),eye+unit*(10.*i),ignored);
        if (hit.hit) return hit;
    }
    return {eye+unit*180.};
}

void Battle::Designate(const Field& world, const Sherman& tank, Vec requested)
{
    if (!commanderAlive || Finished()) return;
    const Vec eye=CommanderEye(tank);
    const Vec delta=requested-eye;
    if (!std::isfinite(delta.Dot(delta)) || delta.Length()>182. || delta.Length()<2.) return;
    // Only the host decides which object is visible from the cupola.
    const Contact hit=Trace(world,eye,requested+delta*(.26/delta.Length()));
    mark={hit.point,MarkSeconds,hit.actor};
    if (hit.actor>=0 && units[hit.actor].Up()) units[hit.actor].spotted=MarkSeconds;
    if (outcome==Outcome::Waiting) outcome=Outcome::Fighting;
}

// The two hulls can be facing different directions. Project onto each
// vehicle's longitudinal and lateral axes and allow motion out of contact.
// Barrels can pass over a wreck without acting like a solid track guard.
bool Battle::Obstructed(Vec from, Vec to, double fromYaw, double toYaw) const
{
    for (int i=0; i<count; ++i)
    {
        const Enemy& bot=units[i];
        if (bot.kind==Unit::Rocket || (to-bot.p).FlatSq()>Square(8.)) continue;
        const Vec b=Direction(bot.yaw);
        const Profile& spec=Stats(bot.kind);
        const auto depth=[&](Vec center, double yaw)
        {
            const Vec a=Direction(yaw);
            double nearest=100.;
            for (const Vec axis : {a,a.Right(),b,b.Right()})
            {
                const double self=2.755*std::abs(a.Dot(axis))+1.37*std::abs(a.Right().Dot(axis));
                const double other=.489*(spec.length*std::abs(b.Dot(axis))+spec.width*std::abs(b.Right().Dot(axis)));
                nearest=std::min(nearest,self+other-std::abs((center-bot.p).Dot(axis)));
            }
            return nearest;
        };
        const double overlap=depth(to,toYaw);
        if (overlap>0. && overlap>depth(from,fromYaw)+1.e-9) return true;
    }
    return false;
}

void Battle::Prepare(Sherman& tank, Orders& input)
{
    if (Finished()) { input={}; input.driver.brake=true; input.gunner={tank.gun.bearing,tank.gun.elevation}; return; }
    hatch=Approach(hatch,hatchOpen ? 1. : 0.,Step/HatchSeconds);
    if (outcome==Outcome::Waiting && (input.gunner.fire || input.driver.throttle || input.driver.steer || input.bow || input.coax))
        outcome=Outcome::Fighting;
    if (input.shell!=tank.gun.round)
    {
        tank.gun.round=input.shell;
        tank.gun.reload=std::max(2.4,tank.gun.reload);
        tank.events.push_back({EventType::Swap,tank.hull.position});
    }
    // Hull integrity never regenerates. One continuous, stationary, undisturbed
    // hold repairs one module. Taking a penetrating hit cancels the work.
    if (mechanic)
    {
        input.driver={0.,0.,true};
        input.bow=false;
        if (door<0.)
        {
            door=Approach(door,0.,Step);
            if (!door) StopService();
        }
        else if (door>0.) door=Approach(door,0.,Step);
        else if (input.repair) Refit(tank,servicePoint,repair);
        else repair=0.;
    }
    else if (input.repair && damage && !(damage&TrackFault) && sinceHit>5. && std::abs(tank.hull.speed)<.12 &&
        !input.driver.throttle && !input.driver.steer && !input.gunner.fire && !input.bow && !input.coax)
    {
        repair+=Step;
        input.driver.brake=true;
        if (repair>=RepairSeconds)
        {
            const int fixed=(damage&EngineFault)? EngineFault : TraverseFault;
            damage=static_cast<uint8_t>(damage&~fixed);
            tank.events.push_back({EventType::Repaired,tank.hull.position,-1,0.,fixed});
            repair=0.;
        }
    }
    else repair=0.;
    if (DriverLost()) { input.driver={0.,0.,true}; input.bow=false; }
    // Track damage stops the hull. The driver's ball mount still moves.
    if (damage&TrackFault) input.driver={0.,0.,true,input.driver.sight};
    if (damage&EngineFault) input.driver.throttle*=.39;
}

// A blast can pass through leaves and thin wooden fences. Earth, tree trunks,
// logs and buildings intercept fragmentation.
static bool Shielded(const Field& world, Vec burst, Vec target)
{
    std::array<int,12> skip{};
    burst.z+=.12;
    for (int n=0; n<12; ++n)
    {
        const Contact hit=world.Trace(burst,target,{skip.data(),static_cast<size_t>(n)});
        if (!hit.hit) return false;
        if (hit.index<0 || world.objects[hit.index].Solid()) return true;
        skip[n]=hit.index;
    }
    return true;
}

void Battle::PassingFire(const Field& world,const Sherman& tank,Vec start,Vec end,bool fromSherman,
                         double intensity,double radius,bool sustained)
{
    const Vec v=end-start;
    const double length2=v.Dot(v);
    const auto& h=tank.hull;
    const auto expose=[&](Vec ear,double& stress) {
        const double u=length2>.0001?Clamp((ear-start).Dot(v)/length2):0.;
        const Vec point=start+v*u;
        const double distance=(ear-point).Length();
        if (distance>=radius) return;
        // Test from just before the impact, so the far face of a log,
        // gun shield or hull really protects someone behind it.
        const Vec probe=point-v*std::min(u,.081/std::max(.001,std::sqrt(length2)));
        double gain=1.-Smooth(.28,radius,distance);
        if (Shielded(world,probe,ear)) return;
        const Vec local=h.Inverse(probe-h.position), ray=h.Inverse(ear-probe);
        double t=1.;
        if (CutBox(local,ray,{},0.,2.91,1.43,.13,1.77,t) ||
            CutBox(local,ray,{RingX,0.,0.},tank.gun.bearing,1.27,1.10,1.77,2.78,t)) gain*=.08;
        if (mission==Mission::Ambush) for (int i=6;i<count;++i)
        {
            const auto& gun=units[i];
            if (gun.Up() && gun.kind==Unit::Pak38 &&
                CutBox(probe,ear-probe,gun.p+Direction(gun.aim)*.28,gun.aim,.14,.92,.47,1.38,t)) gain*=.22;
        }
        // One shell sampled over multiple ticks must not count as a burst.
        const double push=gain*intensity;
        stress=sustained?std::max(stress,push):Clamp(stress+push*(1.-.26*stress));
    };
    if (!fromSherman)
    {
        if (Exposed()) expose(CommanderEye(tank),exposedShock);
        else if (WorkingOutside()) expose(servicePoint+Vec{0,0,1.05},exposedShock);
    }
    for (int i=0;i<count;++i)
    {
        const auto& man=units[i];
        if (!man.Up() || man.tanker==fromSherman) continue;
        if (man.kind==Unit::Gun88)
        {
            // Either surviving loader can be pinned, but one passing
            // round should only add pressure to the gun crew once.
            double level=pressure[i];
            for (int j=0;j<2;++j) if (man.members&(1<<j))
            {
                double member=pressure[i];
                expose(man.Soldier(j)+Vec{0,0,1.06},member);
                level=std::max(level,member);
            }
            pressure[i]=level;
            continue;
        }
        if (man.kind!=Unit::Rocket) continue;
        const Vec head=man.p+Direction(man.aim).Right()*man.lean+
            Vec{0,0,man.prone?.34:man.Low()?.92:1.43};
        expose(head,pressure[i]);
    }
}

Burst Battle::Impact(const Field& world, Sherman& tank, const Contact& hit)
{
    const bool he=tank.gun.projectileRound==Shell::HE;
    const auto strength=StrengthAt(Unit::Sherman,tank.gun.travel);
    Burst response=Burst::Ground;
    bool successful=false;
    for (int i=0; i<count; ++i)
    {
        Enemy& bot=units[i];
        const bool direct=i==hit.actor;
        if (direct && bot.kind!=Unit::Rocket) response=he ? Burst::HighExplosive : Burst::Armor;
        if (bot.tanker || !bot.Up() || (!direct && (!he || (hit.point-bot.p).FlatSq()>36.))) continue;
        if (FieldGun(bot.kind) && direct)
        {
            const Vec axis=Direction(bot.aim), local=hit.point-bot.p;
            bot.wear.Record({local.Dot(axis),local.Dot(axis.Right()),local.z},
                he ? ScarType::Scorch : ScarType::Breach,true);
        }
        int amount=0;
        bool track=false;
        if (bot.kind==Unit::Rocket)
        {
            if (direct) response=he ? Burst::InfantryHE : Burst::InfantryAP;
            for (int j=0; j<2; ++j) if (bot.members&(1<<j))
            {
                const Vec center=bot.Soldier(j)+Vec{0,0,.91};
                if ((direct && hit.part==j) || (he && (center-hit.point).Length()<=4.6 && !Shielded(world,hit.point,center)))
                {
                    bot.CasualtyAt(j,hit.point,tank.gun.velocity,he);
                    bot.members&=~(1<<j);
                    amount+=13;
                }
            }
        }
        else if (FieldGun(bot.kind))
        {
            if (direct || ((bot.AimAt()-hit.point).Length()<3.6 && !Shielded(world,hit.point,bot.AimAt())))
                amount=he ? 60 : int(std::round(29.*strength.power/Stats(Unit::Sherman).power));
        }
        else if (direct)
        {
            const Vec axis=Direction(hit.part ? bot.aim : bot.yaw), local=hit.point-bot.p;
            const Vec point{local.Dot(axis),local.Dot(axis.Right()),local.z-(hit.part ? Stats(bot.kind).bodyHeight : 0.)};
            const auto plate=ArmorTest(bot.kind,hit.part ? bot.aim : bot.yaw,tank.gun.velocity,hit.part==1,
                                        strength.penetration,point);
            track=!hit.part && OnTrack(bot.kind,point);
            bot.wear.Record(point,track ? ScarType::Track : he ? ScarType::Scorch :
                plate.through ? ScarType::Breach : ScarType::Spall,hit.part!=0);
            if (track)
            {
                bot.damage|=TrackFault;
                bot.moveUntil=0.;
                amount=he ? 5 : int(std::round(10.*strength.power/Stats(Unit::Sherman).power));
                tank.events.push_back({EventType::TrackHit,hit.point,i});
            }
            else if (he)
            {
                amount=bot.kind==Unit::Luchs ? 22 : 5;
                tank.events.push_back({EventType::GlancingHE,hit.point,i});
            }
            else if (!plate.through)
            {
                response=Burst::Ricochet;
                tank.events.push_back({EventType::Glance,hit.point,i,0.,static_cast<int>(plate.thickness)});
            }
            else
            {
                amount=strength.power+(plate.side==Plate::Rear ? 35 : plate.side==Plate::Side ? 14 : 0);
                if (hit.part) { bot.gunDisabled=3.6; bot.lock=0.; }
                else if (plate.side==Plate::Rear) bot.damage|=EngineFault;
            }
        }
        if (amount<=0) continue;
        successful=true;
        bot.spotted=std::max(bot.spotted,2.);
        amount=std::min(amount,bot.hp);
        bot.hp-=amount;
        if (bot.Up())
        {
            if (!bot.Tank() || (!he && !track))
                tank.events.push_back({EventType::Hit,hit.point,i,0.,amount});
        }
        else
        {
            if (FieldGun(bot.kind) && mission!=Mission::Ambush)
            {
                for (int j=0;j<2;++j) if (bot.fallen[j].cause==Fall::None)
                    bot.CasualtyAt(j,hit.point,tank.gun.velocity,he);
                bot.members=0;
            }
            bot.drive=bot.lock=0.;
            bot.sees=false;
            tank.events.push_back({EventType::Destroyed,bot.p,i,bot.yaw,amount});
            if (mark.id==i) mark.time=0.;
        }
    }
    if (successful) ++tank.gun.hits;
    return response;
}

// Body above the cupola, in hull space. Both the direct sweep and a nearby
// detonation use the same volume while the commander moves onto the .50.
struct HatchTarget
{
    static constexpr double Length=.205, Width=.245, Top=.16;
    Vec eye;
    double yaw,bottom;
    HatchTarget(const Battle& war,const Sherman& tank)
    {
        eye=tank.hull.Inverse(war.CommanderEye(tank)-tank.hull.position);
        yaw=tank.gun.bearing+war.mg.Raised()*Wrap(war.mg.bearing-tank.gun.bearing);
        bottom=std::max(-.43,CupolaHeight+.13-eye.z);
    }
    bool Hit(Vec start,Vec ray,double& nearest) const
    {
        return CutBox(start,ray,eye,yaw,Length,Width,bottom,Top,nearest);
    }
    bool InBlast(Vec point) const
    {
        if (point.z<Stats(Unit::Sherman).height-1.e-6) return false;
        const Vec d=point-eye,axis=Direction(yaw);
        const double dx=std::max(0.,std::abs(d.Dot(axis))-Length);
        const double dy=std::max(0.,std::abs(d.Dot(axis.Right()))-Width);
        const double dz=d.z-Clamp(d.z,bottom,Top);
        return dx*dx+dy*dy+dz*dz<=Square(.35);
    }
};

Burst Battle::Incoming(Sherman& tank, const Enemy& source, Vec hit, Vec velocity)
{
    const auto spec=StrengthAt(source.kind,source.shotDistance);
    const Chassis& h=tank.hull;
    const Vec local=h.Inverse(hit-h.position);
    const bool turret=local.z>=Stats(Unit::Sherman).bodyHeight;
    const Vec axis=Direction(tank.gun.bearing), rel=local-Vec{RingX,0.,TurretBase};
    const Vec point=turret ? Vec{rel.Dot(axis),rel.Dot(axis.Right()),rel.z} : local;
    const auto plate=ArmorTest(Unit::Sherman,turret?tank.gun.bearing:0.,h.Inverse(velocity),turret,spec.penetration,point);
    const bool low=OnTrack(Unit::Sherman,local);
    wear.Record(point,low ? ScarType::Track : plate.through ? ScarType::Breach : ScarType::Spall,turret);
    if (Exposed() && turret)
    {
        if (source.kind==Unit::Rocket)
        {
            if (HatchTarget(*this,tank).InBlast(local)) LoseCommander(tank,hit,true);
        }
        else if (source.kind!=Unit::Pak38 && (hit-CommanderEye(tank)).Length()<(plate.through ? 1.88 : .94))
            LoseCommander(tank,hit);
    }
    const double yaw=std::atan2(-velocity.y,-velocity.x);
    // The track guard and upper edge can catch a grazing rocket. Break
    // the links only on a square, penetrating strike into the running gear.
    const Vec approach=h.Inverse(velocity)*(1./std::max(.01,velocity.Length()));
    const bool direct=plate.through && local.z>=.14 && local.z<=.815 &&
        (std::abs(local.x)>2.88 ? std::abs(approach.x)>.69 && std::abs(std::abs(local.y)-TrackHalf)<.192 :
        std::abs(approach.y)>.67);
    const bool broken=low && (mission!=Mission::Ambush || direct);
    if (broken) { damage|=TrackFault; repair=sinceHit=0.; }
    if (!plate.through)
    {
        tank.events.push_back({EventType::Deflect,hit,-1,yaw,broken?TrackFault:0});
        return Burst::Ricochet;
    }
    if (turret) damage|=TraverseFault;
    else if (!low && (plate.side==Plate::Rear || local.x<-1.52)) damage|=EngineFault;
    int power=spec.power;
    if (mission==Mission::Ambush && !low)
    {
        // Only penetrations through occupied positions can claim a crewman.
        // A shot into the rear engine bay is a mobility and hull hit instead.
        if (source.kind==Unit::Rocket)
            power=plate.side==Plate::Rear ? 76 : plate.side==Plate::Side ? 62 : 47;
        const Vec ray=h.Inverse(velocity)*(1./std::max(.01,velocity.Length()));
        auto station=[&](int seat,Vec center,double radius) {
            // A fresh crew gets a chance to react to the first light-gun hit.
            // A direct hit on someone above the hatch is resolved separately.
            if (source.kind==Unit::Pak38 && health==MaxHealth) return;
            // The exposed commander's upper body has moved out of the seat.
            if (seat==2 && source.kind==Unit::Rocket && Exposed()) return;
            const Vec delta=center-local;
            const Vec miss=delta-ray*Clamp(delta.Dot(ray),0.,2.05);
            if (miss.Dot(miss)<Square(radius)) struckSeats|=1<<seat;
        };
        if (!turret) station(0,{1.66,-.69,1.27},.38);
        else
        {
            const Vec center{RingX,0,0};
            station(1,center+axis*.38+axis.Right()*.46+Vec{0,0,2.04},.355);
            station(2,center-axis*.37+axis.Right()*.39+Vec{0,0,2.44},.33);
        }
    }
    const int loss=std::min(health,low ? std::max(1,spec.power/8) : power);
    health-=loss;
    repair=sinceHit=0.;
    tank.hull.roll.velocity+=velocity.Dot(h.Right())>0. ? .25 : -.25;
    tank.hull.pitch.velocity+=velocity.Dot(h.Forward())>0. ? -.22 : .22;
    tank.events.push_back({health ? EventType::Wounded : EventType::CrewLost,hit,-1,yaw,loss});
    if (!health && mission!=Mission::Ambush) outcome=Outcome::Lost;
    return Burst::Armor;
}
void Battle::Fly(Field& world, Sherman& tank, Enemy& bot)
{
    if (!bot.inFlight) return;
    const Vec previous=bot.projectile;
    if (!bot.flight) bot.shotDistance=0.;
    const Vec start=bot.flight==0. ? bot.Breech() : previous;
    bot.flight+=Step;
    bot.projectile=bot.projectile+bot.velocity*Step-Vec{0.,0.,4.905*Step*Step};
    bot.velocity.z-=9.81*Step;
    const Vec v=bot.projectile-start;
    bot.shotDistance+=(bot.projectile-previous).Length();
    const Contact obstruction=world.Trace(start,bot.projectile);
    double nearest=obstruction.hit ? (obstruction.point-start).Length()/std::max(.0001,v.Length()) : 1.;
    // A vehicle or wreck on the firing line stops the shot.
    bool blocked=obstruction.hit;
    for (int i=0; i<count; ++i)
    {
        const Enemy& other=units[i];
        if (&bot==&other || other.kind==Unit::Rocket) continue;
        const Profile& armor=Stats(other.kind);
        blocked |= CutBox(start,v,other.p,other.yaw,armor.length*.5,armor.width*.5,.12,armor.bodyHeight,nearest);
        blocked |= CutBox(start,v,other.p,other.aim,armor.length*.22,armor.width*.36,armor.bodyHeight,armor.height,nearest);
    }
    const Chassis& h=tank.hull;
    const Vec local=h.Inverse(start-h.position), ray=h.Inverse(v);
    bool hit=CutBox(local,ray,{},0.,2.91,1.43,.13,1.77,nearest);
    hit |= CutBox(local,ray,{RingX,0.,0.},tank.gun.bearing,1.27,1.10,1.77,2.78,nearest);
    // The upper body is an extra target only while it protrudes above the
    // rim. Compare against the existing sweep so cover and armor win first.
    const bool person=Exposed() && HatchTarget(*this,tank).Hit(local,ray,nearest);
    Enemy* walker=nullptr;
    if (mission==Mission::Ambush) for (int i=0;i<count;++i)
    {
        auto& man=units[i];
        if (!man.tanker || !man.Up()) continue;
        const Vec center=man.p+Direction(man.aim).Right()*man.lean*.6-Direction(man.aim)*(man.prone?.39:0.);
        if (CutBox(start,v,center,man.aim,man.prone?.91:.24,.24,0.,man.prone?.49:man.Low()?1.13:1.77,nearest))
            walker=&man;
    }
    PassingFire(world,tank,start,start+v*nearest,false,.62,4.7,true);
    if (hit || blocked || person || walker)
    {
        bot.inFlight=false;
        const Vec p=start+v*nearest;
        bot.shotDistance=std::max(0.,bot.shotDistance-(bot.projectile-p).Length());
        const double angle=std::atan2(bot.velocity.y,bot.velocity.x);
        Burst response=Burst::Ground;
        const bool rocket=bot.kind==Unit::Rocket;
        if (walker)
        {
            walker->CasualtyAt(0,p,bot.velocity,rocket);
            walker->hp=walker->members=0;
            response=rocket?Burst::InfantryHE:Burst::InfantryAP;
        }
        else if (person)
        {
            LoseCommander(tank,p,rocket);
            response=rocket?Burst::InfantryHE:Burst::InfantryAP;
        }
        else if (hit) response=health?Incoming(tank,bot,p,bot.velocity):Burst::Armor;
        else if (obstruction.index>=0 && (p-obstruction.point).Length()<.01)
        {
            Prop& prop=world.objects[obstruction.index];
            if (!prop.Solid())
            {
                prop.broken=true;
                tank.events.push_back({EventType::Crack,prop.base,obstruction.index,angle});
            }
        }
        // A passing rocket is silent here. Only an actual impact outside the
        // armor and within reach of the exposed body can also catch him.
        if (rocket && (walker || (!person && !hit)) && Exposed() &&
            HatchTarget(*this,tank).InBlast(h.Inverse(p-h.position)) && !Shielded(world,p,CommanderEye(tank)))
        {
            LoseCommander(tank,p,true);
            response=Burst::InfantryHE;
        }
        tank.events.push_back({EventType::Blast,p,int(&bot-units.data()),angle,int(response)});
    }
    if (bot.flight>2. || v.Length()*bot.flight>2.5) bot.inFlight=false;
}

// Playtest values, tuned to the forest's short sight lines. Falloff and
// placement are resolved once by the authority for all small-arms mounts.
int BulletDamage(SmallArm weapon,HitZone zone,double distance)
{
    if (zone==HitZone::Head) return SoldierHealth;
    struct Power { int chest,arm,leg; double nearRange,farRange,retained; };
    static constexpr Power loads[]={
        {5,3,3,12.,62.,.52}, {5,3,3,22.,96.,.54}, {6,3,4,19.,88.,.55},
        {13,6,7,53.,145.,.65}, {11,7,8,61.,144.,.72}, {16,10,11,83.,175.,.63}
    };
    const auto& v=loads[int(weapon)];
    const int raw=zone==HitZone::Arm?v.arm:zone==HitZone::Leg?v.leg:v.chest;
    return int(std::round(raw*(1.-(1.-v.retained)*Smooth(v.nearRange,v.farRange,distance))));
}

// Returns true only for an irreversible loss. A downed teammate stays
// targetable in the prone pose. The match owns rescue and bleed-out timing.
bool Enemy::Wound(int member,SmallArm weapon,HitZone zone,double distance)
{
    const int amount=BulletDamage(weapon,zone,distance);
    if (!player)
    {
        injuries[member]+=amount;
        return injuries[member]>=SoldierHealth;
    }
    hp=std::max(0,hp-amount);
    if (hp) return false;
    if (!down && zone!=HitZone::Head && amount<SoldierHealth &&
        !(zone==HitZone::Chest && weapon==SmallArm::Browning50))
    {
        down=prone=true;
        hp=1;
        drive=lean=0.;
        return false;
    }
    return true;
}

static HitZone HatchZone(Vec impact,double bearing)
{
    if (impact.z>=-.108) return HitZone::Head;
    return std::abs(impact.Dot(Direction(bearing).Right()))>.15?HitZone::Arm:HitZone::Chest;
}

void Battle::RifleShot(const Field& world,Sherman& tank,int index,Vec from,Vec axis,SmallArm weapon)
{
    const Vec ray=axis*175.;
    const Contact cover=Trace(world,from,from+ray,{},true,index);
    double t=cover.hit ? (cover.point-from).Length()/175. : 1.;
    const Chassis& h=tank.hull;
    const Vec p=h.Inverse(from-h.position),v=h.Inverse(ray);
    bool steel=CutBox(p,v,{},0.,2.91,1.43,.13,1.77,t);
    steel|=CutBox(p,v,{RingX,0.,0.},tank.gun.bearing,1.27,1.10,1.77,2.78,t);
    const Vec eye=h.Inverse(CommanderEye(tank)-h.position);
    const bool crew=index>=0 && index<count && units[index].tanker;
    const bool hit=!crew && Exposed() && CutBox(p,v,eye,tank.gun.bearing,.194,.224,
        std::max(-.42,CupolaHeight+.13-eye.z),.14,t);
    const Vec end=from+ray*t;
    const double range=(end-from).Length();
    PassingFire(world,tank,from,end,crew,.35,3.15);
    int wound=steel?SteelHit(weapon):0;
    if (hit)
    {
        const HitZone zone=HatchZone(p+v*t-eye,tank.gun.bearing);
        commanderCondition=std::max(0,commanderCondition-BulletDamage(weapon,zone,range));
        wound=commanderCondition?1:0;
    }
    else if (!steel && cover.actor>=0)
    {
        auto& target=units[cover.actor];
        if (target.player && target.Up() && target.tanker!=crew)
        {
            const bool fatal=target.Wound(0,weapon,cover.zone,range);
            wound=fatal?2:1;
            if (fatal)
            {
                target.CasualtyAt(0,end,axis,false);
                target.members=0;
                target.drive=0.;
            }
        }
    }
    tank.events.push_back({EventType::SmallArms,end,index,std::atan2(axis.y,axis.x),wound});
    if (hit && !commanderCondition) LoseCommander(tank,end);
}

Vec Enemy::SmallArmsMuzzle() const
{
    if (player) return Breech()+Direction(aim,elevation)*.77;
    if (kind==Unit::Rocket) return Soldier(1)+Vec{0,0,1.18}+Direction(aim)*.62;
    const double exit=std::max(.44,Stats(kind).length*.219-1.03+.07);
    return Breech()+Direction(aim)*exit+Direction(aim).Right()*.37+Vec{0,0,.08};
}

void Battle::Suppress(const Field& world, Sherman& tank, int index)
{
    Enemy& bot=units[index];
    const bool rifle=bot.kind==Unit::Rocket;
    const bool exposedDriver=WorkingOutside();
    const Vec muzzle=bot.SmallArmsMuzzle(),eye=exposedDriver?servicePoint+Vec{0,0,.97}:CommanderEye(tank);
    const Vec sight=eye-muzzle;
    const double range=sight.Length();
    if ((!Exposed() && !exposedDriver) || !bot.sees || bot.gunDisabled>0. || FieldGun(bot.kind) ||
        (rifle && (!(bot.members&2) || bot.intent!=Maneuver::Hold)) ||
        range>(rifle ? 42. : 64.) || sight.Dot(Direction(bot.aim))<range*.965 ||
        world.Trace(muzzle,eye).hit)
    {
        bot.watch=bot.nextBurst=0.;
        bot.burstShots=0;
        return;
    }
    bot.watch+=Step;
    if (bot.watch<1.23 || bot.watch<bot.nextBurst) return;
    bot.nextBurst=bot.watch+(rifle ? 1.04 : ++bot.burstShots%3 ? .145 : 1.22);
    const Chassis& h=tank.hull;
    // First shots range in. A moving commander can escape a burst.
    const double spread=(.095+.89*(1.-Smooth(1.4,5.1,bot.watch))+.051*std::abs(h.speed))*(.74+range*.007);
    const Vec target=eye+Vec{0.,0.,-.105}+Direction(bot.aim).Right()*burstRandom.Range(-spread,spread)
        +Vec{0,0,burstRandom.Range(-spread,spread)};
    const Vec start=h.Inverse(muzzle-h.position), ray=h.Inverse(target-muzzle);
    const Vec at=h.Inverse(eye-h.position);
    const Contact obstacle=Trace(world,muzzle,target);
    double limit=obstacle.hit ? (obstacle.point-muzzle).Length()/std::max(.01,ray.Length()) : 1.;
    bool steel=CutBox(start,ray,{},0.,2.91,1.43,.13,1.77,limit);
    steel|=CutBox(start,ray,{RingX,0.,0.},tank.gun.bearing,1.27,1.10,1.77,2.78,limit);
    const bool hit=CutBox(start,ray,at,tank.gun.bearing,.17,.203,
        exposedDriver?-.72:std::max(-.39,CupolaHeight+.13-at.z),.149,limit);
    const Vec end=muzzle+(target-muzzle)*limit;
    PassingFire(world,tank,muzzle,end,false,rifle?.35:.42,rifle?3.15:3.8);
    const auto weapon=rifle?SmallArm::Rifle:SmallArm::Browning30;
    int response=!hit && steel?SteelHit(weapon):0;
    if (hit && !exposedDriver)
    {
        const HitZone zone=HatchZone(start+ray*limit-at,tank.gun.bearing);
        commanderCondition=std::max(0,commanderCondition-BulletDamage(weapon,zone,range));
        if (commanderCondition) response=1;
    }
    tank.events.push_back({EventType::SmallArms,end,index,bot.aim,response});
    if (hit && exposedDriver)
    {
        // Under aimed fire a patrol driver must break off and take cover.
        // In one-life Ambush the exposed player is hit directly instead.
        repair=sinceHit=0.;
        door=-DoorSeconds;
        tank.events.push_back({EventType::Wounded,end,-1,bot.aim,0});
    }
    else if (hit && !commanderCondition) LoseCommander(tank,end);
}
}
