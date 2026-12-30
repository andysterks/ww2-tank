#pragma once

#include "Art/FinalReplay.h"
#include "Art/TurretFlight.h"

namespace TurretImpactChecks
{
using namespace Patrol;

static Wear History(Unit type,bool release=true)
{
    for (int i=0;i<200;++i)
    {
        Wear marks;
        marks.Record({(i%100-50)*.01,(i/100-25)*.01,.52},ScarType::Breach,true);
        if ((TurretPath::Select(type,marks)!=0)==release) return marks;
    }
    CHECK(false);
    return {};
}

static Vec Drop(const Field& world,const TurretPath& flight)
{
    return world.Ground(flight.At(flight.landing+.18).Point({.08,0.,.425}));
}

// Exercise the real room, including the dismount, the last survivor,
// roster, dropped launcher, fresh snapshots and the actual replay director.
static void Survivor(int victim)
{
    Ambush::Checks::Run run;
    run.Start();
    auto& b=run.war;
    auto& t=run.tank;
    auto& s=run.s;
    auto& land=run.world;
    run.game.Command(0,s.revision,Action::Dismount);
    run.Tick(165);
    CHECK(s.people[0].OnFoot() && s.people[1].Defender());
    t.Place(Route(62.),RouteHeading(62.));
    const auto marks=History(Unit::Sherman);
    TurretPath path;
    path.Prepare(Unit::Sherman,marks,land,TurretPath::Mount(t),TurretPath::Release);
    CHECK(path.seed==2734368411u && path.landing>4.);
    const Vec drop=Drop(land,path);
    auto& person=b.units[3];
    auto& infantry=b.units[0];
    s.feet[3].support=Ambush::Support::Ground;
    s.feet[3].stance=Ambush::Stance::Stand;
    person.p=victim==0?drop:Route(50.);
    infantry.p=victim==1?drop:Route(79.);
    auto recording=std::make_unique<Art::FinalReplay>();
    for (int i=0;i<100;++i)
    {
        run.Tick(1);
        recording->Observe(s.ticks*Step,t,b,&s,land.crater);
    }
    b.health=0;
    b.wear=victim==3?History(Unit::Sherman,false):marks;
    if (victim==3) person.p=drop;
    if (victim==4) s.feet[0].stance=Ambush::Stance::Prone;
    if (victim==4 || victim==5) infantry.p=drop;
    for (int i=0;i<810 && !s.Finished();++i)
    {
        run.Tick(1);
        if (i==302)
        {
            if (victim!=3)
            {
                CHECK(b.wrecks[0].flight && b.wrecks[0].ticks==302);
                auto bytes=run.SnapshotTest(1);
                Ambush::Frame f;
                int slot=-1;
                CHECK(f.Decode(bytes,slot) && f.scene.battle.wrecks[0].ticks==302);
                bytes.pop_back();
                CHECK(!f.Decode(bytes,slot));
            }
            else CHECK(!b.wrecks[0].flight);
            // Moving away while the steel is in flight wins the race.
            if (victim==5) infantry.p=Route(79.);
        }
        recording->Observe(s.ticks*Step,t,b,&s,land.crater);
    }
    CHECK(s.Valid(1) && s.people[0].dead==(victim==0) && s.people[1].dead==(victim==1 || victim==4));
    CHECK(s.Finished()==(victim==0));
    if (victim==0)
    {
        CHECK(s.result==Ambush::Result::Destroyed && person.fallen[0].cause==Fall::Crushed);
        CHECK(!person.hp && !s.feet[3].bleed && !s.feet[3].down);
        CHECK(b.wrecks[0].ticks>395 && b.wrecks[0].ticks<413);
        Field stage;
        CHECK(recording->Begin(stage,land));
        CHECK(recording->Story().ejected && recording->Story().crushed==3 && recording->Story().subject==-1);
    }
    else if (victim==1 || victim==4)
    {
        CHECK(infantry.fallen[0].cause==Fall::Crushed && !infantry.members);
        CHECK(s.launcher.rounds>0 && !s.feet[0].rockets && !s.feet[0].down);
        CHECK(!s.feet[0].bleed && s.Fighting());
    }
    else
    {
        CHECK(person.Up() && infantry.Up());
        // Touching the same shape after it comes to rest is harmless.
        infantry.p=drop;
        run.Tick(15);
        CHECK(infantry.Up() && !s.people[1].dead);
    }
    run.SnapshotTest(0);
}

static void PatrolCrew()
{
    Field world;
    world.Generate();
    Battle b;
    Sherman t;
    b.Start(world,t,Mission::Patrol);
    b.outcome=Outcome::Fighting;
    auto& panzer=b.units[0];
    panzer.p=Route(62.);
    panzer.hp=0;
    panzer.wear=History(panzer.kind);
    TurretPath flight;
    flight.Prepare(panzer.kind,panzer.wear,world,TurretPath::Mount(panzer),TurretPath::Release);
    const Vec drop=Drop(world,flight);
    // Put the same cupola under the falling turret twice. A buttoned-up
    // commander is protected. Someone standing in the hatch is exposed.
    for (bool open:{false,true})
    {
        auto scene=std::make_unique<Battle>(b);
        Sherman mount;
        scene->hatch=open?1.:0.;
        scene->hatchOpen=open;
        const Vec impact=flight.At(flight.landing-.30).Point({.08,0.,.425});
        mount.Place(world.Ground(impact));
        const auto off=scene->CommanderEye(mount)-mount.hull.position;
        mount.Place(world.Ground(impact-off));
        for (int tick=0;tick<=770;++tick) scene->StepWrecks(world,mount);
        CHECK(scene->commanderAlive!=open);
    }
    t.Place(drop+Vec{0.,2.12,0.});
    b.damage=TrackFault;
    b.mechanic=1;
    b.servicePoint=drop;
    for (int tick=0;tick<=770;++tick) b.StepWrecks(world,t);
    CHECK(b.DriverLost() && !b.mechanic && b.commanderAlive);
    CHECK(b.driverLoss.cause==Fall::Crushed && b.driverLoss.crouching && !b.driverLoss.tube && !b.wrecks[1].flight);
    b.Service(world,t);
    CHECK(!b.mechanic);
    Snapshot snap{{},201,t.hull,t.gun,b};
    auto bytes=snap.Encode(0);
    Snapshot after;
    int slot=-1;
    CHECK(!bytes.empty() && after.Decode(bytes,slot) && after.battle.DriverLost());
    CHECK(after.Encode(0)==bytes);
    b.Start(world,t,Mission::Patrol);
    CHECK(!b.DriverLost() && !b.wrecks[1].flight && b.wrecks[1].ticks<0);
}

static void Run()
{
    for (int victim=0;victim<6;++victim) Survivor(victim);
    PatrolCrew();
    // Touch the casting or swinging gun, not merely a nearby point within
    // the turret's broad-phase radius. A parked or attached turret is safe.
    Field land;
    Vec impulse;
    for (Unit type:{Unit::Sherman,Unit::Panzer,Unit::Panther,Unit::Tiger,Unit::Luchs})
    {
        TurretPath path;
        path.Prepare(type,History(type),land,{land.Ground({})+Vec{0,0,2.}},TurretPath::Release);
        const double age=TurretPath::Release+.74;
        auto pose=path.At(age);
        const auto& shape=TurretSteel::For(type);
        const auto& face=shape.triangles.front();
        const Vec hit=pose.Point((face.a.Get()+face.b.Get()+face.c.Get())*(1./3.));
        const TurretPath::Box contact{hit,Direction(.4),{.06,.06,.06}};
        CHECK(path.Strikes(type,age,contact,impulse) && impulse.Length()>.006);
        auto muzzle=Vec{};
        for (const auto& triangle:shape.triangles)
            if (triangle.a.x>muzzle.x) muzzle=triangle.a.Get();
        CHECK(muzzle.x>1.7);
        CHECK(path.Strikes(type,age,{pose.Point(muzzle),Direction(-.7),{.04,.04,.04}},impulse));
        CHECK(!path.Strikes(type,age,{pose.Point(muzzle+Vec{0.,.54,0.}),Direction(-.7),{.04,.04,.04}},impulse));
        CHECK(!path.Strikes(type,age,{pose.Point({0.,2.5,.25}),Direction(.4),{.15,.15,.15}},impulse));
        CHECK(!path.Strikes(type,TurretPath::Release-.1,contact,impulse));
        CHECK(!path.Strikes(type,path.End()+.1,contact,impulse));
    }
}
}
