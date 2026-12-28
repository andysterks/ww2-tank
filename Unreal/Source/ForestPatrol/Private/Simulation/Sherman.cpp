#include "Sherman.h"
#include "Battle.h"

namespace Patrol
{
void Spring::Follow(double target, double frequency, double damping)
{
    const double w = 2. * Pi * frequency;
    velocity += (Square(w) * (target - value) - 2. * damping * w * velocity) * Step;
    value += velocity * Step;
}

Vec Chassis::Right() const
{
    return Direction(yaw).Right() * std::cos(roll.value) - Direction(yaw, pitch.value + Pi * .5) * std::sin(roll.value);
}
Vec Chassis::Up() const
{
    return Direction(yaw).Right() * std::sin(roll.value) + Direction(yaw, pitch.value + Pi * .5) * std::cos(roll.value);
}

void Sherman::Place(Vec ground, double yaw)
{
    *this = Sherman{};
    hull.position = ground;
    hull.yaw = yaw;
    Settle(0., true);
}

// Estimate the terrain plane from the six road wheels under each track.
// Ride, pitch and roll have independent dampers. The running gear can move
// relative to the sprung mass without letting the whole hull follow every rut.
void Sherman::Settle(double acceleration, bool reset, const Crater& crater)
{
    const Vec f = Direction(hull.yaw), r = f.Right();
    double mean = 0., along = 0., across = 0., weight = 0.;
    std::array<double, 12> ground{};
    for (int i = 0; i < 12; ++i)
    {
        const double side = i < 6 ? -TrackHalf : TrackHalf;
        const double x = WheelX[i % 6];
        const Vec p = hull.position + f * x + r * side;
        const double h = Height(p.x, p.y)+crater.Offset(p);
        ground[i] = h;
        mean += h;
        along += x * h;
        across += side * h;
        weight += x * x;
    }
    mean /= 12.;
    const double pitch = std::atan(along / weight) + Clamp(acceleration, -5., 3.) * .0056;
    const double roll = -std::atan(across / (12. * Square(TrackHalf))) - hull.yawRate * hull.speed * .012;
    if (reset)
    {
        hull.ride = {mean,0.};
        hull.pitch = {pitch,0.};
        hull.roll = {roll,0.};
    }
    // On a fresh bomb hole the wheels can lose contact all at once.
    // Gravity, not the spring pulling towards the new floor, starts the fall.
    const double falling=hull.ride.velocity-9.81*Step;
    hull.ride.Follow(mean, 2.35, .67);
    if (crater.active && hull.ride.velocity<falling &&
        (hull.position-crater.center).FlatSq()<Square(Crater::Radius+3.))
    {
        hull.ride.value+=(falling-hull.ride.velocity)*Step;
        hull.ride.velocity=falling;
    }
    hull.pitch.Follow(pitch, 1.45, .62);
    hull.roll.Follow(roll, 1.81, .67);
    hull.position.z = hull.ride.value;
    for (int i = 0; i < 12; ++i)
    {
        const Vec p = hull.Point({WheelX[i % 6], i < 6 ? -TrackHalf : TrackHalf, 0.});
        const double offset = Clamp(ground[i] - p.z, -.155, .154);
        hull.wheels[i] = reset ? offset : Approach(hull.wheels[i], offset, 1.65 * Step);
    }
}

void Sherman::SettleInCrater(const Crater& crater,bool finalPose)
{
    if (!crater.active || (hull.position-crater.center).FlatSq()>=Square(Crater::Radius+3.)) return;
    // A disabled engine doesn't disable suspension. This must never run
    // the gearbox, weapons, collisions or combat clock again.
    Settle(0.,finalPose,crater);
}

void Sherman::Break(Field& world, int index, double direction)
{
    Prop& obj = world.objects[index];
    if (obj.broken || obj.Solid()) return;
    obj.broken = true;
    events.push_back({EventType::Crack, obj.base, index, direction});
}

static double Overlap(Vec center, double yaw, const Prop& obj)
{
    // Circle against an oriented hull with rounded corners. Test a row of
    // circles along long objects so the tracks can brush a rail or log pile.
    const Vec f = Direction(yaw), r = f.Right(), d = Direction(obj.yaw);
    const bool rail = obj.kind == Kind::Fence || obj.kind == Kind::Logs || obj.kind == Kind::Cottage;
    const double span = (obj.kind == Kind::Fence ? 1.2 : obj.kind == Kind::Logs ? 1.18 : 1.42) * obj.scale;
    const double radius = rail ? obj.radius - span : obj.radius;
    double best = 0.;
    for (int n = rail ? -3 : 0; n <= (rail ? 3 : 0); ++n)
    {
        const Vec v = obj.base + d * (span * n / 3.) - center;
        const double dx = std::max(0., std::abs(v.Dot(f)) - 2.45);
        const double dy = std::max(0., std::abs(v.Dot(r)) - 1.21);
        best = std::max(best, radius + .21 - std::sqrt(dx * dx + dy * dy));
    }
    return best;
}

void Sherman::Move(Field& world, Driver input, Battle* battle)
{
    impactCooldown = std::max(0., impactCooldown - Step);
    const double old = hull.speed;
    const double speed = std::abs(old);
    const double throttle = input.brake ? 0. : Clamp(input.throttle, -1., 1.);
    const double steer = input.brake ? 0. : Clamp(input.steer, -1., 1.);
    const double dirt = Smooth(2.1, 5.4, ShoulderDistance(hull.position.x, hull.position.y));
    const double fraction = Clamp(speed / 6.);
    // Leave the rim traversable at bends. Ploughing through the centre
    // costs several seconds, but even a damaged tank can crawl out.
    const double churn=std::max(world.crater.Drag(hull.position),
        world.crater.Drag(hull.position+Direction(hull.yaw)*(throttle<0.?-2.74:2.74)));
    const double grip = (1. - dirt * .29)*(1.-.38*churn);

    // Low gear creeps the outer track around a nearly stopped inner track.
    // Steering never counter-rotates both tracks with the hull stationary.
    const double turning = .56 * (1. - .54 * fraction) * grip;
    const double turn = steer * turning;
    const double creep = std::abs(turn) * TrackHalf;
    hull.yawRate = Approach(hull.yawRate, turn, (steer ? 1.28 : 1.95) * Step);
    const bool reversing = old * throttle < -.0001;
    const double cruise = throttle * (throttle < 0 ? 1.55 : 6.) * grip * (1. - .39 * std::abs(steer))*
        (1.-(throttle<0.?.43:.816)*churn);
    const double want = reversing ? 0. : (std::abs(cruise) >= creep ? cruise : (old < 0. ? -creep : creep));
    const bool brakingNow = reversing || std::abs(want) + .01 < speed || input.brake;
    const double grade = std::sin(hull.pitch.value) * (throttle < 0 ? -1. : 1.);
    const double force = std::max(.46, (1.99 - .93 * fraction) * grip - grade * 2.6);
    int gear = want < 0 ? -1 : want > 0 ? 1 : 0;
    if (gear == 1) gear += (speed > (hull.gear >= 2 ? 1.58 : 1.93)) + (speed > (hull.gear >= 3 ? 3.65 : 4.03));
    if (!reversing && gear != hull.gear)
    {
        if (hull.gear > 0 && gear > 0)
        {
            shift = .17;
            events.push_back({EventType::Clutch, hull.position});
        }
        hull.gear = gear;
    }
    shift = std::max(0., shift - Step);
    braking = Approach(braking, brakingNow ? 1. : 0., 9. * Step);
    const double brake = (input.brake || reversing ? 4.68 : 2.52) * (.5 + .5 * grip) * (.39 + .61 * braking);
    hull.speed = Approach(old, want, Step * (brakingNow ? brake : force * (shift > 0. ? .14 : 1.)));
    const double ratio = gear == 3 ? 6. : gear == 2 ? 4.2 : 2.1;
    const double rpm = 620. + (std::abs(want) > 0 ? 480. : 0.) + 1300. * Clamp(speed / ratio) - 260. * (shift > 0.);
    hull.rpm = Approach(hull.rpm, rpm, Step * (rpm > hull.rpm ? 1220. : 1830.));

    const Vec start = hull.position;
    const double startYaw = hull.yaw;
    double deltaYaw = hull.yawRate * Step, delta = hull.speed * Step;
    Vec next = start + Direction(startYaw + deltaYaw * .5) * delta;
    int obstacle = -1;
    bool blocked = false;
    world.Nearby(start, 9., [&](int index, const Prop& obj) {
        const double depth = Overlap(next, startYaw + deltaYaw, obj);
        if (depth <= 0.) return;
        if (!obj.Solid()) return;
        const double current = Overlap(start, startYaw, obj);
        if (current > 0. && depth <= current) return;
        // Accept the unblocked component of a move. Reversing and steering
        // away from the side of a trunk must always be possible.
        if (Overlap(next, startYaw, obj) <= current)
        {
            deltaYaw = 0.;
            hull.yawRate = 0.;
        }
        else
        {
            next = start;
            delta = 0.;
            if (Overlap(start, startYaw + deltaYaw, obj) > current) deltaYaw = 0.;
            blocked = true;
            obstacle = index;
        }
    });
    if (battle && battle->Obstructed(start,next,startYaw,startYaw+deltaYaw))
    {
        if (!battle->Obstructed(start,next,startYaw,startYaw))
        {
            deltaYaw=0.;
            hull.yawRate=0.;
        }
        else
        {
            blocked=true;
            obstacle=int(world.objects.size());
            next=start;
            delta=0.;
            if (battle->Obstructed(start,start,startYaw,startYaw+deltaYaw)) deltaYaw=0.;
        }
    }
    if (next.x < MinX + 6 || next.x > MaxX - 6 || next.y < MinY + 6 || next.y > MaxY - 6)
    {
        blocked = true;
        next = start;
        delta = 0.;
    }
    if (blocked)
    {
        if (impactCooldown <= 0.)
        {
            events.push_back({obstacle < 0 ? EventType::Limit : EventType::Strike, start,
                obstacle<int(world.objects.size()) ? obstacle : -1});
            if (speed > 1.) hull.pitch.velocity -= Clamp(old * .08, -.32, .42);
            impactCooldown = 1.15;
        }
        hull.speed = 0.;
    }
    hull.position = next;
    hull.yaw = Wrap(startYaw + deltaYaw);
    hull.distance += std::abs(delta);
    hull.tracks[0] += delta + deltaYaw * TrackHalf;
    hull.tracks[1] += delta - deltaYaw * TrackHalf;
    if (delta != 0. || deltaYaw != 0.)
    {
        world.Nearby(next, 5.8, [&](int index, const Prop& obj) {
            if (!obj.Solid() && Overlap(next, hull.yaw, obj) > 0.)
                Break(world, index, hull.yaw + (delta < 0. ? Pi : 0.));
        });
    }
    Settle((hull.speed - old) / Step,false,world.crater);
}

Vec Sherman::Axis() const { return hull.Local(Direction(gun.bearing, gun.elevation)); }
Vec Sherman::Pivot() const { return hull.Point(Vec{RingX, 0., BoreHeight} + Direction(gun.bearing) * PivotX); }
Vec Sherman::Muzzle() const { return Pivot() + Axis() * (Barrel - gun.recoil); }

Gunner Sherman::Lay(Vec target) const
{
    Vec v = hull.Inverse(target - hull.Point({RingX, 0., BoreHeight}));
    const double range = std::max(.5, std::sqrt(v.FlatSq()) - PivotX);
    const double drop = 4.905 * Square(std::max(0., range - Barrel) / MuzzleSpeed);
    return {std::atan2(v.y, v.x), Clamp(std::atan2(v.z + drop, range), -10. * Deg, 25. * Deg), false};
}

void Sherman::Operate(Field& world, Gunner input, Battle* battle)
{
    const double difference = Wrap(input.bearing - gun.bearing);
    const double rate = (battle && (battle->damage & TraverseFault) ? 7. : 24.)*Deg;
    const double omega = Clamp(difference / Step, -rate, rate);
    gun.traverse = Approach(gun.traverse, omega, Step * 96. * Deg);
    if (std::abs(difference) <= std::abs(gun.traverse) * Step) gun.traverse = difference / Step;
    gun.bearing = Wrap(gun.bearing + gun.traverse * Step);
    gun.elevation = Approach(gun.elevation, Clamp(input.elevation, -10. * Deg, 25. * Deg), Step * 8. * Deg);
    if (gun.reload > 0.)
    {
        const double old = gun.reload;
        gun.reload = std::max(0., gun.reload - Step);
        if (gun.reload < 1.e-8) gun.reload = 0.;
        if (old > 1.18 && gun.reload <= 1.18) events.push_back({EventType::Load, hull.position});
        if (gun.reload == 0.) events.push_back({EventType::Ready, hull.position});
        const double t = LoadSeconds - gun.reload;
        gun.recoil = .36 * Smooth(0., .075, t) * (1. - Smooth(.1, .69, t));
    }
    if (input.fire && gun.reload == 0.)
    {
        gun.reload = LoadSeconds;
        gun.projectileRound = gun.round;
        gun.shots++;
        gun.projectile = Muzzle();
        gun.velocity = Axis() * MuzzleSpeed;
        gun.travel = 0.;
        gun.inFlight = true;
        hull.pitch.velocity += .39 * std::cos(gun.bearing);
        hull.roll.velocity -= .36 * std::sin(gun.bearing);
        hull.ride.velocity -= .185;
        events.push_back({EventType::Shot, gun.projectile, -1, hull.yaw + gun.bearing});
    }
    if (!gun.inFlight) return;
    const Vec start = gun.travel == 0. ? Pivot() : gun.projectile;
    gun.projectile = gun.projectile + gun.velocity * Step - Vec{0, 0, 4.905 * Square(Step)};
    gun.velocity.z -= 9.81 * Step;
    gun.travel += gun.velocity.Length()*Step;
    const Contact contact = battle ? battle->Trace(world,start,gun.projectile) : world.Trace(start,gun.projectile);
    if (battle) battle->PassingFire(world,*this,start,contact.hit?contact.point:gun.projectile,true,.78,6.15,true);
    if (contact.hit)
    {
        gun.inFlight = false;
        gun.travel=std::max(0.,gun.travel-(gun.projectile-contact.point).Length());
        gun.projectile = contact.point;
        const double direction = std::atan2(gun.velocity.y, gun.velocity.x);
        Burst response=battle ? battle->Impact(world,*this,contact) : Burst::Ground;
        // Send the impact type with the event. A client might not have
        // received a snapshot of the projectile before a close hit.
        if (response==Burst::Ground && gun.projectileRound==Shell::HE) response=Burst::ShellHE;
        events.push_back({EventType::Blast,contact.point,-1,direction,int(response)});
        if (contact.index >= 0)
        {
            if (world.objects[contact.index].kind == Kind::Target) ++gun.hits;
            Break(world, contact.index, direction);
        }
        if (gun.projectileRound == Shell::HE) world.Nearby(contact.point, 2.6, [&](int i, const Prop& obj) {
            if (obj.kind == Kind::Bush || obj.kind == Kind::Fence || obj.kind == Kind::Sapling)
                Break(world, i, direction);
        });
    }
    if (gun.travel > 370.) gun.inFlight = false;
}

void Sherman::Tick(Field& world, Orders input, Battle* battle)
{
    events.clear();
    if (battle) battle->Prepare(*this,input);
    hull.sight=input.driver.sight.Valid()?input.driver.sight:BowAim{};
    Move(world, input.driver, battle);
    Operate(world, input.gunner, battle);
    if (battle && !battle->Finished()) battle->OperateMG(world,*this,input.spotter);
    if (battle && !battle->Finished())
    {
        battle->OperateSecondary(world,*this,Mount::Bow,input.bow);
        battle->OperateSecondary(world,*this,Mount::Coax,input.coax);
    }
    if (battle) battle->Advance(world,*this);
}
}
