#pragma once

#include "Field.h"

namespace Patrol
{
class Battle;
enum class Shell : uint8_t { AP, HE };
constexpr double MuzzleSpeed = 590.;
constexpr double TrackHalf = 1.185;
constexpr double PitchLink = .1524;
constexpr double LoadSeconds = 4.8;
constexpr double BoreHeight = 2.25;
constexpr double RingX = .28;
constexpr double TurretBase = 1.708;
constexpr double CupolaHeight = 2.79;
constexpr double CupolaHinge = CupolaHeight-TurretBase+.084;
constexpr Vec CupolaPivot{-.331,.362,CupolaHeight};
constexpr double PivotX = 1.04;
constexpr double Barrel = 2.28;
constexpr double WheelX[] = {-1.905, -1.145, -.38, .38, 1.145, 1.905};

// Hull-relative movement of the ball-mounted .30. A centred input
// preserves the original close-range zero, independent of the turret.
struct BowAim
{
    static constexpr double Arc=18.*Deg, Low=-10.*Deg, High=4.*Deg;
    static constexpr Vec Socket{2.477,.627,1.438};
    static constexpr double Length=.543;
    double yaw=0.,pitch=0.;
    bool Valid() const
    {
        return std::abs(yaw)<=Arc+1.e-6 && pitch>=Low-1.e-6 && pitch<=High+1.e-6;
    }
    void Move(double dx,double dy,bool fine)
    {
        const double gain=fine?.24:1.;
        yaw=Clamp(yaw+dx*.00124*gain,-Arc,Arc);
        pitch=Clamp(pitch+dy*.00112*gain,Low,High);
    }
    double Bearing() const { return yaw-.012; }
    double Elevation() const { return pitch-.013; }
    Vec Axis() const { return Direction(Bearing(),Elevation()); }
};
struct Driver
{
    double throttle = 0;
    double steer = 0;
    bool brake = false;
    BowAim sight{};
};
struct Gunner
{
    double bearing = 0; // Relative to the oscillating hull, not a stabilised world bearing.
    double elevation = 0;
    bool fire = false;
};
struct Orders
{
    Driver driver;
    Gunner gunner;
    Shell shell = Shell::HE;
    bool repair = false;
    Gunner spotter;
    bool bow=false, coax=false, aid=false;
};

struct Spring
{
    double value = 0, velocity = 0;
    void Follow(double target, double frequency, double damping);
};
struct Chassis
{
    Vec position;
    double yaw = 0, yawRate = 0, speed = 0, distance = 0, rpm = 620;
    int gear = 0;
    Spring ride, pitch, roll;
    std::array<double, 2> tracks{};
    std::array<double, 12> wheels{};
    BowAim sight{};
    Vec Forward() const { return Direction(yaw, pitch.value); }
    Vec Right() const;
    Vec Up() const;
    Vec Local(Vec p) const { return Forward() * p.x + Right() * p.y + Up() * p.z; }
    Vec Point(Vec p) const { return position + Local(p); }
    Vec Inverse(Vec v) const { return {v.Dot(Forward()), v.Dot(Right()), v.Dot(Up())}; }
};
struct Weapon
{
    double bearing = 0, elevation = 0, reload = 0, traverse = 0;
    double recoil = 0;
    Vec projectile, velocity;
    double travel = 0;
    bool inFlight = false;
    int shots = 0, hits = 0;
    Shell round = Shell::HE, projectileRound = Shell::HE;
};
enum class EventType : uint8_t
{
    Crack, Strike, Shot, Blast, Load, Ready, Clutch, Limit, EnemyShot, Hit, Glance, Destroyed,
    Wounded, Deflect, Repaired, Swap, TrackHit, Mark, GlancingHE, CrewLost,
    Hatch, SmallArms, CommanderLost, Mount, MachineGun, Belt
};
// Shot, EnemyShot and Blast identify the same flight by its shooter (-1 for
// the Sherman). Blast carries the surface response in amount, never a prop ID.
enum class Burst : uint8_t { Ground, Armor, HighExplosive, Ricochet, InfantryAP, InfantryHE, ShellHE, AirBomb, Mine };
inline bool Explosive(Burst impact)
{
    return impact==Burst::HighExplosive || impact==Burst::InfantryHE ||
        impact==Burst::ShellHE || impact==Burst::AirBomb || impact==Burst::Mine;
}
struct Event
{
    EventType type;
    Vec point;
    int index = -1;
    double direction = 0;
    int amount = 0;
};

class Sherman
{
    double shift = 0, braking = 0, impactCooldown = 0;
    void Move(Field& world, Driver input, Battle* battle);
    void Settle(double acceleration, bool reset = false, const Crater& crater={});
    void Operate(Field& world, Gunner input, Battle* battle);
    void Break(Field& world, int index, double direction);
public:
    Chassis hull;
    Weapon gun;
    std::vector<Event> events;

    void Place(Vec ground = {}, double yaw = 0.);
    void SettleInCrater(const Crater& crater,bool finalPose=false);
    void Tick(Field& world, Orders input, Battle* battle = nullptr);
    Vec Axis() const;
    Vec Pivot() const;
    Vec Muzzle() const;
    Gunner Lay(Vec target) const;
};
}
