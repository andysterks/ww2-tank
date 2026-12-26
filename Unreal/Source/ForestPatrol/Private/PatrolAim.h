#pragma once

#include "Simulation/Field.h"

namespace Patrol
{
// The first part of a key press is a fine correction. Integrate the ramp
// over the actual frame interval so a tap travels the same angle at 30/120 Hz.
struct Handwheel
{
    double held=0.,sign=0.;
    static double Ramp(double t)
    {
        constexpr double delay=.185, rise=.79;
        const double u=Clamp((t-delay)/rise);
        return rise*u*u*u*(1.-.5*u)+std::max(0.,t-delay-rise);
    }
    double Turn(double direction, double dt, double zoom, bool fine, bool elevation=false, bool damaged=false)
    {
        if (!direction || sign*direction<=0.) held=0.;
        sign=direction;
        if (!direction) return 0.;
        const double slow=elevation ? .68 : 1.35;
        const double fast=elevation ? 4.1 : damaged ? 6. : 11.5;
        const double blend=Ramp(held+dt)-Ramp(held);
        held=std::min(2.,held+dt);
        const double travel=fine ? slow*.29*dt : slow*dt+(fast-slow)*blend;
        return direction*Deg*travel/std::max(1.,zoom);
    }
};
}
