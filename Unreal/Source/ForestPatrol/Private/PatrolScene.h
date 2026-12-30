#pragma once

#include "CoreMinimal.h"
#include "PatrolFigures.h"
#include "Art/Forest.h"
#include "Art/Opposition.h"
#include "Art/Fallen.h"
#include "Art/Spatter.h"
#include "Art/Impact.h"
#include "Art/BlastArmor.h"
#include "Art/Cookoff.h"
#include "Art/AmbushArt.h"

class APatrolTank;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UInstancedStaticMeshComponent;
class UProceduralMeshComponent;
class UPointLightComponent;

namespace Patrol::View
{
inline FVector Cm(Vec v) { return FVector(v.x, v.y, v.z) * 100.; }
inline FVector Axis(Vec v) { return FVector(v.x, v.y, v.z); }
inline Vec Metres(FVector v) { return {v.X*.01,v.Y*.01,v.Z*.01}; }
inline FTransform Transform(Art::Pose pose)
{
    return FTransform(FRotator(pose.pitch/Deg,pose.yaw/Deg,pose.roll/Deg),Cm(pose.p),FVector(pose.scale));
}

// Mount the exit compartment under its actual hatch. Its aperture opens
// directly into the playable level, including the moving tank and canopy.
inline FTransform Cabin(const Sherman& tank,int from,int to)
{
    if (to!=Ambush::ExitSeat) return FTransform(Cm({-2.65,0.,-56.}));
    const auto hatch=Ambush::StationHatch(tank,from);
    const auto& h=tank.hull;
    const auto hull=Transform({h.position,h.yaw,h.pitch.value,h.roll.value});
    const Vec offset=(Direction(hatch.bearing)*1.062+Vec{0.,0.,1.934})*hatch.scale;
    return Transform({hatch.rim-offset,hatch.bearing,0.,0.,hatch.scale})*hull;
}

struct Instance
{
    UInstancedStaticMeshComponent* Solid = nullptr;
    UInstancedStaticMeshComponent* Leaves = nullptr;
    int32 Index = INDEX_NONE;
    double Visibility = 1.;
    double Fall = -1.;
    double Direction = 0.;
    void Move(const FTransform& Position) const;
};

struct Plume
{
    Vec Position, Velocity;
    double Age = 0., Life = 1., Size = 1.;
    Art::Color Color = 0xffffff;
    bool Hot = false;
    bool Muzzle = false;
    double Stretch=1., Density=1.;
};

struct Fragment
{
    Vec P,V;
    double Life, Size;
    bool Steel;
    Art::Color Soil=0;
};

struct DamageView
{
    UProceduralMeshComponent* Skin[2]{};
    Wear Last;
    Vec Vent[2]{};
    bool Leaking[2]{}, Wreck=false;
    double SmokeTime=0.,Heat=0.,Drift=0.;
};

class Scene
{
public:
    explicit Scene(APatrolTank& InOwner) : Owner(InOwner) {}
    void Start(const Field& Land, const Sherman& Tank);
    void Reset(const Field& Land);
    void EnterReplay(const Field& Stage);
    void LeaveReplay(const Field& Land);
    void FrameSubject(Vec Focus);
    void Update(const Field& Land, const Sherman& Tank, Vec Camera, bool Overhead, double Delta,
        const Ambush::State* Raid=nullptr,double Subframe=0.);
    void Opposition(const Field& Land, const Battle& War, const Sherman& Tank, bool ObserverView, double Dt,
        int Operator=-1,int Gun=-1,const Ambush::State* Raid=nullptr);
    bool HasUniforms() const { return Wardrobe[0].Mesh && Wardrobe[1].Mesh && Wardrobe[2].Mesh && Wardrobe[3].Mesh; }
    int DriverLoss() const { return DriverFall-1; }
    int LossFor(int Man) const { return Man>=0 && Man<MaxEnemies?FallenSlots[Man][0]-1:HatchFall-1; }
    const Art::Fallen* RemainsAt(int Index) const { return FallenCrew.IsValidIndex(Index)?&FallenCrew[Index]:nullptr; }
    int EyeLoss=-1;
    FTransform HatchEyes=FTransform::Identity;
    bool HasHatchEyes() const { return Collapse>=0.; }
    bool ShowsLookout() const { return Station.Shown; }
    bool ShowsSoldier(int Id,int Member=0) const { return Troops[Id][Member].Shown; }
    void Roadblock(const Ambush::State* State);
    void Hands(const Ambush::Foot* Body,const FTransform& Camera,const Art::Handling& Motion);
    void EnterSeat(const Sherman& Tank,int From,int To,bool Blocked,double Progress);
    void OnEvent(const Field& Land, const Sherman& Tank, const Battle& War, const Event& What);
    std::span<const Art::Cookoff> Cookoffs() const { return Fires; }
    bool HasTrace() const { return Shots[0].tail>0.; }
    int GroundHits() const { return GroundCursor; }
    bool HasStains(bool Hatch) const;
#if WITH_EDITOR
    bool ShowsBlast(Art::BlastArmor Expected) const;
    bool ShowsTurretLoss(int Index) const;
#endif
    bool HasBeltTrace() const
    {
        for (const auto& Trace:Belt) if (Trace.Showing()) return true;
        return false;
    }
    std::span<const int> HiddenByCamera() const { return {Concealed.GetData(),size_t(Concealed.Num())}; }

private:
    APatrolTank& Owner;
    Uniform Wardrobe[4]{};
    Figure Station,Mechanic,Troops[MaxEnemies][2];
    double CrewTime=0.;
    void Dress(Figure& Player,const Art::Human::Pose& Person,const FTransform& Base,bool Loose=false);
    UMaterialInterface* Materials[int(Art::SurfaceType::Count)]{};
    UInstancedStaticMeshComponent* Parts[Art::PartCount]{};
    struct FinishPair
    {
        UInstancedStaticMeshComponent* Panel;
        UStaticMesh* Paint;
        UStaticMesh* Burnt;
    };
    TArray<FinishPair> Finishes;
    UStaticMesh* Buckled[Art::BlastArmor::Quarters]{};
    UStaticMesh* BurntGuards[Art::BlastArmor::Quarters]{};
    UStaticMesh* TornHull[Art::BlastArmor::Quarters]{};
    UStaticMesh* TornTurret[Art::BlastArmor::Sectors]{};
    Art::BlastArmor StrikeFinish;
    UPointLightComponent* Firelight=nullptr;
    UPointLightComponent* VentLight=nullptr;
    UPointLightComponent* DeckLight=nullptr;
    using Wrecks=std::array<Art::Cookoff,MaxEnemies+1>;
    Wrecks Fires{};
    struct Bearing
    {
        Unit Kind=Unit::Sherman;
        UProceduralMeshComponent* Seat=nullptr;
        UProceduralMeshComponent* Basket=nullptr;
    };
    Bearing Rings[MaxEnemies+1]{};
    FTransform TurretShift=FTransform::Identity;
    void HideRing(int Index);
    FTransform ReleaseTurret(int Index,Unit Kind,const Wear& Hits,const Field& Land,const FTransform& Mounted,TurretPath::Frame Mount);
    void Vent(int Index,Unit Kind,const FTransform& Hull,const FTransform& Top);
    // Reuse the volume components across shots, replay and new rounds.
    // Match the source indices in Tools/Fire.ush.
    enum class FlameSource { Roof, Seam, Deck, Leak, Flare };
    struct FireProxy
    {
        Vec Mouth;
        double DeckGlow=0.;
        UProceduralMeshComponent* Shell=nullptr;
        UMaterialInstanceDynamic* Shader=nullptr;
    };
    TArray<FireProxy> Burners;
    int32 ActiveBurners=0;
    void FlameVolume(Art::Cookoff::Vent Port,const Art::Cookoff::Flow& Shape,
                     double Clock,FlameSource Model,int Variation);
    void EndVolumes(Vec Camera);
    bool BurntOut=false;
    void CacheArmor(const Art::Mesh& Shape,Art::Part Part);
    void ShowWreck(bool Wreck,Art::BlastArmor Hit={});
    void InsideFire(const Chassis& Hull);
    UStaticMesh* BuildShape(const Art::Mesh& Shape,Art::SurfaceType Material);
    UInstancedStaticMeshComponent* Fitting(Art::Mesh Shape,Art::Part Part);
    UProceduralMeshComponent* WireMesh = nullptr;
    UProceduralMeshComponent* Smoke = nullptr;
    UProceduralMeshComponent* Flashes = nullptr;
    UProceduralMeshComponent* FallenMesh = nullptr;
    UProceduralMeshComponent* Shards = nullptr;
    UProceduralMeshComponent* SoilStains = nullptr;
    UProceduralMeshComponent* HatchStains = nullptr;
    Art::Spatter Blood;
    // Retain the end of the live round while the same renderer plays a cut.
    // Only dynamic state is parked. Terrain and character assets stay shared.
    struct Aftermath
    {
        Vec Focus;
        bool Cut=true;
        TArray<Art::Fallen> People;
        int Slots[MaxEnemies][2]{};
        int Hatch=0,Driver=0,Style=0;
        double Collapse=-1.,Age=0.,HatchDirection=0.;
        bool Stained=false;
        Art::Spatter Blood;
        Wrecks Fires;
        TArray<Plume> Smoke;
        TArray<Fragment> Pieces;
        TArray<FTransform> Tracks,CraterMarks,BulletMarks;
        Random Seed{};
    };
    TUniquePtr<Aftermath> Live;
    double HatchDirection=0.;
    UProceduralMeshComponent* Equipment[int(Ambush::Kit::Glasses)]{};
    UProceduralMeshComponent* Sleeves=nullptr;
    UProceduralMeshComponent* Bulkhead=nullptr;
    UProceduralMeshComponent* Crewman=nullptr;
    UProceduralMeshComponent* Roadside=nullptr;
    UProceduralMeshComponent *Stuka=nullptr, *Rotor=nullptr, *Bomb=nullptr, *Debris=nullptr, *DroppedTube=nullptr;
    UProceduralMeshComponent* Terrain[Art::TileRows][Art::TileCols]{};
    UInstancedStaticMeshComponent* Cover[12]{};
    struct Displaced { UInstancedStaticMeshComponent* Mesh; int32 Index; FTransform Pose; };
    TArray<Displaced> Buried;
    Crater Pit;
    void Excavate(const Crater& Basin);
    void AirRaid(const Ambush::State* State);
    UProceduralMeshComponent* Explosives[Ambush::MineCount]{};
    UPointLightComponent* Lamp=nullptr;
    int SeatShown=-1, ItemShown=-1;
    UInstancedStaticMeshComponent* Lid = nullptr;
    UInstancedStaticMeshComponent* CrewLids[2]{};
    UInstancedStaticMeshComponent* Lookout = nullptr;
    UProceduralMeshComponent* FallenLookout = nullptr;
    UProceduralMeshComponent* Repairman = nullptr;
    double Collapse=-1.;
    int FallStyle=0;
    UInstancedStaticMeshComponent* Receiver = nullptr;
    UInstancedStaticMeshComponent* Pedestal = nullptr;
    double RoofRecoil=0.;
    DamageView Damage[MaxEnemies+1];
    Art::Flight Shots[MaxEnemies+1];
    Art::Flight Bullets[MaxEnemies];
    Art::BeltTrace Belt[5];
    int BeltCursor=0;
    double SinceBurst=1.;
    TArray<Fragment> Flecks;
    bool Interior=false;
    int BrokenSide=0;
    TArray<Art::Fallen> FallenCrew;
    TArray<Figure> FallenViews;
    int FallenSlots[MaxEnemies][2]{};
    int HatchFall=0,DriverFall=0;
    bool CommanderWasAlive=true;
    int LastEyeLoss=-1;
    void HitRemains(const Field& Land,const Sherman& Tank,const Battle& War,const Event& What);
    UInstancedStaticMeshComponent* Marks = nullptr;
    UInstancedStaticMeshComponent* Craters = nullptr;
    UInstancedStaticMeshComponent* Holes = nullptr;
    struct Impact
    {
        Vec P;
        double Angle=0.,Delay=0.;
        bool Ground=false;
        bool Heavy=false;
    };
    TArray<Impact> PendingHits;
    UPointLightComponent* Light = nullptr;
    TArray<Instance> Objects;
    TArray<Plume> Clouds;
    TArray<int32> Changing;
    TArray<int32> Concealed;
    Art::Rig Gear;
    struct Defender
    {
        UInstancedStaticMeshComponent* Pieces[Art::EnemyParts]{};
        Art::Formation Rig;
        Enemy Last;
        Ambush::Kit Held=Ambush::Kit::Rifle;
        bool Built=false, Visible=false, Loose=false;
    };
    Defender Opponents[MaxEnemies];
    Random Seed{Art::CoverSeed};
    double LastPrint[2]{};
    int32 MarkCursor = 0, CraterCursor = 0, GroundCursor=0;
    double Exhaust = 0., FlashTime = 0.;

    UInstancedStaticMeshComponent* Batch(const Art::Mesh& Shape, Art::SurfaceType Material, bool AttachToTank, double Range = 0.);
    UProceduralMeshComponent* Procedural(Art::SurfaceType Material, bool Cast = true);
    void Populate(const Field& Land);
    void Sky();
    void Uncover(const Field& Land, Vec Position, Vec Camera, bool Overhead, double Delta);
    void Trails(const Sherman& Tank, double Delta);
    void Effects(const Field& Land,Vec Camera, double Delta,const Ambush::State* Raid,double Subframe);
    void Puff(Vec Place, Vec Velocity, double Size, double Lifetime, Art::Color Color, bool Hot=false, bool Muzzle=false,
        double Delay=0., double Stretch=1.,double Density=1.);
    void ThrowEarth(Vec P,Vec V,double Size,double Life,bool Wood=false);
    void StrikeSurface(const Impact& Hit);
    void Detonate(const Field& Land,const Event& What);
    void Scatter(Vec Point,double Angle,Burst Response,bool Wreck=false);
    void Armor(DamageView& State,Unit Kind,const Wear& Hits,int Health,uint8 Faults,
               const FTransform& Hull,const FTransform& Top,double Dt);
    void Tracers(Art::Mesh& Flames,Vec Camera,double Delta);
};
void DrawMesh(UProceduralMeshComponent* Component, const Art::Mesh& Shape);
}
