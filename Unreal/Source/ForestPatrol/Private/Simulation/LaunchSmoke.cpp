#include "Ambush.h"

namespace Patrol::Ambush
{
// A short, rearward jet expands into a low cloud. Once the propellant
// loses its momentum the prevailing breeze carries the smoke up through
// the branches. Presentation and optical depth use this same envelope.
SmokeVolume LaunchSmoke::Volume(double age) const
{
    if (age<0. || age>=Lifetime*Step) return {};
    const double jet=1.-std::exp(-10.*age);
    const double bloom=1.-std::exp(-1.84*age);
    const double wind=age*Smooth(.2,3.8,age);
    const Vec center=origin-Direction(yaw)*(.97*jet)+
        Vec{.215*wind,.08*wind,.18*bloom+.25*age+.13*wind};
    const double radius=.47+1.86*bloom+.16*age;
    const double height=.38+.97*bloom+.12*age;
    const double density=(.56+.44*jet)*(1.-.49*Smooth(2.3,6.,age))*(1.-Smooth(6.,Lifetime*Step,age));
    return {center,radius,height,density};
}

double SmokeVolume::Transmission(Vec from,Vec to) const
{
    if (density<=0. || height<=0. || radius<=0.) return 1.;
    // Clip the actual segment against the ellipsoid. Looking at the
    // near edge or standing just outside should cost little visibility.
    const auto local=[&](Vec v) { return Vec{v.x/radius,v.y/radius,v.z/height}; };
    const Vec a=local(from-center), v=local(to-from);
    const double vv=v.Dot(v);
    if (vv<1.e-9) return 1.;
    const double t=-a.Dot(v)/vv;
    const Vec nearest=a+v*t;
    const double chord=1.-nearest.Dot(nearest);
    if (chord<=0.) return 1.;
    const double half=std::sqrt(chord/vv);
    const double length=Clamp(t+half)-Clamp(t-half);
    return std::exp(-1.65*density*chord*length*std::sqrt(vv));
}

double State::SmokeView(Vec from,Vec to) const
{
    double visible=1.;
    for (const auto& cloud:smoke)
        if (cloud.Active(ticks)) visible*=cloud.Volume((ticks-cloud.fired)*Step).Transmission(from,to);
    return visible;
}
}
