#pragma once

#include "Simulation/Ambush.h"

// Offline only. Both teams drive the ordinary six-player match through the
// same movement samples and station commands as a human crew.
namespace Patrol::Ambush
{
enum class Directive { Cover, FallBack, Automatic };
enum class Duty { Moving, Watching, Flanking, Aiming, Reloading, Gun, Covering, Down };
enum class Tactic { Advance, Face, Withdraw, Recover, Dismounted, EngageGun };
enum class ShotRequest { None, Aiming, Blocked, Fired };

struct March
{
    std::vector<Vec> path;
    Vec goal, last;
    int due=-1, cursor=0;
    void Reset() { path.clear(); due=-1; cursor=0; }
    bool Follow(const Match& match,int id,Input& input,Vec destination,bool run,const Vec* avoid=nullptr);
};

struct SentryPost
{
    int shield=-1, next=0, until=-1;
    Vec edge;
    double lean=0.;
};

struct Teammate
{
    March march;
    SentryPost post;
    Vec position, watch, order;
    double sector=0.;
    int shift=-1, contact=-1, shelter=-1, lastSeen=-10000, rethink=-10000;
    int lockedSince=-1, lastAligned=-2;
    int shotsAtPost=0, plantUntil=-1, radioUntil=-1, laid=0;
    Vec trap, strike;
    Vec firedFrom, threat, hide;
    int withdraw=-1, seek=-1, screened=-1;
    bool relocating=false, intercepting=false, prepareMine=false;
    bool ordered=false, gun=false, seen=false;
    Duty duty=Duty::Moving;
    int battery=0;
    int GunIndex() const { return battery; }
};

// Last confirmed visual contact. An impact gives a bearing, never the
// shooter's live position. Lost contacts stay at their last known point.
struct Sighting
{
    Vec point, velocity;
    double evidence=0.;
    int seen=-10000, acquired=-10000, fired=-10000, shots=0;
    bool clear=false, identified=false, emplacement=false, moving=false, antiTank=false, clearBore=false;
};

struct Squad
{
    explicit Squad(Match& game) : match(game) {}
    Match& match;
    // Player slots stay fixed even when a tanker changes seats or climbs out.
    static constexpr int AllComputer=-4; // Headless balance tests only.
    int human=-1;
    bool TankSide() const { return human>=0 && !match.state.people[human].Defender(); }
    int FirstBot() const { return human<0 || TankSide()?0:1; }
    bool hold=false;
    std::array<Teammate,DefenderCount> defenders{};
    // Indexed by Battle::units. Gun contacts persist independently of
    // whoever happens to be at the breech. Crew slots remain unused.
    std::array<Sighting,FirstGun+GunCount> contacts{};
    std::array<March,3> escape{};
    Tactic tactic=Tactic::Advance;
    ShotRequest request=ShotRequest::None;
    int target=-1;
    // Last visually located launch cloud, independent of soldier contacts.
    // A crew can engage this patch even when nobody saw the shooter.
    struct SmokeSearch
    {
        Vec point;
        int fired=-1, observed=-1, burst=-1;
        bool Recent(int now) const { return observed>=0 && now-observed<435 && now-fired<615; }
    } smokeSearch;
    int mechanic=-1, safeAfter=0, heardUntil=-1, repairLoss=-1;
    bool escaping=false;
    void Start(uint32_t seed,int station=-1,uint32_t driverSeed=0);
    void Advance(const Input& input,const Orders& orders={});
    bool OrderDriver();
    double LookDirection() const { return scan; }
    int Order(Directive directive,Vec point={});
    void SkipBriefing();

private:
    Random dice{1};
    // Driver knowledge is restricted to the road and the crew's own track damage.
    static constexpr double LineLimit=.85;
    double approachLine=0., returnLine=0., changeAt=0., struckAt=StartRoad-100., recoveryLine=0.;
    double RoadLine(double road) const;
    int focusSince=0, backing=-1, reverseAgain=-1, attack=-10000;
    int searchUntil=-1, aimAgain=-1, burstEnd=-1, burstNext=-1;
    int stalled=0, reverseUntil=-1;
    bool diveReverse=false;
    bool CheckingHit(int now) const { return now-attack<535; }
    int lastCall=-1000, called=-1, fireRequest=-1;
    double danger=0., retreatFrom=0., scan=0., progress=StartRoad;
    Vec gunError, mgError;
    int bowFocus=-1, bowSince=0;
    std::array<March,Capacity> rescueRoutes{};
    std::array<int,Capacity> assist{};
    void WoundOrders();
    void MoveWounded(int id);
    void BowFire(Orders& order);
    bool WithdrawLauncher(int id);
    double heardFrom=0., bypass=0.;
    int lookUntil=-1, evadeUntil=-1, nearbyEnemy=-1, buttonUp=-1;
    std::array<double,DefenderCount> lastStep{};
    void Guard(int outside);
    void Evacuate();
    double Detour(double road);
    // Approximate route progress for choosing another position. This
    // report supplies no aiming point to the infantry.
    double reportedRoad=StartRoad;
    int reportedAt=-10000;
    void ListenForTank();
    bool SecondGunFree(int id,double road) const;
    void Intercept(int id,double road);
    void Defend(int id);
    bool Specialist(int id,Input& input,bool visible,bool infantry,bool holding);
    bool FindPost(int id,Vec origin,Vec avoid);
    bool WorkPost(int id,Input& input,bool infantry);
    void Plan(int id,double sector,bool useGun=false);
    void DriveCrew();
    double Visibility(Vec from,Vec to) const;
    void CheckSmoke(bool driver,bool gunner,bool observer);
    void SweepSmoke(Orders& order);
    void Observe();
    void Engage();
    Driver Steer();
    void Recover(int slot);
    void Survivor(int slot);
};
}
