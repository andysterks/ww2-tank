#include "Battle.h"

namespace Patrol
{
static double Toward(Vec v) { return std::atan2(v.y,v.x); }
static double TurnBy(double a, double b, double step) { return Wrap(a+Clamp(Wrap(b-a),-step,step)); }

void Battle::Displace(const Field& world, Enemy& bot, Vec player)
{
    // Search the near shoulder for a screened kneeling position. Prefer a
    // short, unobstructed run with substantial sideways movement.
    bot.firingPoint=bot.p;
    const Vec ahead=Direction(Toward(player-bot.p));
    bot.goal=bot.p+ahead.Right()*(bot.offset>0. ? -2.8 : 2.8)-ahead*1.4;
    double best=1.e9;
    world.Nearby(bot.p,9.5,[&](int, const Prop& prop) {
        if (!prop.Tree() && prop.kind!=Kind::Rock && prop.kind!=Kind::Bush && prop.kind!=Kind::Logs) return;
        const Vec behind=prop.base-Direction(Toward(player-prop.base))*(prop.radius+.79);
        const Vec pos=Surface(behind.x,behind.y);
        const double dist=(pos-bot.p).Length();
        if (dist<1.8 || dist>9.6 || RoadDistance(pos.x,pos.y)>8.2) return;
        // Check a path around the cover on both sides before committing.
        for (double side : {-1.,1.})
        {
            const Vec at=pos+ahead.Right()*(side*(prop.radius+.52));
            const Vec candidate=Surface(at.x,at.y);
            const Vec chest{0,0,1.02};
            const Contact path=world.Trace(bot.p+chest,candidate+chest);
            if (path.hit && (path.index<0 || world.objects[path.index].Solid())) continue;
            const bool screened=world.Trace(player,candidate+Vec{0,0,.68}).hit;
            const double score=(candidate-bot.p).Length()+(screened ? -3.7 : .6)
                -std::abs((candidate-bot.p).Dot(ahead.Right()))*.37+(prop.Solid()? -.8 : 0.);
            if (score<best) { best=score; bot.goal=candidate; }
        }
    });
    bot.intent=Maneuver::Displacing;
    bot.moveUntil=elapsed+3.4;
    bot.lock=0.;
}

void Battle::MoveEnemy(Field& world, Sherman& tank, Enemy& bot)
{
    const Vec player=tank.hull.Point({0.,0.,1.51});
    const Vec toPlayer=player-bot.p;
    const double distance=toPlayer.Length();
    const Profile& spec=Stats(bot.kind);
    if (bot.kind==Unit::Rocket)
    {
        if (distance<3.2)
        {
            for (int j=0;j<2;++j) if (bot.members&(1<<j))
                bot.CasualtyAt(j,player,tank.hull.Forward(),false,true);
            bot.members=bot.hp=0;
            tank.events.push_back({EventType::Destroyed,bot.p,static_cast<int>(&bot-units.data())});
            return;
        }
        if (bot.Low() && bot.moveUntil<=elapsed)
        {
            // Return at a different point along the road, keeping a clear lane.
            bot.goal=Route(bot.origin+random.Range(-4.5,4.5),bot.offset+random.Range(-.52,.52));
            if (world.Trace(bot.goal+Vec{0,0,1.46},player).hit) bot.goal=bot.firingPoint;
            bot.intent=Maneuver::Returning;
            bot.moveUntil=elapsed+3.5;
        }
        if (bot.intent==Maneuver::Displacing || bot.intent==Maneuver::Returning)
        {
            const Vec delta=bot.goal-bot.p;
            const double length=std::sqrt(delta.FlatSq());
            const double step=std::min(length,spec.speed*Step);
            if (length>.06 && elapsed<bot.moveUntil)
            {
                const Vec next=bot.p+delta*(step/length);
                bot.p=Surface(next.x,next.y);
                bot.drive=spec.speed;
                bot.travelled+=step;
                bot.yaw=TurnBy(bot.yaw,Toward(delta),Step*6.);
                bot.aim=bot.yaw;
            }
            else
            {
                bot.drive=0.;
                bot.intent=bot.intent==Maneuver::Displacing ? Maneuver::Crouched : Maneuver::Hold;
                bot.moveUntil=elapsed+random.Range(1.4,2.5);
                bot.decision=elapsed+3.;
            }
        }
        else bot.yaw=bot.aim;
        return;
    }
    if (!bot.Tank() || distance>105.) return;
    // Tanks bound up and down the lane. They brake to aim, then back away
    // after firing. Stay on their assigned stretch even if the crew retreats.
    const double roadSign=std::cos(RouteHeading(bot.road)-Toward(toPlayer))>0. ? 1. : -1.;
    if (elapsed>=bot.decision && !bot.lock && distance<86.)
    {
        const bool withdraw=distance<16. || (bot.sees && distance<31. && bot.shots%2);
        const double d=(withdraw ? -1. : 1.)*roadSign*random.Range(6.,12.);
        bot.goal.x=Clamp(bot.road+d,bot.origin-18.,bot.origin+16.);
        bot.moveUntil=elapsed+random.Range(2.5,4.1);
        bot.decision=elapsed+random.Range(5.,7.);
    }
    const double delta=bot.goal.x-bot.road;
    const bool roll=!(bot.damage&TrackFault) && bot.moveUntil>elapsed && std::abs(delta)>.18 &&
        (!bot.sees || bot.reload>(bot.kind==Unit::Panzer ? 2.35 : 1.6) || bot.gunDisabled>.4 || bot.visible<.44);
    double speed=spec.speed*((bot.damage&EngineFault) ? .37 : 1.);
    if (delta>0.) speed*=.52;
    const double wish=roll? std::copysign(std::min(speed,std::sqrt(3.6*std::abs(delta))),delta) : 0.;
    bot.drive=Approach(bot.drive,wish,Step*(std::abs(wish)<std::abs(bot.drive)? 3.4 : 1.82));
    if (std::abs(bot.drive)<.001) return;
    const double road=bot.road+bot.drive*Step;
    const Vec next=Route(road,bot.offset);
    if ((player-next).FlatSq()<Square(7.3) && (player-next).FlatSq()<toPlayer.FlatSq())
    { bot.drive=0.; return; }
    bot.yaw=TurnBy(bot.yaw,RouteHeading(road)+Pi,Step*.42);
    bot.travelled-=bot.drive*Step;
    bot.road=road;
    bot.p=next;
    // Don't let an advancing tank leave intact railings or shrubs through it.
    world.Nearby(next,3.2,[&](int index, const Prop& prop) {
        if (prop.Solid() || prop.kind==Kind::Post || (prop.base-next).FlatSq()>Square(1.52+prop.radius)) return;
        world.objects[index].broken=true;
        tank.events.push_back({EventType::Crack,prop.base,index,bot.yaw});
    });
}

void Battle::Engage(Field& world, Sherman& tank, int index)
{
    Enemy& bot=units[index];
    const Profile& spec=Stats(bot.kind);
    const Chassis& h=tank.hull;
    const bool launcher=bot.kind==Unit::Rocket, gun=FieldGun(bot.kind);
    const bool moving=std::abs(bot.drive)>.38;
    // When the commander stands up, a visible turret invites a higher
    // shot. Keep the gun's ordinary slew, lock, dispersion and fire delay.
    const Vec focus=Exposed() && !launcher ? h.Point({RingX,0.,2.66}) : h.Point({0.,0.,1.44});
    const double distance=(focus-bot.p).Length();
    const double reach=launcher ? 41. : gun ? 104. : bot.kind==Unit::Panzer ? 64. : 69.;
    const double velocity=launcher ? 98. : gun ? 805. : 640.;
    const bool allowed=distance<reach && bot.intent==Maneuver::Hold && pressure[index]<.54;
    // Test visibility at 10 Hz, staggered across units. A round still traces
    // against the exact scene at every fixed simulation step.
    const int tick=static_cast<int>(elapsed/Step+.5);
    if (!allowed) bot.sees=false;
    else if ((tick+index)%10==1)
    {
        const Vec eye=bot.Breech();
        const Vec behind=focus-eye;
        bot.sees=!world.Trace(eye,focus).hit;
        for (int j=0; j<count && bot.sees; ++j)
        {
            const Enemy& other=units[j];
            if (j==index || other.kind==Unit::Rocket) continue;
            const double f=Clamp((other.p-eye).Dot(behind)/std::max(1.,behind.Dot(behind)));
            if ((eye+behind*f-other.p).FlatSq()<Square(Stats(other.kind).width*.55)) bot.sees=false;
        }
    }
    bot.spotted=std::max(0.,bot.spotted-Step);
    bot.visible=bot.sees ? std::min(6.,bot.visible+Step) : std::max(0.,bot.visible-Step*2.);
    if (!bot.sees)
    {
        bot.lock=std::max(0.,bot.lock-2.*Step);
        return;
    }
    bot.spotted=std::max(bot.spotted,.46);
    const double targetYaw=Toward(focus-bot.p);
    if (gun && std::abs(Wrap(targetYaw-bot.yaw))>57.*Deg)
    {
        bot.sees=false;
        bot.lock=0.;
        return;
    }
    const double lead=distance/velocity;
    const Vec target=focus+h.Forward()*(h.speed*lead*.68);
    bot.aim=TurnBy(bot.aim,targetYaw,Step*(launcher ? 93. : gun ? 13. : 19.)*Deg);
    const Vec v=target-bot.Breech();
    const double pitch=std::atan2(v.z+4.905*lead*lead,std::sqrt(v.FlatSq()));
    bot.elevation=Approach(bot.elevation,Clamp(pitch,-10.*Deg,23.*Deg),Step*.38);
    const bool aligned=std::abs(Wrap(targetYaw-bot.aim))<Deg*2.4 && std::abs(pitch-bot.elevation)<Deg*1.6;
    const double delay=gun ? 2.7 : launcher ? 1.82 : bot.kind==Unit::Luchs ? 1.18 : 1.64;
    bot.lock=aligned && !moving && bot.gunDisabled<=0. && bot.reload<=delay ?
        std::min(1.,bot.lock+Step/delay) : std::max(0.,bot.lock-Step*2.);
    if (bot.lock<1. || bot.reload>0. || bot.inFlight) return;

    // The sight is imperfect, especially on the first shot and against a
    // moving target. The gun deals full damage only if its projectile lands.
    const double spread=(gun ? .009 : launcher ? .026 : .017)+.002*std::abs(h.speed);
    const Vec error=Direction(bot.aim).Right()*random.Range(-spread,spread)*distance
        +Vec{0,0,random.Range(-spread,spread)*distance*.72};
    const Vec aim=target+error-bot.Muzzle();
    const double yaw=Toward(aim);
    bot.velocity=Direction(yaw,std::atan2(aim.z+4.905*lead*lead,std::sqrt(aim.FlatSq())))*velocity;
    bot.projectile=bot.Muzzle();
    bot.flight=bot.lock=0.;
    bot.inFlight=true;
    bot.flash=.16;
    bot.recoil=launcher ? 0. : .33;
    bot.reload=spec.loading;
    bot.spotted=std::max(bot.spotted,3.);
    ++bot.shots;
    tank.events.push_back({EventType::EnemyShot,bot.projectile,index,yaw});
    if (launcher) Displace(world,bot,focus);
    else if (!gun) bot.decision=elapsed+.27;
}

void Battle::Advance(Field& world, Sherman& tank)
{
    if (outcome!=Outcome::Fighting) return;
    elapsed+=Step;
    sinceHit+=Step;
    exposedShock=std::max(0.,exposedShock-Step*(Exposed() || WorkingOutside()?.48:1.9));
    for (auto& p:pressure) p=std::max(0.,p-Step*.48);
    mark.time=std::max(0.,mark.time-Step);
    for (int i=0; i<count && (health || mission==Mission::Ambush); ++i)
    {
        Enemy& bot=units[i];
        bot.recoil=Approach(bot.recoil,0.,Step*.76);
        bot.flash=std::max(0.,bot.flash-Step);
        if (!bot.Tank()) for (auto& loss:bot.fallen)
            if (loss.cause!=Fall::None) loss.age=std::min(Casualty::Duration,loss.age+Step);
        if (bot.Up())
        {
            bot.reload=std::max(0.,bot.reload-Step);
            bot.gunDisabled=std::max(0.,bot.gunDisabled-Step);
            if (mission!=Mission::Ambush) MoveEnemy(world,tank,bot);
            if (bot.Up() && mission!=Mission::Ambush)
            {
                Engage(world,tank,i);
                if (Exposed() || WorkingOutside() || bot.watch>0.) Suppress(world,tank,i);
            }
        }
        Fly(world,tank,bot);
    }
    if (mission!=Mission::Ambush && health)
    {
        StepWrecks(world,tank);
        if (!Remaining()) outcome=Outcome::Won;
    }
}
}
