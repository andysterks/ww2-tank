#pragma once

#include "Art/ShermanArt.h"
#include "Simulation/Battle.h"

namespace Patrol::Art
{
// Cached variants for the Sherman's asymmetric castings. Only the struck
// quarter changes. The turret can be facing away from the point of impact.
struct BlastArmor
{
    static constexpr int Quarters=4, Sectors=8;
    int panel=-1, crown=-1;

    bool Bent() const { return panel>=0; }
    bool Torn() const { return crown>=0; }
    bool Front() const { return panel<2; }
    int Side() const { return (panel&1)?1:-1; }
    Vec InQuarter(Vec p) const { return {Front()?p.x:-p.x,-Side()*p.y,p.z}; }
    static BlastArmor From(const Wear& wear,bool wreck,double turretYaw);
    bool operator==(const BlastArmor&) const = default;
};

// Paint damage is projected onto the same folded geometry as the base skin.
void BuckleGuard(Mesh& model,int quarter);
void TearCasting(Mesh& burnt, Part part,int variant);
}
