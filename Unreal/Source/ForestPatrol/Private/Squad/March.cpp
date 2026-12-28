#include "Squad.h"
#include <queue>

namespace Patrol::Ambush
{
namespace
{
double Distance(Vec a,Vec b) { return std::sqrt((a-b).FlatSq()); }

// Sample the same capsule as Walk, with a little room for momentum when
// coming out of a sprint. The fixed gun carriages also block pedestrians.
bool Open(const Match& m,Vec p)
{
    if (!ClearGround(m.land,p,.35)) return false;
    for (int g=FirstGun;g<FirstGun+GunCount;++g)
    {
        const auto& gun=m.war.units[g];
        if ((p-gun.p).FlatSq()<Square(1.90)) return false;
    }
    // Walk also collides with the Sherman, even when it has burned out.
    const auto& hull=m.tank.hull;
    if ((p-hull.position).FlatSq()<Square(4.1))
    {
        const Vec offset=hull.Inverse(m.land.Ground(p)-hull.position);
        if (std::abs(offset.x)<3.28 && std::abs(offset.y)<1.84) return false;
    }
    return true;
}

bool Segment(const Match& m,Vec a,Vec b)
{
    const int n=int(Distance(a,b)/.32)+1;
    for (int i=1;i<=n;++i)
        if (!Open(m,a+(b-a)*(double(i)/n))) return false;
    return true;
}

// A short-lived metre grid keeps the search independent of Unreal's
// navigation meshes. Trees, logs and fences reflect this round's damage.
std::vector<Vec> RouteTo(const Match& m,Vec start,Vec end,const Vec* avoid)
{
    if (!avoid && Segment(m,start,end) && Distance(start,end)<14.) return {end};
    constexpr int width=int(MaxX-MinX)+1, height=int(MaxY-MinY)+1;
    struct Node { double cost=1.e7; int parent=-1; bool closed=false, tested=false, clear=false; };
    struct Edge { double estimate; int id; bool operator<(const Edge& b) const {return estimate>b.estimate;} };
    std::vector<Node> nodes(width*height);
    std::priority_queue<Edge> todo;
    auto point=[](int i) -> Vec { return {MinX+i%width,MinY+i/width,0.}; };
    auto legal=[&](int i) {
        auto& n=nodes[i];
        if (!n.tested) { n.tested=true; n.clear=Open(m,point(i)); }
        return n.clear;
    };
    const int x=int(std::round(start.x-MinX)),y=int(std::round(start.y-MinY));
    for (int dx=-2;dx<=2;++dx) for (int dy=-2;dy<=2;++dy)
    {
        const int at=(y+dy)*width+x+dx;
        if (at<0 || at>=int(nodes.size()) || !legal(at)) continue;
        const Vec p=point(at);
        if (!Segment(m,start,p) && Distance(p,start)>1.45) continue;
        nodes[at].cost=Distance(p,start);
        todo.push({nodes[at].cost+Distance(p,end),at});
    }
    int best=-1;
    double left=1.e6;
    for (int expanded=0;!todo.empty() && expanded<11000;)
    {
        const int here=todo.top().id;
        todo.pop();
        auto& node=nodes[here];
        if (node.closed) continue;
        node.closed=true;
        ++expanded;
        const Vec p=point(here);
        const double remaining=Distance(p,end);
        if (remaining<left) { best=here; left=remaining; }
        if (remaining<1.1 && Segment(m,p,end)) break;
        // Prefer a forest approach to running down the middle of the road.
        const double shoulder=ShoulderDistance(p.x,p.y);
        double risk=shoulder<2.8 ? .56 : 0.;
        if (avoid)
        {
            // Take the longer way around a trunk if it keeps the first
            // sprint out of the last observed gun and cupola sight lines.
            risk+=1.4*Clamp((7.-shoulder)/4.);
            if ((p-start).FlatSq()<Square(22.))
            {
                const Vec back=m.land.Ground(p)+Vec{0.,0.,1.42};
                if (!m.land.Trace(back,*avoid+Vec{0.,0.,1.24}).hit) risk+=5.;
                if (!m.land.Trace(back,*avoid+Vec{0.,0.,.42}).hit) risk+=2.;
            }
        }
        for (int dx=-1;dx<=1;++dx) for (int dy=-1;dy<=1;++dy)
        {
            const int next=here+dx+dy*width;
            auto& n=nodes[next];
            if (n.closed || !legal(next)) continue;
            if (dx && dy && (!legal(here+dx) || !legal(here+dy*width))) continue;
            const double cost=node.cost+(dx && dy ? 1.4142 : 1.)*(1.+risk);
            if (cost>=n.cost || !Open(m,(p+point(next))*.5)) continue;
            n.cost=cost;
            n.parent=here;
            todo.push({cost+1.12*Distance(point(next),end),next});
        }
    }
    std::vector<Vec> path;
    if (best>=0 && left<1.55 && Segment(m,point(best),end)) path.push_back(end);
    for (int i=best;i>=0;i=nodes[i].parent) path.push_back(point(i));
    std::reverse(path.begin(),path.end());
    return path;
}
}

bool March::Follow(const Match& m,int id,Input& input,Vec destination,bool run,const Vec* avoid)
{
    const auto& man=m.war.units[id];
    const auto& body=m.state.feet[id];
    const int now=m.state.Clock();
    const Vec here=man.p;
    if (Distance(here,destination)<.64) { Reset(); return true; }
    if (due==-1 || Distance(goal,destination)>1.4 || (now>=due &&
        (path.empty() || Distance(here,last)<.42 || cursor>=int(path.size()))))
    {
        path=RouteTo(m,here,destination,avoid);
        goal=destination;
        cursor=0;
        last=here;
        due=now+135;
    }
    if (now>=due) { last=here; due=now+125; }
    while (cursor<int(path.size()) && Distance(here,path[cursor])<.56) ++cursor;
    if (cursor>=int(path.size())) return true;
    if (now%12==0)
        for (int i=std::min(cursor+(avoid?2:7),int(path.size())-1);i>cursor;--i)
            if ((!avoid || Distance(here,path[i])<=2.15) && Segment(m,here,path[i]))
            { cursor=i; break; }
    const Vec delta=path[cursor]-here;
    const double error=Wrap(std::atan2(delta.y,delta.x)-body.yaw);
    input.yaw=Wrap(body.yaw+Clamp(error,-.062,.062));
    input.pitch=Approach(body.pitch,-.035,.04);
    input.forward=Clamp(std::cos(error)*1.5);
    input.sprint=run && std::abs(error)<.51 && Distance(here,destination)>2.;
    return false;
}
}
