#include "Squad.h"

namespace Patrol::Ambush
{
// A moving Sherman is audible through the trees. Crew noise gives the
// squad a stretch of road to defend, never a solution for firing a weapon.
// Ignore a distant engine and stale reports from dead teammates.
void Squad::ListenForTank()
{
    const auto& hull=match.tank.hull;
    const auto& s=match.state;
    const double speed=std::abs(hull.speed);
    const double hearing=Clamp(22.+speed*6.5,22.,55.);
    bool heard=false;
    for (int i=TankSide()?0:1;i<DefenderCount;++i)
    {
        const auto& man=match.war.units[i];
        const auto& mate=defenders[i];
        if (!man.Up() || s.feet[i].down) continue;
        if (mate.seen && s.ticks-mate.lastSeen<18)
        {
            reportedRoad=RoadAt(mate.threat);
            reportedAt=s.ticks;
            return;
        }
        if (speed>.38 && (man.p-hull.position).FlatSq()<Square(hearing)) heard=true;
    }
    if (heard)
    {
        reportedRoad=9.*std::round(RoadAt(hull.position)/9.);
        reportedAt=s.ticks;
    }
}

bool Squad::SecondGunFree(int id,double road) const
{
    const auto& s=match.state;
    const auto& gun=match.war.units[FirstGun+1];
    if (!gun.Up() || s.feet[id].rockets || gun.road<=road+25.) return false;
    const int operatorId=s.Gunner(1);
    if (operatorId>=0 && operatorId!=id) return false;
    for (int other=0;other<DefenderCount;++other)
    {
        const auto& teammate=defenders[other];
        if (other!=id && match.war.units[other].Up() && !s.feet[other].down &&
            teammate.gun && teammate.GunIndex()==1) return false;
    }
    return true;
}

void Squad::Intercept(int id,double road)
{
    auto& mate=defenders[id];
    const auto& s=match.state;
    const auto& body=s.feet[id];
    const auto& gun=match.war.units[FirstGun+1];
    mate.ordered=false;
    mate.plantUntil=mate.radioUntil=mate.shelter=-1;
    const bool gunReady=SecondGunFree(id,road);
    // Skip the long S-bend. The navigation grid routes the soldier across
    // the woods to the return lane instead of chasing the tracks up the road.
    const double returnLane=246.+Pi*46.-TrailX;
    // A straggler on the return leg can lose the engine in the distance.
    // If the last report already put it well ahead, head for the known
    // objective. Waiting at a nearer post would let it drive out of earshot.
    const bool trailing=road-RoadAt(match.war.units[id].p)>31.;
    const double sector=road<213. ? returnLane+(id==1?18.:-19.) :
        trailing ? FinishRoad-7. : std::min(FinishRoad-7.,road+(id==1?52.:68.));
    Plan(id,gunReady?gun.road:sector,gunReady);
    mate.intercepting=true;
    mate.duty=Duty::Flanking;
    if (!gunReady && body.specialty==Specialty::Engineer && !body.rockets && s.used<MineCount)
    {
        // Use the normal mine action, supplies and placement time only if
        // the engineer gets ahead with enough space to set up.
        mate.trap=Route(mate.sector-5.,(id==1?-1.:1.)*TrackHalf);
        mate.prepareMine=CanPlant(match.land,s,mate.trap);
    }
}
}
