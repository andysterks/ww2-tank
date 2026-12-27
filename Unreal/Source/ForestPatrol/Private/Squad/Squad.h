#pragma once

#include "Simulation/Ambush.h"

// Offline only. Both teams drive the ordinary six-player match through the
// same movement samples and station commands as a human crew.
namespace Patrol::Ambush
{
enum class Directive { Cover, FallBack, Automatic };
enum class Duty { Moving, Watching, Flanking, Aiming, Reloading, Gun, Covering, Down };
enum class Tactic { Advance, Face, Withdraw, Recover, Dismounted };

struct March
{
    std::vector<Vec> path;
    Vec goal, last;
    int due=-1, cursor=0;
    void Reset() { path.clear(); due=-1; cursor=0; }
    bool Follow(const Match& match,int id,Input& input,Vec destination,bool run);
};

struct Teammate
{
    March march;
    Vec position, watch, order;
    double sector=0.;
    int shift=-1, contact=-1, shelter=-1, lastSeen=-10000, rethink=-10000;
    int shotsAtPost=0;
    bool ordered=false, gun=false, seen=false;
    Duty duty=Duty::Moving;
};

// Last confirmed visual contact. An impact gives a bearing, never the
// shooter's live position. Lost contacts stay at their last known point.
struct Sighting
{
    Vec point, velocity;
    double evidence=0.;
    int seen=-10000, acquired=-10000, fired=-10000, shots=0;
    bool clear=false, identified=false, emplacement=false, moving=false;
};

struct Squad
{
    static constexpr int Human=1;
    explicit Squad(Match& game) : match(game) {}
    Match& match;
    std::array<Teammate,2> friends{};
    std::array<Sighting,DefenderCount> contacts{};
    std::array<March,3> escape{};
    Tactic tactic=Tactic::Advance;
    int target=-1;
    void Start(uint32_t seed);
    void Advance(const Input& input);
    int Order(Directive directive,Vec point={});
    void SkipBriefing();

private:
    Random dice{1};
    int focusSince=0, backing=-1, reverseAgain=-1, attack=-10000;
    int searchUntil=-1, aimAgain=-1, burstEnd=-1, burstNext=-1;
    int stalled=0, reverseUntil=-1;
    double danger=0., retreatFrom=0., scan=0., progress=StartRoad;
    Vec gunError, mgError;
    void Defend(int id);
    void Plan(int id,double sector,bool useGun=false);
    void DriveCrew();
    void Observe();
    void Engage();
    Driver Steer();
    void Recover(int slot);
    void Survivor(int slot);
};
}
