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
Mesh CommanderHatch();
Mesh CrewHatch(double radius);
Mesh RoofReceiver();
Mesh Pintle();
Mesh Observer();
Mesh FallenObserver(double time,int variation);
void Animate(const Sherman& tank, Rig& rig);
}
