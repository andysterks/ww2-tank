#pragma once
#include "Art/FinalReplay.h"
#include "Art/Cookoff.h"

namespace ReplayChecks
{
using namespace Patrol;
using Film=Art::FinalReplay;
using Result=Ambush::Result;

static void Run()
{
    Field world,stage;
    world.Generate();
    Sherman tank;
    Battle war;
    war.Start(world,tank,Mission::Ambush);
    war.outcome=Outcome::Fighting;
    war.count=Ambush::Capacity;
    auto& shooter=war.units[0];
    shooter.kind=Unit::Rocket;
    shooter.hp=100;
    shooter.members=1;
    shooter.p=Ambush::Lane(85.);
    shooter.aim=Pi;
    Ambush::State raid;
    raid.active=true;
    raid.people[0]={0,0};
    raid.people[1]={3,-1};
    Film film;
    Film::Picture picture;
    for (int frame=0;frame<=900;++frame)
    {
        const double t=frame*.01;
        raid.ticks=frame;
        tank.Place(Ambush::Lane(20.+t*4.),0.);
        if (frame==652) { film.Record({EventType::Crack,world.objects[2].base,2}); world.objects[2].broken=true; }
        if (frame==852) film.Record({EventType::EnemyShot,shooter.Muzzle(),0});
        if (frame==898) film.Record({EventType::SmallArms,shooter.p,1});
        if (frame==900)
        {
            film.Record({EventType::Blast,tank.hull.position,0,0.,int(Burst::Armor)});
            war.health=0;
            raid.result=Result::Destroyed;
            war.outcome=Outcome::Lost;
        }
        film.Observe(t,tank,war,&raid,world.crater);
        if (frame<900) CHECK(!film.Available());
    }
    CHECK(film.Available() && film.Pending() && !film.Playing());
    CHECK(film.Count()<=256 && film.Count()>100);
    CHECK(film.Begin(stage,world));
    CHECK(!film.Pending() && film.Playing() && !film.Begin(stage,world));
    CHECK(film.Story().shooter==0 && std::abs(film.Story().fire-8.52)<.001);
    CHECK(!stage.objects[2].broken && world.objects[2].broken);
    unsigned int seen=0;
    int frames=0;
    while (film.Playing() && ++frames<700)
    {
        const auto events=film.Advance(1./60.,stage,picture);
        seen+=unsigned(events.size());
        CHECK((picture.battle.health==0)==(film.Position()>=9.));
        CHECK(picture.time<=film.Position());
        const auto view=film.Camera(picture,stage);
        CHECK(view.eye.z>stage.Elevation(view.eye) && (view.eye-view.focus).Length()>.3);
        if (frames==60) CHECK(std::abs(film.Position()-5.7)<.0001);
    }
    CHECK(frames>=565 && frames<=575 && seen==4 && film.Progress()>.999);
    CHECK(std::abs(film.Position()-9.-Art::Cookoff::ReplayTail)<.0001);
    CHECK(stage.objects[2].broken);
    CHECK(film.Begin(stage,world) && !stage.objects[2].broken);
    film.Dismiss();
    CHECK(!film.Playing() && !film.Pending() && film.Available());
    CHECK(film.Advance(1.,stage,picture).empty());
    film.Reset();
    CHECK(!film.Available() && !film.Count() && !film.Begin(stage,world));

    // Single-packet join at a debrief must not invent a shot.
    film.Observe(0.,tank,war,&raid,world.crater);
    CHECK(!film.Available());
    for (const auto result:{Result::Reached,Result::Time,Result::NoCrew,Result::Destroyed})
    {
        film.Reset();
        raid.result=Result::Playing;
        war.outcome=Outcome::Fighting;
        war.health=24;
        raid.people[0]={0,0};
        for (int n=0;n<=75;++n)
        {
            if (n==75)
            {
                raid.result=result;
                war.outcome=result==Result::Reached ? Outcome::Won : Outcome::Lost;
                if (result==Result::Reached) raid.people[0].reached=true;
                if (result==Result::Destroyed)
                {
                    war.health=0;
                    film.Record({EventType::Blast,tank.hull.position,MaxEnemies,0.,int(Burst::AirBomb)});
                }
            }
            film.Observe(n/30.,tank,war,&raid,result==Result::Destroyed && n==75?Crater{tank.hull.position,true}:Crater{});
        }
        CHECK(film.Begin(stage,world));
        if (result==Result::Reached) CHECK(film.Story().finish==Film::Finish::Checkpoint);
        if (result==Result::Time) CHECK(film.Story().finish==Film::Finish::Hold);
        if (result==Result::Destroyed)
        {
            CHECK(film.Story().strike && !stage.crater.active);
            film.Advance(3.25,stage,picture);
            CHECK(!stage.crater.active);
            film.Advance(.11,stage,picture);
            CHECK(stage.crater.active && !world.crater.active);
        }
    }

    auto& runner=war.units[3];
    runner.kind=Unit::Rocket;
    runner.tanker=runner.player=true;
    for (bool arrives:{true,false})
    {
        film.Reset();
        raid.people[0]={0,-1};
        raid.result=Result::Playing;
        war.outcome=Outcome::Fighting;
        runner.hp=100;
        for (int n=0;n<=120;++n)
        {
            runner.p=Route(372.+n*.14);
            if (n==120)
            {
                raid.result=arrives?Result::Reached:Result::Destroyed;
                raid.people[0].reached=arrives;
                war.outcome=arrives?Outcome::Won:Outcome::Lost;
                if (!arrives) { runner.hp=0; raid.people[0].dead=true; }
            }
            film.Observe(n/30.,tank,war,&raid,{});
        }
        if (!arrives) film.Record({EventType::SmallArms,runner.p+Vec{0.,0.,1.},0});
        CHECK(film.Begin(stage,world));
        CHECK(film.Story().subject==3);
        CHECK(film.Story().finish==(arrives?Film::Finish::Runner:Film::Finish::Infantry));
        if (!arrives) CHECK(film.Story().gunfire && film.Story().shooter==0);
    }

    // Expiring with a survivor on the road must not cut to the old wreck.
    film.Reset();
    raid.people[0]={0,-1};
    raid.result=Result::Playing;
    runner.hp=12;
    war.health=0;
    war.outcome=Outcome::Fighting;
    for (int i=0;i<=240;++i)
    {
        runner.p=Route(370.+i*.04);
        if (i==240) { raid.result=Result::Time; war.outcome=Outcome::Lost; }
        film.Observe(i/60.,tank,war,&raid,{});
    }
    CHECK(film.Begin(stage,world) && film.Story().subject==3 && film.Story().finish==Film::Finish::Hold);
    film.Advance(.2,stage,picture);
    CHECK((film.Camera(picture,stage).focus-picture.battle.units[3].p).Length()<3.);

    // A fatal shot on an exposed commander can end a round with no
    // dismounted casualty. It should show the hatch and the shooter.
    film.Reset();
    raid.people[0]={2,2};
    raid.result=Result::Playing;
    war.health=MaxHealth;
    war.commanderAlive=true;
    war.outcome=Outcome::Fighting;
    const Vec hatch=war.CommanderEye(tank);
    for (int i=0;i<=120;++i)
    {
        if (i==120)
        {
            war.commanderAlive=false;
            raid.people[0].dead=true;
            raid.result=Result::NoCrew;
            war.outcome=Outcome::Lost;
            film.Record({EventType::CommanderLost,hatch,-1});
            film.Record({EventType::SmallArms,hatch,0});
        }
        film.Observe(i/30.,tank,war,&raid,{});
    }
    CHECK(film.Begin(stage,world) && film.Story().finish==Film::Finish::Hatch);
    CHECK(film.Story().shooter==0 && film.Story().gunfire);
    film.Advance(5.42,stage,picture);
    CHECK((film.Camera(picture,stage).focus-hatch).Length()<.4);

    // A burst, duplicate render timestamps and a clock reset cannot
    // grow the history without bound or carry shots into a new match.
    film.Reset();
    raid.result=Result::Playing;
    war.outcome=Outcome::Fighting;
    for (int i=0;i<1024;++i)
    {
        film.Record({EventType::SmallArms,hatch,0});
        film.Observe(i*.01,tank,war,&raid,{});
        film.Observe(i*.01,tank,war,&raid,{});
    }
    CHECK(film.Count()<=256 && !film.Available());
    film.Observe(.01,tank,war,&raid,{});
    CHECK(film.Count()==1);
    raid.result=Result::Time;
    film.Observe(1.2,tank,war,&raid,{});
    CHECK(film.Begin(stage,world));
    CHECK(film.Advance(3.,stage,picture).empty());

    film.Reset();
    war.Start(world,tank,Mission::Patrol);
    war.outcome=Outcome::Fighting;
    for (int n=0;n<=400;++n)
    {
        if (n==385) film.Record({EventType::Shot,tank.Muzzle()});
        if (n==400)
        {
            film.Record({EventType::Blast,war.units[0].p,-1,0.,int(Burst::Armor)});
            war.units[0].hp=0;
            war.outcome=Outcome::Won;
        }
        film.Observe(n*.01,tank,war,nullptr,{});
    }
    CHECK(film.Begin(stage,world));
    CHECK(film.Story().subject==0 && film.Story().shooter==-1);
}
}
