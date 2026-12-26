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
        used<0 || used>MineCount || bodies<0 || bodies>7 || result>Result::Time) return false;
    int claims=0;
    for (int i=0;i<Capacity;++i)
    {
        const Player& p=people[i];
        if (p.role<-1 || p.role>=Capacity || (p.Present() && AtRole(p.role)!=i)) return false;
        if (p.next<-1 || p.next>2 || p.station<-1 || p.station>2 ||
            (p.Present() && !p.Defender())!=(p.station>=0)) return false;
        if (p.next>=0 && (!p.Alive() || p.Defender() || p.transfer<=0. || p.transfer>Duration(p)+.001)) return false;
        if (p.Alive() && !p.Defender()) for (int station:{p.station,p.next}) if (station>=0)
        {
            if ((claims&(1<<station)) || (station==p.station && Blocked(station))) return false;
            claims|=1<<station;
        }
    }
    for (int i=0;i<DefenderCount;++i)
    {
        const auto& f=feet[i];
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
    if (p.Defender())
    {
        c.foot.yaw=state.feet[p.Man()].yaw;
        c.foot.pitch=state.feet[p.Man()].pitch;
    }
}

void Match::Arrange()
{
    tank.Place(Route(StartRoad),RouteHeading(StartRoad));
    tank.gun.round=Shell::HE;
    tank.gun.elevation=-.015;
    war.count=FirstGun+GunCount;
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
    // Both batteries must have a clear lane to a reachable bend, a safe
    // approach on foot and enough room at the side for the tank to pass.
    for (int g=0;g<GunCount;++g)
    {
        auto& gun=war.units[FirstGun+g];
        gun.kind=Unit::Gun88;
        gun.hp=Stats(gun.kind).hp;
        gun.members=0;
        gun.road=g ? 254. : 116.;
        gun.p=Route(gun.road,g ? 4.45 : -4.4);
        for (int n=0;n<512;++n)
        {
            const double road=g ? dice.Range(221.,322.) : dice.Range(78.,149.);
            const Vec p=Route(road,(dice.Unit()>.5 ? -1. : 1.)*dice.Range(4.04,5.18));
            if (!ClearGround(land,p,1.53) || !openView(p)) continue;
            // A longitudinal road offset on a cambered bend is not a
            // perpendicular distance. Test the neighbouring centreline.
            bool clear=true;
            for (int m=-10;m<=10;++m)
                if ((Route(road+m*.5)-p).FlatSq()<Square(3.97)) { clear=false; break; }
            if (!clear) continue;
            const Vec target=Route(road-29.)+Vec{0,0,1.39};
            const Vec delta=p-target;
            if (std::abs(delta.z)>5. || land.Trace(p+Vec{0,0,1.24},target).hit) continue;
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
        gun.elevation=Clamp(std::atan2(d.z+.12,std::sqrt(d.FlatSq())),-.115,.22);
    }
    for (int i=0;i<DefenderCount;++i)
    {
        Enemy& e=war.units[i];
        e.kind=Unit::Rocket;
        e.player=true;
        e.hp=state.AtRole(i+3)<0 ? 0 : 13;
        e.members=e.Up() ? 1 : 0;
        const auto& gun=war.units[FirstGun+i%2];
        const double road=i==2 ? 178. : gun.road;
        const Vec across=Route(road)-gun.p;
        const Vec inward=across*(1./std::max(.01,across.Length()));
        e.p=i==2?Route(road,-2.6):gun.p+inward*2.37;
        for (int n=0;n<64;++n)
        {
            const Vec p=i==2 ? Route(road+dice.Range(-6.,6.),dice.Range(2.63,4.77)) :
                gun.p-Direction(gun.aim)*dice.Range(.83,1.58)+inward*dice.Range(1.49,2.14);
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
    if (!p.Alive() || p.Defender() || p.next>=0 || state.Busy(target)) return;
    // A commander has to get below the hatch before moving across the hull.
    if (p.station==2 && (war.mg.Busy() || war.hatchOpen || war.hatch>.01))
    {
        war.TakeCover(tank);
        return;
    }
    p.next=target;
    p.transfer=state.Duration(p);
    ClearControls(slot);
}

void Match::Kill(int slot)
{
    if (slot<0 || slot>=Capacity) return;
    auto& p=state.people[slot];
    if (!p.Alive()) return;
    p.dead=true;
    p.next=-1;
    p.transfer=0.;
    if (p.Defender())
    {
        auto& man=war.units[p.Man()];
        if (man.Up()) man.CasualtyAt(0,man.p,Direction(man.aim),false);
        man.hp=man.members=0;
        man.drive=0.;
        state.feet[p.Man()]={};
    }
    else
    {
        state.bodies|=1<<p.station;
        if (p.station==2)
        {
            war.commanderAlive=war.hatchOpen=false;
            war.mark={};
            war.mg.state=MountState::Free;
            war.mg.remaining=war.mg.loading=0.;
            war.mg.closeAfter=false;
        }
        if (state.Count(false,true)==0) Finish(Result::NoCrew);
    }
    ClearControls(slot);
}

void Match::Finish(Result why)
{
    if (state.Finished()) return;
    state.result=why;
    if (why==Result::Destroyed)
        for (int i=0;i<Capacity;++i)
            if (state.people[i].Alive() && !state.people[i].Defender()) Kill(i);
    war.outcome=why==Result::Reached ? Outcome::Won : Outcome::Lost;
    tank.hull.speed=tank.hull.yawRate=0.;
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
    if (!state.Fighting() || !p.Alive() || p.next>=0) return false;
    if (p.Defender()) ControlFoot(slot,action,arg);
    else if (action==Action::Transfer) Transfer(slot,arg);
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
    if (!state.Fighting() || slot<0 || slot>=Capacity || revision!=state.revision) return;
    const auto& p=state.people[slot];
    if (!p.Alive() || p.Defender() || p.next>=0) return;
    auto& c=controls[slot];
    c.received=state.ticks;
    if (p.station==0) { c.tank.driver=orders.driver; c.tank.repair=orders.repair; }
    if (p.station==1)
    {
        c.tank.gunner.bearing=Wrap(orders.gunner.bearing);
        c.tank.gunner.elevation=Clamp(orders.gunner.elevation,-10.*Deg,25.*Deg);
    }
    if (p.station==2) c.tank.spotter=orders.spotter;
}
}
