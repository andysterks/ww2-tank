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

// Keep a mounted M2 easy to nudge without slowing the commander's free
// look. The mouse gives direct displacement. Only the arrow keys ramp.
struct PintleAim
{
    double held=0.,sign=0.;
    double Move(double mouse,double key,double dt,bool fine,bool vertical,bool overhead)
    {
        if (!key || fine || sign*key<=0.) held=0.;
        sign=key;
        constexpr double rise=.55;
        const double span=rise*(Handwheel::Ramp((held+dt)/rise)-Handwheel::Ramp(held/rise));
        if (!fine && key) held=std::min(1.,held+dt);
        // First person returns radians. Overhead returns pixels at a
        // reference height of 1080, converted by the overhead camera.
        const double sensitivity=overhead ? .64 : vertical ? .00071 : .00093;
        const double slow=overhead ? 52. : (vertical ? 1.95 : 4.)*Deg;
        const double fast=overhead ? 363. : (vertical ? 18. : 38.)*Deg;
        const double travel=slow*dt+(fine ? 0. : (fast-slow)*span);
        return (mouse*sensitivity+key*travel)*(fine ? .21 : 1.);
    }
};
}
