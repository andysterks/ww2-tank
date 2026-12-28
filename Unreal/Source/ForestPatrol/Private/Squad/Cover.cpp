#include "Squad.h"
#include "Art/Forest.h"

namespace Patrol::Ambush
{
namespace
{
// A post is a place to wait, with a separate step to the edge to observe
// or fire. Check the incoming lane, never the unseen Sherman's position.
Vec Towards(Vec line)
{
    return Direction(std::atan2(line.y,line.x));
}

bool FreePost(const Match& m,Vec p,double clearance=.38)
{
    if (!ClearGround(m.land,p,clearance)) return false;
    for (int i=FirstGun;i<FirstGun+GunCount;++i)
        if ((p-m.war.units[i].p).FlatSq()<Square(2.45)) return false;
    return true;
}

// Check the actual silhouette from the bow and cupola. A pole between the
// two soldiers, a remote hill or a shrub beside the post isn't protection.
// Only trace the last few metres here, near the intended obstacle.
int Protection(const Field& land,Vec p,Vec lane,int shield)
{
    const Vec forward=Towards(lane-p);
    const Vec side=forward.Right();
    const double part=std::min(1.,4./std::max(.1,(lane-p).Length()));
    int hidden=0;
    for (double eye:{1.65,2.94})
    {
        const Vec from=lane+Vec{0,0,eye};
        for (double across:{-.215,0.,.215})
        {
            const Vec to=p+side*across+Vec{0,0,across==0.?EyeCrouch+.11:.78};
            if (land.Trace(to,to+(from-to)*part).index==shield) ++hidden;
        }
    }
    return hidden;
}

bool ClearStep(const Match& m,Vec from,Vec to,double clearance=.38)
{
    const int count=1+int((to-from).Length()/.22);
    for (int k=1;k<=count;++k)
        if (!FreePost(m,from+(to-from)*(double(k)/count),clearance)) return false;
    return true;
}

// The metre grid gets us to the tree. The last stride can still clip
// its corner between samples, even with a clear destination behind it.
bool ApproachPost(const Match& m,Vec here,Vec& goal)
{
    const Vec gap=goal-here;
    if (gap.FlatSq()<=Square(.06)) return true;
    const Vec forward=Towards(gap);
    if (ClearGround(m.land,here+forward*.045,.24))
        return gap.FlatSq()<=Square(.26) || ClearStep(m,here,goal,.24);
    // Check both legs of a short sidestep before moving the soldier.
    for (double offset:{-.28,.28,-.52,.52})
    {
        const Vec via=here+forward.Right()*offset;
        if (!ClearStep(m,here,via,.24) || !ClearStep(m,via,goal,.24)) continue;
        goal=via;
        return true;
    }
    return false;
}
}

bool Squad::FindPost(int id,Vec origin,Vec avoid)
{
    auto& mate=defenders[id];
    auto& post=mate.post;
    const auto& land=match.land;
    const bool scout=match.state.feet[id].specialty==Specialty::Scout && !match.state.air.Spent();
    const double sector=mate.sector;
    const bool lookout=scout && !mate.ordered && !match.state.Fighting() &&
        std::abs(sector-TrailX)<40.;
    // The scout can use the woods between the original approach and the
    // return trail. A hold order, in contrast, is a local search only.
    const Vec search=lookout ? Route((sector+TrailX)*.5,5.) : origin;
    const double radius=mate.ordered?3.8:lookout?18.+.5*std::abs(sector-TrailX):12.;
    double best=-1.e6;
    land.Nearby(search,radius+2.,[&](int index,const Prop& prop) {
        if (!prop.Solid() || prop.height<1.04) return;
        const double at=RoadAt(prop.base);
        if (lookout && (at>sector+36. || at<sector-15. ||
            std::abs(prop.base.y-Bend(prop.base.x))>17.)) return;
        const auto lane=[&](double distance) { return land.Ground(Lane(std::max(StartRoad,at-distance))); };
        const std::array<Vec,4> watch={lane(scout?36.:16.),lane(scout?49.:23.),
            lane(scout?63.:30.),lane(scout?79.:39.)};
        const Vec focus=watch[scout?2:1];
        const Vec forward=Towards(focus-prop.base), side=forward.Right();
        // Start just behind the trunk or rock. Use the actual shape for
        // the near face, including the rotation of the obstacle.
        const Vec base=prop.base+Vec{0,0,.68};
        const auto hit=land.Trace(base-forward*(1.6*prop.radius+.1),base);
        if (hit.index!=index) return;
        const Vec p=land.Ground(hit.point-forward*.52);
        if ((p-search).FlatSq()>Square(radius) || (p-avoid).FlatSq()<Square(3.6) ||
            (!mate.ordered && ShoulderDistance(p.x,p.y)<4.4) || !FreePost(match,p)) return;
        // Keep clear of the other ambush and its blast area.
        if (lookout && ((p-match.war.units[FirstGun].p).FlatSq()<Square(8.) ||
            (p-match.war.units[0].p).FlatSq()<Square(8.))) return;
        int covered=0;
        for (double d:{19.,30.,43.,56.}) covered+=Protection(land,p,lane(d),index);
        if (covered<18) return;
        const double home=(lookout?.15:.34)*(p-origin).Length()+.28*std::abs(at-sector);
        // The scout will have to run towards the forest cut after calling.
        // Don't choose the opposite bank for a marginally better view.
        const double exitCost=lookout && p.y<Bend(p.x)?28.:0.;
        const double score=1.65*covered-home-exitCost;
        if (score+25.<best) return;
        const Vec along=Direction(prop.yaw);
        const double width=prop.radius*(std::abs(side.Dot(along))+std::abs(side.Dot(along.Right())));
        for (double sign:{-1.,1.})
        {
            for (double extra:{.09,.32,.62})
            {
                // The shoulder stays inside the edge. Only the normal
                // player lean and a small crouched step move the eye out.
                const double step=std::max(.04,width+extra-.29);
                const Vec edge=land.Ground(p+side*(step*sign));
                if (step>1.36 || (mate.ordered && (edge-origin).FlatSq()>Square(radius)) ||
                    !ClearStep(match,p,edge)) break;
                const Vec head=edge+Vec{0,0,EyeCrouch};
                if (land.Trace(head,head+side*(sign*.45)).hit) continue;
                const Vec eye=head+side*(sign*.295)-Vec{0,0,.042};
                double value=score-(scout?33.:12.)*step;
                int lines=0;
                for (const Vec point:watch)
                {
                    const Vec targetPoint=point+Vec{0,0,1.43};
                    if (land.Trace(eye,targetPoint).hit) continue;
                    if (Art::FoliageView(land,eye,targetPoint)<.42) continue;
                    ++lines;
                    value+=5.;
                    const Vec chest=edge+side*(sign*.2)+Vec{0.,0.,.72};
                    const Vec beam=targetPoint+Vec{0.,0.,1.3}-chest;
                    if (land.Trace(chest,chest+beam*(3./beam.Length())).index==index) value+=1.2;
                }
                if (!lines || value<=best) continue;
                best=value;
                mate.position=p;
                mate.watch=focus+Vec{0,0,1.43};
                post.shield=index;
                post.edge=edge;
                post.lean=sign;
            }
        }
    });
    if (lookout && post.shield>=0) mate.sector=RoadAt(mate.position);
    return post.shield>=0;
}

// Forward and strafe are ordinary player inputs. Brake early on the last
// step so the soldier settles behind the trunk, without snapping or turning
// his back to the road each time he moves between cover and its edge.
bool Squad::WorkPost(int id,Input& input,bool infantry)
{
    auto& mate=defenders[id];
    auto& post=mate.post;
    auto& s=match.state;
    auto& f=s.feet[id];
    const Vec here=match.war.units[id].p;
    if (post.shield<0 || mate.gun || f.gun>=0 || mate.plantUntil>=0 || mate.prepareMine ||
        mate.relocating) return false;
    if (match.land.objects[post.shield].broken)
    {
        Plan(id,mate.sector);
        return false;
    }
    Vec approach=mate.position;
    if (!ApproachPost(match,here,approach)) return false;
    const int now=s.Clock();
    if (f.stance!=Stance::Crouch && !f.Busy())
        match.Command(s.AtRole(id+DefenderCount),s.revision,Action::Posture,{double(Stance::Crouch)});
    // A rifle won't hurt the armor. Stay screened until the tank reaches
    // our second mine, unless there is a dismounted target to engage.
    const bool guardTrap=match.war.health && mate.intercepting && !mate.ordered && !infantry && !f.rockets &&
        f.specialty==Specialty::Engineer && mate.laid<s.used &&
        s.mines[mate.laid].active && (s.mines[mate.laid].p-mate.trap).FlatSq()<Square(.8) &&
        reportedRoad<RoadAt(mate.trap)+3.;
    if (guardTrap || f.shock>.24 || f.radio || f.task==Task::Reload || f.bleed>0)
    {
        post.until=-1;
        post.next=now+174;
    }
    const bool scout=f.specialty==Specialty::Scout && !s.air.Spent();
    const bool close=now-reportedAt<430 && reportedRoad>=mate.sector-(f.rockets?40.:49.);
    // The radio operator checks the approach periodically. The launcher
    // and engineer listen from cover until the engine is in their sector.
    if (s.Fighting() && now>=post.next && (here-mate.position).FlatSq()<Square(.067) &&
        (scout || close || infantry || now-mate.lastSeen<370 || now>=post.next+310))
    {
        post.until=now+(scout?134:close?189:105);
        post.next=post.until+(scout?157:close?173:284);
    }
    if (now<post.until && (infantry || (mate.seen && (scout || f.rockets))) && now<post.next-25)
        post.until=std::min(post.next-25,now+132);
    const bool peek=s.Fighting() && now<post.until;
    if (peek) input.lean=post.lean;
    const Vec delta=mate.watch-here-Vec{0,0,f.EyeHeight()};
    input.yaw=Wrap(f.yaw+Clamp(Wrap(std::atan2(delta.y,delta.x)-f.yaw),-.045,.045));
    input.pitch=Approach(f.pitch,Clamp(std::atan2(delta.z,std::sqrt(delta.FlatSq())),-1.27,1.27),.026);
    const Vec front=Direction(input.yaw);
    const Vec travel=(peek?post.edge:approach)-here;
    const Vec correction=(travel-f.velocity*.12)*(f.ads>.55?11.:5.2);
    input.forward=Clamp(correction.Dot(front),-1.,1.);
    input.side=Clamp(correction.Dot(front.Right()),-1.,1.);
    mate.duty=peek?Duty::Watching:travel.FlatSq()>Square(.06)?Duty::Moving:Duty::Covering;
    return true;
}
}
