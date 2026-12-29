#pragma once

#include "Art/ShermanArt.h"
#include "Simulation/Ambush.h"

namespace Patrol::Art
{
// One centreline for both the shoulder sight and the simulated aim axis.
// Indexed geometry is built once. Only the hands, bolt and reload kit move.
Mesh Equipment(Ambush::Kit item);
struct Handling
{
    double aim=0., phase=0., yaw=0., pitch=0., kick=0., time=0.;
    double care=0.;
    bool helping=false;
};
Pose Carry(const Ambush::Foot& body,const Handling& motion);
Mesh Operate(const Ambush::Foot& body,const Handling& motion,const Pose& gear);
void Glove(Mesh& m,Vec elbow,Vec hand,double side,bool grasp,Color sleeve);
Mesh Compartment(int seat);
Mesh ClearStation(double progress);
Pose StationLook(int from,int to,double time);
Mesh Clamber(int from,int to,double time);
Mesh Waymarkers();
Mesh BuriedMine();
Mesh DiveBomber();
Mesh Propeller();
Mesh AirBomb();
Mesh Rubble(const Crater& crater);
void LaunchPlume(Mesh& mist,const Ambush::LaunchSmoke& shot,double age,Vec camera);
struct AirPose { Pose plane, bomb; bool released; };
AirPose Dive(const Ambush::AirSupport& raid,double seconds);
}
