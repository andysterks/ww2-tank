#include "Ambush.h"

namespace Patrol::Ambush
{
void Match::Move(int slot,uint16_t revision,const Input& input)
{
    if (!state.Fighting() || slot<0 || slot>=Capacity || revision!=state.revision) return;
    const auto& p=state.people[slot];
    if (!p.Alive() || !p.Defender()) return;
    for (double n:{input.forward,input.side,input.lean,input.yaw,input.pitch}) if (!std::isfinite(n)) return;
    if (std::abs(input.lean)>1. || std::abs(input.side)>1. || std::abs(input.forward)>1. ||
        std::abs(input.yaw)>3.15 || std::abs(input.pitch)>1.32) return;
    controls[slot].foot=input;
    controls[slot].received=state.ticks;
}

void Match::ControlFoot(int slot,Action action,int option)
{
    const int i=state.people[slot].Man();
    auto& f=state.feet[i];
    auto& man=war.units[i];
    if (action==Action::Equip && option>=0 && option<=2 && f.kit!=Kit(option) && f.gun<0 &&
        (f.task==Task::None || f.task==Task::Plant || f.task==Task::Reload))
    {
        f.kit=Kit(option);
        f.task=Task::Equip;
        f.remaining=f.Duration();
        f.ads=0.;
        return;
    }
    if (f.Busy()) return;
    if (action==Action::UseGun)
    {
        if (f.gun>=0) f.task=Task::Leave;
        else
        {
            const int nearby=state.NearGun(war,i);
            if (nearby<0) return;
            const Enemy& gun=war.units[FirstGun+nearby];
            if (land.Trace(man.p+Vec{0,0,1.1},gun.Breech()).hit) return;
            f.stance=Stance::Crouch;
            f.task=Task::Mount;
            f.target=nearby;
        }
        f.lean=f.ads=0.;
        f.remaining=f.Duration();
    }
    else if (action==Action::FireFoot && !f.running && f.delay<=0.) Shoot(slot);
    else if (f.gun<0)
    {
        if (action==Action::Posture && option>=0 && option<=2) f.stance=Stance(option);
        if (action==Action::Reload && ((f.kit==Kit::Launcher && !f.loaded && f.rockets) ||
           (f.kit==Kit::Rifle && f.rounds<Magazine && f.clips)))
        {
            f.task=Task::Reload;
            f.remaining=f.Duration();
            f.ads=0.;
        }
    }
}

void Match::Shoot(int slot)
{
    const int i=state.people[slot].Man();
    auto& f=state.feet[i];
    auto& man=war.units[i];
    const bool cannon=f.gun>=0;
    const int id=cannon ? FirstGun+f.gun : i;
    auto& source=war.units[id];
    if (!source.Up() || !man.Up() || source.reload>0. || source.inFlight) return;
    double yaw=source.aim, pitch=source.elevation;
    if (!cannon)
    {
        if (f.kit==Kit::Mine || (f.kit==Kit::Rifle && !f.rounds) ||
            (f.kit==Kit::Launcher && (!f.loaded || f.ads<.9 || f.stance==Stance::Prone))) return;
        // A look sample and the trigger can arrive in one server tick.
        // Use the new direction immediately, but leave movement, stance,
        // the 88's mechanical traverse and time to shoulder authoritative.
        const auto& aim=controls[slot];
        const bool fresh=state.ticks-aim.received<44;
        if (fresh)
        {
            yaw=f.yaw=source.yaw=source.aim=Wrap(aim.foot.yaw);
            pitch=f.pitch=source.elevation=Clamp(aim.foot.pitch,-1.31,1.31);
        }
        const double steady=fresh && aim.foot.steady && !f.winded && f.ads>.95 ? .32 : 1.;
        const double spread=(1.-f.ads)*.054+.00066+.008*f.shock+.0015*f.velocity.Length();
        yaw+=steady*WeaponSway(f,war.elapsed,true)+dice.Range(-spread,spread);
        pitch+=steady*WeaponSway(f,war.elapsed,false)+dice.Range(-spread,spread);
        if (f.kit==Kit::Rifle)
        {
            --f.rounds;
            f.delay=1.18;
            source.flash=.085;
            ++source.shots;
            war.RifleShot(land,tank,i,FootEye(man,f),Direction(yaw,pitch));
            return;
        }
        --f.rockets;
        f.loaded=false;
        f.delay=.62;
    }
    else
    {
        source.reload=Stats(Unit::Gun88).loading;
        source.recoil=.33;
    }
    source.velocity=Direction(yaw,pitch)*(cannon ? 805. : 98.);
    source.projectile=cannon ? source.Muzzle() : FootEye(man,f)+Direction(yaw,pitch)*.88;
    source.inFlight=true;
    source.flight=0.;
    source.flash=.18;
    ++source.shots;
    tank.events.push_back({EventType::EnemyShot,source.projectile,id,yaw});
}

void Match::StepFoot(int slot)
{
    const int i=state.people[slot].Man();
    auto& f=state.feet[i];
    auto& man=war.units[i];
    if (!man.Up()) { Kill(slot); return; }
    const Vec local=tank.hull.Inverse(man.p-tank.hull.position);
    if (std::abs(local.x)<2.85 && std::abs(local.y)<1.43 && std::abs(tank.hull.speed)>.27)
    {
        man.CasualtyAt(0,tank.hull.position,tank.hull.Forward(),false,true);
        man.hp=0;
        Kill(slot);
        return;
    }
    const auto& c=controls[slot];
    const auto input=state.ticks-c.received<44 ? c.foot : Input{0.,0.,f.yaw,f.pitch};
    f.delay=std::max(0.,f.delay-Step);
    f.shock=std::max(0.,f.shock-Step*1.23);
    if ((f.gun>=0 && !war.units[FirstGun+f.gun].Up()) ||
        (f.target>=0 && !war.units[FirstGun+f.target].Up()))
    {
        f.task=Task::None;
        f.target=f.gun=-1;
        f.remaining=0.;
    }
    if (f.gun>=0)
    {
        auto& gun=war.units[FirstGun+f.gun];
        const double target=Wrap(gun.yaw+Clamp(Wrap(input.yaw-gun.yaw),-.89,.89));
        gun.aim=Wrap(gun.aim+Clamp(Wrap(target-gun.aim),-Step*.62,Step*.62));
        gun.elevation=Approach(gun.elevation,Clamp(input.pitch,-.14,.32),Step*.34);
        f.pitch=man.elevation=gun.elevation;
        f.yaw=man.yaw=man.aim=gun.aim;
        f.ads=Approach(f.ads,input.aiming ? 1. : 0.,Step*3.65);
        f.running=false;
        man.lean=man.drive=0.;
        man.prone=false;
        man.intent=Maneuver::Crouched;
        const Vec pos=gun.p-Direction(gun.aim)*1.38+Direction(gun.aim).Right()*.63;
        man.p=Surface(pos.x,pos.y);
    }
    else Walk(land,war,tank,man,f,input,Step);
    man.rifle=f.kit!=Kit::Launcher || f.gun>=0;
    if (f.task==Task::Plant && (!input.use || std::abs(input.forward)+std::abs(input.side)>.05 ||
        !CanPlant(land,state,f.plant)))
    {
        f.task=Task::None;
        f.remaining=0.;
    }
    if (f.kit==Kit::Mine && !f.Busy() && f.gun<0 && input.use && f.delay<=0. &&
        f.stance!=Stance::Stand && std::abs(input.forward)+std::abs(input.side)<.04)
    {
        const Vec mine=MinePoint(man);
        if (CanPlant(land,state,mine))
        {
            f.plant=mine;
            f.task=Task::Plant;
            f.remaining=PlantSeconds;
        }
    }
    if (!f.Busy()) return;
    f.remaining=std::max(0.,f.remaining-Step);
    if (f.remaining>1.e-7) return;
    switch (f.task)
    {
        case Task::Plant:
            if (CanPlant(land,state,f.plant))
            {
                state.mines[state.used++]={f.plant,true,2.};
                f.delay=.6;
            }
            break;
        case Task::Mount:
            f.gun=f.target;
            f.target=-1;
            controls[slot].foot.yaw=war.units[FirstGun+f.gun].aim;
            controls[slot].foot.pitch=war.units[FirstGun+f.gun].elevation;
            break;
        case Task::Leave:
            f.gun=-1;
            f.ads=0.;
            controls[slot].foot.yaw=f.yaw;
            controls[slot].foot.pitch=f.pitch;
            break;
        case Task::Reload:
            if (f.kit==Kit::Rifle) { f.rounds=Magazine; --f.clips; }
            if (f.kit==Kit::Launcher) f.loaded=true;
            break;
        default: break;
    }
    f.remaining=0.;
    f.task=Task::None;
}

void Match::StepMines()
{
    for (auto& mine:state.mines)
    {
        if (!mine.active) continue;
        mine.arming=std::max(0.,mine.arming-Step);
        bool cleared=false;
        for (const auto& e:tank.events)
            if (e.type==EventType::Blast && e.index==-1 &&
                (e.point-mine.p).Length()<(tank.gun.projectileRound==Shell::HE ? 3.25 : .21)) cleared=true;
        const Vec q=tank.hull.Inverse(mine.p-tank.hull.position);
        const bool track=std::abs(q.x)<2.66 && std::abs(std::abs(q.y)-TrackHalf)<.455;
        if (!cleared && (mine.arming>0. || !track)) continue;
        mine.active=false;
        tank.events.push_back({EventType::Blast,mine.p,-1,0.,int(Burst::HighExplosive)});
        if (!cleared)
        {
            war.damage|=TrackFault;
            war.wear.Record({q.x,std::copysign(TrackHalf,q.y),.26},ScarType::Track,false);
            war.health=std::max(0,war.health-33);
            war.repair=war.sinceHit=0.;
            tank.hull.roll.velocity+=q.y>0. ? .49 : -.49;
            tank.events.push_back({war.health ? EventType::Wounded : EventType::CrewLost,
                mine.p,-1,tank.hull.yaw+(q.y>0. ? Pi*.5 : -Pi*.5),33});
        }
        for (int i=0;i<DefenderCount;++i)
        {
            Enemy& e=war.units[i];
            const int who=state.AtRole(3+i);
            if (who>=0 && e.Up() && (mine.p-e.p).Length()<3.6 &&
                !land.Trace(mine.p+Vec{0,0,.22},e.p+Vec{0,0,.95}).hit)
            {
                e.CasualtyAt(0,mine.p,{},true);
                e.hp=0;
                Kill(who);
            }
        }
    }
}

void Match::Advance()
{
    if (!state.active || state.Finished()) return;
    if (state.ready>0)
    {
        if (!--state.ready) war.outcome=Outcome::Fighting;
        return;
    }
    Orders order;
    order.shell=tank.gun.round;
    order.gunner={tank.gun.bearing,tank.gun.elevation};
    order.spotter={war.mg.bearing,war.mg.elevation};
    order.driver.brake=true;
    for (int i=0;i<Capacity;++i)
    {
        auto& p=state.people[i];
        if (!p.Alive() || p.Defender()) continue;
        if (p.next>=0)
        {
            p.transfer=std::max(0.,p.transfer-Step);
            if (p.transfer<=1.e-7)
            {
                state.bodies&=~(1<<p.next);
                p.station=p.next;
                p.next=-1;
                p.transfer=0.;
                if (p.station==2) war.commanderAlive=true;
                ClearControls(i);
                ++state.revision;
            }
            continue;
        }
        auto& c=controls[i];
        const bool fresh=state.ticks-c.received<44;
        if (p.station==0 && fresh) { order.driver=c.tank.driver; order.repair=c.tank.repair; }
        if (p.station==1)
        {
            if (fresh) order.gunner=c.tank.gunner;
            order.gunner.fire=c.tank.gunner.fire;
            order.shell=c.tank.shell;
            c.tank.gunner.fire=false;
        }
        if (p.station==2 && fresh) order.spotter=c.tank.spotter;
    }
    tank.Tick(land,order,&war);
    ++state.ticks;
    if (!war.health) { Finish(Result::Destroyed); return; }
    if (!war.commanderAlive) war.struckSeats|=4;
    for (int s=0;s<3;++s) if (war.struckSeats&(1<<s)) Kill(state.AtStation(s));
    war.struckSeats=0;
    if (state.Finished()) return;
    for (int i=0;i<Capacity;++i) if (state.people[i].Alive() && state.people[i].Defender()) StepFoot(i);
    StepMines();
    for (const auto& e:tank.events)
    {
        if (e.type!=EventType::Blast && e.type!=EventType::MachineGun) continue;
        for (int i=0;i<DefenderCount;++i)
        {
            const double d=(war.units[i].p-e.point).Length();
            auto& shock=state.feet[i].shock;
            shock=std::max(shock,Clamp(1.-d/(e.type==EventType::Blast ? 12. : 3.1)));
        }
    }
    // A last defender may leave armed mines behind. The Sherman still has
    // to cross the finish on its own tracks before the clock runs down.
    if (!war.health) Finish(Result::Destroyed);
    else if ((tank.hull.position-Route(FinishRoad)).FlatSq()<=Square(FinishRadius)) Finish(Result::Reached);
    else if (state.ticks>=RoundTicks) Finish(Result::Time);
}
}
