#include "Crew.h"
#include "Ambush.h"
#include "TurretPath.h"
#include <bit>

namespace Patrol
{
namespace Wire
{
struct Packet
{
    std::vector<uint8_t> out;
    std::span<const uint8_t> in;
    size_t pos=0;
    bool reading, ok=true;
    Packet() : reading(false) { out.reserve(800); }
    explicit Packet(std::span<const uint8_t> bytes) : in(bytes), reading(true) {}
    void U(uint32_t& value, int size)
    {
        if (reading)
        {
            if (pos+size>in.size()) { ok=false; value=0; return; }
            value=0;
            for (int i=0;i<size;++i) value|=uint32_t(in[pos++])<<(i*8);
        }
        else for (int i=0;i<size;++i) out.push_back(uint8_t(value>>(i*8)));
    }
    template<class T> void Number(T& v, int low=0, int high=255)
    {
        const int bytes=high-low>255 ? 2 : 1;
        uint32_t u=uint32_t(int(v)-low);
        U(u,bytes);
        if (int(u)>high-low) { ok=false; u=0; }
        if (reading) v=static_cast<T>(int(u)+low);
    }
    void Float(double& d, double limit=100000.)
    {
        uint32_t bits=std::bit_cast<uint32_t>(float(d));
        U(bits,4);
        if (reading)
        {
            d=std::bit_cast<float>(bits);
            if (!std::isfinite(d) || std::abs(d)>limit) { d=0.; ok=false; }
        }
    }
    void Point(Vec& p) { Float(p.x,1024.); Float(p.y,1024.); Float(p.z,1024.); }
    void Flag(bool& b) { Number(b,0,1); }
    void Fallen(Casualty& f)
    {
        int flags=int(f.cause)+(f.tube?8:0)+(f.crouching?16:0);
        Number(flags,0,28);
        if ((flags&7)>4 || (flags && !(flags&7))) { ok=false; return; }
        f.cause=Fall(flags&7);
        if (f.cause==Fall::None) return;
        int age=int(std::round(f.age*50.));
        Number(age,0,int(Casualty::Duration*50.));
        int x=int(std::round(f.p.x*100.)), y=int(std::round(f.p.y*100.));
        int heading=int(std::round(Wrap(f.heading)/Deg)), impulse=int(std::round(Wrap(f.impulse)/Deg));
        Number(x,-30000,30000); Number(y,-30000,30000);
        Number(heading,-180,180); Number(impulse,-180,180);
        if (reading) f={Surface(x*.01,y*.01),heading*Deg,impulse*Deg,f.cause,age*.02,bool(flags&8),bool(flags&16)};
    }
    void Marks(Wear& w)
    {
        Number(w.count,0,Wear::Capacity);
        if (!ok) return;
        for (int j=0;j<w.count;++j)
        {
            Scar& s=w.spots[j];
            for (double* d : {&s.p.x,&s.p.y,&s.p.z})
            {
                int cm=int(std::round(*d*100.));
                Number(cm,-400,400);
                if (reading) *d=cm*.01;
            }
            Number(s.type,0,3);
            Flag(s.turret);
        }
    }

    // Send the authority's cook-off clock while a throw is in progress.
    // A late joiner sees the moving turret instead of an already cold wreck.
    // Only opted-in rooms send the optional trailer. No mesh or path on wire.
    void Throws(Battle& b)
    {
        if (!ok || (reading && pos==in.size()) || (!reading && !GroundTravel.turretImpacts)) return;
        const auto enabled=[&](int i)
        {
            const auto& w=b.wrecks[i];
            return w.ticks>=0 &&
                TurretPath::Select(i?b.units[i-1].kind:Unit::Sherman,i?b.units[i-1].wear:b.wear);
        };
        int count=0;
        if (!reading)
        {
            for (int i=0;i<=b.count;++i) if (enabled(i)) ++count;
            if (!count) return;
        }
        int marker=0xd4;
        Number(marker);
        Number(count,1,MaxEnemies+1);
        if (marker!=0xd4) { ok=false; return; }
        for (int i=0; i<=b.count && count>0 && ok; ++i)
        {
            if (!reading && !enabled(i)) continue;
            int index=i;
            Number(index,0,MaxEnemies);
            if (index<i || index>b.count ||
                (index?(!b.units[index-1].Tank() || b.units[index-1].Up()):b.health>0))
            {
                ok=false;
                return;
            }
            i=index;
            Number(b.wrecks[i].ticks,0,750);
            --count;
        }
        if (count) ok=false;
    }
    void Transfer(Snapshot& s, int& slot)
    {
        int version=Snapshot::Version;
        Number(version);
        Number(slot,0,2);
        if (version!=Snapshot::Version) { ok=false; return; }
        U(s.serial,4);
        Crew& c=s.team;
        for (int& seat : c.seats) Number(seat,-1,2);
        for (int& who : c.requests) Number(who,-1,2);
        Number(c.revision,0,65535);
        Number(c.round,0,65535);
        Number(c.mission,1,2);
        Number(c.view,0,1);
        Flag(c.underway);
        if (!c.Valid() || c.seats[slot]<0) { ok=false; return; }
        Vehicle(s,c.mission);
        auto& b=s.battle;
        // The extra service state is emitted only in opted-in Patrol rooms.
        // Retain the original byte layout for all earlier builds.
        int service=b.DriverLost()?2:b.mechanic;
        Number(service,-1,2);
        if (reading) b.mechanic=service==2?0:service;
        if (service==2)
        {
            Fallen(b.driverLoss);
            if (b.driverLoss.cause!=Fall::Crushed) ok=false;
        }
        else if (b.mechanic)
        {
            Point(b.servicePoint);
            Float(b.door,DoorSeconds+.01);
            if ((b.servicePoint-s.hull.position).Length()>5.) ok=false;
        }
    }
    void Vehicle(Snapshot& s,Mission mission)
    {
        Chassis& h=s.hull;
        Point(h.position); Float(h.yaw); Float(h.yawRate); Float(h.speed,12.);
        Float(h.distance); Float(h.rpm); Number(h.gear,-1,3);
        Float(h.pitch.value); Float(h.roll.value);
        h.ride.value=h.position.z;
        for (double& d : h.tracks) Float(d);
        // Tenths of a millimetre are ample for visible suspension travel.
        // This pays for both spare belts even in a full damage snapshot.
        for (double& d : h.wheels)
        {
            int travel=int(std::round(d*10000.));
            Number(travel,-2500,2500);
            if (reading) d=travel*.0001;
        }
        Weapon& g=s.gun;
        Float(g.bearing); Float(g.elevation); Float(g.traverse);
        Float(g.reload,6.); Float(g.recoil,1.);
        Number(g.shots,0,65535); Number(g.hits,0,65535);
        Number(g.round,0,1); Number(g.projectileRound,0,1);
        Flag(g.inFlight);
        if (g.inFlight) Point(g.projectile);
        Battle& b=s.battle;
        b.mission=mission;
        Number(b.outcome,0,3); Number(b.count,1,MaxEnemies);
        Number(b.health,0,MaxHealth); Number(b.damage,0,7);
        int exposed=int(std::round(b.exposedShock*255.));
        Number(exposed);
        if (reading) b.exposedShock=exposed/255.;
        for (auto* gun:{&b.bow,&b.coax})
        {
            Number(gun->rounds,0,Browning::BeltSize);
            Number(gun->spare,0,3);
            if (!gun->rounds) Float(gun->loading,4.51);
        }
        // The older co-op format reserves the open command for a living
        // commander. The hinge position still records a raised, empty hatch.
        bool lifting=b.hatchOpen && b.commanderAlive;
        Flag(b.commanderAlive); Flag(lifting); Float(b.hatch,1.);
        if (b.hatch<0. || (lifting && !b.commanderAlive)) ok=false;
        if (reading) b.hatchOpen=lifting || (!b.commanderAlive && b.hatch>.57);
        RoofGun& mg=b.mg;
        Number(mg.state,0,3); Flag(mg.closeAfter);
        Number(mg.rounds,0,RoofGun::BeltSize); Number(mg.spare,0,2);
        if (mg.Busy())
        {
            Float(mg.bearing,3.15); Float(mg.elevation,.7);
            Float(mg.remaining,2.41); Float(mg.loading,5.26);
            if (!b.Outside() || mg.remaining<0. || mg.loading<0. ||
                (mg.Manned() && mg.remaining>0.) || (mg.loading>0. && (mg.rounds || !mg.Manned()))) ok=false;
        }
        else if (mg.closeAfter) ok=false;
        Marks(b.wear);
        // The same field carries longer in-hull engine and traverse work.
        Float(b.elapsed); Float(b.sinceHit); Float(b.repair,std::max(TrackSeconds,RepairSeconds)+.01);
        Float(b.mark.time,13.);
        if (b.mark.time>0.) { Point(b.mark.point); Number(b.mark.id,-1,b.count-1); }
        for (int i=0; i<b.count; ++i)
        {
            Enemy& e=b.units[i];
            Number(e.kind,0,mission==Mission::Ambush?int(Unit::Pak38):int(Unit::Tiger)); Point(e.p);
            Float(e.yaw); Float(e.aim); Float(e.elevation); Float(e.drive); Float(e.travelled);
            Float(e.reload); Float(e.lock,1.01); Float(e.flash); Float(e.recoil);
            Float(e.spotted); Float(e.gunDisabled);
            Number(e.hp,0,Stats(e.kind).hp); Number(e.members,0,3); Number(e.damage,0,7);
            Number(e.intent,0,3); Flag(e.sees); Flag(e.inFlight);
            if (e.inFlight) Point(e.projectile);
            if (e.kind!=Unit::Rocket) Marks(e.wear);
            if (e.kind==Unit::Rocket || FieldGun(e.kind))
                for (auto& f:e.fallen) Fallen(f);
        }
        Float(h.sight.yaw,.32); Float(h.sight.pitch,.18);
        if (!h.sight.Valid()) ok=false;
        const int expected=mission==Mission::Contact ? 1 : mission==Mission::Ambush ?
            Ambush::FirstGun+Ambush::GunCount : PatrolSize;
        if (b.count!=expected) ok=false;
    }
    void Skirmish(Ambush::Frame& frame,int& slot)
    {
        using namespace Ambush;
        const int version=GroundTravel.legacyAmbush?Ambush::Frame::LegacyVersion:
            GroundTravel.timberGates?Ambush::Frame::TimberVersion:Ambush::Frame::Version;
        int format=version;
        Number(format);
        Number(slot,0,Capacity-1);
        if (format!=version || !ok) { ok=false; return; }
        U(frame.scene.serial,4);
        auto& s=frame.state;
        Number(s.revision,0,65535); Number(s.round,0,65535);
        Number(s.host,0,Capacity-1); Flag(s.active);
        Number(s.result,0,4); Number(s.ready,0,ReadyTicks); Number(s.ticks,0,RoundTicks);
        Number(s.bodies,0,7); Number(s.used,0,MineCount);
        for (auto& p:s.people)
        {
            Number(p.role,-1,Capacity-1); Flag(p.dead); Number(p.station,-1,2); Number(p.next,-1,ExitSeat);
            Flag(p.reached);
            if (p.next>=0) Float(p.transfer,ClearSeconds+.01);
        }
        for (auto& f:s.feet)
        {
            Number(f.stance,0,2); Number(f.kit,0,6); Number(f.task,0,7); Number(f.support,0,3);
            Number(f.gun,-1,GunCount-1); Number(f.target,-1,GunCount-1);
            Number(f.rockets,0,RocketCount); Number(f.rounds,0,32); Number(f.clips,0,3);
            Flag(f.loaded); Flag(f.running);
            Float(f.remaining,std::max(TrackSeconds,RocketLoad)+.01); Float(f.delay,1.3); Float(f.ads,1.); Float(f.lean,.31);
            Float(f.breath,1.); Float(f.travel); Float(f.yaw,3.16); Float(f.pitch,1.32);
            Float(f.winded,3.); Float(f.shock,1.);
            Point(f.velocity);
            if (f.task==Task::Plant) Point(f.plant);
        }
        for (auto& mine:s.mines)
        {
            Flag(mine.active);
            if (mine.active) { Point(mine.p); Float(mine.arming,2.); }
        }
        for (int i=0;i<DefenderCount;++i)
        {
            auto& f=s.feet[i];
            Number(f.specialty,0,2);
            Float(f.radio,RadioSeconds+.01);
        }
        Number(s.launcher.rounds,0,RocketCount);
        if (s.launcher.rounds) { Point(s.launcher.p); Flag(s.launcher.loaded); }
        Number(s.spotted,-SpotTicks,RoundTicks);
        if (s.Marked()) Point(s.spot);
        Number(s.air.called,-1,RoundTicks);
        if (s.air.Spent()) { Point(s.air.target); Float(s.air.bearing,3.16); }
        if (!GroundTravel.legacyAmbush)
        {
            for (auto& f:s.feet)
            {
                Float(f.steady,1.); Float(f.exertion,1.); Float(f.strain,1.);
            }
            for (auto& cloud:s.smoke)
            {
                if (!reading && !cloud.Active(s.ticks)) cloud={};
                Number(cloud.fired,-1,RoundTicks);
                if (cloud.fired<0) continue;
                Point(cloud.origin);
                Float(cloud.yaw,3.16);
                if (!cloud.Active(s.ticks)) ok=false;
            }
        }
        if (!ok || !s.Valid(slot)) { ok=false;return; }
        Vehicle(frame.scene,Mission::Ambush);
        auto& battle=frame.scene.battle;
        if (s.Finished()!=battle.Finished()) ok=false;
        // Only your own side receives private medical and inventory data.
        // Opponents already see the authoritative stance and incapacitation.
        for (int i=0;i<Capacity;++i)
        {
            auto& f=s.feet[i];
            Flag(f.down);
            if (s.people[slot].Defender()==(i<DefenderCount))
            {
                Flag(f.bandage);
                Number(f.condition,0,SoldierHealth);
                Number(f.bleed,0,BleedTicks);
                Number(f.patient,-1,Capacity-1);
                if (f.Treating()) Number(f.care,0,LiftTicks);
            }
            else if (reading && f.down) f.bleed=RescueTicks;
            battle.units[i].down=f.down;
        }
        for (auto& lid:s.lids)
        {
            Flag(lid.open);
            Float(lid.lift,1.);
            if (lid.lift<0.) ok=false;
        }
        if (!s.Valid(slot)) { ok=false; return; }
        for (int i=0;i<FirstGun+GunCount;++i)
        {
            auto& actor=battle.units[i];
            if (i<FirstGun)
            {
                const auto& f=s.feet[i];
                if (actor.kind!=Unit::Rocket) ok=false;
                actor.player=true;
                actor.tanker=i>=DefenderCount;
                actor.captain=i==DefenderCount+2;
                actor.working=f.task==Task::Repair;
                actor.rifle=f.kit!=Kit::Launcher || f.gun>=0;
                actor.lean=f.lean;
                actor.prone=f.stance==Stance::Prone;
            }
            else if (actor.kind!=Unit::Pak38) ok=false;
        }
    }
};
}

std::vector<uint8_t> Ambush::Frame::Encode(int slot) const
{
    if (slot<0 || slot>=Capacity || !state.Valid(slot)) return {};
    Wire::Packet w;
    Frame copy=*this;
    // Send a private briefing. Excluding the other side here also keeps
    // their markers out of the world behind the paper map and pause menu.
    const bool defend=state.people[slot].Defender();
    if (!defend)
    {
        copy.state.mines={};
        copy.state.used=0;
        copy.state.launcher={};
        copy.state.spotted=-SpotTicks;
        for (auto& f:copy.state.feet) f.radio=0.;
        if (!state.active || state.ready)
        {
            for (int i=0;i<DefenderCount;++i) copy.state.feet[i]={};
            for (int i=0;i<FirstGun+GunCount;++i)
            {
                auto& actor=copy.scene.battle.units[i];
                actor={};
                actor.kind=i<FirstGun?Unit::Rocket:Unit::Pak38;
                actor.p={-512.,-512.,-99.};
            }
        }
    }
    else if (!state.active || state.ready)
    {
        copy.scene.hull={};
        copy.scene.hull.position={-512.,-512.,-99.};
        copy.scene.gun={};
    }
    w.Skirmish(copy,slot);
    w.Throws(copy.scene.battle);
    if (!w.ok || w.out.size()>Limit) return {};
    return std::move(w.out);
}
bool Ambush::Frame::Decode(std::span<const uint8_t> bytes,int& slot)
{
    if (bytes.empty() || bytes.size()>Limit) return false;
    Wire::Packet w(bytes);
    int who=0;
    Frame copy;
    w.Skirmish(copy,who);
    w.Throws(copy.scene.battle);
    if (!w.ok || w.pos!=bytes.size()) return false;
    slot=who;
    *this=copy;
    return true;
}

std::vector<uint8_t> Snapshot::Encode(int slot) const
{
    Wire::Packet w;
    Snapshot temp=*this;
    w.Transfer(temp,slot);
    w.Throws(temp.battle);
    if (!w.ok || w.out.size()>1000) return {};
    return std::move(w.out);
}

bool Snapshot::Decode(std::span<const uint8_t> bytes, int& slot)
{
    if (bytes.empty() || bytes.size()>1000) return false;
    Snapshot state;
    int who=0;
    Wire::Packet w(bytes);
    w.Transfer(state,who);
    w.Throws(state.battle);
    if (!w.ok || w.pos!=bytes.size()) return false;
    slot=who;
    *this=state;
    return true;
}

void Snapshot::Present(Sherman& tank, Battle& war, double dt, bool snap) const
{
    const Chassis old=tank.hull;
    const Weapon previous=tank.gun;
    const Battle last=war;
    tank.hull=hull;
    tank.gun=gun;
    war=battle;
    if (snap || last.count!=war.count || (old.position-hull.position).Length()>3.) return;
    // Interpolate only the visuals. Damage, reloads and outcome are always
    // those in the host's last packet. Angles must take the shortest arc.
    const double mix=1.-std::exp(-dt*24.);
    auto blend=[mix](double a, double b){ return a+(b-a)*mix; };
    auto turn=[mix](double a, double b){ return Wrap(a+Wrap(b-a)*mix); };
    auto move=[mix](Vec a, Vec b){ return a+(b-a)*mix; };
    Chassis& h=tank.hull;
    h.position=move(old.position,h.position);
    h.yaw=turn(old.yaw,h.yaw);
    h.pitch.value=blend(old.pitch.value,h.pitch.value);
    h.roll.value=blend(old.roll.value,h.roll.value);
    h.sight={blend(old.sight.yaw,h.sight.yaw),blend(old.sight.pitch,h.sight.pitch)};
    for (int i=0; i<2; ++i) h.tracks[i]=blend(old.tracks[i],h.tracks[i]);
    for (int i=0; i<12; ++i) h.wheels[i]=blend(old.wheels[i],h.wheels[i]);
    tank.gun.bearing=turn(previous.bearing,gun.bearing);
    tank.gun.elevation=blend(previous.elevation,gun.elevation);
    if (last.mg.Busy() && battle.mg.Busy())
    {
        war.mg.bearing=turn(last.mg.bearing,battle.mg.bearing);
        war.mg.elevation=blend(last.mg.elevation,battle.mg.elevation);
    }
    for (int i=0; i<war.count; ++i)
    {
        const Enemy& a=last.units[i];
        Enemy& b=war.units[i];
        if (a.Up()!=b.Up() || (a.p-b.p).FlatSq()>Square(3.)) continue;
        b.p=move(a.p,b.p);
        b.yaw=turn(a.yaw,b.yaw);
        b.aim=turn(a.aim,b.aim);
        b.elevation=blend(a.elevation,b.elevation);
        b.travelled=blend(a.travelled,b.travelled);
    }
}
}
