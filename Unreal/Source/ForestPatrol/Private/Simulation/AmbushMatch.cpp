#include "Ambush.h"

namespace Patrol::Ambush
{
int State::Count(bool defenders,bool living) const
{
    int n=0;
    for (const Player& p:people)
        if (p.Present() && p.Defender()==defenders && (!living || p.Alive())) ++n;
    return n;
}
int State::Arrivals() const
{
    int n=0;
    for (const Player& p:people) if (p.Alive() && !p.Defender() && p.reached) ++n;
    return n;
}
int State::AtRole(int role) const
{
    if (role<0 || role>=Capacity) return -1;
    for (int i=0;i<Capacity;++i) if (people[i].role==role) return i;
    return -1;
}
int State::AtStation(int station) const
{
    if (station<0 || station>=3) return -1;
    for (int i=0;i<Capacity;++i)
        if (people[i].Alive() && people[i].station==station) return i;
    return -1;
}
bool State::Can(int slot,int station) const
{
    return slot>=0 && slot<Capacity && AtStation(station)==slot && people[slot].next<0;
}
bool State::Busy(int station) const
{
    if (station<0 || station>=3 || AtStation(station)>=0) return true;
    for (auto& other:people) if (other.next==station) return true;
    return false;
}
int State::Gunner(int gun) const
{
    if (gun<0 || gun>=GunCount) return -1;
    for (int i=0;i<DefenderCount;++i)
        if (feet[i].gun==gun || feet[i].target==gun) return i;
    return -1;
}
int State::NearGun(const Battle& war,int id) const
{
    if (id<0 || id>=DefenderCount || feet[id].gun>=0) return -1;
    const Vec pos=war.units[id].p;
    for (int i=0;i<GunCount;++i)
    {
        const auto& gun=war.units[FirstGun+i];
        if (gun.Up() && Gunner(i)<0 && (pos-gun.p).FlatSq()<=Square(3.15)) return i;
    }
    return -1;
}
bool State::Valid(int slot) const
{
    if (host<0 || host>=Capacity || !people[host].Present() || slot<0 || slot>=Capacity ||
        !people[slot].Present() || ticks<0 || ticks>RoundTicks || ready<0 || ready>ReadyTicks ||
        used<0 || used>MineCount || bodies<0 || bodies>7 || result>Result::Time ||
        spotted>ticks || air.called>ticks || (air.Spent() && (ready || air.target.x<MinX || air.target.x>MaxX ||
        air.target.y<MinY || air.target.y>MaxY))) return false;
    for (const auto& cloud:smoke)
        if (cloud.fired< -1 || cloud.fired>ticks || (cloud.fired>=0 &&
            (!active || ready || !std::isfinite(cloud.origin.Dot(cloud.origin)) ||
             !std::isfinite(cloud.yaw) || std::abs(cloud.yaw)>3.16))) return false;
    int claims=0;
    for (int i=0;i<Capacity;++i)
    {
        const Player& p=people[i];
        if (p.role<-1 || p.role>=Capacity || (p.Present() && AtRole(p.role)!=i)) return false;
        if (p.next<-1 || p.next>ExitSeat || p.station<-1 || p.station>2 ||
            ((p.Defender() || !p.Present()) && (p.station>=0 || p.reached)) ||
            (p.next==ExitSeat && p.station<0) || (!active && p.Present() && !p.Defender() && p.station<0)) return false;
        if (p.next>=0 && (!p.Alive() || p.Defender() || p.transfer<=0. || p.transfer>Duration(p)+.001)) return false;
        if (p.Alive() && !p.Defender()) for (int station:{p.station,p.next}) if (station>=0 && station<3)
        {
            if ((claims&(1<<station)) || (station==p.station && Blocked(station))) return false;
            claims|=1<<station;
        }
    }
    for (int i=0;i<Capacity;++i)
    {
        const auto& f=feet[i];
        if (!(f.steady>=0. && f.steady<=1. && f.strain>=0. && f.strain<=1. &&
              f.exertion>=0. && f.exertion<=1.)) return false;
        if (f.condition<0 || f.condition>SoldierHealth || f.bleed<0 || f.bleed>BleedTicks ||
            (f.down && (!f.bleed || f.bleed>RescueTicks || f.stance!=Stance::Prone)) ||
            f.patient<-1 || f.patient>=Capacity || f.Treating()!=(f.care>0) ||
            (f.Treating() && (f.down || !f.bandage || !feet[f.patient].bleed ||
              f.care>=feet[f.patient].TreatmentTime() || (f.patient<DefenderCount)!=(i<DefenderCount)))) return false;
        if (i>=DefenderCount && (f.gun>=0 || f.target>=0 || f.kit!=(i==5?Kit::Thompson:Kit::Pistol))) return false;
        if (i<DefenderCount && (!f.Allows(f.kit,range) || f.task==Task::Repair || f.radio<0.)) return false;
        if (f.rounds>FullMag(i<DefenderCount?f.Personal():f.kit) || (f.task==Task::Mount)!=(f.target>=0) ||
            (f.task==Task::Leave && f.gun<0) || f.remaining<0. || f.remaining>f.Duration()+.001) return false;
        if (f.gun<-1 || f.gun>=GunCount || f.target<-1 || f.target>=GunCount ||
            (f.gun>=0 && Gunner(f.gun)!=i) || (f.target>=0 && Gunner(f.target)!=i)) return false;
    }
    return true;
}

void Match::Init(uint32_t seed)
{
    AddBarricades(land);
    dice.seed=seed ? seed : 1;
    state={};
    state.people[0]={0,0};
    Restart(false);
}

int Match::Join()
{
    if (state.active) return -1;
    for (int i=0;i<Capacity;++i) if (!state.people[i].Present())
        for (int role:{0,3,1,4,2,5}) if (state.AtRole(role)<0)
        {
            state.people[i]={role,role<3 ? role : -1};
            ++state.revision;
            return i;
        }
    return -1;
}

void Match::Depart(int slot)
{
    if (slot<0 || slot>=Capacity || !state.people[slot].Present()) return;
    if (state.active && !state.Finished()) Kill(slot);
    state.people[slot]={};
    if (state.host==slot)
    {
        state.host=-1;
        for (int i=0;i<Capacity;++i) if (state.people[i].Present()) { state.host=i; break; }
    }
    ++state.revision;
}

void Match::ClearControls(int slot)
{
    Control& c=controls[slot];
    c={};
    c.tank.gunner={tank.gun.bearing,tank.gun.elevation};
    c.tank.shell=tank.gun.round;
    c.tank.driver.brake=true;
    const Player& p=state.people[slot];
    if (p.OnFoot())
    {
        c.foot.yaw=state.feet[p.Man()].yaw;
        c.foot.pitch=state.feet[p.Man()].pitch;
    }
}

void Match::Assign(int id,Specialty role)
{
    if (id<0 || id>=DefenderCount) return;
    auto& f=state.feet[id];
    f.specialty=role;
    f.loaded=role==Specialty::AntiTank;
    f.rockets=f.loaded?RocketCount:0;
    f.kit=f.loaded?Kit::Launcher:f.Personal();
    f.rounds=FullMag(f.Personal());
    f.clips=role==Specialty::Scout?3:2;
    war.units[id].rifle=!f.loaded;
}

void Match::Arrange()
{
    tank.Place(Route(StartRoad),RouteHeading(StartRoad));
    tank.gun.round=Shell::HE;
    tank.gun.elevation=-.015;
    war.count=FirstGun+GunCount;
    // Each player keeps the same body, sidearm and ammunition across seat changes.
    for (int i=DefenderCount;i<Capacity;++i)
    {
        auto& crew=war.units[i];
        crew.kind=Unit::Rocket;
        crew.player=crew.tanker=crew.rifle=true;
        crew.captain=i==DefenderCount+2;
        auto& body=state.feet[i];
        body.kit=crew.captain?Kit::Thompson:Kit::Pistol;
        body.rounds=FullMag(body.kit);
        body.clips=3;
        body.rockets=0;
        body.loaded=false;
    }
    // A clear collision capsule can still be inside a spruce bough.
    // Keep both optical exits and standing spawn points clear of foliage.
    const auto openView=[&](Vec eye) {
        bool free=true;
        land.Nearby(eye,5.,[&](int,const Prop& prop) {
            const double padding=prop.kind==Kind::Spruce?3.25:prop.kind==Kind::Sapling?1.94:
                prop.kind==Kind::Bush?1.43:0.;
            if (padding && (eye-prop.base).FlatSq()<Square(prop.scale*padding+.33)) free=false;
        });
        return free;
    };
    // Draw without replacement, then number the guns in driving order.
    // The approach and return legs are equally available to both draws.
    int first=0, second=1;
    if (!GroundTravel.timberGates)
    {
        const int count=int(GunSites.size());
        first=int(dice.Unit()*count);
        second=int(dice.Unit()*(count-1));
        if (second>=first) ++second;
        if (first>second) std::swap(first,second);
    }
    // Both batteries must have a clear lane to a reachable bend, a safe
    // approach on foot and enough room at the side for the tank to pass.
    for (int g=0;g<GunCount;++g)
    {
        auto& gun=war.units[FirstGun+g];
        gun.kind=Unit::Pak38;
        gun.hp=Stats(gun.kind).hp;
        gun.members=0;
        const auto site=GroundTravel.timberGates ? (g?GunSite{303.,4.45}:GunSite{83.,-4.4}) :
            GunSites[g?second:first];
        gun.road=site.road;
        gun.p=Route(site.road,site.shoulder);
        for (int n=0;n<512;++n)
        {
            const double road=GroundTravel.timberGates ? (g?dice.Range(285.,328.):dice.Range(67.,108.)) :
                site.road+dice.Range(-GunSiteSpread,GunSiteSpread);
            const Vec p=Route(road,(dice.Unit()>.5 ? -1. : 1.)*dice.Range(4.04,5.18));
            if (std::abs(p.x-TrailX)<2.88) continue;
            if (!ClearGround(land,p,1.53) || !openView(p)) continue;
            // A longitudinal road offset on a cambered bend is not a
            // perpendicular distance. Test the neighbouring centreline.
            bool clear=true;
            for (int m=-10;m<=10;++m)
                if ((Route(road+m*.5)-p).FlatSq()<Square(3.97)) { clear=false; break; }
            if (!clear) continue;
            const Vec target=Route(road-29.)+Vec{0,0,1.39};
            const Vec delta=p-target;
            if (std::abs(delta.z)>5. || land.Trace(p+Vec{0,0,.94},target).hit) continue;
            if (g && !GroundTravel.timberGates)
            {
                // The first carriage must not block the second gun's fire
                // lane or overlap its mount and dismount area.
                const Vec other=war.units[FirstGun].p;
                const double along=Clamp((other-target).Dot(delta)/delta.Dot(delta));
                if ((p-other).FlatSq()<Square(7.) || (target+delta*along-other).FlatSq()<Square(1.45)) continue;
            }
            const Vec dir=Direction(std::atan2(delta.y,delta.x));
            // Use the exact dismount position. Keep the optical path clear
            // of low branches as well as checking the actual shell sweep.
            const Vec behind=p+dir*1.38-dir.Right()*.63;
            if (!ClearGround(land,behind,.46) || !openView(behind)) continue;
            for (double m=2.;m<23.;m+=2.5)
                if (!openView(p-dir*m)) { clear=false; break; }
            if (!clear) continue;
            gun.road=road;
            gun.p=p;
            break;
        }
        const Vec d=Route(gun.road-29.)-gun.p;
        gun.aim=gun.yaw=std::atan2(d.y,d.x);
        gun.elevation=Clamp(std::atan2(d.z+.45,std::sqrt(d.FlatSq())),-.115,.22);
    }
    for (int i=0;i<DefenderCount;++i)
    {
        Enemy& e=war.units[i];
        e.kind=Unit::Rocket;
        e.player=true;
        Assign(i,Specialty(i));
        e.hp=state.AtRole(i+3)<0 ? 0 : 13;
        e.members=e.Up() ? 1 : 0;
        const auto& gun=war.units[FirstGun+i%2];
        const double road=i==2 ? 148. : gun.road;
        const Vec across=Route(road)-gun.p;
        const Vec inward=across*(1./std::max(.01,across.Length()));
        e.p=i==2?Route(road,-2.6):gun.p+inward*2.37;
        for (int n=0;n<64;++n)
        {
            const Vec p=i==2 ? Route(road+dice.Range(-6.,6.),dice.Range(2.63,4.77)) :
                gun.p-Direction(gun.aim)*dice.Range(.83,1.58)+inward*dice.Range(1.49,2.14);
            if (i!=2 && !GroundTravel.timberGates)
            {
                // Give the operator room to step back from the wheels,
                // including when the barrel points across the bend.
                const Vec axis=Direction(gun.aim), offset=p-gun.p;
                if ((std::abs(offset.Dot(axis))<1.34 && std::abs(offset.Dot(axis.Right()))<1.54) ||
                    !ClearGround(land,p-axis*.66,.32) || offset.FlatSq()>Square(3.05)) continue;
            }
            if (ClearGround(land,p,.36) && openView(p) &&
                (i==2 || !land.Trace(Surface(p.x,p.y)+Vec{0,0,1.1},gun.Breech()).hit))
            { e.p=Surface(p.x,p.y); break; }
        }
        e.p=Surface(e.p.x,e.p.y);
        const Vec d=Route(road-29.)-e.p;
        auto& f=state.feet[i];
        e.aim=e.yaw=f.yaw=std::atan2(d.y,d.x);
        f.pitch=e.elevation=std::atan2(d.z,std::sqrt(d.FlatSq()));
    }
}

void Match::Restart(bool launch)
{
    mineStrike=0;
    const State old=state;
    state={};
    state.host=old.host;
    state.round=old.round+1;
    state.revision=old.revision+1;
    state.people=old.people;
    for (Player& p:state.people) p={p.role,p.Defender() ? -1 : p.role};
    state.active=launch;
    state.ready=launch ? ReadyTicks : 0;
    state.seed=dice.seed;
    war.Start(land,tank,Mission::Ambush);
    Arrange();
    for (int i=0;i<Capacity;++i) ClearControls(i);
}

void Match::Transfer(int slot,int target)
{
    Player& p=state.people[slot];
    if (!p.Alive() || p.Defender() || p.next>=0 || !war.health) return;
    const bool alreadyUp=target==ExitSeat && p.station==2 && war.Outside();
    if (target==ExitSeat)
    {
        Vec landing;
        if (p.OnFoot() || std::abs(tank.hull.speed)>GrabSpeed || !ExitPoint(p.station,landing)) return;
        auto& lid=state.lids[p.station];
        lid.open=true;
        if (p.station==2)
        {
            lid.lift=war.hatch;
            // Y is a single emergency exit. Release the grips as the climb begins.
            war.mg.state=MountState::Free;
            war.mg.remaining=war.mg.loading=0.;
            war.mg.closeAfter=false;
            war.hatchOpen=true;
        }
    }
    else if (state.Busy(target)) return;
    else if (p.OnFoot())
    {
        const auto& body=state.feet[p.Man()];
        if (body.Busy() || body.support==Support::Air || !AtHull(tank,war.units[p.Man()].p) ||
            std::abs(tank.hull.speed)>GrabSpeed) return;
    }
    // A commander has to get below the hatch before moving across the hull.
    if (p.station==2 && target!=ExitSeat && (war.mg.Busy() || war.hatchOpen || war.hatch>.01))
    {
        war.TakeCover(tank);
        return;
    }
    if (p.OnFoot()) state.lids[target].open=true;
    p.next=target;
    // An exposed commander is already through the door. Keep just the
    // final step onto the roof, without sending the camera back inside.
    p.transfer=alreadyUp?.36:state.Duration(p);
    ClearControls(slot);
}

void Match::Kill(int slot)
{
    if (slot<0 || slot>=Capacity) return;
    auto& p=state.people[slot];
    if (!p.Alive()) return;
    p.dead=true;
    auto& wound=state.feet[p.Man()];
    wound.StopAid();
    wound.bleed=wound.condition=0;
    wound.down=war.units[p.Man()].down=false;
    if (const int id=state.Carer(p.Man());id>=0) state.feet[id].StopAid();
    p.next=-1;
    p.transfer=0.;
    if (p.OnFoot())
    {
        auto& man=war.units[p.Man()];
        if (man.Up()) man.CasualtyAt(0,man.p,Direction(man.aim),false);
        man.hp=man.members=0;
        man.drive=0.;
        auto& body=state.feet[p.Man()];
        if (p.Defender() && body.rockets>0)
        {
            state.launcher={land.Ground(man.p),body.rockets,body.loaded};
            // The loose weapon follows the pickup, including after a
            // teammate recovers it. Leave the rifle with the casualty.
            man.fallen[0].tube=false;
            body.loaded=false;
            body.rockets=0;
            if (body.kit==Kit::Launcher) body.kit=body.Personal();
        }
        body.gun=body.target=-1;
        body.radio=0.;
        body.task=Task::None;
        body.remaining=0.;
        body.running=false;
    }
    else
    {
        state.bodies|=1<<p.station;
        if (p.station==2)
        {
            war.hatchOpen=war.hatch>.57;
            war.commanderAlive=false;
            war.mark={};
            war.mg.state=MountState::Free;
            war.mg.remaining=war.mg.loading=0.;
            war.mg.closeAfter=false;
        }
    }
    if (!p.Defender() && state.Count(false,true)==0) Finish(war.health?Result::NoCrew:Result::Destroyed);
    ClearControls(slot);
}

void Match::Finish(Result why)
{
    if (state.Finished()) return;
    state.result=why;
    war.outcome=why==Result::Reached ? Outcome::Won : Outcome::Lost;
    tank.hull.speed=tank.hull.yawRate=0.;
    // The last snapshot must rest on the new ground, even if time ran
    // out or the last dismounted crewman died on the impact tick.
    tank.SettleInCrater(land.crater,true);
}

bool Match::Command(int slot,uint16_t revision,Action action,Vec data)
{
    if (slot<0 || slot>=Capacity || revision!=state.revision ||
        !state.people[slot].Present() || !std::isfinite(data.x) || std::abs(data.x)>1024.) return false;
    auto& p=state.people[slot];
    const int arg=int(data.x);
    if (!state.active)
    {
        if (action==Action::Choose && arg>=0 && arg<Capacity && state.AtRole(arg)<0)
        {
            p={arg,arg<3 ? arg : -1};
            ++state.revision;
            return true;
        }
        if (action!=Action::Start || slot!=state.host || !state.Ready()) return false;
        Restart(true);
        return true;
    }
    if (state.Finished())
    {
        if (slot==state.host && action==Action::Lobby) { Restart(false); return true; }
        return false;
    }
    if (!state.Mobile(p) || state.feet[p.Man()].Treating()) return false;
    if (action==Action::Transfer && !p.Defender() && arg>=0 && arg<3) Transfer(slot,arg);
    else if (action==Action::Dismount && !p.Defender()) Transfer(slot,ExitSeat);
    else if (action==Action::Hatch && !p.Defender() && p.station!=2 && war.health)
    {
        const int id=p.OnFoot()?state.NearbyLid(tank,war.units[p.Man()].p):p.station;
        if (id>=0 && id<3 && (!p.OnFoot() || !state.feet[p.Man()].Busy()))
        {
            auto& lid=state.lids[id];
            lid.open=!lid.open;
            tank.events.push_back({EventType::Hatch,tank.hull.Point(StationHatch(tank,id).rim),-1,0.,int(lid.open)});
        }
    }
    else if (p.OnFoot())
    {
        if (state.Fighting() || action!=Action::FireFoot) ControlFoot(slot,action,arg);
    }
    else if (p.station==1)
    {
        if (action==Action::Shoot && tank.gun.reload<=0.) controls[slot].tank.gunner.fire=true;
        if (action==Action::Change) controls[slot].tank.shell=tank.gun.round==Shell::HE ? Shell::AP : Shell::HE;
    }
    else if (p.station==2) CommanderOrder(war,land,tank,action,data);
    return false;
}

void Match::Sample(int slot,uint16_t revision,const Orders& orders)
{
    if (!orders.driver.sight.Valid()) return;
    if (!state.Fighting() || slot<0 || slot>=Capacity || revision!=state.revision) return;
    const auto& p=state.people[slot];
    if (!p.Alive() || p.OnFoot() || p.next>=0) return;
    auto& c=controls[slot];
    c.received=state.ticks;
    c.tank.aid=orders.aid;
    if (p.station==0) { c.tank.driver=orders.driver; c.tank.repair=orders.repair; c.tank.bow=orders.bow; }
    if (p.station==1)
    {
        c.tank.gunner.bearing=Wrap(orders.gunner.bearing);
        c.tank.coax=orders.coax;
        c.tank.gunner.elevation=Clamp(orders.gunner.elevation,-10.*Deg,25.*Deg);
    }
    if (p.station==2) c.tank.spotter=orders.spotter;
}
}
