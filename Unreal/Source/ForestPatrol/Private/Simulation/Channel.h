#pragma once
#include "Crew.h"
#include "Ambush.h"
#include <bit>

// Hosted co-op uses a small binary protocol. No engine types, object
// layouts, player-supplied snapshots or damage amounts cross this boundary.
namespace Patrol::Channel
{
enum Message : uint8_t { Hello=1, Leave, Motion, Order, Baseline, State, Effect, Error, FootMotion };
enum ErrorCode : uint8_t { Mismatch=1, Missing, Full, Capacity, Expired, Unavailable, Invalid, InProgress };
// 38/39 (v4) and 40/41 (v5) still use the timber barriers and old gun sites.
constexpr int AmbushCapability=42;
// 44/45 opt into physical turret losses. A mixed room keeps the same
// snapshot version and 42/43 reply, with cosmetic-only turrets.
constexpr int TurretCapability=44;
constexpr int MaxFrame=16384;
constexpr int CodeSize=8;
constexpr int MotionSize=36, FootMotionSize=28, OrderSize=16, EffectSize=28;

struct Output
{
    uint8_t* data;
    int size=0;
    void Byte(int n) { data[size++]=uint8_t(n); }
    void Short(int n) { Byte(n); Byte(n>>8); }
    void Long(uint32_t n) { Short(int(n&65535)); Short(int(n>>16)); }
    void Real(double x) { Long(std::bit_cast<uint32_t>(float(x))); }
    void Point(Vec p) { Real(p.x); Real(p.y); Real(p.z); }

    void Sample(uint16_t revision, const Orders& cmd)
    {
        Byte(Motion); Short(revision);
        Byte(int(cmd.driver.brake) | (int(cmd.repair)<<1) | (int(cmd.spotter.fire)<<2) |
            (int(cmd.bow)<<3) | (int(cmd.coax)<<4) | (int(cmd.aid)<<5));
        Real(cmd.driver.throttle); Real(cmd.driver.steer);
        Real(cmd.gunner.bearing); Real(cmd.gunner.elevation);
        Real(cmd.spotter.bearing); Real(cmd.spotter.elevation);
        Real(cmd.driver.sight.yaw); Real(cmd.driver.sight.pitch);
    }
    void ActionPacket(uint16_t revision, Action what, Vec p)
    {
        Byte(Order); Short(revision); Byte(int(what)); Point(p);
    }
    void FootPacket(uint16_t revision,const Ambush::Input& move)
    {
        Byte(FootMotion); Short(revision);
        Byte(int(move.sprint) | (int(move.aiming)<<1) | (int(move.use)<<2) | (int(move.steady)<<3) | (int(move.tool)<<4) | (int(move.aid)<<5));
        Real(move.forward); Real(move.side); Real(move.yaw); Real(move.pitch); Real(move.lean); Real(0.);
    }
    void Cue(uint16_t round, const Event& e)
    {
        Byte(Effect); Short(round); Byte(int(e.type));
        Long(uint32_t(e.index)); Long(uint32_t(e.amount));
        Point(e.point); Real(e.direction);
    }
};

struct Input
{
    std::span<const uint8_t> data;
    size_t pos=0;
    bool ok=true;
    int Byte()
    {
        if (pos==data.size()) { ok=false; return 0; }
        return data[pos++];
    }
    uint16_t Short()
    {
        const int low=Byte();
        return uint16_t(low | (Byte()<<8));
    }
    uint32_t Long()
    {
        const uint32_t low=Short();
        return low | (uint32_t(Short())<<16);
    }
    double Real(double bound)
    {
        const double x=std::bit_cast<float>(Long());
        if (!std::isfinite(x) || std::abs(x)>bound) { ok=false; return 0.; }
        return x;
    }
    Vec Point() { return {Real(1024.),Real(1024.),Real(1024.)}; }
    bool Done() const { return ok && pos==data.size(); }
    bool Sample(Orders& cmd)
    {
        const int mask=Byte();
        cmd.driver={Real(1.),Real(1.),bool(mask&1)};
        cmd.repair=mask&2;
        cmd.gunner={Real(3.15),Real(.5)};
        cmd.spotter={Real(3.15),Real(1.),bool(mask&4)};
        cmd.driver.sight={Real(.32),Real(.18)};
        cmd.bow=mask&8;
        cmd.coax=mask&16;
        cmd.aid=mask&32;
        return mask<=63 && cmd.driver.sight.Valid() && Done();
    }
    bool FootPacket(Ambush::Input& move)
    {
        const int mask=Byte();
        move.sprint=mask&1; move.aiming=mask&2; move.use=mask&4; move.steady=mask&8; move.tool=mask&16;
        move.aid=mask&32;
        move.forward=Real(1.); move.side=Real(1.); move.yaw=Real(3.15); move.pitch=Real(1.32);
        move.lean=Real(1.); Real(0.);
        return mask<=63 && Done();
    }
    bool Cue(Event& e)
    {
        e.type=EventType(Byte());
        e.index=std::bit_cast<int32_t>(Long());
        e.amount=std::bit_cast<int32_t>(Long());
        e.point=Point(); e.direction=Real(30.);
        return Done() && e.type<=EventType::Belt;
    }
};
}
