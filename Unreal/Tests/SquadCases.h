#pragma once

#include "Squad/Squad.h"

namespace Patrol::Ambush::SquadChecks
{
struct Scenario
{
    Field land;
    Sherman tank;
    Battle war;
    Match match{land,tank,war};
    Squad squad{match};
    State& s=match.state;
    explicit Scenario(int seed=11,bool forest=false,int station=-1,uint32_t driverSeed=0)
    {
        if (forest) land.Generate();
        squad.Start(seed,station,driverSeed);
        CHECK(s.Valid(squad.human) && s.Briefing() && s.people[squad.human].role==(station<0?3:station));
        CHECK(s.Count(true)==3 && s.Count(false)==3);
    }
    void StepFor(int ticks,Input input={},Orders orders={})
    {
        for (int i=0;i<ticks && !s.Finished();++i) squad.Advance(input,orders);
    }
    void ClearRoad()
    {
        for (int role=3;role<Capacity;++role) match.Kill(s.AtRole(role));
        for (int g=0;g<GunCount;++g) war.units[FirstGun+g].hp=0;
        s.ready=1;
        squad.Advance({});
        CHECK(s.Fighting());
    }
    void Alone()
    {
        match.Kill(s.AtRole(4));
        match.Kill(s.AtRole(5));
        for (int g=0;g<GunCount;++g) war.units[FirstGun+g].hp=0;
        s.ready=1;
        squad.Advance({});
        CHECK(s.Fighting());
        tank.Place(Route(12.),0.);
        // Isolate observation from vehicle movement and recoil.
        war.damage=TrackFault;
        war.sinceHit=0.;
        war.wear.Record({0.,TrackHalf,.5},ScarType::Track,false);
        war.units[0].p=Surface(tank.hull.position.x+30.,tank.hull.position.y);
    }
};

void Vision()
{
    Scenario view;
    view.Alone();
    // Test losing and reacquiring the same living contact without a
    // machine-gun burst ending the observation early.
    view.war.bow.rounds=view.war.bow.spare=0;
    view.war.coax.rounds=view.war.coax.spare=0;
    auto& bot=view.squad;
    auto& enemy=view.war.units[0];
    const Vec origin=view.tank.hull.position;
    view.StepFor(125);
    CHECK(bot.target==0 && bot.contacts[0].clear);
    const auto remembered=bot.contacts[0].point;
    const int wall=view.land.Add(Kind::Cottage,origin.x+12.,origin.y);
    enemy.p=Surface(enemy.p.x,enemy.p.y+3.);
    view.StepFor(40);
    CHECK(!bot.contacts[0].clear && (bot.contacts[0].point-remembered).Length()<.001);
    view.StepFor(268);
    CHECK(bot.target==-1 && !bot.contacts[0].identified);
    CHECK(!view.tank.gun.shots && view.war.mg.rounds==RoofGun::BeltSize);
    view.land.objects[wall].broken=true;
    view.StepFor(124);
    CHECK(bot.contacts[0].clear);

    Scenario hidden;
    hidden.Alone();
    const auto& pos=hidden.war.units[0].p;
    hidden.land.Add(Kind::Bush,pos.x-1.17,pos.y,0.,1.31);
    hidden.s.feet[0].stance=Stance::Crouch;
    hidden.StepFor(345);
    CHECK(hidden.squad.target<0 && hidden.tank.gun.shots==0);
    hidden.land.objects.back().broken=true;
    hidden.s.feet[0].stance=Stance::Stand;
    Input run;
    run.forward=1.;
    run.yaw=Pi*.5;
    run.sprint=true;
    hidden.StepFor(86,run);
    CHECK(hidden.squad.target==0 && hidden.squad.contacts[0].moving);

    Scenario sound;
    sound.Alone();
    sound.land.Add(Kind::Cottage,origin.x+12.,origin.y);
    sound.war.units[0].flash=.18;
    ++sound.war.units[0].shots;
    sound.StepFor(31);
    CHECK(sound.squad.contacts[0].fired>=0 && sound.squad.target<0);
    sound.StepFor(294);
    CHECK(sound.tank.gun.shots==0 && sound.war.mg.rounds==RoofGun::BeltSize);

    // The prone collision shape extends past the tree. It must not be
    // mistaken for a clear ray to the soldier's head behind the trunk.
    Scenario trunk;
    trunk.Alone();
    auto& man=trunk.war.units[0];
    man.p=Surface(origin.x+18.,origin.y);
    const int tree=trunk.land.Add(Kind::Spruce,man.p.x-.81,man.p.y);
    trunk.s.feet[0].stance=Stance::Prone;
    trunk.s.feet[0].yaw=0.;
    man.prone=true;
    man.flash=.18;
    ++man.shots;
    trunk.StepFor(372);
    CHECK(man.prone && trunk.squad.contacts[0].fired>=0);
    CHECK(!trunk.squad.contacts[0].identified && !trunk.squad.contacts[0].evidence && trunk.squad.target<0);
    CHECK(!trunk.tank.gun.shots && trunk.war.mg.rounds==RoofGun::BeltSize);
    trunk.land.objects[tree].broken=true;
    trunk.StepFor(178);
    CHECK(trunk.squad.contacts[0].clear);
}

void Threats()
{
    // Simulate an actual incoming rocket from beside the hull while a
    // rifleman ahead keeps firing. An impact does not disclose its source.
    for (int side:{-1,1}) for (bool blocked:{false,true})
    {
        Scenario hit;
        hit.Alone();
        hit.war.damage=0;
        hit.match.Kill(hit.s.AtStation(2));
        hit.s.feet[0].kit=Kit::Rifle;
        hit.StepFor(106);
        CHECK(hit.squad.target==0 && !hit.squad.contacts[0].antiTank);
        const auto& h=hit.tank.hull;
        if (blocked) hit.land.Add(Kind::Cottage,h.position.x-7.9,h.position.y);
        auto& round=hit.war.units[1];
        round.inFlight=true;
        round.flight=.1;
        round.projectile=h.Point({-.35,side*2.03,1.14});
        round.velocity=h.Right()*(-side*110.);
        hit.StepFor(1);
        CHECK(hit.war.health<MaxHealth);
        auto& rifle=hit.war.units[0];
        rifle.flash=.24;
        ++rifle.shots;
        hit.StepFor(35);
        CHECK(blocked ? hit.squad.tactic==Tactic::Face : hit.squad.tactic==Tactic::Withdraw);
        hit.StepFor(121);
        CHECK(hit.squad.target<0 && hit.squad.contacts[0].fired>100);
        CHECK(side*h.yaw>.18 && side*Wrap(hit.tank.gun.bearing+h.yaw)>.52);
        std::printf("Impact on %s, rear %s. Speed %.2f, hull %.1f, turret %.1f.\n",
            side<0?"left":"right",blocked?"blocked":"clear",h.speed,h.yaw/Deg,(h.yaw+hit.tank.gun.bearing)/Deg);
        CHECK(blocked ? h.speed>=-.01 : h.speed<-.28);
        CHECK(hit.squad.tactic==(blocked?Tactic::Face:Tactic::Withdraw));
        hit.StepFor(200);
        CHECK(!hit.tank.gun.shots && hit.war.coax.rounds==Browning::BeltSize);
        CHECK(side*Wrap(hit.tank.gun.bearing+h.yaw)>1.19);
    }
    // Present a nearby firing rifle and a more distant, visible launcher.
    // Hiding the launcher must take away its priority.
    Scenario duel(45,false,-2);
    duel.match.Kill(duel.s.AtRole(5));
    duel.s.ready=1;
    duel.squad.Advance({});
    duel.tank.Place(Route(12.),0.);
    duel.war.damage=TrackFault;
    duel.war.sinceHit=0.;
    const auto p=duel.tank.hull.position;
    duel.war.units[0].p=Surface(p.x+15.,p.y-4.);
    duel.s.feet[0].kit=Kit::Rifle;
    for (int tick=0;tick<140;++tick)
    {
        auto& launcher=duel.s.feet[1];
        launcher.stance=Stance::Stand;
        launcher.kit=Kit::Launcher;
        duel.war.units[1].p=Surface(p.x+37.,p.y+7.);
        if (tick%40==0) { ++duel.war.units[0].shots; duel.war.units[0].flash=.19; }
        duel.squad.Advance({});
    }
    CHECK(duel.squad.contacts[0].clear && duel.squad.contacts[1].clear);
    CHECK(duel.squad.target==1 && duel.squad.contacts[1].antiTank);
    duel.land.Add(Kind::Cottage,p.x+24.,p.y+5.);
    duel.StepFor(20);
    CHECK(!duel.squad.contacts[1].clear && duel.squad.target==0);
}

void ArmorAndCrew()
{
    Scenario side;
    side.Alone();
    side.war.damage=0;
    const Vec p=side.tank.hull.position;
    side.war.units[0].p=Surface(p.x+21.,p.y+16.);
    const double before=std::abs(Wrap(std::atan2(16.,21.)-side.tank.hull.yaw));
    side.StepFor(205);
    CHECK(side.squad.target==0);
    CHECK(side.squad.tactic==Tactic::Face);
    CHECK(std::abs(Wrap(std::atan2(16.,21.)-side.tank.hull.yaw))<before-.14);
    side.tank.gun.reload=LoadSeconds;
    side.war.units[0].flash=.18;
    ++side.war.units[0].shots;
    side.StepFor(145);
    CHECK(side.squad.tactic==Tactic::Withdraw && side.tank.hull.speed<-.25);
    const Vec threat=side.war.units[0].p-side.tank.hull.position;
    CHECK(side.tank.hull.Forward().Dot(threat)>threat.Length()*.78);

    Scenario repair;
    repair.Alone();
    repair.match.Kill(repair.squad.human);
    for (int i=0;i<850 && repair.s.feet[3].task!=Task::Repair;++i) repair.StepFor(1);
    CHECK(repair.s.AtStation(0)<0 && (repair.war.damage&TrackFault));
    CHECK(repair.s.people[0].OnFoot() && repair.s.feet[3].task==Task::Repair);
    repair.StepFor(495);
    CHECK(repair.war.damage&TrackFault);
    repair.StepFor(320);
    CHECK(!(repair.war.damage&TrackFault) && repair.s.Can(0,0));
    repair.StepFor(15000);
    CHECK(repair.s.result==Result::Reached && repair.s.Arrivals()==3);

    Scenario transfer;
    transfer.Alone();
    transfer.war.damage=0;
    transfer.match.Kill(transfer.squad.human);
    transfer.match.Kill(0);
    transfer.StepFor(215);
    CHECK(transfer.s.Blocked(0) && transfer.s.AtStation(0)<0);
    transfer.StepFor(500);
    CHECK(transfer.s.AtStation(0)>=0 && !transfer.s.Blocked(0) && transfer.s.people[0].dead);
    CHECK(transfer.s.Count(false,true)==2);
}

void Rounds()
{
    int fought=0,planted=0,mounted=0,withdrew=0,air=0;
    for (int seed=1;seed<=12;++seed)
    {
        Scenario r(seed,true);
        auto& s=r.s;
        auto& plan=r.squad;
        const auto begin=r.war.units[1].p;
        r.StepFor(490);
        CHECK(s.Briefing() && (r.war.units[1].p-begin).Length()<.001 && !s.ticks);
        CHECK(!plan.Order(Directive::Cover,Route(89.)));
        plan.SkipBriefing();
        CHECK(s.ready==DeployTicks);
        r.StepFor(DeployTicks);
        CHECK(s.Fighting() && !s.ticks && s.Seconds()==180 && r.tank.hull.distance==0.);
        CHECK(!r.tank.gun.shots && !r.war.units[1].shots && s.feet[0].rockets==RocketCount);
        CHECK((r.war.units[1].p-begin).Length()>8.);
        CHECK((r.war.units[2].p-r.war.units[1].p).Length()>22.);
        bool backed=false,occupied=false;
        for (int i=0;i<RoundTicks && !s.Finished();++i)
        {
            plan.Advance({});
            if (!(i%100)) CHECK(s.Valid(plan.human));
            backed|=plan.tactic==Tactic::Withdraw && r.tank.hull.speed<-.25;
            occupied|=s.Gunner(1)==2 && s.feet[2].gun==1;
        }
        CHECK(s.Finished() && s.ticks<=RoundTicks && s.used<=MineCount);
        CHECK(s.feet[0].rockets+s.feet[1].rockets+s.feet[2].rockets+s.launcher.rounds<=RocketCount);
        CHECK(s.result!=Result::Reached || s.Arrivals()==s.Count(false,true));
        CHECK(s.result!=Result::Destroyed || !s.Count(false,true));
        fought+=bool(r.tank.gun.shots || r.war.mg.rounds<RoofGun::BeltSize);
        planted+=int(s.used>0);
        air+=int(s.air.Spent());
        mounted+=occupied;
        withdrew+=backed;
    }
    std::printf("Squad outcomes %d fighting, %d mines, %d field guns, %d reversing, %d air support\n",fought,planted,mounted,withdrew,air);
    CHECK(fought>=10 && planted>=9 && mounted>=6 && withdrew>=6 && air>=8);
}

void HumanStations()
{
    for (int station=0;station<3;++station)
    {
        Scenario crew(41,true,station);
        auto& s=crew.s;
        auto& bots=crew.squad;
        CHECK(bots.TankSide() && s.Can(bots.human,station));
        Orders order;
        order.driver.throttle=1.;
        order.gunner.bearing=.72;
        order.spotter.fire=true;
        crew.StepFor(80,{},order);
        CHECK(s.Briefing() && !bots.OrderDriver());
        bots.SkipBriefing();
        crew.StepFor(DeployTicks,{},order);
        CHECK(s.Fighting() && !s.ticks && s.Seconds()==180);
        CHECK(s.Gunner(0)==0 && s.feet[0].gun==0);
        CHECK(!bots.Order(Directive::Cover,Lane(88.)));
        CHECK(crew.tank.hull.distance==0. && !crew.tank.gun.shots && !crew.war.hatchOpen);
        if (station==0)
        {
            CHECK(!bots.OrderDriver());
            crew.StepFor(210);
            CHECK(crew.tank.hull.distance<.1 && crew.war.hatchOpen);
            crew.StepFor(280,{},order);
            CHECK(crew.tank.hull.distance>2. && std::abs(crew.tank.gun.bearing)<.1);
        }
        else
        {
            crew.StepFor(260,{},order);
            CHECK(crew.tank.hull.distance>2. && bots.OrderDriver());
            crew.StepFor(260,{},order);
            CHECK(std::abs(crew.tank.hull.speed)<.02 && bots.hold);
            if (station==1)
            {
                CHECK(crew.war.hatchOpen && std::abs(crew.tank.gun.bearing-.72)<.02 && !crew.tank.gun.shots);
                crew.match.Command(bots.human,s.revision,Action::Shoot);
                crew.StepFor(2,{},order);
                CHECK(crew.tank.gun.shots==1);
            }
            else CHECK(!crew.war.hatchOpen && !crew.war.mg.Busy());
            CHECK(bots.OrderDriver() && !bots.hold);
            crew.StepFor(132);
            CHECK(crew.tank.hull.speed>.1);
        }
        CHECK(s.Can(bots.human,station) && s.Valid(bots.human));
    }
    // Request a round at empty ground. There is no enemy the gunner
    // could silently track (or auto-fire at a second time).
    Scenario mark(12,false,2);
    mark.ClearRoad();
    CHECK(mark.squad.OrderDriver());
    const int commander=mark.squad.human;
    const auto& h=mark.tank.hull;
    const Vec point=h.position+h.Forward()*33.+h.Forward().Right()*5.+Vec{0,0,1.4};
    mark.match.Command(commander,mark.s.revision,Action::Mark,point);
    mark.StepFor(1000);
    CHECK(mark.tank.gun.shots==1 && mark.s.Can(commander,2) && !mark.war.hatchOpen);
    CHECK(mark.squad.request==ShotRequest::Fired);
    mark.match.Command(commander,mark.s.revision,Action::Mark,point);
    mark.StepFor(18);
    CHECK(mark.squad.request==ShotRequest::Aiming);
    mark.match.Command(commander,mark.s.revision,Action::Clear);
    mark.StepFor(200);
    CHECK(mark.tank.gun.shots==1 && !mark.war.mark.time && mark.squad.request==ShotRequest::None);
    mark.match.Command(commander,mark.s.revision,Action::Mark,h.position+h.Forward()*5.+Vec{0.,0.,1.7});
    mark.StepFor(150);
    CHECK(mark.squad.request==ShotRequest::Blocked && mark.tank.gun.shots==1);
    mark.match.Command(commander,mark.s.revision,Action::Clear);
    mark.match.Command(commander,mark.s.revision,Action::Hatch);
    mark.StepFor(150);
    CHECK(mark.war.Outside() && !mark.war.mg.Busy());
    mark.match.Command(commander,mark.s.revision,Action::Dismount);
    mark.StepFor(311);
    CHECK(mark.s.people[commander].OnFoot() && mark.s.feet[5].support==Support::Roof);
    CHECK(mark.tank.hull.distance<.1 && mark.s.AtStation(2)<0);
    // Give the dismounted player a chance to get back in. The AI must
    // leave the exit station available and never steer the player on foot.
    mark.match.Command(commander,mark.s.revision,Action::Transfer,{2.});
    mark.StepFor(205);
    CHECK(mark.s.Can(commander,2) && !mark.war.hatchOpen);
    CHECK(mark.squad.OrderDriver());
    mark.match.Command(commander,mark.s.revision,Action::Dismount);
    mark.StepFor(480);
    CHECK(mark.s.people[commander].OnFoot() && mark.s.feet[5].support==Support::Roof);
    CHECK(mark.tank.hull.distance<.1 && mark.s.AtStation(2)<0);
    mark.war.health=0;
    mark.StepFor(240);
    CHECK(!mark.s.Finished() && mark.s.Count(false,true)==1 && mark.s.people[commander].Alive());
    CHECK(mark.s.feet[5].support==Support::Roof && !mark.s.feet[5].running);

    Scenario driver(73,false,0);
    driver.ClearRoad();
    driver.war.damage=TrackFault;
    driver.war.sinceHit=12.;
    driver.StepFor(480);
    CHECK(driver.s.Can(driver.squad.human,0) && (driver.war.damage&TrackFault));
    driver.match.Command(driver.squad.human,driver.s.revision,Action::Dismount);
    driver.StepFor(350);
    CHECK(driver.s.people[driver.squad.human].OnFoot() && !driver.s.Busy(0));
    driver.StepFor(1400);
    CHECK(driver.s.feet[3].support==Support::Deck && !driver.s.Busy(0));
    driver.match.Kill(driver.squad.human);
    driver.StepFor(350);
    CHECK(driver.s.Busy(0) && driver.s.people[driver.squad.human].dead);

    // The player can take the driver's empty seat during a track repair.
    // The mechanic must still get back aboard without displacing anyone.
    for (int station:{1,2})
    {
        Scenario relief(41,false,station);
        relief.ClearRoad();
        const int mechanic=relief.s.AtStation(0), player=relief.squad.human;
        relief.war.damage=TrackFault;
        relief.war.sinceHit=8.;
        relief.war.wear.Record({0.,TrackHalf,.5},ScarType::Track,false);
        relief.StepFor(600);
        CHECK(relief.s.people[mechanic].OnFoot() && !relief.s.Busy(0));
        relief.match.Command(player,relief.s.revision,Action::Transfer,{0.});
        relief.StepFor(215);
        CHECK(relief.s.Can(player,0) && (relief.war.damage&TrackFault));
        relief.StepFor(2200);
        CHECK(!(relief.war.damage&TrackFault) && relief.s.Can(player,0));
        CHECK(!relief.s.people[mechanic].OnFoot() && relief.s.Can(relief.s.AtStation(1),1) &&
              relief.s.Can(relief.s.AtStation(2),2) && relief.s.Valid(player));
    }

    Scenario separated(42,true,2);
    separated.ClearRoad();
    separated.tank.Place(Route(FinishRoad-36.),RouteHeading(FinishRoad-36.));
    separated.war.damage=TrackFault;
    separated.war.sinceHit=8.;
    separated.war.wear.Record({0.,TrackHalf,.5},ScarType::Track,false);
    separated.StepFor(650);
    separated.match.Command(separated.squad.human,separated.s.revision,Action::Transfer,{0.});
    separated.StepFor(240);
    CHECK(separated.s.Can(separated.squad.human,0) && separated.s.people[0].OnFoot());
    // The tank reaches the flags without the mechanic. A survivor left
    // behind has to catch up on foot before the crew wins.
    separated.war.damage=0;
    separated.tank.Place(Route(FinishRoad),RouteHeading(FinishRoad));
    separated.StepFor(10);
    CHECK(separated.s.Arrivals()==2 && separated.s.Fighting());
    separated.StepFor(2400);
    CHECK(separated.s.result==Result::Reached && separated.s.Arrivals()==3);

    Scenario lost(51,true,1);
    lost.ClearRoad();
    CHECK(lost.squad.OrderDriver());
    lost.match.Kill(lost.squad.human);
    lost.StepFor(1900);
    CHECK(!lost.squad.hold && lost.s.AtStation(1)>=0 && lost.s.AtStation(1)!=lost.squad.human);
    CHECK(lost.s.people[lost.squad.human].dead && lost.tank.hull.distance>15.);
}

void ComputerOpposition()
{
    int fired=0,marked=0;
    for (int seed=1;seed<=6;++seed)
    {
        Scenario gunner(seed,true,1);
        gunner.squad.SkipBriefing();
        bool contact=false;
        int count=0;
        for (int i=0;i<DeployTicks+6000 && !gunner.s.Finished();++i)
        {
            gunner.squad.Advance({});
            for (const auto& e:gunner.tank.events) if (e.type==EventType::Mark) contact=true;
            if (gunner.s.people[gunner.squad.human].Alive()) count=gunner.tank.gun.shots;
        }
        // The player never asked to fire. Crew aim assistance must leave
        // this station alone, even while the first Pak is engaging them.
        CHECK(!count);
        CHECK(gunner.tank.hull.distance>8.);
        fired+=int(gunner.war.units[FirstGun].shots>0);
        marked+=int(contact);
    }
    std::printf("With human gunner %d guns engaged, %d contacts marked\n",fired,marked);
    CHECK(fired>=5 && marked>=5);
}

void Climb()
{
    for (int from=-1;from<3;++from) for (int to=0;to<=ExitSeat;++to)
    {
        if (from==to || (from<0 && to==ExitSeat)) continue;
        Vec last=Art::StationLook(from,to,0.).p;
        const auto start=last;
        for (int i=1;i<=120;++i)
        {
            const auto pose=Art::StationLook(from,to,i/120.);
            CHECK((pose.p-last).Length()<(to==ExitSeat?.069:.057) && std::abs(pose.p.y)<1. &&
                pose.p.z>.69 && pose.p.z<(to==ExitSeat?3.57:1.77));
            last=pose.p;
            if (!(i%24))
            {
                const auto mesh=Art::Clamber(from,to,i/120.);
                bool valid=mesh.vertices.size()>450;
                for (auto v:mesh.vertices) valid&=std::isfinite(v.Point().Length()) && std::isfinite(v.Normal().Length());
                CHECK(valid);
            }
        }
        CHECK((last-start).Length()>1.);
    }
}

void Poses()
{
    using Art::Layer;
    Enemy actor;
    actor.kind=Unit::Rocket;
    actor.hp=actor.members=1;
    actor.player=actor.prone=true;
    actor.p=Lane(343.);
    actor.intent=Maneuver::Crouched;
    Art::Formation rig;
    for (Layer pose:{Layer::ProneLauncher,Layer::ProneRifle,Layer::PronePistol,Layer::ProneThompson})
    {
        actor.tanker=pose==Layer::PronePistol || pose==Layer::ProneThompson;
        actor.captain=pose==Layer::ProneThompson;
        actor.rifle=pose!=Layer::ProneLauncher;
        Art::Assemble(actor,rig);
        CHECK(rig[int(pose)].size()==1 && rig[int(Layer::CrawlLeg)].size()==2);
        CHECK(rig[int(Layer::Leg)].empty() && rig[int(Layer::Commander)].empty());
        const auto mesh=Art::EnemyShape(actor.kind,pose);
        double low=1.,high=0.;
        for (auto v:mesh.vertices)
        {
            low=std::min(low,double(v.z));
            high=std::max(high,double(v.z));
        }
        CHECK(low>-.013 && high>.49 && high<.6);
    }
    actor.prone=false;
    Art::Assemble(actor,rig);
    CHECK(rig[int(Layer::KneelingFront)].size()==1 && rig[int(Layer::KneelingRear)].size()==1);
    for (Layer layer:{Layer::Tanker,Layer::Mechanic,Layer::Captain})
    {
        Art::Fallen man;
        man.Start({actor.p,0.,0.,Fall::Shot,0.,false,true},49,nullptr,layer);
        man.Advance(Casualty::Duration);
        Art::Mesh after;
        man.Draw(after);
        bool khaki=false,helmet=false,grey=false;
        for (auto v:after.vertices)
        {
            khaki|=v.color==0x948256;
            helmet|=v.color==0x60452e;
            grey|=v.color==0x616955 || v.color==0x555b45;
        }
        CHECK(khaki && helmet && !grey);
    }
}

void All()
{
    Vision();
    Threats();
    ArmorAndCrew();
    Rounds();
    HumanStations();
    ComputerOpposition();
    Climb();
    Poses();
}
}
