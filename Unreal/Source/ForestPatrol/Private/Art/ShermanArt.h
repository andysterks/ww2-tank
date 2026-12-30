#pragma once
#include "Art/Form.h"
#include "Simulation/Sherman.h"

namespace Patrol::Art
{
enum class Part { Body, Turret, Mantlet, Gun, Bogie, Wheel, Sprocket, Idler, Shoe, BowGun, Count };
constexpr int PartCount = static_cast<int>(Part::Count);
constexpr double RingHeight = TurretBase;
constexpr int ShoeCount = 79;
struct Pose
{
    Vec p;
    double yaw = 0., pitch = 0., roll = 0., scale = 1.;
};
using Rig = std::array<std::vector<Pose>, PartCount>;
Mesh MakePart(Part part);
Mesh TurretMesh();
Mesh MantletMesh();
Mesh GunMesh();
void BurnFinish(Mesh& mesh,Part part);

// The last server frame already contains the resting pose. Continue a
// final drop on screen without running the match or moving its hit boxes.
struct CraterLanding
{
    Sherman display;
    double lag=0.;
    bool previous=false;
    const Sherman& Present(const Sherman& tank,const Crater& crater,bool endedInPit,double dt);
};
Mesh CommanderHatch();
Mesh CrewHatch(double radius);
Mesh RoofReceiver();
Mesh Pintle();
Mesh Observer();
Mesh FallenObserver(double time,int variation);
void Animate(const Sherman& tank, Rig& rig,double slump=0.);
}
