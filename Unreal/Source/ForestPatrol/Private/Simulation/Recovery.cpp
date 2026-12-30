#include "Ambush.h"

namespace Patrol
{
bool Battle::BesideTrack(const Sherman& tank,Vec position) const
{
    if (!(damage&TrackFault) || !health || std::abs(tank.hull.speed)>.12) return false;
    const Vec here=tank.hull.Inverse(position-tank.hull.position);
    const double side=here.y*wear.TrackSide();
    return std::abs(here.x)<=2.51 && side>=1.37 && side<=2.75 && std::abs(here.z)<1.12;
}

bool Battle::Refit(Sherman& tank,Vec position,double& progress)
{
    if (sinceHit<5. || !BesideTrack(tank,position)) { progress=0.; return false; }
    progress+=Step;
    if (progress+1.e-7<TrackSeconds) return false;
    damage&=~TrackFault;
    progress=0.;
    tank.events.push_back({EventType::Repaired,position,-1,0.,TrackFault});
    return true;
}

void Battle::Service(const Field& world,const Sherman& tank)
{
    if (mission==Mission::Ambush || !Active() || Finished() || door!=0. || DriverLost()) return;
    if (mechanic) { door=-DoorSeconds; repair=0.; return; }
    if (!(damage&TrackFault) || std::abs(tank.hull.speed)>.12) return;
    const int side=wear.TrackSide();
    for (double x:{.74,1.76,-.54,-1.63,2.26,-2.26})
    {
        const Vec outside=tank.hull.Point({x,side*2.18,.59});
        const Vec ground=Surface(outside.x,outside.y);
        if (!BesideTrack(tank,ground) || !Ambush::ClearGround(world,ground,.31)) continue;
        mechanic=side;
        door=DoorSeconds;
        servicePoint=ground;
        repair=0.;
        return;
    }
}
}
