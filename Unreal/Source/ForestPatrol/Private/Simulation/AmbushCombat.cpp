#include "Ambush.h"

namespace Patrol::Ambush
{
void Match::Move(int slot,uint16_t revision,const Input& input)
{
    if (slot<0 || slot>=Capacity || revision!=state.revision) return;
    const auto& p=state.people[slot];
    if (!p.OnFoot() || !state.Mobile(p)) return;
    for (double n:{input.forward,input.side,input.lean,input.yaw,input.pitch}) if (!std::isfinite(n)) return;
    if (std::abs(input.lean)>1. || std::abs(input.side)>1. || std::abs(input.forward)>1. ||
        std::abs(input.yaw)>3.15 || std::abs(input.pitch)>1.32) return;
    controls[slot].foot=input;
    controls[slot].received=state.Clock();
}

void Match::ControlFoot(int slot,Action action,int option)
{
    const int i=state.people[slot].Man();
    auto& f=state.feet[i];
    auto& man=war.units[i];
    if (man.down || f.Treating()) return;
    if (action==Action::Equip && !man.tanker && option>=0 && option<=int(Kit::Glasses) &&
        f.Allows(Kit(option),state.range) && f.kit!=Kit(option) && f.gun<0 &&
        (f.task==Task::None || f.task==Task::Plant || f.task==Task::Reload))
    {
        f.kit=Kit(option);
        f.task=Task::Equip;
        f.remaining=f.Duration();
        f.ads=0.;
        return;
    }
    if (f.Busy()) return;
    if (action==Action::Salvage && !man.tanker && f.gun<0 && f.support==Support::Ground)
    {
        if (state.Pickup(war,i))
        {
            const auto& drop=state.launcher;
            if (land.Trace(FootEye(man,f),drop.p+Vec{0,0,.3}).hit) return;
            f.rockets=drop.rounds;
            f.loaded=drop.loaded;
            state.launcher={};
            ControlFoot(slot,Action::Equip,int(Kit::Launcher));
        }
        else if (const int n=state.RecoverableMine(war,i);n>=0)
        {
            if (land.Trace(FootEye(man,f),state.mines[n].p+Vec{0,0,.24}).hit) return;
            state.mines[n]=state.mines[--state.used];
            state.mines[state.used]={};
        }
        return;
    }
    if (action==Action::Jump && f.gun<0)
    {
        if (state.Clock()-controls[slot].received<44) f.yaw=controls[slot].foot.yaw;
        Jump(land,tank,man,f);
    }
    else if (action==Action::UseGun && !man.tanker && f.support==Support::Ground)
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
    else if (action==Action::FireFoot && !f.running && f.delay<=0. && f.support!=Support::Air) Shoot(slot);
    else if (f.gun<0)
    {
        if (action==Action::Posture && f.support!=Support::Air && option>=0 && option<=2) f.stance=Stance(option);
        if (action==Action::Reload && ((f.kit==Kit::Launcher && !f.loaded && f.rockets) ||
           (Firearm(f.kit) && f.rounds<FullMag(f.kit) && f.clips)))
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
    if (man.down || !source.Up() || !man.Up() || source.reload>0. || source.inFlight) return;
    double yaw=source.aim, pitch=source.elevation;
    if (!cannon)
    {
        if (!f.Allows(f.kit,state.range) && !man.tanker) return;
        if (f.kit==Kit::Mine || (Firearm(f.kit) && !f.rounds) ||
            (f.kit==Kit::Launcher && (!f.loaded || f.ads<.9 || f.stance==Stance::Prone))) return;
        // A look sample and the trigger can arrive in one server tick.
        // Use the new direction immediately, but leave movement, stance,
        // the carriage's mechanical traverse and time to shoulder authoritative.
        const auto& aim=controls[slot];
        const bool fresh=state.Clock()-aim.received<44;
        if (fresh)
        {
            yaw=f.yaw=source.yaw=source.aim=Wrap(aim.foot.yaw);
            pitch=f.pitch=source.elevation=Clamp(aim.foot.pitch,-1.31,1.31);
        }
        if (f.kit==Kit::Glasses)
        {
            const auto look=ScoutSight(land,tank,man,f);
            if (look.hit && f.Optics())
            {
                state.spot=look.point;
                state.spotted=state.ticks;
                f.delay=.62;
            }
            return;
        }
        const double steady=GroundTravel.legacyAmbush && fresh && aim.foot.steady && !f.winded && f.ads>.95 ? .32+.68*f.shock : 1.;
        const double spread=(1.-f.ads)*.054+.00066+.008*f.shock+.0015*f.velocity.Length()+
            (f.kit==Kit::MP40?.0075:f.kit==Kit::Thompson?.005:f.kit==Kit::Pistol?.003:0.);
        yaw+=steady*WeaponSway(f,war.elapsed,true)+dice.Range(-spread,spread);
        pitch+=steady*WeaponSway(f,war.elapsed,false)+dice.Range(-spread,spread);
        if (Firearm(f.kit))
        {
            --f.rounds;
            f.delay=f.kit==Kit::MP40?.118:f.kit==Kit::Thompson?.105:f.kit==Kit::Pistol?.235:1.18;
            source.flash=.085;
            ++source.shots;
            const auto weapon=f.kit==Kit::Pistol?SmallArm::Pistol:f.kit==Kit::Thompson?SmallArm::Thompson:
                f.kit==Kit::MP40?SmallArm::MP40:SmallArm::Rifle;
            war.RifleShot(land,tank,i,FootEye(man,f),Direction(yaw,pitch),weapon);
            return;
        }
        if (!GroundTravel.legacyAmbush)
        {
            // At most three rounds per team. Store the firing position,
            // never a reference to the soldier who carried the launcher.
            auto* oldest=&state.smoke[0];
            for (auto& cloud:state.smoke) if (cloud.fired<oldest->fired) oldest=&cloud;
            *oldest={FootEye(man,f),Wrap(yaw),state.ticks};
        }
        --f.rockets;
        f.loaded=false;
        if (!f.rockets && f.specialty!=Specialty::AntiTank)
        {
            f.kit=f.Personal();
            f.task=Task::Equip;
            f.remaining=f.Duration();
        }
        f.delay=.62;
    }
    else
    {
        if (f.shock>.01)
        {
            yaw+=dice.Range(-.006,.006)*f.shock;
            pitch+=dice.Range(-.004,.004)*f.shock;
        }
        source.reload=Stats(source.kind).loading;
        source.recoil=.33;
    }
    source.velocity=Direction(yaw,pitch)*(cannon ? 800. : 98.);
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
    if (!f.Riding() && f.task!=Task::Climb && local.z<1.21 && std::abs(local.x)<2.85 &&
        std::abs(local.y)<1.43 && std::abs(tank.hull.speed)>.27)
    {
        man.CasualtyAt(0,tank.hull.position,tank.hull.Forward(),false,true);
        man.hp=0;
        Kill(slot);
        return;
    }
    const auto& c=controls[slot];
    const auto input=state.Clock()-c.received<44 && state.people[slot].next<0 ? c.foot : Input{0.,0.,f.yaw,f.pitch};
    if (f.down || man.down)
    {
        Walk(land,war,tank,man,f,Input{0.,0.,f.yaw,f.pitch},Step);
        return;
    }
    const bool repair=man.tanker && input.tool && !input.use && !input.aiming &&
        std::abs(input.forward)+std::abs(input.side)<.04 && f.support==Support::Ground &&
        f.condition==man.hp && war.sinceHit>=5. && war.BesideTrack(tank,man.p);
    if (f.task==Task::Repair && !repair) { f.task=Task::None; f.remaining=0.; }
    if (repair && !f.Busy())
    {
        f.task=Task::Repair;
        f.stance=Stance::Crouch;
        f.remaining=TrackSeconds;
        f.running=false;
        f.ads=f.lean=0.;
    }
    man.working=f.task==Task::Repair;
    f.delay=std::max(0.,f.delay-Step);
    f.shock=std::max(war.pressure[i],f.shock-Step*.53);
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
        man.p=land.Ground(pos);
    }
    else Walk(land,war,tank,man,f,input,Step);
    man.rifle=f.kit!=Kit::Launcher || f.gun>=0;
    if (f.task==Task::Plant && (!input.use || std::abs(input.forward)+std::abs(input.side)>.05 ||
        !CanPlant(land,state,f.plant)))
    {
        f.task=Task::None;
        f.remaining=0.;
    }
    if (state.Fighting() && !state.air.Spent() && f.Optics() && f.specialty==Specialty::Scout &&
        !man.tanker && input.tool && f.support==Support::Ground && f.ads>.90)
    {
        if (!f.radio)
        {
            const Contact aim=ScoutSight(land,tank,man,f);
            if (aim.hit && (aim.point-man.p).FlatSq()>=Square(11.))
            {
                f.transmission=aim.point;
                f.radio=Step;
            }
        }
        else f.radio+=Step;
        if (f.radio>=RadioSeconds-1.e-7)
        {
            const Vec offset=f.transmission-man.p;
            state.air={f.transmission,state.ticks,std::atan2(offset.y,offset.x)};
            state.spot=f.transmission;
            state.spotted=state.ticks;
            f.radio=0.;
        }
    }
    else f.radio=0.;
    if (Automatic(f.kit) && f.gun<0 && input.use && state.Fighting() && !f.Busy() && !f.running &&
        f.support!=Support::Air && f.delay<=0.) Shoot(slot);
    if (f.kit==Kit::Mine && !f.Busy() && f.support==Support::Ground && f.gun<0 && input.use && f.delay<=0. &&
        f.stance!=Stance::Stand && std::abs(input.forward)+std::abs(input.side)<.04)
    {
        const Vec mine=land.Ground(MinePoint(man));
        if (CanPlant(land,state,mine))
        {
            f.plant=mine;
            f.task=Task::Plant;
            f.remaining=PlantSeconds;
        }
    }
    if (!f.Busy()) return;
    if (f.task==Task::Repair)
    {
        double progress=TrackSeconds-f.remaining;
        if (!war.Refit(tank,man.p,progress)) { f.remaining=TrackSeconds-progress; return; }
        f.task=Task::None;
        f.remaining=0.;
        man.working=false;
        return;
    }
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
            f.steady=f.strain=f.exertion=0.;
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
            if (Firearm(f.kit)) { f.rounds=FullMag(f.kit); --f.clips; }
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
        tank.events.push_back({EventType::Blast,mine.p,MaxEnemies,0.,int(Burst::Mine)});
        if (!cleared)
        {
            mineStrike=q.y>0. ? 1 : -1;
            war.damage|=TrackFault;
            war.wear.Record({q.x,std::copysign(TrackHalf,q.y),.26},ScarType::Track,false);
            war.health=std::max(0,war.health-33);
            war.repair=war.sinceHit=0.;
            tank.hull.roll.velocity+=q.y>0. ? .49 : -.49;
            tank.events.push_back({war.health ? EventType::Wounded : EventType::CrewLost,
                mine.p,-1,tank.hull.yaw+(q.y>0. ? Pi*.5 : -Pi*.5),33});
        }
        for (int i=0;i<Capacity;++i)
        {
            Enemy& e=war.units[i];
            const int who=state.AtRole((3+i)%Capacity);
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
    mineStrike=0;
    if (!state.active || state.Finished()) return;
    if (state.ready>0)
    {
        tank.events.clear();
        if (state.Deploying())
        {
            for (int i=0;i<Capacity;++i)
                if (state.people[i].Alive() && state.people[i].Defender()) StepFoot(i);
            for (auto& mine:state.mines) if (mine.active) mine.arming=std::max(0.,mine.arming-Step);
        }
        if (!--state.ready) war.outcome=Outcome::Fighting;
        return;
    }
    for (int slot=0;slot<Capacity;++slot) ObserveWound(slot);
    if (state.Finished()) return;
    StepLids();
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
            ChangeSeat(i);
            continue;
        }
        if (p.OnFoot()) continue;
        auto& c=controls[i];
        const bool fresh=state.ticks-c.received<44;
        if (fresh && c.tank.aid && (state.feet[p.Man()].Treating() || state.AidTarget(war,land,i)>=0))
        {
            c.tank.gunner.fire=false;
            continue;
        }
        if (p.station==0 && fresh) { order.driver=c.tank.driver; order.repair=c.tank.repair; order.bow=c.tank.bow; }
        if (p.station==1)
        {
            if (fresh) order.gunner=c.tank.gunner;
            order.coax=fresh && c.tank.coax;
            order.gunner.fire=c.tank.gunner.fire;
            order.shell=c.tank.shell;
            c.tank.gunner.fire=false;
        }
        if (p.station==2 && fresh) order.spotter=c.tank.spotter;
    }
    const bool intact=war.health>0;
    if (intact) tank.Tick(land,order,&war);
    else
    {
        tank.events.clear();
        war.Advance(land,tank);
    }
    ++state.ticks;
    StepDive();
    if (!war.health)
    {
        if (!state.Finished()) tank.SettleInCrater(land.crater);
        Wreck();
    }
    if (!war.commanderAlive) war.struckSeats|=4;
    for (int s=0;s<3;++s) if (war.struckSeats&(1<<s)) Kill(state.AtStation(s));
    for (const auto& e:tank.events)
        if (e.type==EventType::CommanderLost && e.amount==RocketStrike)
            state.bodies&=~(1<<2);
    war.struckSeats=0;
    if (state.Finished()) return;
    for (int i=0;i<Capacity;++i) if (state.people[i].Alive() && state.people[i].OnFoot()) StepFoot(i);
    if (war.health)
    {
        StepMines();
        if (!war.health) Wreck();
    }
    for (const auto& e:tank.events)
    {
        if (e.type!=EventType::Blast) continue;
        for (int i=0;i<Capacity;++i)
        {
            if (!war.units[i].Up()) continue;
            const double d=(war.units[i].p-e.point).Length();
            if (d>=12. || land.Trace(e.point+Vec{0,0,.19},FootEye(war.units[i],state.feet[i])).hit) continue;
            auto& shock=state.feet[i].shock;
            shock=std::max(shock,Clamp(1.-d/12.));
        }
    }
    // A last defender may leave armed mines behind. The Sherman still has
    // to cross the finish on its own tracks before the clock runs down.
    // Walk first so running out from under the falling turret counts.
    // A crush clears hp before wound handling and cannot be bandaged.
    if (!war.health) war.StepWrecks(land,tank);
    StepWounds();
    if (!state.Finished()) CheckFinish();
}
}
