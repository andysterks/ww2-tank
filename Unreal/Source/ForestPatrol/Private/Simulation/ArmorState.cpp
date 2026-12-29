#include "Battle.h"

namespace Patrol
{
void Wear::Record(Vec p, ScarType type, bool turret)
{
    const auto cm=[](double v){ return std::round(Clamp(v,-4.,4.)*100.)*.01; };
    p={cm(p.x),cm(p.y),cm(p.z)};
    if (count==Capacity)
    {
        // Keep the most recent track and guard deformations even when
        // newer hits replace the old paint marks and holes.
        int track=-1, guard=-1;
        for (int i=0;i<count;++i)
        {
            if (type!=ScarType::Track && spots[i].type==ScarType::Track) track=i;
            if (spots[i].BucklesGuard()) guard=i;
        }
        static_assert(Capacity>2);
        int oldest=-1;
        for (int i=0;i<count;++i)
        {
            if (i==track || i==guard) continue;
            if (oldest<0) oldest=i;
            if (spots[i].type!=ScarType::Breach) { oldest=i; break; }
        }
        for (int i=oldest+1;i<count;++i) spots[i-1]=spots[i];
        --count;
    }
    spots[count++]={p,type,turret};
}

bool Wear::Pierced() const
{
    for (int i=0;i<count;++i) if (spots[i].type==ScarType::Breach) return true;
    return false;
}

int Wear::TrackSide() const
{
    for (int i=count-1;i>=0;--i)
        if (spots[i].type==ScarType::Track) return spots[i].p.y<0. ? -1 : 1;
    return 0;
}

double TrackWidth(Unit type)
{
    return type==Unit::Luchs ? .37 : type==Unit::Panther ? .57 : type==Unit::Tiger ? .64 :
        type==Unit::Sherman ? .422 : .41;
}

bool Wear::operator==(const Wear& other) const
{
    if (count!=other.count) return false;
    for (int i=0;i<count;++i)
    {
        const Scar& a=spots[i];
        const Scar& b=other.spots[i];
        if (a.turret!=b.turret || a.type!=b.type || a.p.x!=b.p.x || a.p.y!=b.p.y || a.p.z!=b.p.z) return false;
    }
    return true;
}

Vec Battle::CommanderEye(const Sherman& tank) const
{
    const Vec forward=Direction(tank.gun.bearing);
    const Vec eye=tank.hull.Point(Vec{RingX,0.,CupolaHeight+(3.36-CupolaHeight)*Smooth(.33,1.,hatch)}
        +forward*CupolaPivot.x+forward.Right()*CupolaPivot.y);
    return mg.Busy() ? eye+(mg.Eye(tank)-eye)*mg.Raised() : eye;
}

void Battle::ToggleHatch(Sherman& tank)
{
    if (!Active() || Finished() || !commanderAlive) return;
    if (mg.Busy()) { TakeCover(tank); return; }
    hatchOpen=!hatchOpen;
    if (hatchOpen && outcome==Outcome::Waiting) outcome=Outcome::Fighting;
    tank.events.push_back({EventType::Hatch,CommanderEye(tank),-1,0.,int(hatchOpen)});
}

void Battle::LoseCommander(Sherman& tank, Vec point,bool rocket)
{
    if (!Exposed()) return;
    const Vec eye=CommanderEye(tank);
    const Vec offset=point-eye;
    commanderAlive=false;
    hatchOpen=true;
    mg.state=MountState::Free;
    mg.closeAfter=false;
    mg.remaining=mg.loading=0.;
    mark={};
    tank.events.push_back({EventType::CommanderLost,eye,-1,std::atan2(-offset.y,-offset.x),
        rocket?RocketStrike:int(elapsed*100.)%3});
}
}
