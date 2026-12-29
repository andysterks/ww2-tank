#pragma once

#include "Art/Form.h"
#include "Simulation/Battle.h"

namespace Patrol::Art
{
// Cosmetic only. Decide from the replicated marks, never from the frame
// number, the local particle generator, or the simulation's random stream.
struct TurretFlight
{
    struct Frame
    {
        Vec p,x{1,0,0},z{0,0,1};
        Vec Rotate(Vec v) const { return x*v.x+Cross(z,x)*v.y+z*v.z; }
        Vec Point(Vec v) const { return p+Rotate(v); }
    };
    static constexpr double Release=2.28, StepTime=1./120., ReplayTail=6.18;
    static uint32_t Select(Patrol::Unit type,const Wear& wear);
    static void BuildRings(Patrol::Unit type,Mesh& seat,Mesh& basket);

    uint32_t seed=0;
    std::vector<Frame> path;
    double landing=-1.;
    Vec strike;
    bool Loose(double age) const { return seed && age>=Release; }
    bool Landed(double previous,double age) const { return landing>=0. && previous<landing && landing<=age; }
    void Prepare(Patrol::Unit type,const Wear& wear,const Field& land,Frame mounted,double age);
    Frame At(double age) const;
    void Follow(const Field& land,double age,Vec& eye,Vec& focus,double& fov) const;
};
}
