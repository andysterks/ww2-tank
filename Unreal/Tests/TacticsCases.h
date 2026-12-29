#pragma once

#include "Art/Forest.h"
#include "SquadCases.h"

namespace Patrol::Ambush::TacticsChecks
{
void RoadDiscipline()
{
    using SquadChecks::Scenario;
    // Survey a clean run, then put a mine exactly under its right track
    // and a second one in the gap between tracks on another identical run.
    // Even the last steering sample before the impact must be identical.
    Scenario clean(11,true),hit(11,true),straddle(11,true),retry(11,true,-1,1);
    for (auto* r:{&clean,&hit,&straddle,&retry}) r->ClearRoad();
    CHECK((clean.war.units[FirstGun].p-retry.war.units[FirstGun].p).Length()==0.);
    while (RoadAt(clean.tank.hull.position)<72. && clean.s.ticks<5000) clean.StepFor(1);
    CHECK(clean.s.ticks<5000);
    const Vec track=clean.tank.hull.Point({0.,TrackHalf,0.});
    const Vec belly=clean.tank.hull.position;
    hit.s.mines[0]={Surface(track.x,track.y),true,0.};
    straddle.s.mines[0]={Surface(belly.x,belly.y),true,0.};
    hit.s.used=straddle.s.used=1;
    Scenario empty(11,true);
    empty.ClearRoad();
    bool same=true;
    for (int t=0;t<clean.s.ticks;++t)
    {
        empty.StepFor(1);
        straddle.StepFor(1);
        retry.StepFor(1);
        if (hit.war.damage&TrackFault) continue;
        hit.StepFor(1);
        const auto& a=empty.match.controls[0].tank.driver;
        const auto& b=hit.match.controls[0].tank.driver;
        same&=a.throttle==b.throttle && a.brake==b.brake && a.steer==b.steer;
        same&=(empty.tank.hull.position-hit.tank.hull.position).Length()==0.;
    }
    CHECK(same && hit.match.mineStrike==1 && (hit.war.damage&TrackFault) && !hit.s.mines[0].active);
    CHECK((retry.tank.hull.position-belly).FlatSq()>Square(.15));
    straddle.StepFor(250);
    empty.StepFor(250);
    CHECK(straddle.s.mines[0].active && !straddle.war.damage &&
          (straddle.tank.hull.position-empty.tank.hull.position).Length()==0.);
    const auto line=[](Vec p) {
        const double road=RoadAt(p);
        return (p-Lane(road)).Dot(Direction(RouteHeading(road)).Right());
    };
    while (RoadAt(hit.tank.hull.position)<97. && hit.s.ticks<7000) hit.StepFor(1);
    CHECK(!(hit.war.damage&TrackFault) && hit.s.ticks<7000 && !hit.match.mineStrike);
    CHECK(std::abs(line(hit.tank.hull.position)-line(belly))>.32);
}

void EmptyGun()
{
    // No defender is alive. The fixed shield itself must be visible before
    // anyone brakes, requests fire, or spends a round on the empty site.
    for (int scenario=0;scenario<6;++scenario)
    {
        const bool wall=scenario==1;
        const bool manual=scenario==2;
        const bool leaves=scenario==3;
        const bool driving=scenario==4;
        SquadChecks::Scenario r(73,false,manual?1:driving?0:scenario==5?2:-1);
        r.ClearRoad();
        r.tank.Place(Route(12.),RouteHeading(12.));
        const int id=FirstGun+1;
        auto& gun=r.war.units[id];
        gun.hp=Stats(gun.kind).hp;
        gun.p=Route(48.,4.55);
        const Vec p=r.tank.hull.position, delta=gun.p-p;
        gun.yaw=gun.aim=std::atan2(-delta.y,-delta.x);
        const Vec screen=p+delta*.55;
        if (wall) r.land.Add(Kind::Cottage,screen.x,screen.y);
        if (leaves)
            for (double f:{.4,.48,.56,.64})
                r.land.Add(Kind::Sapling,p.x+delta.x*f,p.y+delta.y*f,0.,1.8);
        if (wall || leaves)
        {
            r.tank.hull.speed=0.;
            r.war.damage=TrackFault;
            r.war.sinceHit=0.;
            r.StepFor(324);
            CHECK(!r.squad.contacts[id].identified && !r.tank.gun.shots && gun.Up());
            continue;
        }
        r.tank.hull.speed=3.;
        Orders input;
        if (driving) input.driver={.38,0.,false};
        bool stopped=false,called=false,overrideBrake=false;
        for (int step=0;step<1250 && gun.Up();++step)
        {
            r.StepFor(1,{},input);
            if (driving) overrideBrake|=r.match.controls[r.squad.human].tank.driver.brake;
            stopped|=r.squad.tactic==Tactic::EngageGun && std::abs(r.tank.hull.speed)<.12;
            called|=r.war.mark.time>0. && (r.war.mark.point-gun.p).FlatSq()<Square(2.);
        }
        CHECK(stopped!=driving && r.s.Gunner(1)<0 && !gun.shots);
        if (driving) CHECK(called && !overrideBrake);
        if (manual) CHECK(called && !r.tank.gun.shots && gun.Up());
        else
        {
            CHECK(!gun.Up() && r.tank.gun.shots>0);
            r.StepFor(340,{},input);
            CHECK(r.squad.target<0 && r.tank.hull.speed>1.);
        }
    }
}

void FlankGun()
{
    // Only the commander's sweep covers this bearing. Keep the hull
    // stationary and give the crew no sound or damage cue to turn toward.
    for (bool commander:{false,true})
    {
        SquadChecks::Scenario r(73);
        r.ClearRoad();
        r.tank.Place(Route(12.),RouteHeading(12.));
        r.war.damage=TrackFault;
        r.war.sinceHit=0.;
        if (!commander) r.match.Kill(r.s.AtStation(2));
        auto& gun=r.war.units[FirstGun+1];
        gun.hp=Stats(gun.kind).hp;
        const Vec p=r.tank.hull.position;
        gun.p=Surface(p.x+12.,p.y+22.);
        gun.yaw=gun.aim=std::atan2(p.y-gun.p.y,p.x-gun.p.x);
        bool seen=false;
        for (int i=0;i<294;++i)
        {
            r.StepFor(1);
            seen|=r.squad.contacts[FirstGun+1].clear;
        }
        CHECK(seen==commander && !gun.shots);
    }
}

void EmptyBattery()
{
    // A sight line opens on the bend in 13. In 223 both guns are on
    // the same short stretch. Use the real forest and no operators.
    for (int seed:{13,223})
    {
        Field land;
        land.Generate();
        Sherman tank;
        Battle war;
        Match match(land,tank,war);
        Squad squad(match);
        squad.Start(seed,Squad::AllComputer);
        auto& s=match.state;
        for (int role=3;role<Capacity;++role) match.Kill(s.AtRole(role));
        if (seed==223)
            CHECK(war.units[FirstGun+1].road-war.units[FirstGun].road<11.);
        s.ready=1;
        bool stopped[GunCount]{};
        for (int i=0;i<=RoundTicks && !s.Finished();++i)
        {
            squad.Advance({});
            for (int g=0;g<GunCount;++g)
            {
                const int id=FirstGun+g;
                if (squad.target!=id || squad.tactic!=Tactic::EngageGun) continue;
                stopped[g]|=std::abs(tank.hull.speed)<.12 && squad.contacts[id].clearBore;
            }
        }
        CHECK(s.result==Result::Reached);
        for (int g=0;g<GunCount;++g) CHECK(stopped[g] && !war.units[FirstGun+g].Up());
    }
}

void Concealment()
{
    // Identical crouching target, observer and range. A gap in the collision
    // shapes can still be filled with actual leaves. Sound gives no lock.
    for (int row=0;row<4;++row)
    {
        SquadChecks::Scenario r;
        r.Alone();
        auto& man=r.war.units[0];
        r.s.feet[0].stance=Stance::Crouch;
        const Vec p=man.p;
        const Vec center=p+Vec{0.,0.,EyeCrouch*.71};
        const Vec eye=r.tank.hull.Point({1.94,-.63,1.69});
        if (row==1) r.land.Add(Kind::Bush,p.x-1.45,p.y+1.16);
        if (row==2)
        {
            r.land.Add(Kind::Bush,p.x-1.45,p.y+1.07);
            r.land.Add(Kind::Bush,p.x-3.05,p.y-1.07);
        }
        if (row==3) r.land.Add(Kind::Sapling,p.x-1.45,p.y+1.);
        CHECK(!r.land.Trace(eye,center).hit);
        auto& sight=r.squad.contacts[0];
        r.StepFor(125);
        CHECK(sight.clear==(row==0));
        if (row<2)
        {
            r.StepFor(60);
            CHECK(sight.clear && r.squad.target==0);
            continue;
        }
        CHECK(Art::FoliageView(r.land,eye,center)<.28);
        ++man.shots;
        man.flash=.5;
        r.StepFor(225);
        CHECK(sight.fired>=0 && sight.seen<0 && !sight.identified && r.squad.target<0);
        CHECK(!r.tank.gun.shots && r.war.mg.rounds==RoofGun::BeltSize);
        for (auto& plant:r.land.objects) plant.broken=true;
        CHECK(Art::FoliageView(r.land,eye,center)>.98);
        r.StepFor(143);
        CHECK(sight.clear && r.squad.target==0);
        const Vec old=sight.point;
        for (auto& plant:r.land.objects) plant.broken=false;
        man.p=Surface(p.x+.04,p.y);
        r.StepFor(30);
        CHECK(!sight.clear && (sight.point-old).Length()<.001 && sight.velocity.Length()<.001);
    }
}

void PassBehindCover()
{
    // A sound report should move the last defender off a stale ambush,
    // without aiming or firing through the obstruction. A living player's
    // explicit order stays in force until that player dies.
    for (int ordered=0;ordered<2;++ordered)
    {
        SquadChecks::Scenario r(2);
        r.s.ready=1;
        r.StepFor(1);
        r.match.Kill(r.s.AtRole(5));
        auto& bot=r.squad.defenders[1];
        auto& man=r.war.units[1];
        const Vec start=Route(78.,6.);
        man.p=start;
        r.war.units[0].p=Route(36.,5.);
        bot.ordered=ordered!=0;
        bot.sector=78.;
        bot.order=bot.position=start;
        bot.plantUntil=-1;
        r.tank.Place(Lane(96.),RouteHeading(96.));
        r.tank.hull.speed=3.;
        const Vec middle=(start+r.tank.hull.position)*.5;
        r.land.Add(Kind::Cottage,middle.x,middle.y);
        CHECK(r.land.Trace(start+Vec{0.,0.,1.7},r.tank.hull.Point({0.,0.,1.43})).hit);
        r.StepFor(34);
        CHECK(!bot.seen && bot.intercepting==!ordered);
        r.match.Kill(r.squad.human);
        r.StepFor(35);
        CHECK(bot.intercepting && !bot.ordered && bot.sector>SecondGate && !bot.seen);
        CHECK(bot.gun && bot.GunIndex()==1 && !man.shots);
        r.StepFor(280);
        CHECK(man.Up() && (man.p-start).FlatSq()>Square(5.) && !man.shots);
    }
}

void BypassedGun()
{
    SquadChecks::Scenario r;
    auto& bot=r.squad.defenders[1];
    auto& man=r.war.units[1];
    auto& gun=r.war.units[FirstGun];
    man.p=r.war.units[0].p;
    r.war.units[0].p=Route(30.,6.);
    r.match.Kill(r.s.AtRole(5));
    r.s.ready=1;
    bot.position=man.p;
    bot.sector=gun.road;
    bot.plantUntil=-1;
    bot.gun=true;
    r.StepFor(141);
    CHECK(r.s.Gunner(0)==1 && !r.s.feet[1].Busy());
    r.match.Kill(r.squad.human);
    r.tank.Place(Lane(gun.road+16.),RouteHeading(gun.road+16.));
    r.tank.hull.speed=3.;
    r.StepFor(25);
    CHECK(bot.intercepting && r.s.feet[1].task==Task::Leave);
    r.StepFor(250);
    CHECK(r.s.Gunner(0)<0 && r.s.feet[1].gun<0 && bot.GunIndex()==1);
    CHECK((man.p-gun.p).FlatSq()>Square(3.) && gun.Up());
}

void LastReport()
{
    // Near the last bend a straggler cannot catch a tank on the straight.
    // The known checkpoint is a better rendezvous than an empty firing post.
    // A quiet tank behind the same cover must not reveal its progress.
    for (int moving=0;moving<2;++moving)
    {
        SquadChecks::Scenario r(8,false,-2);
        r.s.ready=1;
        r.StepFor(1);
        r.match.Kill(r.s.AtRole(5));
        r.match.Kill(r.squad.human);
        auto& bot=r.squad.defenders[1];
        auto& man=r.war.units[1];
        bot.sector=234.;
        man.p=bot.position=Route(234.,4.);
        r.tank.Place(Lane(273.),RouteHeading(273.));
        r.tank.hull.speed=moving?4.:0.;
        const Vec middle=(man.p+r.tank.hull.position)*.5;
        r.land.Add(Kind::Cottage,middle.x,middle.y);
        r.StepFor(9);
        CHECK(!bot.seen && !man.shots);
        CHECK(moving ? bot.intercepting && bot.sector>FinishRoad-10. :
            !bot.intercepting && bot.sector==234.);
    }
}

void LostLeader()
{
    // An F1 order away from the road outlasts the sound of the passing
    // engine. The leader dies after the last report is over 30 seconds old.
    SquadChecks::Scenario r(11,true);
    // Isolate the stale engine report from the crew stopping to engage
    // an otherwise unoccupied gun on the approach.
    for (int g=0;g<GunCount;++g) r.war.units[FirstGun+g].hp=0;
    r.squad.SkipBriefing();
    const int id=r.squad.Order(Directive::Cover,Route(94.,19.));
    CHECK(id==2);
    r.war.units[0].p=Route(53.,-23.);
    r.s.feet[0].stance=Stance::Prone;
    r.StepFor(DeployTicks+8850);
    const Vec post=r.war.units[2].p;
    const auto& bot=r.squad.defenders[2];
    CHECK(bot.ordered && !bot.seen && r.s.people[r.squad.human].Alive());
    CHECK(RoadAt(r.tank.hull.position)>bot.sector+50.);
    r.match.Kill(r.squad.human);
    r.StepFor(202);
    CHECK(!bot.ordered && bot.intercepting && bot.sector>SecondGate);
    CHECK((r.war.units[2].p-post).FlatSq()>Square(3.) && !r.war.units[2].shots);
}

void FirstPositions()
{
    // Test the actual stopped player capsule, not the ideal waypoint.
    // A pole off to the side and a distant hill must not count as cover.
    for (int seed:{2,8,11,18,25,31})
    {
        SquadChecks::Scenario r(seed,true);
        auto& s=r.s;
        r.squad.SkipBriefing();
        r.StepFor(DeployTicks);
        bool stopped[3]{},looked=false,radioHidden=false,locked=false;
        for (int tick=0;tick<2000 && !s.Finished();++tick)
        {
            const auto& scout=s.feet[2];
            if (!s.air.Spent())
            {
                looked|=std::abs(scout.lean)>.2 && scout.Optics();
                locked|=r.squad.target==2;
                if (scout.radio>.81 && std::abs(scout.lean)<.015 &&
                    (r.war.units[2].p-r.squad.defenders[2].position).FlatSq()<Square(.11)) radioHidden=true;
            }
            for (int id:{1,2})
            {
                const auto& mate=r.squad.defenders[id];
                const auto& f=s.feet[id];
                const Vec p=r.war.units[id].p;
                if (stopped[id] || mate.duty!=Duty::Covering || f.velocity.Length()>.11) continue;
                stopped[id]=true;
                CHECK((p-mate.position).FlatSq()<Square(.13) && f.stance==Stance::Crouch);
                const int shield=mate.post.shield;
                CHECK(shield>=0 && r.land.objects[shield].Solid());
                int blocked=0;
                for (double distance:{19.,30.,42.,55.})
                {
                    const Vec lane=Lane(mate.sector-distance);
                    const Vec side=Direction(std::atan2(lane.y-p.y,lane.x-p.x)).Right();
                    for (double z:{1.65,2.9}) for (double offset:{-.19,0.,.19})
                    {
                        const Vec point=p+side*offset+Vec{0,0,offset==0.?f.EyeHeight()+.07:.76};
                        const auto hit=r.land.Trace(point,lane+Vec{0,0,z});
                        blocked+=hit.index==shield && (hit.point-p).FlatSq()<Square(3.);
                    }
                }
                CHECK(blocked>=16);
            }
            if (stopped[1] && stopped[2] && s.air.Spent()) break;
            r.StepFor(1);
        }
        CHECK(stopped[1] && stopped[2]);
        CHECK(looked && radioHidden && s.air.Spent() && !locked);
    }
    // A scout under fire should abandon the peek rather than freeze at
    // the exposed edge with binoculars raised.
    SquadChecks::Scenario underFire(8,true);
    underFire.squad.SkipBriefing();
    underFire.StepFor(DeployTicks+26);
    auto& foot=underFire.s.feet[2];
    const auto& scout=underFire.squad.defenders[2];
    CHECK(std::abs(foot.lean)>.2 && !foot.radio);
    foot.shock=.77;
    underFire.StepFor(80);
    CHECK(std::abs(foot.lean)<.01 && scout.duty==Duty::Covering);
    CHECK((underFire.war.units[2].p-scout.position).FlatSq()<Square(.09));
}

void ReachTree()
{
    // On this approach the launcher caught the corner of the trunk and
    // kept walking in place until the Sherman passed him 38 seconds later.
    SquadChecks::Scenario r(92763,true,-2);
    r.squad.SkipBriefing();
    const auto& mate=r.squad.defenders[1];
    const auto& otto=r.war.units[1];
    const Vec goal=mate.position;
    const int tree=mate.post.shield;
    // The loaded launcher now arrives later than the rifleman.
    r.StepFor(DeployTicks+700);
    CHECK(tree>=0 && mate.post.shield==tree && (otto.p-goal).FlatSq()<Square(.08));
    CHECK(mate.duty==Duty::Covering && !otto.shots && r.s.feet[1].stance==Stance::Crouch);
    while (!r.s.Finished() && r.s.ticks<3800 && !otto.shots) r.StepFor(1);
    CHECK(otto.Up() && otto.shots>0);
}

void SecondAmbush()
{
    // Regression for an engineer stranded at the bend after losing the
    // human launcher. Run the ordinary forest, movement and equipment.
    // In one run the track hits the new trap. In the other the
    // engineer still gets into position but the Sherman passes it.
    for (int seed:{1,6})
    {
        SquadChecks::Scenario r(seed,true);
        r.squad.SkipBriefing();
        r.StepFor(DeployTicks+1550);
        CHECK(r.s.Fighting() && r.s.used==1 && r.war.units[1].Up());
        r.match.Kill(r.squad.human);
        bool crossed=false,planted=false;
        while (!r.s.Finished() && r.s.ticks<13500)
        {
            r.StepFor(1);
            const auto& mate=r.squad.defenders[1];
            const double road=RoadAt(r.tank.hull.position);
            crossed|=mate.intercepting && road<260. && RoadAt(r.war.units[1].p)>280.;
            const auto& trap=r.s.mines[1];
            if (!planted && trap.active)
            {
                CHECK(crossed && r.s.used==2 && RoadAt(trap.p)>road+25.);
                planted=true;
            }
            if (planted && (!trap.active || road>RoadAt(trap.p)+6.)) break;
        }
        CHECK(crossed && planted);
        if (seed==1)
            CHECK(!r.s.mines[1].active && r.match.mineStrike && (r.war.damage&TrackFault));
        else
            CHECK(r.s.mines[1].active && RoadAt(r.tank.hull.position)>RoadAt(r.s.mines[1].p)+6.);
    }
}

void Run()
{
    RoadDiscipline();
    EmptyGun();
    FlankGun();
    EmptyBattery();
    Concealment();
    PassBehindCover();
    BypassedGun();
    LastReport();
    LostLeader();
    FirstPositions();
    ReachTree();
    SecondAmbush();
}
}
