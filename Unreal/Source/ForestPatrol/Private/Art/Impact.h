#pragma once
#include "Art/Opposition.h"

namespace Patrol::Art
{
// Conform the burn pattern to actual armor triangles, including stowage,
// vision blocks and bolted-on parts. Rebuild only when another round hits.
struct DamageSkin
{
    Mesh surface;
    Vec vent;
    bool breached=false;
};
DamageSkin Damage(Patrol::Unit model, const Wear& wear, bool turret, bool wreck=false);

// One trail per weapon, retained briefly after the impact. Never predict a
// position beyond a physics sample, even for rounds within one video frame.
struct Flight
{
    Vec muzzle,head;
    double idle=0.,tail=0.;
    bool active=false, thin=false;
    void Fire(Vec origin, bool bullet=false);
    void Visit(Vec point, bool end=false);
    void Age(double dt);
    void Paint(Mesh& light,Vec camera) const;
};
void Streak(Mesh& m, Vec a, Vec b, Vec camera, double r, Color start, Color end);
void Glow(Mesh& m, Vec p, Vec camera, double r, Color tint);

// The roof gun resolves each hit in a simulation step. Render the visible
// burn separately so the observer still sees the flight along the barrel.
struct BeltTrace
{
    Vec muzzle,impact;
    double age=0.,duration=0.;
    bool bright=false;
    void Start(Vec from,Vec to,bool tracer);
    bool Showing() const { return duration>0. && age<duration+.046; }
    void Paint(Mesh& light,Vec camera,double dt);
};
}
