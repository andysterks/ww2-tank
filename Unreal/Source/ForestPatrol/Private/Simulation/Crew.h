#pragma once

#include "Battle.h"

namespace Patrol
{
enum class Seat : uint8_t { Driver, Gunner, Commander };
enum class TeamView : uint8_t { Stations, Overhead };
enum class Action : uint8_t
{
    Choose, Decline, ToggleMission, ToggleView, Start, Lobby, Shoot, Change, Mark, Clear, Hatch, Mount,
    Transfer, UseGun, Reload, Equip, Posture, FireFoot, Jump, Dismount, Salvage
};
void CommanderOrder(Battle& war, Field& world, Sherman& tank, Action action, Vec data);

// Roster slots identify connections. Seats identify responsibilities and can
// be traded without replacing a connection. Slot 0 always owns the room.
struct Crew
{
    std::array<int,3> seats{0,-1,-1};
    std::array<int,3> requests{-1,-1,-1};
    Mission mission=Mission::Patrol;
    TeamView view=TeamView::Stations;
    bool underway=false;
    uint16_t revision=1, round=1;

    int Count() const;
    int Owner(Seat seat) const;
    bool Can(int slot, Seat seat) const;
    int Join();
    void Leave(int slot);
    int Depart(int slot);
    bool LobbyAction(int slot, Action action, int option=0);
    bool Valid() const;
private:
    void Changed();
};

// Only the authority combines input. In particular, the commander never
// transmits the gun direction when scanning with binoculars.
struct Controls
{
    Orders command;
    std::array<double,3> received{{-2.,-2.,-2.}};
    void Reset(const Sherman& tank);
    void Sample(const Crew& team, int slot, uint16_t revision, const Orders& input, double time);
    bool Trigger(const Crew& team, int slot, uint16_t revision, Action action, const Sherman& tank);
    Orders Consume(const Crew& team, const Sherman& tank, double time);
};

// A fixed simulation is rendered locally. The network carries only a small
// explicitly encoded state, never native object memory or procedural meshes.
struct Snapshot
{
    static constexpr int Version=7;
    // LAN listen hosts do not negotiate capabilities with each guest.
    static constexpr int LanVersion=8;
    Crew team;
    uint32_t serial=0;
    Chassis hull;
    Weapon gun;
    Battle battle;
    std::vector<uint8_t> Encode(int slot) const;
    bool Decode(std::span<const uint8_t> bytes, int& slot);
    void Present(Sherman& tank, Battle& war, double dt, bool snap) const;
};
}
