#pragma once

#include "Art/Form.h"

namespace Patrol::Art
{
// One projection path for the broad pool and the little marks left by spray.
void BloodPool(Mesh& mesh,Vec center,Vec slope,double reach,double spin,const Crater& crater);
Mesh HatchSpatter(double localBearing,bool blast);

// Render-only. A particle can land once, and only settled drops are redrawn
// when a later airstrike changes the ground under them.
class Spatter
{
public:
    void Spray(Vec hit,double bearing,bool blast,uint32_t seed,Vec inherited={});
    bool Advance(double dt,const Crater& crater);
    void DrawAir(Mesh& mist,Vec camera) const;
    Mesh Ground() const;
private:
    struct Drop { Vec p,v; double radius,age; Color color; };
    struct Spot { Vec p; double radius,yaw; Color color; };
    std::vector<Drop> flying;
    std::vector<Spot> spots;
    size_t cursor=0;
    Crater pit;
};
}
