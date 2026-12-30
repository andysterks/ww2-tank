#pragma once

#include "Battle.h"

namespace Patrol
{
// A single portable trajectory for live contact, the renderer and replay.
// The seed comes only from replicated scars, never the simulation's RNG.
struct TurretPath
{
    struct Frame
    {
        Vec p,x{1,0,0},z{0,0,1};
        Vec Right() const { return {z.y*x.z-z.z*x.y,z.z*x.x-z.x*x.z,z.x*x.y-z.y*x.x}; }
        Vec Rotate(Vec v) const { return x*v.x+Right()*v.y+z*v.z; }
        Vec Point(Vec v) const { return p+Rotate(v); }
    };
    static constexpr double Release=2.28, StepTime=1./120., ReplayTail=6.18;
    static uint32_t Select(Unit type,const Wear& wear);
    static Frame Mount(const Sherman& tank);
    static Frame Mount(const Enemy& wreck);

    uint32_t seed=0;
    std::vector<Frame> path;
    double landing=-1.;
    Vec strike;
    bool Loose(double age) const { return seed && age>=Release; }
    bool Landed(double previous,double age) const { return landing>=0. && previous<landing && landing<=age; }
    void Prepare(Unit type,const Wear& wear,const Field& land,Frame mounted,double age);
    Frame At(double age) const;
    double End() const { return path.empty()?Release:Release+(path.size()-1)*StepTime; }
    // World-space centre, forward axis and half-extents of an exposed body part.
    struct Box { Vec center,forward,half; };
    bool Strikes(Unit type,double age,const Box& body,Vec& impulse) const;
    bool Crushes(Unit type,double age,const Enemy& man,int member,Vec& impulse) const;
};

namespace TurretSteel
{
// Built once per tank model from its actual casting, mantlet, basket and
// barrel. Batches give the host a cheap bounds check before triangle tests.
struct Facet
{
    struct Point
    {
        float x,y,z;
        explicit Point(Vec v):x(float(v.x)),y(float(v.y)),z(float(v.z)) {}
        Vec Get() const { return {x,y,z}; }
    };
    Point a,b,c;
};
struct Batch { Vec center,half; size_t begin,end; };
struct Shape
{
    std::vector<Vec> supports,detail;
    std::vector<Facet> triangles;
    std::vector<Batch> batches;
};
const Shape& For(Unit type);
}
}
