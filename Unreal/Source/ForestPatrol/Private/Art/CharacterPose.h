#pragma once
#include "Simulation/Ambush.h"

// Render poses use the simulation's metres and axes. They never participate in
// traces, damage, AI sensing, or network prediction.
namespace Patrol::Art::Human
{
constexpr Vec Up{0.,0.,1.}, Forward{1.,0.,0.}, Right{0.,1.,0.};
inline Vec Cross(Vec a,Vec b)
{
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
inline Vec Normal(Vec v,Vec fallback=Up)
{
    const double d=v.Length();
    return d>1.e-8 ? v*(1./d) : fallback;
}
inline Vec Mix(Vec a,Vec b,double t) { return a+(b-a)*t; }

struct Basis
{
    Vec x=Forward, y=Right, z=Up;
    Vec Apply(Vec v) const { return x*v.x+y*v.y+z*v.z; }
    Vec Inverse(Vec v) const { return {v.Dot(x),v.Dot(y),v.Dot(z)}; }
    Basis operator*(const Basis& b) const { return {Apply(b.x),Apply(b.y),Apply(b.z)}; }
};
Basis Turn(double yaw=0.,double bend=0.,double roll=0.);
Basis Upright(Vec axis,Vec lateral);
Basis Blend(Basis a,Basis b,double t);
struct Joint
{
    Vec p;
    Basis r;
    Vec Point(Vec v) const { return p+r.Apply(v); }
    Joint Child(Vec v,const Basis& b={}) const { return {Point(v),r*b}; }
};
inline Joint Blend(Joint a,Joint b,double t) { return {Mix(a.p,b.p,t),Blend(a.r,b.r,t)}; }

enum class Prop { Empty, Rifle, MP40, Glasses, Mine, Pistol, Thompson, Spanner, Count };
struct Side
{
    Joint eye, arm, elbow, fore, hand, loose, thigh, knee, shin, boot;
    // Each articulated glove has four curved sections on each finger.
    std::array<Joint,20> fingers;
};
struct Pose
{
    Joint spine,pack,flap,rig,head,blink,neck,weapon;
    Side limb[2];
    Prop prop=Prop::Empty;
    bool launcher=false, american=false;
    Vec Eyes() const { return (limb[0].eye.p+limb[1].eye.p)*.5; }
    void Torso(Joint body,const Basis& look,double breath,double blinkAmount,double flex,double lean);
    void Arm(int i,Joint grip,Vec bend,double spread=0.,double rest=0.,double press=0.,Vec offset={});
    void Leg(int i,Vec hip,Joint boot,Vec bend);
    void FoldSkirt();
};

struct Motion
{
    double time=0., step=0., low=0., crawl=0., moving=0., sprint=0., sight=0., yaw=0.;
    double screened=0.;
    Vec previous, travel;
    bool initialized=false;
    // A short visual transition between stances keeps the authoritative
    // collision positions and the first-person camera independent.
    void Advance(const Enemy& man,const Ambush::Foot* foot,Vec base,int index,double dt,const Field* land=nullptr);
};
Pose Infantry(const Enemy& man,int member,const Ambush::Foot* foot,const Motion& m);
Joint Cradle(double raised,double pitch,double recoil);
Pose Commander(double hatch,double raised,double pitch,double recoil,double time,double collapse,int fallStyle);
}
