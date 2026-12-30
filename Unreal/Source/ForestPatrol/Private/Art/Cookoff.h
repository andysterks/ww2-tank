#pragma once

#include "Art/TurretFlight.h"

namespace Patrol::Art
{
// A presentation clock for a single vehicle. Bursts drive the hatch, escaping
// gas, flying embers, reflected light and sound from the same wreck age.
struct Cookoff
{
    struct Charge { double time,power; bool side; };
    static constexpr std::array<Charge,7> charges{{
        {.68,.79,false}, {.97,.36,true}, {1.58,.43,false},
        {TurretFlight::Release,1.,false}, {2.46,.67,true}, {3.69,.38,true}, {4.41,.29,false}
    }};
    static constexpr double Duration=7.5;
    static constexpr double ReplayTail=charges[4].time+.62;
    struct Vent { Vec p,axis; };
    struct Light { Vec p; double intensity=0.; };

    // A first sighting of a pre-existing wreck skips the ignition. A real
    // destruction event also arms the effect if there was no living frame.
    TurretFlight flight;
    double Tail() const { return flight.seed?TurretFlight::ReplayTail:ReplayTail; }
    bool primed=false;
    double age=-1.,previous=-1.;
    void Advance(bool wreck,double dt,int ticks=-1);
    bool Active() const { return age>=0. && age<Duration; }
    bool Fired(Charge c) const { return previous<c.time && c.time<=age; }
    static double HatchAt(double time);
    double Hatch() const { return HatchAt(age); }
    static Vec Roof(Patrol::Unit type);

    // Attached vents follow the vehicle as it settles. Once ejected the
    // sparks and smoke travel in world space, independent of the wreck.
    Vent roof,side;
    std::array<Vent,charges.size()> sources{};
    void Place(Vent top,Vent seam);
    // Axial dimensions are metres. Smoke can outlive a detached flame.
    struct Flow
    {
        double height=0.,lift=0.,width=0.,heat=0.,smoke=0.,power=0.;
        Vec Bounds() const
        {
            const double top=std::max(height*1.13,smoke);
            return {1.22*width+.185*top, top+.08,.11*width};
        }
    };
    Flow Jet(bool seam,uint32_t seed) const;
    static Flow Bed(double clock,double age,bool breach);
    Light Draw(Mesh& sparks,const Field& field,Vec camera,uint32_t seed) const;
};
}
