#pragma once
#include "Art/Opposition.h"
#include "Art/CharacterPose.h"

namespace Patrol::Art
{
// Fixed-size articulated body. Plates and equipment use the same world as
// the tank, but the visual aftermath never intercepts gameplay traces.
class Fallen
{
public:
    enum class Origin { Ground, Elevated };
    void Start(const Casualty& loss,uint32_t seed,const Field* land=nullptr,
        Layer clothing=Layer::Count,Origin origin=Origin::Ground,bool prone=false);
    bool Advance(double seconds);
    bool Advance(double seconds,const Crater& current);
    void Draw(Mesh& mesh) const;
    void DrawGround(Mesh& mesh) const;
    Human::Pose BodyPose() const;
    // Cosmetic aftermath is evaluated against the current pose. It cannot
    // block shots, inflict damage or affect scoring.
    struct Contact { Vec p; int node=-1; double along=1.; };
    void Intersect(Vec from,Vec to,Contact& closest) const;
    void Jolt(const Contact& hit,Vec direction,double force);
    bool Blast(const Field& land,Vec source,double radius,Vec& impact);
    Human::Joint Eyes() const;
    bool Fragmented() const { return shattered; }
    bool Resting() const { return time+1.e-9>=restAt; }
    Vec Location() const { return points[0].p; }
private:
    // Keep the triangle under each joint until it crosses an edge. The six
    // constraint passes usually touch the same face for many steps.
    struct ContactPlane
    {
        Vec base,normal;
        int x=0,y=0;
        bool lower=false;
        void Sample(Vec p,const Crater& crater);
        double Distance(Vec p) const { return (p-base).Dot(normal); }
    };
    struct Node { Vec p, v; double r=.07; ContactPlane floor{}; };
    struct Joint { int a=0,b=0; double length=0.; };
    struct Obstacle { Vec base,axis; double x,y,top,bound; bool trunk; };
    std::vector<Obstacle> obstacles;
    std::array<Node,18> points{};
    std::array<Joint,32> joints{};
    int count=0;
    Crater crater;
    double time=0., remainder=0., restAt=Casualty::Duration;
    Layer kit=Layer::Count;
    bool tube=false, shattered=false;
    double spin=0.;
    Human::Basis gaze;
    Vec angular;
    void Wake();
    void Structure();
    void Scatter(Vec direction);
    void Surroundings(const Field& land,Vec center);
    void Collide(Node& node,Vec last);
    void Join(int a,int b);
    void Integrate();
};
}
