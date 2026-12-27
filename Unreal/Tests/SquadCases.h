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
    explicit Scenario(int seed=11,bool forest=false)
    {
        if (forest) land.Generate();
        squad.Start(seed);
        CHECK(s.Valid(Squad::Human) && s.Briefing() && s.people[Squad::Human].Man()==0);
        CHECK(s.Count(true)==3 && s.Count(false)==3);
    }
    void StepFor(int ticks,Input input={})
    {
        for (int i=0;i<ticks && !s.Finished();++i) squad.Advance(input);
    }
    void Alone()
    {
        match.Kill(s.AtRole(4));
        match.Kill(s.AtRole(5));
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
    repair.match.Kill(Squad::Human);
    repair.StepFor(763);
    CHECK(repair.s.AtStation(0)<0 && (repair.war.damage&TrackFault));
    CHECK(repair.s.people[0].OnFoot() && repair.s.feet[3].task==Task::Repair);
    repair.StepFor(1380);
    CHECK(repair.war.damage&TrackFault);
    repair.StepFor(790);
    CHECK(!(repair.war.damage&TrackFault) && repair.s.Can(0,0));
    repair.StepFor(15000);
    CHECK(repair.s.result==Result::Reached && repair.s.Arrivals()==3);

    Scenario transfer;
    transfer.Alone();
    transfer.war.damage=0;
    transfer.match.Kill(Squad::Human);
    transfer.match.Kill(0);
    transfer.StepFor(215);
    CHECK(transfer.s.Blocked(0) && transfer.s.AtStation(0)<0);
    transfer.StepFor(500);
    CHECK(transfer.s.AtStation(0)>=0 && !transfer.s.Blocked(0) && transfer.s.people[0].dead);
    CHECK(transfer.s.Count(false,true)==2);
}

void Rounds()
{
    int fought=0,rockets=0,mounted=0,withdrew=0;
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
            if (!(i%100)) CHECK(s.Valid(Squad::Human));
            backed|=plan.tactic==Tactic::Withdraw && r.tank.hull.speed<-.25;
            occupied|=s.Gunner(1)==2 && s.feet[2].gun==1;
        }
        CHECK(s.Finished() && s.ticks<=RoundTicks && s.feet[0].rockets==RocketCount && !s.used);
        CHECK(s.result!=Result::Reached || s.Arrivals()==s.Count(false,true));
        CHECK(s.result!=Result::Destroyed || !s.Count(false,true));
        fought+=bool(r.tank.gun.shots || r.war.mg.rounds<RoofGun::BeltSize);
        rockets+=int(r.war.units[1].shots>0);
        mounted+=occupied;
        withdrew+=backed;
    }
    CHECK(fought>=10 && rockets>=8 && mounted>=9 && withdrew>=7);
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
    ArmorAndCrew();
    Rounds();
    Climb();
    Poses();
}
}
