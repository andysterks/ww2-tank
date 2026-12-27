#include "Ambush.h"

namespace Patrol::Ambush
{
bool State::Pickup(const Battle& war,int id) const
{
    return id>=0 && id<DefenderCount && launcher.rounds && !feet[id].rockets &&
        (launcher.p-war.units[id].p).FlatSq()<Square(2.05);
}

int State::RecoverableMine(const Battle& war,int id) const
{
    if (id<0 || id>=DefenderCount || (!range && feet[id].specialty!=Specialty::Engineer)) return -1;
    for (int i=0;i<used;++i)
        if (mines[i].active && (mines[i].p-war.units[id].p).FlatSq()<Square(1.62)) return i;
    return -1;
}

Contact ScoutSight(const Field& land,const Sherman& tank,const Enemy& man,const Foot& body)
{
    // Compute both actions from the scout's real view. A sight line can
    // stop on the tank, ground, or foliage. Sky never designates a point.
    const Vec eye=FootEye(man,body), axis=Direction(body.yaw,body.pitch);
    Contact hit=land.Trace(eye,eye+axis*156.);
    const auto& h=tank.hull;
    const Vec p=h.Inverse(eye-h.position), dir=h.Inverse(axis);
    double near=0., far=(hit.point-eye).Length();
    const auto slab=[&](double o,double v,double low,double high) {
        if (std::abs(v)<.000001) return o>=low && o<=high;
        const double a=(low-o)/v, b=(high-o)/v;
        near=std::max(near,std::min(a,b));
        far=std::min(far,std::max(a,b));
        return near<far;
    };
    if (slab(p.x,dir.x,-2.86,2.86) && slab(p.y,dir.y,-1.43,1.43) && slab(p.z,dir.z,.15,2.68))
        hit={eye+axis*near,-1,true};
    const auto q=hit.point;
    if (q.x<MinX+2. || q.x>MaxX-2. || q.y<MinY+2. || q.y>MaxY-2. || q.z>land.Elevation(q)+6.) hit.hit=false;
    hit.point=land.Ground(q);
    return hit;
}

void Match::StepDive()
{
    const auto& air=state.air;
    if (!air.Spent() || air.Until(state.ticks)!=0) return;
    const Vec hit=air.target;
    land.crater=air.Basin(state.ticks);
    // Dig out soft cover, leave the solid road barriers and tree trunks
    // intact. Finite blast and wheel drag make even a narrow bend passable.
    land.Nearby(hit,Crater::Radius,[&](int index,const Prop& p) {
        if (p.Solid() || p.barricade || p.kind==Kind::Target) return;
        land.objects[index].broken=true;
        tank.events.push_back({EventType::Crack,p.base,index,air.bearing});
    });
    // No gun fired this shot. Keep the Sherman's in-flight tracer intact.
    tank.events.push_back({EventType::Blast,hit,MaxEnemies,air.bearing,int(Burst::HighExplosive)});
    for (auto& mine:state.mines) if (mine.active)
    {
        if ((mine.p-hit).FlatSq()<Square(4.4)) mine.active=false;
        mine.p=land.Ground(mine.p);
    }
    if (state.launcher.rounds) state.launcher.p=land.Ground(state.launcher.p);
    const Vec delta=hit-tank.hull.position;
    const double d=std::sqrt(delta.FlatSq());
    const double force=1.-Smooth(1.8,10.,d);
    if (war.health && force>0.)
    {
        const double side=delta.Dot(tank.hull.Right())>0.?1.:-1.;
        tank.hull.roll.velocity+=side*.63*force;
        tank.hull.pitch.velocity-=.38*force;
        const int loss=std::min(war.health,int(49.*Square(force)+.5));
        if (loss)
        {
            war.health-=loss;
            war.repair=war.sinceHit=0.;
            const Vec q=tank.hull.Inverse(delta);
            war.wear.Record({Clamp(q.x,-2.21,2.21),side*1.28,1.22},ScarType::Scorch,false);
            tank.events.push_back({war.health?EventType::Wounded:EventType::CrewLost,hit,-1,
                std::atan2(delta.y,delta.x),loss});
        }
    }
    for (int i=0;i<war.count;++i)
    {
        auto& e=war.units[i];
        if ((e.p-hit).FlatSq()>Square(Crater::Radius)) continue;
        if (i>=FirstGun || state.feet[i].support==Support::Ground) e.p=land.Ground(e.p);
        if (!e.Up() || (e.p-hit).FlatSq()>Square(i>=FirstGun?2.56:4.55) ||
            land.Trace(hit+Vec{0,0,1.12},e.p+Vec{0,0,.87}).hit) continue;
        if (i<FirstGun)
        {
            e.CasualtyAt(0,hit,{},true);
            e.hp=0;
            Kill(state.AtRole((i+3)%Capacity));
        }
        else
        {
            e.hp=0;
            tank.events.push_back({EventType::Destroyed,e.p,i});
        }
    }
}
}
