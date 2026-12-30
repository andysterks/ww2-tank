#pragma once

#include "Art/Form.h"
#include "Simulation/TurretPath.h"

namespace Patrol::Art
{
struct TurretFlight : TurretPath
{
    static void BuildRings(Patrol::Unit type,Mesh& seat,Mesh& basket);
    void Follow(const Field& land,double age,Vec& eye,Vec& focus,double& fov,const Vec* casualty=nullptr) const;
};
}
