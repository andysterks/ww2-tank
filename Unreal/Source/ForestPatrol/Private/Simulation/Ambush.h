#pragma once

#include "Crew.h"

// Time, seat changes, player movement and all combat are resolved by the
// same portable simulation on the game server and in the native tests.
namespace Patrol::Ambush
{
constexpr int Capacity=6, DefenderCount=3, GunCount=2, MineCount=3;
constexpr int RoundTicks=18000, BriefTicks=3000, DeployTicks=1500, ReadyTicks=BriefTicks+DeployTicks;
constexpr int FirstGun=Capacity, ExitSeat=3;
static_assert(FirstGun+GunCount<=MaxEnemies);
constexpr double StartRoad=-26., FinishRoad=396., FinishRadius=8.25;
constexpr double TrailX=86., FirstGate=176., SecondGate=196.;
// Each turnout has a surveyed fallback location. Both guns draw from the
// same list and can occupy neighbouring turnouts on either leg of the route.
struct GunSite { double road, shoulder; };
inline constexpr std::array<GunSite,15> GunSites={{
    {65.,-4.75}, {78.,4.55}, {102.,-4.75}, {132.,-4.35}, {158.,-4.75},
    {184.,4.45}, {201.,-4.65}, {218.,-4.65}, {237.,-4.35}, {248.,-4.65},
    {272.,4.85}, {296.,4.55}, {319.,-4.65}, {341.,4.55}, {364.,4.35}
}};
constexpr double GunSiteSpread=4.5;
constexpr double ChangeSeconds=1.8, ClearSeconds=5.4, PlantSeconds=2.65;
constexpr double BailSeconds=DoorSeconds, ClimbSeconds=1.18, GrabSpeed=1.2;
constexpr double MountFieldGun=1.3, LeaveFieldGun=.95, RocketLoad=6., RifleLoad=3.15;
constexpr int RocketCount=3, Magazine=5;
constexpr int BleedTicks=3000, RescueTicks=1500, DressTicks=300, LiftTicks=500;
constexpr double AidReach=2.15, LidSeconds=HatchSeconds;
// Measure from the initial valid keypress, including the radio hold.
// Keep this independent of the defenders' deployment window.
constexpr int StrikeSeconds=22;
constexpr int StrikeTicks=StrikeSeconds*100, RadioTicks=115, SirenTicks=550, SpotTicks=600;
constexpr int DiveTicks=StrikeTicks-RadioTicks;
constexpr double RadioSeconds=RadioTicks*Step;
constexpr double EyeStand=1.595, EyeCrouch=1.014, EyeProne=.405;
constexpr double DeckHeight=1.773, RoofHeight=2.66;
// Hatch centres and landing points are in hull space. Only the two
// turret hatches rotate with the main gun.
struct Hatch
{
    Vec rim, landing;
    double bearing, scale;
};
Hatch StationHatch(const Sherman& tank,int station);
enum class Stance : uint8_t { Stand, Crouch, Prone };
enum class Specialty : uint8_t { AntiTank, Engineer, Scout };
enum class Kit : uint8_t { Launcher, Rifle, Mine, Pistol, Thompson, MP40, Glasses };
constexpr bool Automatic(Kit kit) { return kit==Kit::Thompson || kit==Kit::MP40; }
constexpr bool Firearm(Kit kit) { return kit==Kit::Rifle || kit==Kit::Pistol || Automatic(kit); }
constexpr int FullMag(Kit kit) { return kit==Kit::MP40?32:kit==Kit::Thompson?30:kit==Kit::Pistol?7:Magazine; }
enum class Result : uint8_t { Playing, Reached, Destroyed, NoCrew, Time };
enum class Task : uint8_t { None, Equip, Reload, Plant, Mount, Leave, Climb, Repair };
enum class Support : uint8_t { Ground, Air, Deck, Roof };

struct Input
{
    double forward=0., side=0., yaw=0., pitch=0., lean=0.;
    bool sprint=false, aiming=false, use=false, steady=false, tool=false, aid=false;
};

struct Foot
{
    Stance stance=Stance::Stand;
    Kit kit=Kit::Launcher;
    Task task=Task::None;
    int gun=-1, target=-1;
    int rockets=RocketCount, rounds=Magazine, clips=2, condition=13;
    bool loaded=true, running=false;
    // Inventory and injuries follow the individual across vehicle stations.
    bool bandage=true, down=false;
    int bleed=0, patient=-1, care=0;
    bool Treating() const { return patient>=0; }
    int TreatmentTime() const { return down?LiftTicks:DressTicks; }
    void StopAid() { patient=-1; care=0; }
    double remaining=0., delay=0., ads=0., lean=0., breath=1., travel=0.;
    double yaw=0., pitch=0., winded=0., shock=0.;
    // Normalized and simulated on the host. The sight and the projectile
    // share the same breath, recovery after a sprint, and shoulder fatigue.
    double steady=0., exertion=0., strain=0.;
    double LoadFraction() const;
    Vec velocity, plant;
    Support support=Support::Ground;
    Specialty specialty=Specialty::AntiTank;
    double radio=0.;
    Kit Personal() const { return specialty==Specialty::Scout?Kit::MP40:Kit::Rifle; }
    bool Optics() const { return gun<0 && kit==Kit::Glasses && !Busy() && !running; }
    bool Allows(Kit choice,bool range=false) const
    {
        return choice==Personal() || (choice==Kit::Launcher && (rockets || specialty==Specialty::AntiTank)) ||
            (choice==Kit::Mine && (specialty==Specialty::Engineer || range)) ||
            (choice==Kit::Glasses && specialty==Specialty::Scout);
    }
    // Only the authority needs the attachment and ballistic state. The
    // replicated world position is the source of truth for rendering.
    Vec anchor, reach, transmission;
    double vertical=0., jumpWait=0.;
    bool Riding() const { return support==Support::Deck || support==Support::Roof; }
    // Distance per footfall, shared by the player view, audio and body rig.
    static constexpr double WalkingStep=.725, RunningStep=1.20, CrouchingStep=.52, CrawlingStep=.34;
    double StepLength() const
    {
        return stance==Stance::Prone ? CrawlingStep : stance==Stance::Crouch ? CrouchingStep :
            running ? RunningStep : WalkingStep;
    }
    double EyeHeight() const;
    double Duration() const;
    bool Busy() const { return task!=Task::None; }
};

struct Mine
{
    Vec p;
    bool active=false;
    double arming=0.;
};
struct Drop
{
    Vec p;
    int rounds=0;
    bool loaded=false;
};
struct SmokeVolume
{
    Vec center;
    double radius=0., height=0., density=0.;
    double Transmission(Vec from,Vec to) const;
};
// One immutable world origin per round fired. This survives moving, dying,
// changing kit, sharing the launcher and starting a replay mid-cloud.
struct LaunchSmoke
{
    static constexpr int Lifetime=1200;
    Vec origin;
    double yaw=0.;
    int fired=-1;
    bool Active(int now) const { return fired>=0 && now>=fired && now-fired<Lifetime; }
    SmokeVolume Volume(double age) const;
};
struct AirSupport
{
    // A committed call stays fixed in the world, even if the scout dies.
    Vec target;
    int called=-1;
    double bearing=0.;
    bool Spent() const { return called>=0; }
    int Until(int ticks) const { return called+DiveTicks-ticks; }
    bool Incoming(int ticks) const { return Spent() && Until(ticks)>0; }
    double SirenAge(int ticks) const { return Spent()?(SirenTicks-Until(ticks))*Step:-1.; }
    Crater Basin(int ticks) const { return {target,Spent() && Until(ticks)<=0}; }
};
struct Player
{
    // The assigned lobby role is a stable identity for one round. Moving to
    // an unoccupied station never spawns another crewman.
    int role=-1, station=-1, next=-1;
    double transfer=0.;
    bool dead=false, reached=false;
    bool Present() const { return role>=0; }
    bool Alive() const { return Present() && !dead; }
    bool Defender() const { return role>=3; }
    bool OnFoot() const { return Present() && station<0; }
    int Man() const { return Defender() ? role-3 : role+DefenderCount; }
};
struct Lid
{
    double lift=0.;
    bool open=false;
};
struct State
{
    std::array<Player,Capacity> people{};
    std::array<Foot,Capacity> feet{};
    std::array<Lid,3> lids{};
    int NearbyLid(const Sherman& tank,Vec p) const;
    int AidTarget(const Battle& war,const Field& land,int slot) const;
    int Carer(int man) const;
    std::array<Mine,MineCount> mines{};
    Drop launcher;
    std::array<LaunchSmoke,RocketCount> smoke{};
    double SmokeView(Vec from,Vec to) const;
    AirSupport air;
    Vec spot;
    int spotted=-SpotTicks;
    bool range=false;
    bool Marked() const { return spotted>=0 && ticks-spotted<SpotTicks; }
    bool Pickup(const Battle& war,int id) const;
    int RecoverableMine(const Battle& war,int id) const;
    int host=0, bodies=0, used=0, ticks=0, ready=0;
    uint16_t round=1, revision=1;
    uint32_t seed=0;
    bool active=false;
    Result result=Result::Playing;
    bool Finished() const { return result!=Result::Playing; }
    bool Fighting() const { return active && !ready && !Finished(); }
    bool Briefing() const { return active && ready>DeployTicks && !Finished(); }
    bool Deploying() const { return active && ready>0 && ready<=DeployTicks && !Finished(); }
    bool Mobile(const Player& p) const { return p.Alive() && !feet[p.Man()].down && p.next<0 && (Fighting() || (Deploying() && p.Defender())); }
    int Clock() const { return ticks-ready; }
    int Arrivals() const;
    int Count(bool defenders,bool living=false) const;
    bool Ready() const { return !active && Count(true)>0 && Count(false)>0; }
    int AtRole(int role) const;
    int AtStation(int station) const;
    bool Can(int slot,int station) const;
    bool Blocked(int station) const { return station>=0 && station<3 && (bodies&(1<<station)); }
    double Duration(const Player& p) const { return p.next==ExitSeat ? BailSeconds : Blocked(p.next) ? ClearSeconds : ChangeSeconds; }
    bool Busy(int station) const;
    int Gunner(int gun) const;
    int NearGun(const Battle& war,int id) const;
    int Seconds() const { return (RoundTicks-ticks+99)/100; }
    double Progress(const Player& p) const { return p.next<0 ? 0. : Clamp(1.-p.transfer/Duration(p)); }
    bool Valid(int slot) const;
};

// Extra geometry is appended after the shared forest, leaving the co-op
// layout ID and scenery indices unchanged for existing players.
void AddBarricades(Field& world);
double RoadAt(Vec p);
Vec Lane(double road);
bool AtHull(const Sherman& tank,Vec p);
Input ReachTrack(const Sherman& tank,const Battle& battle,const Enemy& man,const Foot& body);
bool FacingHull(const Sherman& tank,const Enemy& man,const Foot& body);
bool Jump(const Field& world,const Sherman& tank,Enemy& man,Foot& body);
Vec FootEye(const Enemy& man,const Foot& body);
Vec GunEye(const Enemy& gun);
Vec MinePoint(const Enemy& man);
bool CanPlant(const Field& world,const State& state,Vec point);
bool ClearGround(const Field& world,Vec p,double radius);
Contact ScoutSight(const Field& land,const Sherman& tank,const Enemy& man,const Foot& body);
double WeaponSway(const Foot& body,double clock,bool side);
void Walk(const Field& world,const Battle& battle,const Sherman& tank,Enemy& man,
          Foot& body,const Input& input,double dt);

// Each socket has its own command cache, independent of station. Commands
// expire quickly and a dead or transferring player never contributes input.
struct Control
{
    Orders tank;
    Input foot;
    int received=-100000;
};
struct Match
{
    Field& land;
    Sherman& tank;
    Battle& war;
    State state;
    std::array<Control,Capacity> controls{};
    Random dice{1};
    // Physical feedback for this step only. No signal from unexploded mines
    // or mines destroyed by gunfire. Negative is the left track.
    int mineStrike=0;
    Match(Field& world,Sherman& vehicle,Battle& battle) : land(world),tank(vehicle),war(battle) {}
    void Init(uint32_t seed);
    int Join();
    void Depart(int slot);
    bool Command(int slot,uint16_t revision,Action action,Vec data={});
    void Sample(int slot,uint16_t revision,const Orders& orders);
    void Move(int slot,uint16_t revision,const Input& input);
    void Advance();
    void Kill(int slot);
    void Restart(bool launch);
    void Assign(int id,Specialty role);
private:
    void Arrange();
    void ClearControls(int slot);
    void Transfer(int slot,int target);
    void ChangeSeat(int slot);
    bool ExitPoint(int station,Vec& point) const;
    void Wreck();
    void CheckFinish();
    void ControlFoot(int slot,Action action,int option);
    void StepFoot(int slot);
    void Shoot(int slot);
    void StepMines();
    void StepLids();
    void StepWounds();
    void ObserveWound(int slot);
    void StepDive();
    void Finish(Result why);
};

// The regular co-op packet stays unchanged. Ambush includes its own roster
// and timed infantry state followed by the existing vehicle/impact data.
struct Frame
{
    static constexpr int Version=6, TimberVersion=5, LegacyVersion=4, Limit=2560;
    State state;
    Snapshot scene;
    std::vector<uint8_t> Encode(int slot) const;
    bool Decode(std::span<const uint8_t> bytes,int& slot);
};
}
