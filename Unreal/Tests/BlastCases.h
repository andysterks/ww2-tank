#pragma once
#include "Art/BlastArmor.h"
#include "Art/FinalReplay.h"

namespace BlastChecks
{
using namespace Patrol;
using namespace Patrol::Ambush;
using Art::BlastArmor;
using Art::Part;

static void Drop(Vec target,int health,int panel,bool torn,double traverse=0.)
{
    Checks::Run r(6);
    r.Start();
    r.tank.Place(Lane(62.),RouteHeading(62.));
    r.tank.gun.bearing=traverse;
    r.war.health=std::max(health,1);
    auto& s=r.s;
    s.ticks=DiveTicks-2;
    s.air={r.world.Ground(r.tank.hull.Point(target)),0,r.tank.hull.yaw};
    r.Tick(1);
    CHECK(!BlastArmor::From(r.war.wear,false,traverse).Bent());
    CHECK(!r.world.crater.active && r.war.health==std::max(health,1));
    Art::FinalReplay film;
    if (torn) for (int n=0;n<120;++n) film.Observe(n/30.,r.tank,r.war,&s,r.world.crater);
    if (!health) r.war.health=0; // An earlier hit has already destroyed the tank.
    r.Tick(1);
    const bool lost=!r.war.health;
    const auto hit=BlastArmor::From(r.war.wear,lost,traverse);
    if (!r.world.crater.active || hit.panel!=panel || hit.Torn()!=torn)
        std::printf("Impact at %.2f %.2f: hp %d, panel %d, crown %d, pit %d\n",
            target.x,target.y,r.war.health,hit.panel,hit.crown,int(r.world.crater.active));
    CHECK(r.world.crater.active && hit.panel==panel && hit.Torn()==torn);
    CHECK(torn ? lost && s.Finished() : !hit.Torn());
    if (torn)
    {
        const auto p=hit.InQuarter({1.427,-.858,0.})-Vec{RingX,0.,0.};
        const auto direction=Direction(traverse+2.*Pi*hit.crown/BlastArmor::Sectors);
        CHECK(direction.Dot(Art::Unit(p))>.92);
        CHECK(Art::Damage(Unit::Sherman,r.war.wear,false,true).surface.vertices.empty());
        CHECK(Art::Damage(Unit::Sherman,r.war.wear,true,true).surface.vertices.empty());

        // Every direction gets a clear approach on the torn side. The
        // recorded strike is the first frame with a crater and a breach.
        film.Record({EventType::Blast,r.world.crater.center,MaxEnemies,0.,int(Burst::AirBomb)});
        film.Observe(4.,r.tank,r.war,&s,r.world.crater);
        Field stage;
        Art::FinalReplay::Picture picture;
        CHECK(film.Begin(stage,r.world) && film.Story().strike);
        CHECK(film.Advance(2.8,stage,picture).empty() && !stage.crater.active);
        CHECK(!BlastArmor::From(picture.battle.wear,!picture.battle.health,traverse).Bent());
        CHECK(film.Advance(.2,stage,picture).size()==1 && stage.crater.active);
        CHECK(BlastArmor::From(picture.battle.wear,!picture.battle.health,traverse)==hit);
        film.Advance(6.3,stage,picture);
        const auto view=film.Camera(picture,stage);
        const auto eye=view.eye-view.focus;
        CHECK(film.Playing() && film.Progress()>.94 && view.eye.z>stage.Elevation(view.eye));
        CHECK(eye.Dot(Direction(picture.hull.yaw).Right())*hit.Side()>2.);
        CHECK(eye.Dot(Direction(picture.hull.yaw))*(hit.Front()?1.:-1.)>.8);
        CHECK((view.focus-picture.hull.Point(hit.InQuarter({1.29,-.76,1.67}))).Length()<.25);
        film.Advance(.5,stage,picture);
        CHECK(!film.Playing() && film.Begin(stage,r.world) && !stage.crater.active);
        CHECK(r.world.crater.active && r.war.health==0);
    }
    else if (panel>=0 && !lost)
    {
        CHECK(!BlastArmor::From(r.war.wear,true,traverse).Torn()); // Later rocket
        CHECK(!Art::Damage(Unit::Sherman,r.war.wear,false,false).surface.vertices.empty());
        CHECK(!(r.war.damage&TrackFault));
        auto more=r.war.wear;
        more.Record({.11,-1.28,.28},ScarType::Track,false);
        for (int i=0;i<Wear::Capacity*2;++i)
            more.Record({.24*i,1.24,.70},ScarType::Breach,false);
        CHECK(more.TrackSide()==-1 && more.Pierced());
        CHECK(BlastArmor::From(more,true,traverse)==hit);
        more.Record({.11,1.28,.28},ScarType::Track,false);
        CHECK(more.TrackSide()==1 && BlastArmor::From(more,false,traverse)==hit);
        if (target.FlatSq()<Square(1.8)) CHECK(r.war.health==MaxHealth-49);
    }
    else if (target.FlatSq()>Square(10.)) CHECK(r.war.health==health && !r.war.wear.count);
    for (int slot:{0,1})
    {
        Frame copy;
        int who=-1;
        CHECK(copy.Decode(r.SnapshotTest(slot),who));
        const auto& scene=copy.scene;
        CHECK(BlastArmor::From(scene.battle.wear,!scene.battle.health,scene.gun.bearing)==hit);
    }
    r.game.Init(362);
    CHECK(!BlastArmor::From(r.war.wear,false,traverse).Bent());
}

static void Run()
{
    Drop({1.28,-.84,0.},30,0,true);
    Drop({1.28,.84,0.},30,1,true,1.8);
    Drop({-1.22,-.81,0.},30,2,true,-1.58);
    Drop({-1.67,.45,0.},30,3,true,Pi*.9);
    Drop({1.28,-.84,0.},MaxHealth,0,false);
    Drop({1.09,2.4,0.},MaxHealth,1,false);
    Drop({1.23,2.2,0.},10,1,false); // Close, fatal, outside the plate
    Drop({3.31,-.6,0.},10,0,false);
    Drop({2.,-5.,0.},MaxHealth,-1,false);
    Drop({0.,12.,0.},MaxHealth,-1,false);
    // A wreck that was already burning before the plane arrived stays intact.
    Drop({1.28,-.84,0.},0,-1,false);
    size_t total=0;
    for (auto part:{Part::Body,Part::Turret})
    {
        const auto painted=Art::MakePart(part);
        const bool hull=part==Part::Body;
        for (int i=0;i<(hull?BlastArmor::Quarters:BlastArmor::Sectors);++i)
        {
            if (hull)
            {
                auto folded=painted;
                Art::BuckleGuard(folded,i);
                CHECK(Valid(folded) && folded.indices.size()>painted.indices.size());
                Art::BurnFinish(folded,part);
                CHECK(Valid(folded) && folded.indices.size()>painted.indices.size());
            }
            auto model=painted;
            Art::BurnFinish(model,part);
            Art::TearCasting(model,part,i);
            CHECK(Valid(model));
            CHECK(model.indices.size()<300000);
            total+=model.indices.size()/3;
            if (hull)
            {
                // Look straight down into the gap. The pipes are below
                // the plate, and the opposite half must retain its deck.
                const auto roof=[&](double side)
                {
                    int count=0;
                    for (const auto& v:model.vertices)
                    {
                        const auto p=BlastArmor{i}.InQuarter(v.Point());
                        if ((p-Vec{1.47,side,0.}).FlatSq()<Square(.237) && p.z>1.57) ++count;
                    }
                    return count;
                };
                CHECK(!roof(-.844) && roof(.844)>0);
            }
        }
    }
    std::printf("Stuka armor: %zu triangles across all cached ruptures.\n",total);
}
}
