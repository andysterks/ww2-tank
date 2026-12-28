#include "Battle.h"

namespace Patrol
{
double RoofGun::Raised() const
{
    if (state==MountState::Mounting) return Smooth(.02,.95,1.-remaining/MountSeconds);
    if (state==MountState::Dismounting) return Smooth(.04,.94,remaining/DismountSeconds);
    return Manned() ? 1. : 0.;
}

// The cradle traverses on the ring independently of the 75 mm. When not
// manned the receiver rests on the left of the cupola, clear of the door.
Vec RoofGun::Pivot(const Sherman& tank) const
{
    const Vec f=Direction(tank.gun.bearing);
    const Vec rest=Vec{RingX,0.,3.023}-f*.772-f.Right()*.05;
    // Elevating the gun raises its cradle. The observer cannot make their
    // head disappear below the hatch rim by pointing the barrel skyward.
    const Vec live=Vec{RingX,0.,3.175+.335*std::max(0.,std::sin(elevation))}+
        f*CupolaPivot.x+f.Right()*CupolaPivot.y+Direction(bearing)*.64;
    return tank.hull.Point(rest+(live-rest)*Raised());
}

Vec RoofGun::Muzzle(const Sherman& tank) const
{
    return Pivot(tank)+tank.hull.Local(Direction(bearing,elevation))*1.222;
}

Vec RoofGun::Eye(const Sherman& tank) const
{
    const Vec axis=Direction(bearing,elevation), up=Direction(bearing,elevation+Pi*.5);
    return Pivot(tank)+tank.hull.Local(up*.184-axis*.618);
}

Gunner RoofGun::Lay(const Sherman& tank, Vec target) const
{
    const Vec f=Direction(tank.gun.bearing);
    const Vec p=Vec{RingX,0.,3.175}+f*CupolaPivot.x+f.Right()*CupolaPivot.y;
    const Vec v=tank.hull.Inverse(target-tank.hull.Point(p));
    const double d=std::max(.2,std::sqrt(v.FlatSq())-.64);
    const double pitch=std::atan2(v.z+4.905*Square(d/865.),d);
    return {std::atan2(v.y,v.x),Clamp(pitch,MGDepression,MGElevation)};
}

void Battle::ToggleMount(Sherman& tank)
{
    if (!Active() || Finished() || !Outside()) return;
    if (!mg.Busy())
    {
        mg.bearing=tank.gun.bearing;
        mg.elevation=0.;
        mg.state=MountState::Mounting;
        mg.remaining=MountSeconds;
    }
    else if (mg.Manned())
    {
        mg.state=MountState::Dismounting;
        mg.remaining=DismountSeconds;
        mg.loading=0.;
    }
    else return;
    tank.events.push_back({EventType::Mount,CommanderEye(tank),-1,0.,int(mg.state)});
}

void Battle::TakeCover(Sherman& tank)
{
    if (!hatchOpen || !commanderAlive || Finished()) return;
    if (!mg.Busy()) { ToggleHatch(tank); return; }
    // Leaving the camera, losing a connection or repeatedly pressing O
    // never lets a player skip the exposed part of either action.
    mg.closeAfter=true;
    if (mg.Manned()) ToggleMount(tank);
}

Contact Battle::SightMG(const Field& world, const Sherman& tank, double drift, double lift) const
{
    const Vec start=mg.Pivot(tank);
    const Vec axis=tank.hull.Local(Direction(mg.bearing+drift,mg.elevation+lift));
    Vec p=start;
    for (int n=1;n<=18;++n)
    {
        const double distance=10.*n;
        const Vec q=start+axis*distance-Vec{0,0,4.905*Square(distance/865.)};
        const Contact hit=Trace(world,p,q,{},true);
        if (hit.hit) return hit;
        p=q;
    }
    return {p};
}

void Battle::OperateMG(const Field& world, Sherman& tank, Gunner request)
{
    if (!mg.Busy() || !Outside()) return;
    mg.interval=std::max(0.,mg.interval-Step);
    mg.spread=std::max(0.,mg.spread-Step*.948);
    if (mg.state!=MountState::Dismounting)
    {
        const double delta=Wrap(request.bearing-mg.bearing);
        mg.bearing=Wrap(mg.bearing+Clamp(delta,-Step*74.*Deg,Step*74.*Deg));
        mg.elevation=Approach(mg.elevation,Clamp(request.elevation,MGDepression,MGElevation),Step*39.*Deg);
    }
    if (!mg.Manned())
    {
        mg.remaining=std::max(0.,mg.remaining-Step);
        if (mg.remaining>1.e-8) return;
        mg.remaining=0.;
        const bool mount=mg.state==MountState::Mounting;
        mg.state=mount ? MountState::Manned : MountState::Free;
        tank.events.push_back({EventType::Mount,CommanderEye(tank),-1,0.,int(mg.state)});
        if (mg.closeAfter)
        {
            if (!mount) mg.closeAfter=false;
            TakeCover(tank);
        }
        return;
    }
    if (!mg.rounds)
    {
        if (!mg.spare) return;
        if (!mg.loading)
        {
            mg.loading=BeltSeconds;
            tank.events.push_back({EventType::Belt,mg.Pivot(tank)});
        }
        mg.loading-=Step;
        if (mg.loading<=1.e-8)
        {
            mg.loading=0.;
            mg.rounds=RoofGun::BeltSize;
            --mg.spare;
            tank.events.push_back({EventType::Belt,mg.Pivot(tank),-1,0.,1});
        }
        return;
    }
    if (!request.fire || mg.interval>1.e-8) return;
    mg.interval=.12;
    --mg.rounds;
    const double cone=.00135+.005*mg.spread+.00068*std::abs(tank.hull.speed)+.014*exposedShock;
    mg.spread=std::min(1.,mg.spread+.202);
    const double drift=tracerRandom.Range(-cone,cone);
    const double lift=tracerRandom.Range(-cone,cone);
    const Contact hit=SightMG(world,tank,drift,lift);
    Bullet(world,tank,hit,Mount::Roof,tank.hull.yaw+mg.bearing);
}

Vec Battle::GunMuzzle(const Sherman& tank,Mount source) const
{
    if (source==Mount::Bow) return tank.hull.Point(BowAim::Socket+tank.hull.sight.Axis()*BowAim::Length);
    if (source==Mount::Coax)
        return tank.Pivot()+tank.Axis()*.484+tank.hull.Local(Direction(tank.gun.bearing).Right())*.397-tank.hull.Up()*.012;
    return mg.Muzzle(tank);
}

// Use the same elevation, muzzle offset, range and drop for the moving
// guide and the round. Only a fired round includes random dispersion.
Contact Battle::SightBow(const Field& world,const Sherman& tank,BowAim aim,double drift,double lift) const
{
    const Vec start=tank.hull.Point(BowAim::Socket+aim.Axis()*BowAim::Length);
    const Vec axis=tank.hull.Local(Direction(aim.Bearing()+drift,aim.Elevation()+lift));
    return Trace(world,start,start+axis*148.-Vec{0,0,.16},{},true);
}

void Battle::OperateSecondary(const Field& world,Sherman& tank,Mount source,bool trigger)
{
    auto& belt=source==Mount::Bow?bow:coax;
    belt.interval=std::max(0.,belt.interval-Step);
    belt.spread=std::max(0.,belt.spread-Step*.78);
    if (!belt.rounds)
    {
        if (!belt.spare) return;
        if (!belt.loading) belt.loading=4.5;
        belt.loading=std::max(0.,belt.loading-Step);
        if (belt.loading<=1.e-8)
        {
            belt.loading=0.;
            belt.rounds=Browning::BeltSize;
            --belt.spare;
        }
        return;
    }
    if (!trigger || !health || belt.interval>1.e-8) return;
    belt.interval=.112;
    --belt.rounds;
    const bool hull=source==Mount::Bow;
    const double cone=(hull?.0045:.0022)+.0072*belt.spread+.0012*std::abs(tank.hull.speed);
    belt.spread=std::min(1.,belt.spread+.193);
    const double drift=tracerRandom.Range(-cone,cone);
    const double lift=tracerRandom.Range(-cone,cone);
    if (hull)
    {
        const auto hit=SightBow(world,tank,tank.hull.sight,drift,lift);
        Bullet(world,tank,hit,source,tank.hull.yaw+tank.hull.sight.Bearing()+drift);
        return;
    }
    const double yaw=tank.gun.bearing-.009+drift;
    const Vec axis=tank.hull.Local(Direction(yaw,tank.gun.elevation+lift));
    const Vec start=GunMuzzle(tank,source);
    const auto hit=Trace(world,start,start+axis*148.-Vec{0,0,.16},{},true);
    Bullet(world,tank,hit,source,tank.hull.yaw+yaw);
}

void Battle::Bullet(const Field& world,Sherman& tank,Contact hit,Mount source,double bearing)
{
    const bool heavy=source==Mount::Roof;
    PassingFire(world,tank,GunMuzzle(tank,source),hit.point,true,heavy?.55:.33,heavy?5.1:3.8);
    // This stream never changes the main gun reload, shell or hit counter.
    Enemy* target=hit.actor>=0 ? &units[hit.actor] : nullptr;
    const bool crew=target && !target->tanker && target->Up() && (target->kind==Unit::Rocket ||
        (FieldGun(target->kind) && hit.part>=2));
    tank.events.push_back({EventType::MachineGun,hit.point,hit.actor,bearing,
        int(source)*4+(!hit.hit ? 0 : crew ? 3 : !target ? 1 : target->kind==Unit::Rocket ? 0 : 2)});
    if (!crew) return;
    Enemy& bot=*target;
    const int j=hit.part%2;
    const Vec flight=hit.point-GunMuzzle(tank,source);
    if (!bot.Wound(j,heavy?SmallArm::Browning50:SmallArm::Browning30,hit.zone,flight.Length()))
    {
        tank.events.back().amount|=BeltWound;
        return;
    }
    bot.CasualtyAt(j,hit.point,flight,false);
    bot.members&=~(1<<j);
    bot.spotted=std::max(bot.spotted,2.);
    bot.lock=0.;
    bot.hp=bot.members ? std::min(bot.hp,Stats(bot.kind).hp/2) : 0;
    if (bot.Up())
    {
        if (bot.kind==Unit::Rocket) Displace(world,bot,tank.hull.position);
        else bot.reload=std::max(2.1,bot.reload);
    }
    else
    {
        bot.drive=0.;
        bot.sees=false;
        if (mark.id==hit.actor) mark.time=0.;
    }
}
}
