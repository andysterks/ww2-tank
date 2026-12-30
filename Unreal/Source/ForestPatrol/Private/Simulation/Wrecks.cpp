#include "TurretPath.h"

namespace Patrol
{
bool TurretPath::Crushes(Unit kind,double age,const Enemy& man,int member,Vec& motion) const
{
    const Vec base=man.Soldier(member),f=Direction(man.aim);
    const auto hit=[&](Vec center,Vec half)
    {
        const TurretPath::Box box{base+center,f,half};
        // Sample twice per 100 Hz step. Even the muzzle of the longest
        // cannon cannot cross a head between tests at the launch speed.
        return Strikes(kind,age-Step*.5,box,motion) || Strikes(kind,age,box,motion);
    };
    if (man.prone || man.down)
        return hit(Vec{0,0,.15}-f*.905,{.405,.212,.135}) ||
               hit(Vec{0,0,.221}-f*.205,{.322,.25,.191}) ||
               hit(Vec{0,0,.4}+f*.199,{.155,.136,.142});
    const bool low=man.Low() || man.working || FieldGun(man.kind);
    const double hip=low?.45:.812,neck=low?.88:1.52;
    const Vec lean=f.Right()*man.lean;
    return hit(lean+Vec{0,0,neck+.125},{.143,.139,.125}) ||
           hit(lean*.61+Vec{0,0,.5*(hip+neck)},{.184,.244,.5*(neck-hip)}) ||
           hit({0,0,hip*.5},{low?.28:.172,.195,hip*.5});
}

void Battle::StepWrecks(const Field& world,Sherman& tank)
{
    if (outcome!=Outcome::Fighting || !GroundTravel.turretImpacts) return;
    if (DriverLost()) driverLoss.age=std::min(Casualty::Duration,driverLoss.age+Step);
    // Ambush continues after the Sherman is wrecked if anyone got out.
    // Patrol continues after the destruction of individual enemy tanks.
    const bool ambush=mission==Mission::Ambush;
    for (int i=ambush?-1:0;i<(ambush?0:count);++i)
    {
        if (i<0 ? health>0 : !units[i].Tank() || units[i].Up()) continue;
        auto& wreck=wrecks[i+1];
        constexpr int release=int(TurretPath::Release/Step+.5);
        if (wreck.ticks==TurretHazard::Retired) continue;
        const int tick=++wreck.ticks;
        const auto type=i<0?Unit::Sherman:units[i].kind;
        if (tick==release)
        {
            const auto& hits=i<0?wear:units[i].wear;
            if (!TurretPath::Select(type,hits)) { wreck.ticks=TurretHazard::Retired; continue; }
            auto path=std::make_shared<TurretPath>();
            const auto mount=i<0?TurretPath::Mount(tank):TurretPath::Mount(units[i]);
            path->Prepare(type,hits,world,mount,TurretPath::Release);
            wreck.flight=std::move(path);
        }
        if (!wreck.flight) continue;
        const double age=tick*Step;
        const auto& flight=*wreck.flight;
        if (age>flight.End()+Step) { wreck.flight.reset(); wreck.ticks=TurretHazard::Retired; continue; }
        const Vec here=flight.At(age).p;
        Vec motion;
        for (int j=0;j<count;++j)
        {
            auto& man=units[j];
            if (!man.Up() || man.Tank() || !man.members || (here-man.p).FlatSq()>Square(8.)) continue;
            // In Ambush only the six individual soldiers have bodies. A
            // man at a PaK is already represented in his own actor slot.
            if (ambush && !man.player) continue;
            for (int k=0;k<2;++k)
            {
                if (!(man.members&(1<<k)) || !flight.Crushes(type,age,man,k,motion)) continue;
                man.CasualtyAt(k,here,motion,false,true);
                man.members&=~(1<<k);
                man.hp=man.members?std::min(man.hp,Stats(man.kind).hp/2):0;
                man.lock=0.;
                if (!man.Up()) { man.drive=0.; man.sees=false; }
                // Zero HP is consumed by Match::StepWounds on this very
                // tick. No shell hit, kill credit or secondary explosion.
            }
        }
        if (ambush) continue;
        // Armored seats stay protected. Only exposed crew can be hit.
        if (Exposed())
        {
            const Vec eye=CommanderEye(tank);
            const double exposed=std::max(.0,tank.hull.Inverse(eye-tank.hull.position).z-CupolaHeight);
            const TurretPath::Box head{eye+Vec{0,0,.075-.5*exposed},Direction(tank.hull.yaw+tank.gun.bearing),
                {.181,.209,.075+.5*exposed}};
            if (flight.Strikes(type,age-Step*.5,head,motion) || flight.Strikes(type,age,head,motion))
                LoseCommander(tank,here);
        }
        if (mechanic)
        {
            const double d=Smooth(0.,DoorSeconds,std::abs(door));
            Enemy driver;
            driver.player=driver.working=driver.tanker=driver.rifle=true;
            driver.kind=Unit::Rocket;
            driver.aim=tank.hull.yaw-mechanic*Pi*.5;
            driver.p=servicePoint*(1.-d)+tank.hull.Point({1.62,-.56,1.56})*d+Vec{0.,0.,1.09*std::sin(d*Pi)};
            if (flight.Crushes(type,age,driver,0,motion))
            {
                driver.CasualtyAt(0,here,motion,false,true);
                driverLoss=driver.fallen[0];
                driverLoss.crouching=true;
                StopService();
            }
        }
    }
}
}
