#pragma once

#include "Art/Forest.h"
#include "SquadCases.h"

namespace Patrol::Ambush::TacticsChecks
{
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
    r.squad.SkipBriefing();
    const int id=r.squad.Order(Directive::Cover,Route(94.,19.));
    CHECK(id==2);
    r.war.units[0].p=Route(53.,-23.);
    r.s.feet[0].stance=Stance::Prone;
    r.StepFor(DeployTicks+6850);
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
    SquadChecks::Scenario r(2,true);
    r.squad.SkipBriefing();
    r.StepFor(DeployTicks+1550);
    CHECK(r.s.Fighting() && r.s.used==1 && r.war.units[1].Up());
    r.match.Kill(r.squad.human);
    bool crossed=false,planted=false;
    while (!r.s.Finished() && r.s.ticks<11000)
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
        if (planted && !trap.active) break;
    }
    CHECK(crossed && planted && !r.s.mines[1].active && (r.war.damage&TrackFault));
}

void Run()
{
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
