#pragma once

#include "Sherman.h"
#include <memory>

namespace Patrol
{
constexpr int PatrolSize = 7, MaxEnemies = 8; // Ambush has six dismounts and two field guns.
constexpr int MaxHealth = 130;
constexpr int SoldierHealth=13;
enum class SmallArm : uint8_t { Pistol, MP40, Thompson, Rifle, Browning30, Browning50 };
int BulletDamage(SmallArm weapon,HitZone zone,double distance);
// SmallArms carries 0 for a miss, 1/2 for a wound/fatality and a negative
// weapon code only for an actual strike on a vehicle's steel.
constexpr int SteelHit(SmallArm weapon) { return -1-int(weapon); }
constexpr bool OnSteel(int code) { return code<0 && code>=SteelHit(SmallArm::Browning50); }
constexpr SmallArm ImpactWeapon(int code) { return SmallArm(-1-code); }
constexpr int BeltWound=16;
constexpr double RepairSeconds = 14.;
constexpr double TrackSeconds = 5.;
constexpr double DoorSeconds = 1.65;
constexpr double MarkSeconds = 12.;
constexpr double HatchSeconds = 1.;
constexpr double MountSeconds = 2.4, DismountSeconds = 1.65, BeltSeconds = 5.25;
constexpr double MGDepression = -12.*Deg, MGElevation = 39.*Deg;
enum class MountState : uint8_t { Free, Mounting, Manned, Dismounting };

struct Browning
{
    static constexpr int BeltSize=150;
    int rounds=BeltSize, spare=3;
    double loading=0., interval=0., spread=0.;
};
// MachineGun events encode the mount in the high bits and the point of
// impact in the low two. The original roof gun occupies mount zero.
enum class Mount : uint8_t { Roof, Bow, Coax };
constexpr Mount FiredFrom(int amount) { return Mount((amount>>2)&3); }

struct RoofGun
{
    static constexpr int BeltSize=100;
    MountState state=MountState::Free;
    bool closeAfter=false;
    int rounds=BeltSize, spare=2;
    double remaining=0., loading=0., bearing=0., elevation=0., interval=0., spread=0.;
    bool Busy() const { return state!=MountState::Free; }
    bool Manned() const { return state==MountState::Manned; }
    double Raised() const;
    Vec Pivot(const Sherman& tank) const;
    Vec Muzzle(const Sherman& tank) const;
    Vec Eye(const Sherman& tank) const;
    Gunner Lay(const Sherman& tank, Vec target) const;
};
enum class Mission : uint8_t { Range, Contact, Patrol, Ambush };
enum class Outcome : uint8_t { Waiting, Fighting, Won, Lost };
enum class Unit : uint8_t { Panzer, Rocket, Gun88, Luchs, Panther, Tiger, Sherman, Pak38 };
constexpr bool FieldGun(Unit type) { return type==Unit::Gun88 || type==Unit::Pak38; }
enum Fault : uint8_t { TrackFault = 1, EngineFault = 2, TraverseFault = 4 };
enum class Maneuver : uint8_t { Hold, Displacing, Crouched, Returning };
enum class Plate : uint8_t { Front, Side, Rear };

// Coordinates stay in the struck part's local frame. A turret scar follows
// the gun independently of the chassis, including on a late-joining peer.
enum class ScarType : uint8_t { Breach, Spall, Scorch, Track };
struct Scar
{
    Vec p;
    ScarType type = ScarType::Breach;
    bool turret = false;

    // A high hull scorch also bends the guard. Its position is kept at
    // centimetre precision in the same history as the other plate hits.
    static constexpr double UpperPlate=1.46;
    bool BucklesGuard() const { return !turret && type==ScarType::Scorch && p.z>=UpperPlate-.005; }
};
struct Wear
{
    static constexpr int Capacity=4;
    std::array<Scar,Capacity> spots{};
    int count=0;
    void Record(Vec local, ScarType type, bool turret);
    bool Pierced() const;
    int TrackSide() const;
    bool operator==(const Wear& other) const;
};

struct Profile
{
    double length, width, bodyHeight, height;
    int hp, power, penetration;
    double loading, speed;
    std::array<int,3> hull, slope, turret;
};
const Profile& Stats(Unit type);
struct ShotStrength { int penetration, power; };
ShotStrength StrengthAt(Unit gun,double travel);
struct Penetration
{
    Plate side;
    double thickness;
    bool through;
};
Penetration ArmorTest(Unit type, double facing, Vec incoming, bool turret, int penetration, Vec strike={});
double TrackWidth(Unit type);
Vec Route(double distance, double offset = 0.);
double RouteHeading(double distance);

enum class Fall : uint8_t { None, Shot, Thrown, Blast, Crushed };
// CommanderLost uses 0..2 for intact falls and 3 for a direct or point-blank rocket blast.
constexpr int RocketStrike=3;
struct Casualty
{
    Vec p;
    double heading=0., impulse=0.;
    Fall cause=Fall::None;
    static constexpr double Duration=3.6;
    double age=0.;
    bool tube=false, crouching=false;
};

struct Enemy
{
    Unit kind = Unit::Panzer;
    Vec p, goal, firingPoint;
    double yaw = 0., aim = 0., elevation = 0.;
    double road = 0., origin = 0., offset = 0., drive = 0., travelled = 0.;
    double reload = 0., lock = 0., visible = 0., flash = 0., recoil = 0.;
    double decision = 0., spotted = 0., moveUntil = 0., gunDisabled = 0.;
    int hp = 0, members = 0, shots = 0;
    Wear wear;
    std::array<Casualty,2> fallen{};
    // Individual injuries for the two-man patrol teams. Player health is
    // stored directly in hp, including during a recoverable collapse.
    std::array<int,2> injuries{};
    bool down=false;
    bool Wound(int member,SmallArm weapon,HitZone zone,double distance);
    double watch = 0., nextBurst = 0.;
    int burstShots = 0;
    uint8_t damage = 0;
    Maneuver intent = Maneuver::Hold;
    bool sees = false, inFlight = false;
    bool player=false, prone=false, rifle=false, tanker=false, captain=false, working=false;
    double lean=0.;
    Vec projectile, velocity;
    double flight = 0., shotDistance=0.;
    bool Tank() const { return kind!=Unit::Rocket && !FieldGun(kind); }
    bool Up() const { return hp>0; }
    bool Low() const { return intent==Maneuver::Crouched; }
    Vec AimAt() const;
    Vec Soldier(int slot) const;
    void CasualtyAt(int slot, Vec hit, Vec incoming, bool he, bool overrun=false);
    Vec Breech() const;
    Vec Muzzle() const;
    Vec SmallArmsMuzzle() const;
};

struct Designation
{
    Vec point;
    double time = 0.;
    int id = -1;
};

struct TurretPath;
struct TurretHazard
{
    // An immutable path is shared cheaply by local replay samples.
    static constexpr int Retired=-2;
    int ticks=-1;
    std::shared_ptr<const TurretPath> flight;
};

class Battle
{
public:
    Mission mission = Mission::Range;
    Outcome outcome = Outcome::Waiting;
    std::array<Enemy,MaxEnemies> units{};
    int count = 0;
    int health = MaxHealth;
    uint8_t damage = 0;
    double elapsed = 0., sinceHit = 30., repair = 0.;
    // In regular patrols the driver can step out to the damaged track.
    // Ambush represents each crew member as an independent foot soldier.
    std::array<TurretHazard,MaxEnemies+1> wrecks{}; // Sherman first, then Patrol opponents.
    Casualty driverLoss;
    bool DriverLost() const { return driverLoss.cause!=Fall::None; }
    int mechanic=0;
    double door=0.;
    Vec servicePoint;
    bool WorkingOutside() const { return mechanic && door==0.; }
    void Service(const Field& world,const Sherman& tank);
    void StopService() { mechanic=0; door=repair=0.; }
    bool BesideTrack(const Sherman& tank,Vec position) const;
    bool Refit(Sherman& tank,Vec position,double& remaining);
    Wear wear;
    bool commanderAlive = true, hatchOpen = false;
    int struckSeats=0, commanderCondition=SoldierHealth;
    RoofGun mg;
    Browning bow, coax;
    // Per-listener suppression. Only the outside crew member and foot
    // soldiers can be pinned by small arms. Protected seats are insulated.
    std::array<double,MaxEnemies> pressure{};
    double exposedShock=0.;
    void PassingFire(const Field& world,const Sherman& tank,Vec start,Vec end,bool fromSherman,
        double intensity,double radius,bool sustained=false);
    Vec GunMuzzle(const Sherman& tank,Mount source) const;
    Contact SightBow(const Field& world,const Sherman& tank,BowAim aim,double drift=0.,double lift=0.) const;
    void OperateSecondary(const Field& world,Sherman& tank,Mount source,bool trigger);
    double hatch = 0.;
    bool Exposed() const { return commanderAlive && hatch>.57; }
    bool Outside() const { return commanderAlive && hatchOpen && hatch>=.999; }
    Vec CommanderEye(const Sherman& tank) const;
    void ToggleHatch(Sherman& tank);
    void ToggleMount(Sherman& tank);
    void TakeCover(Sherman& tank);
    void OperateMG(const Field& world, Sherman& tank, Gunner request);
    Contact SightMG(const Field& world, const Sherman& tank, double drift=0., double lift=0.) const;
    Designation mark;
    bool Active() const { return mission!=Mission::Range; }
    bool Finished() const { return outcome==Outcome::Won || outcome==Outcome::Lost; }
    int Remaining() const;
    int Closest(Vec p) const;
    void Start(Field& world, Sherman& tank, Mission choice);
    Contact Trace(const Field& world, Vec from, Vec to, std::span<const int> ignored = {}, bool bullet=false,
                  int shooter=-1) const;
    Contact Predict(const Field& world, const Sherman& tank) const;
    Contact Observe(const Field& world, Vec eye, Vec dir, std::span<const int> ignored = {}) const;
    void Designate(const Field& world, const Sherman& tank, Vec requested);
    bool Obstructed(Vec from, Vec to, double fromYaw=0., double toYaw=0.) const;
    void Prepare(Sherman& tank, Orders& input);
    void Advance(Field& world, Sherman& tank);
    void StepWrecks(const Field& world,Sherman& tank);
    Burst Impact(const Field& world, Sherman& tank, const Contact& hit);
    Burst Incoming(Sherman& tank, const Enemy& source, Vec hit, Vec velocity);
    void RifleShot(const Field& world,Sherman& tank,int index,Vec from,Vec axis,SmallArm weapon=SmallArm::Rifle);

private:
    Random random{0x123cc986};
    Random burstRandom{0x87a21ceb};
    Random tracerRandom{0x5a3d29b0};
    void Bullet(const Field& world,Sherman& tank,Contact hit,Mount source,double bearing);
    void Suppress(const Field& world, Sherman& tank, int index);
    void LoseCommander(Sherman& tank, Vec point,bool rocket=false);
    void MoveEnemy(Field& world, Sherman& tank, Enemy& bot);
    void Displace(const Field& world, Enemy& bot, Vec player);
    void Engage(Field& world, Sherman& tank, int index);
    void Fly(Field& world, Sherman& tank, Enemy& bot);
};
}
