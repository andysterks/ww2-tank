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
    void Start(const Casualty& loss, uint32_t seed, const Field* land=nullptr,Layer clothing=Layer::Count);
    bool Advance(double seconds);
    void Draw(Mesh& mesh) const;
    void DrawGround(Mesh& mesh) const;
    Human::Pose BodyPose() const;
    bool Resting() const { return time+1.e-9>=Casualty::Duration; }
    Vec Location() const { return points[0].p; }
private:
    struct Node { Vec p, v; double r=.07; };
    struct Joint { int a=0,b=0; double length=0.; };
    struct Obstacle { Vec base,axis; double x,y,top,bound; bool trunk; };
    std::vector<Obstacle> obstacles;
    std::array<Node,18> points{};
    std::array<Joint,32> joints{};
    int count=0, looseArm=-1, looseLeg=-1;
    double time=0., remainder=0.;
    Layer kit=Layer::Count;
    bool tube=false, shattered=false;
    double spin=0.;
    void Collide(Node& node,Vec last);
    void Join(int a,int b);
    void Integrate();
};
}
