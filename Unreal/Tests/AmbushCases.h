#pragma once
#include "Simulation/Ambush.h"
#include "Simulation/Practice.h"

namespace Patrol::Ambush::Checks
{
struct Run
{
    Field world;
    Sherman tank;
    Battle war;
    Match game{world,tank,war};
    State& s=game.state;
    Run(int n=2,int seed=137)
    {
        world.Generate();
        game.Init(seed);
        CHECK(s.Count(false)==1 && !s.Ready());
        CHECK(!game.Command(0,s.revision,Action::Start));
        for (int i=1;i<n;++i) CHECK(game.Join()==i);
        CHECK(s.Ready() && s.Valid(n-1));
        CHECK(!game.Command(1,s.revision,Action::Start));
    }
    void Start()
    {
        CHECK(game.Command(0,s.revision,Action::Start));
        CHECK(!s.Fighting() && s.ready==ReadyTicks && s.Seconds()==180);
        Tick(ReadyTicks);
        CHECK(s.Fighting() && s.ticks==0 && war.outcome==Outcome::Fighting);
        CHECK(game.Join()<0);
        CHECK(!game.Command(0,s.revision,Action::Start) && !game.Command(0,s.revision,Action::Lobby));
    }
    void Tick(int count)
    {
        for (int i=0;i<count;++i) game.Advance();
    }
    std::vector<uint8_t> SnapshotTest(int slot)
    {
        Frame frame{s,Snapshot{{},16,tank.hull,tank.gun,war}};
        const auto bytes=frame.Encode(slot);
        CHECK(!bytes.empty() && bytes.size()<Frame::Limit);
        Frame copy;
        int id=-1;
        CHECK(copy.Decode(bytes,id));
        CHECK(id==slot && copy.state.ticks==s.ticks && copy.state.host==s.host);
        CHECK(copy.state.bodies==s.bodies && copy.state.people[slot].dead==s.people[slot].dead);
        CHECK(copy.scene.battle.units[0].player && copy.scene.battle.units[FirstGun].kind==Unit::Pak38);
        CHECK(copy.state.Valid(slot));
        CHECK(copy.Encode(slot)==bytes);
        return bytes;
    }
};

void Roster()
{
    Run r(6);
    auto& s=r.s;
    CHECK(s.Count(true)==3 && s.Count(false)==3 && r.game.Join()<0);
    CHECK(s.people[0].role==0 && s.people[1].role==3 && s.people[5].role==5);
    CHECK(!r.game.Command(0,s.revision,Action::Choose,{3}));
    auto bytes=r.SnapshotTest(5);
    for (size_t len=0;len<bytes.size();len+=7)
    {
        Frame check;
        int slot=-1;
        CHECK(!check.Decode({bytes.data(),len},slot) && slot==-1);
    }
    r.Start();
    CHECK(s.Can(0,0) && s.Can(2,1) && s.Can(4,2) && !s.Can(1,0));
    Orders forged;
    forged.driver.throttle=1.;
    forged.gunner={.85,.09,true};
    r.game.Sample(1,s.revision,forged);
    r.game.Command(1,s.revision,Action::Shoot);
    r.game.Command(0,s.revision,Action::Hatch);
    r.game.Command(0,s.revision,Action::Transfer,{2});
    r.Tick(40);
    CHECK(!r.war.hatchOpen && s.people[0].next<0 && r.tank.gun.shots==0 && r.tank.hull.distance==0.);
    r.game.Kill(2);
    CHECK(s.people[2].dead && s.Blocked(1));
    r.game.Command(2,s.revision,Action::Shoot);
    r.game.Command(0,s.revision,Action::Transfer,{1});
    r.game.Command(4,s.revision,Action::Transfer,{1});
    CHECK(s.people[4].next<0 && s.people[0].next==1 && !s.Can(0,0) && !s.Can(0,1));
    r.Tick(539);
    CHECK(!s.Can(0,1) && s.Blocked(1) && s.people[2].dead);
    r.SnapshotTest(0);
    const auto stale=s.revision;
    r.Tick(1);
    CHECK(s.Can(0,1) && !s.Blocked(1) && s.people[2].dead);
    r.game.Command(0,stale,Action::Shoot);
    r.Tick(1);
    CHECK(r.tank.gun.shots==0);
    r.game.Command(0,s.revision,Action::Shoot);
    r.Tick(1);
    CHECK(r.tank.gun.shots==1);
    r.game.Command(0,s.revision,Action::Transfer,{0});
    r.Tick(179);
    CHECK(!s.Can(0,0));
    r.Tick(1);
    CHECK(s.Can(0,0));
    r.game.Depart(0);
    CHECK(s.host==1 && r.game.Join()<0 && s.Count(false,true)==1);
    CHECK(s.Blocked(0));
    r.game.Kill(4);
    CHECK(s.result==Result::NoCrew && r.war.outcome==Outcome::Lost);
    CHECK(r.game.Command(1,s.revision,Action::Lobby));
    CHECK(!s.active && s.Count(false,true)==2);
    CHECK(r.game.Join()==0 && s.host==1);
    CHECK(r.game.Command(1,s.revision,Action::Start));
    r.SnapshotTest(1);
}

void Briefings()
{
    Run r(6);
    auto& s=r.s;
    CHECK(r.game.Command(0,s.revision,Action::Start));
    const auto view=[&](int slot) {
        Frame read;
        int id=-1;
        CHECK(read.Decode(r.SnapshotTest(slot),id) && id==slot);
        return read;
    };
    const Vec spawn=r.war.units[0].p, tank=r.tank.hull.position;
    const Vec cannon=r.war.units[FirstGun].p;
    CHECK(s.Briefing() && s.ready==4500 && s.Seconds()==180);
    const auto defenders=view(1), crew=view(0);
    CHECK((defenders.scene.hull.position-tank).Length()>400.);
    CHECK((defenders.scene.battle.units[0].p-spawn).Length()<.01);
    CHECK((defenders.scene.battle.units[FirstGun].p-cannon).Length()<.01);
    CHECK((crew.scene.hull.position-tank).Length()<.01);
    CHECK((crew.scene.battle.units[0].p-spawn).Length()>400.);
    CHECK((crew.scene.battle.units[FirstGun].p-cannon).Length()>400.);
    r.game.Command(1,s.revision,Action::UseGun);
    Input motion{1.};
    Orders go;
    go.driver.throttle=1.;
    r.game.Move(1,s.revision,motion);
    r.game.Sample(0,s.revision,go);
    r.Tick(2999);
    CHECK(s.Briefing() && (spawn-r.war.units[0].p).Length()==0. && !s.feet[0].Busy());
    r.Tick(1);
    CHECK(s.Deploying() && !s.Briefing() && s.ready==1500 && !s.ticks);
    r.game.Command(1,s.revision,Action::UseGun);
    r.Tick(131);
    CHECK(s.feet[0].gun==0);
    r.game.Command(1,s.revision,Action::FireFoot);
    r.game.Command(0,s.revision,Action::Dismount);
    r.game.Command(4,s.revision,Action::Hatch);
    // Step towards the road, away from the randomly oriented carriage.
    const Vec away=r.war.units[1].p-r.war.units[FirstGun+1].p;
    motion.yaw=std::atan2(away.y,away.x);
    for (int i=0;i<130;++i)
    {
        r.game.Sample(0,s.revision,go);
        r.game.Move(3,s.revision,motion);
        r.Tick(10);
    }
    CHECK(s.Deploying() && s.feet[1].travel>1. && !r.war.units[FirstGun].shots);
    CHECK(!r.war.hatchOpen && s.Can(0,0) && r.tank.hull.distance==0.);
    CHECK((view(0).scene.battle.units[FirstGun].p-cannon).Length()>400.);
    CHECK((view(1).scene.hull.position-tank).Length()>400.);
    r.Tick(69);
    CHECK(s.Fighting() && s.ticks==0 && s.Seconds()==180 && !s.ready);
    CHECK((view(0).scene.battle.units[FirstGun].p-cannon).Length()<.01);
    CHECK((view(1).scene.hull.position-tank).Length()<.01);
    r.game.Command(1,s.revision,Action::FireFoot);
    CHECK(r.war.units[FirstGun].shots==1);
}

void March()
{
    Run r;
    auto& s=r.s;
    r.Start();
    const Vec p=r.war.units[0].p;
    CHECK(s.NearGun(r.war,0)==0);
    r.game.Command(1,s.revision,Action::UseGun);
    r.Tick(131);
    auto& f=s.feet[0];
    CHECK(f.gun==0 && !f.Busy() && s.Gunner(0)==0);
    r.game.Command(1,s.revision,Action::FireFoot);
    r.game.Command(1,s.revision,Action::FireFoot);
    CHECK(r.war.units[FirstGun].shots==1 && r.war.units[FirstGun].inFlight);
    r.game.Command(1,s.revision,Action::UseGun);
    r.Tick(96);
    CHECK(f.gun<0 && s.Gunner(0)<0);
    r.game.Command(1,s.revision,Action::Posture,{0});
    auto& man=r.war.units[0];
    man.p=Route(31.);
    const double before=f.travel;
    Input cmd;
    cmd.sprint=true;
    cmd.forward=1.;
    for (int n=0;n<28;++n) { r.game.Move(1,s.revision,cmd); r.Tick(4); }
    CHECK(f.running && f.travel-before>3.36 && f.travel-before<3.43 && f.breath<1. && (man.p-p).FlatSq()>1.);
    r.Tick(150);
    CHECK(!f.running && f.velocity.Length()<.01);
    r.game.Command(1,s.revision,Action::Posture,{2});
    r.Tick(1);
    CHECK(man.prone && f.EyeHeight()<.5);
    r.game.Command(1,s.revision,Action::FireFoot);
    CHECK(f.loaded && !man.shots);
    r.game.Command(1,s.revision,Action::Equip,{2});
    CHECK(!f.Busy() && f.kit==Kit::Launcher);
    r.game.Assign(0,Specialty::Engineer);
    r.game.Command(1,s.revision,Action::Posture,{1});
    r.game.Command(1,s.revision,Action::Equip,{2});
    r.Tick(69);
    man.p=Route(40.,1.16);
    cmd={};cmd.use=true;
    for (int n=0;n<24;++n) { r.game.Move(1,s.revision,cmd); r.Tick(5); }
    CHECK(!s.used && f.task==Task::Plant);
    cmd.use=false;
    r.game.Move(1,s.revision,cmd);r.Tick(1);
    CHECK(!f.Busy() && !s.used);
    cmd.use=true;
    for (int n=0;n<55;++n) { r.game.Move(1,s.revision,cmd); r.Tick(5); }
    CHECK(s.used==1 && s.mines[0].active && s.mines[0].arming>1.8);
    const Vec center=s.mines[0].p;
    CHECK(!CanPlant(r.world,s,center) && !CanPlant(r.world,s,Route(StartRoad)) &&
          !CanPlant(r.world,s,Route(FinishRoad)));
    man.p=Route(80.);
    r.tank.Place(Surface(center.x,center.y-TrackHalf));
    r.Tick(132);
    CHECK(r.war.health==MaxHealth);
    r.Tick(72);
    CHECK(!s.mines[0].active && (r.war.damage&TrackFault) && r.war.health==MaxHealth-33);
    Orders orders; orders.repair=true;
    for (int n=0;n<184;++n) {r.game.Sample(0,s.revision,orders);r.Tick(10);}
    CHECK(r.war.damage&TrackFault);
    for (int n=0;n<12;++n) {r.game.Sample(0,s.revision,orders);r.Tick(10);}
    CHECK((r.war.damage&TrackFault) && r.war.health==MaxHealth-33);
    r.game.Command(0,s.revision,Action::Dismount);
    r.Tick(166);
    CHECK(s.people[0].OnFoot() && r.war.units[3].Up());
    CHECK(s.feet[3].support==Support::Deck && !r.war.BesideTrack(r.tank,r.war.units[3].p));
    for (int i=0;i<238 && !r.war.units[3].working;++i)
    {
        auto step=ReachTrack(r.tank,r.war,r.war.units[3],s.feet[3]);
        if (step.tool) break;
        r.game.Move(0,s.revision,step);
        r.Tick(1);
    }
    CHECK(s.feet[3].support==Support::Ground && r.war.BesideTrack(r.tank,r.war.units[3].p));
    Input tools;
    tools.tool=true;
    auto work=[&](int ticks) {
        for (int n=0;n<ticks;++n) {r.game.Move(0,s.revision,tools);r.Tick(1);}
    };
    auto& hand=r.war.units[3];
    const Vec good=hand.p;
    hand.p=r.tank.hull.Point({0,-2.,0});
    work(70);
    CHECK(!s.feet[3].Busy());
    hand.p=good;
    work(50);
    CHECK(s.feet[3].task==Task::Repair && std::abs(s.feet[3].remaining-4.5)<.011);
    r.SnapshotTest(0);
    tools.tool=false;
    work(1);
    CHECK(!s.feet[3].Busy() && (r.war.damage&TrackFault));
    tools.tool=true;
    work(499);
    CHECK((r.war.damage&TrackFault) && s.feet[3].remaining<.02);
    work(1);
    CHECK(!r.war.damage && r.war.health==MaxHealth-33 && !s.feet[3].Busy());
    r.SnapshotTest(1);
    r.game.Kill(1);
    CHECK(!s.Finished() && !s.Count(true,true));
    r.Tick(RoundTicks-s.ticks-1);
    CHECK(s.Fighting() && s.Seconds()==1);
    r.Tick(1);
    CHECK(s.result==Result::Time && s.ticks==RoundTicks);
    r.SnapshotTest(0);
}

void Strikes()
{
    Run r(6);
    r.Start();
    auto& s=r.s;
    auto& t=r.tank;
    auto& w=r.war;
    auto& f=s.feet[0];
    auto& man=w.units[0];
    t.Place();
    man.p=Surface(26.,0.);
    const Vec d=t.hull.Point({2.73,-.69,1.27})-FootEye(man,f);
    Input a;
    a.aiming=true;
    a.yaw=std::atan2(d.y,d.x);
    a.pitch=std::atan2(d.z+.27,std::sqrt(d.FlatSq()));
    Input approach=a;
    approach.yaw=Wrap(a.yaw+.24);
    for (int i=0;i<17;++i) { r.game.Move(1,s.revision,approach);r.Tick(4); }
    // The final mouse movement and the click arrive before the next tick.
    r.game.Move(1,s.revision,a);
    r.game.Command(1,s.revision,Action::FireFoot);
    CHECK(man.inFlight && !f.loaded && f.rockets==2);
    const auto& launch=s.smoke[0];
    CHECK(launch.fired==s.ticks && (launch.origin-FootEye(man,f)).Length()<.001 && s.smoke[1].fired<0);
    CHECK(std::abs(Wrap(std::atan2(man.velocity.y,man.velocity.x)-launch.yaw))<1.e-6);
    const Vec anchor=launch.origin;
    r.Tick(34);
    CHECK((launch.origin-anchor).Length()==0.);
    r.SnapshotTest(1);
    s.smoke[1].fired=s.ticks+1;
    CHECK(!s.Valid(1));
    s.smoke[1]={};
    CHECK(!man.inFlight && w.health==MaxHealth-47 && s.people[0].dead && s.Blocked(0));
    r.game.Command(1,s.revision,Action::FireFoot);
    CHECK(man.shots==1);
    r.game.Command(1,s.revision,Action::Reload);
    r.Tick(599);
    CHECK(!f.loaded && std::abs(f.remaining-Step)<1.e-6);
    r.Tick(1);
    CHECK(f.loaded);
    r.game.Command(4,s.revision,Action::Hatch);
    r.game.Command(1,s.revision,Action::Equip,{1});
    r.Tick(int(HatchSeconds/Step));
    CHECK(w.Outside());
    const Vec eye=w.CommanderEye(t)-FootEye(man,f);
    a.yaw=std::atan2(eye.y,eye.x);
    a.pitch=std::atan2(eye.z,std::sqrt(eye.FlatSq()));
    for (int i=0;i<14;++i) { r.game.Move(1,s.revision,a);r.Tick(4); }
    r.game.Command(1,s.revision,Action::FireFoot);
    r.Tick(1);
    CHECK(!w.commanderAlive && s.people[4].dead && f.rounds==4 && w.health==MaxHealth-47);
    r.Tick(200);
    CHECK(w.hatchOpen && w.hatch>.99 && s.Blocked(2) && !w.Outside());
    r.SnapshotTest(1);
    r.game.Command(2,s.revision,Action::Transfer,{2});
    r.Tick(540);
    CHECK(s.Can(2,2) && w.commanderAlive && s.people[4].dead && !w.hatchOpen);
    r.SnapshotTest(4);
    t.gun.projectileRound=Shell::HE;
    const Vec point=man.p;
    w.Impact(r.world,t,{point,-1,true,0,0});
    r.Tick(2);
    CHECK(s.people[1].dead && !man.Up() && man.fallen[0].cause==Fall::Blast);
    r.game.Command(2,s.revision,Action::Transfer,{0});
    w.health=0;
    r.Tick(1);
    CHECK(s.result==Result::Destroyed && !s.Count(false,true) && s.people[2].next<0);
    r.SnapshotTest(2);
}

void FootPace()
{
    using namespace Patrol::Ambush;
    Field world;
    Battle battle;
    Sherman tank;
    tank.Place(Route(-24.));
    const auto measure=[&](Stance stance,Input motion,int ticks=200)
    {
        Enemy man;
        man.p=Route(0.);
        Foot foot;
        foot.stance=stance;
        foot.kit=Kit::Rifle;
        foot.specialty=Specialty::Engineer;
        foot.rockets=0;
        foot.loaded=false;
        for (int i=0;i<ticks;++i) Walk(world,battle,tank,man,foot,motion,Step);
        return foot;
    };
    Input go{1.};
    CHECK(std::abs(measure(Stance::Stand,go).velocity.Length()-2.35)<.01);
    CHECK(std::abs(measure(Stance::Crouch,go).velocity.Length()-1.46)<.01);
    CHECK(std::abs(measure(Stance::Prone,go).velocity.Length()-.64)<.01);
    go.sprint=true;
    const auto runner=measure(Stance::Stand,go);
    const auto early=measure(Stance::Stand,go,10);
    CHECK(early.velocity.x>1.6 && early.velocity.x<2. && early.travel<.13);
    CHECK(std::abs(runner.velocity.x-4.25)<.01);
    go.side=1.;
    CHECK(std::abs(measure(Stance::Stand,go).travel-runner.travel)<.001);
    auto stop=runner;
    Enemy man;
    man.p=Route(9.);
    for (int i=0;i<70;++i) Walk(world,battle,tank,man,stop,{},Step);
    CHECK(stop.travel-runner.travel>.40 && stop.travel-runner.travel<.51 && stop.velocity.Length()<.01);
    std::printf("Infantry: %.2f m/s sprint, %.2f m first 2 s, %.2f m braking.\n",
        runner.velocity.x,runner.travel,stop.travel-runner.travel);
}

void CrouchSprint()
{
    Run r;
    r.Start();
    auto& s=r.s;
    auto& body=s.feet[0];
    Input forward{1.,0.,body.yaw};
    forward.sprint=true;
    r.game.Command(1,s.revision,Action::Posture,{1.});
    CHECK(body.stance==Stance::Crouch);
    forward.aiming=true;
    forward.steady=true;
    r.game.Move(1,s.revision,forward);
    r.Tick(1);
    CHECK(body.stance==Stance::Crouch && !body.running);
    forward.aiming=forward.steady=false;
    r.game.Move(1,s.revision,forward);
    r.Tick(1);
    CHECK(body.stance==Stance::Stand && body.running);
    r.game.Command(1,s.revision,Action::Posture,{2.});
    r.Tick(1);
    CHECK(body.stance==Stance::Prone && !body.running);
    r.SnapshotTest(1);
}

void DirectRocket()
{
    Run r(6);
    r.Start();
    r.tank.Place();
    r.game.Command(4,r.s.revision,Action::Hatch);
    r.Tick(int(HatchSeconds/Step));
    auto& w=r.war;
    const Vec eye=w.CommanderEye(r.tank);
    auto& rocket=w.units[0];
    rocket.inFlight=true;
    rocket.flight=.1;
    rocket.velocity={-98.,0.,0.};
    rocket.projectile=eye+Vec{.68,0.,0.};
    r.Tick(1);
    bool blast=false, direct=false;
    for (const auto& e:r.tank.events)
    {
        direct|=e.type==EventType::CommanderLost && e.amount==RocketStrike;
        blast|=e.type==EventType::Blast && e.amount==int(Burst::InfantryHE);
    }
    CHECK(!rocket.inFlight && direct && blast && !w.commanderAlive && r.s.people[4].dead);
    CHECK(w.health==MaxHealth && !r.s.Blocked(2));
    r.SnapshotTest(1);
}

void RocketContacts()
{
    // A shot that passes the observer, one on the near edge of the hatch,
    // or a penetrating strike on another plate must give distinct results.
    enum class Aim { Lip, Roof, Shut, Turret, Hull, Pass, Mounted };
    for (Aim aim:{Aim::Lip,Aim::Roof,Aim::Shut,Aim::Turret,Aim::Hull,Aim::Pass,Aim::Mounted})
    {
        Run r(6);
        r.Start();
        auto& w=r.war;
        auto& tank=r.tank;
        tank.Place();
        if (aim!=Aim::Shut)
        {
            r.game.Command(4,r.s.revision,Action::Hatch);
            r.Tick(int(HatchSeconds/Step));
        }
        if (aim==Aim::Mounted)
        {
            w.ToggleMount(tank);
            r.Tick(250);
            CHECK(w.mg.Manned());
        }
        auto& shot=w.units[0];
        shot.inFlight=true;
        shot.flight=.2;
        const auto& h=tank.hull;
        const Vec eye=w.CommanderEye(tank);
        const Vec forward=Direction(tank.gun.bearing);
        const Vec ring=Vec{RingX,0.,CupolaHeight}+forward*CupolaPivot.x+forward.Right()*CupolaPivot.y;
        shot.velocity=h.Local({0.,0.,-98.});
        shot.projectile=h.Point(ring+forward*(aim==Aim::Roof?.72:.395)+Vec{0.,0.,.49});
        if (aim==Aim::Turret || aim==Aim::Hull)
        {
            shot.velocity=h.Right()*-98.;
            shot.projectile=h.Point({RingX,1.71,aim==Aim::Hull?1.31:2.45});
        }
        if (aim==Aim::Pass || aim==Aim::Mounted)
        {
            shot.velocity=h.Forward()*-98.;
            shot.projectile=eye+h.Forward()*.54+h.Right()*(aim==Aim::Pass?.285:0.);
        }
        r.Tick(1);
        int ordinary=0,rockets=0;
        for (const auto& e:tank.events) if (e.type==EventType::CommanderLost)
        {
            if (e.amount==RocketStrike) ++rockets;
            else ++ordinary;
        }
        const bool fatal=aim==Aim::Lip || aim==Aim::Mounted;
        CHECK(ordinary==0 && rockets==int(fatal) && shot.inFlight==(aim==Aim::Pass));
        CHECK(w.commanderAlive!=fatal && r.s.people[4].dead==fatal && !r.s.Blocked(2));
        if (fatal) CHECK(w.hatchOpen && !w.mg.Busy());
        if (aim!=Aim::Mounted && aim!=Aim::Pass) CHECK(w.wear.count==1);
        r.SnapshotTest(1);
    }

    for (Stance stance:{Stance::Stand,Stance::Crouch,Stance::Prone})
    {
        Run r(6);
        r.Start();
        r.game.Command(0,r.s.revision,Action::Dismount);
        r.Tick(165);
        const int id=r.s.people[0].Man();
        auto& target=r.war.units[id];
        target.p=r.world.Ground(r.tank.hull.position+r.tank.hull.Right()*2.36);
        target.aim=0.;
        target.intent=stance==Stance::Stand?Maneuver::Hold:Maneuver::Crouched;
        target.prone=stance==Stance::Prone;
        r.s.feet[id].stance=stance;
        r.s.feet[id].support=Support::Ground;
        auto& shot=r.war.units[0];
        shot.inFlight=true;
        shot.flight=.15;
        shot.velocity={0.,-98.,0.};
        shot.projectile=target.p+Vec{0.,.65,stance==Stance::Prone?.24:stance==Stance::Crouch?.75:1.35};
        r.Tick(1);
        CHECK(!shot.inFlight && r.s.people[0].dead && target.fallen[0].cause==Fall::Blast);
        CHECK(r.war.health==MaxHealth && r.war.commanderAlive);
        Frame copy;
        int slot=-1;
        CHECK(copy.Decode(r.SnapshotTest(1),slot) && copy.scene.battle.units[id].fallen[0].cause==Fall::Blast);
        Art::Fallen body;
        body.Start(copy.scene.battle.units[id].fallen[0],682,&r.world,Art::Layer::Tanker);
        body.Advance(.35);
        auto pose=body.BodyPose();
        for (const auto& side:pose.limb)
            CHECK(side.thigh.p.Length()>.84 && side.arm.p.Length()>.84);
    }
}

void Bailout()
{
    Run r(6);
    r.Start();
    auto& s=r.s;
    r.game.Command(0,s.revision,Action::Dismount);
    r.Tick(164);
    CHECK(s.people[0].next==ExitSeat && !s.people[0].OnFoot());
    r.SnapshotTest(0);
    r.Tick(1);
    CHECK(s.people[0].OnFoot() && s.feet[3].kit==Kit::Pistol && r.war.units[3].Up());
    CHECK(s.feet[3].support==Support::Deck && s.feet[3].stance==Stance::Crouch &&
        (r.war.units[3].p-r.tank.hull.Point({1.646,-.563,DeckHeight})).Length()<.02);
    r.game.Command(4,s.revision,Action::Dismount);
    r.Tick(164);
    CHECK(!s.people[4].OnFoot());
    r.war.health=0;
    r.Tick(1);
    CHECK(!s.people[2].Alive() && s.people[0].Alive() && s.people[4].Alive() && s.Fighting());
    CHECK(s.feet[5].kit==Kit::Thompson && r.war.units[5].Up());
    CHECK(s.feet[5].support==Support::Roof);
    r.game.Command(0,s.revision,Action::Transfer,{0.});
    r.Tick(181);
    CHECK(s.people[0].OnFoot() && !s.Finished() && s.Count(false,true)==2);
    r.SnapshotTest(0);
    r.war.units[3].p=Route(FinishRoad);
    s.feet[3].support=Support::Ground;
    r.Tick(1);
    CHECK(s.Arrivals()==1 && !s.Finished());
    r.game.Kill(4);
    r.Tick(1);
    CHECK(!s.Blocked(2) && s.result==Result::Reached && s.Arrivals()==1);
    r.SnapshotTest(1);
    Run mixed(3);
    mixed.Start();
    mixed.game.Command(2,mixed.s.revision,Action::Dismount);
    mixed.Tick(166);
    CHECK(mixed.s.feet[4].support==Support::Roof);
    mixed.s.feet[4].support=Support::Ground;
    mixed.war.units[4].p=Route(27.);
    mixed.tank.Place(Route(FinishRoad));
    mixed.Tick(1);
    CHECK(mixed.s.Arrivals()==1 && mixed.s.people[0].reached && !mixed.s.Finished());
    mixed.war.units[4].p=Route(FinishRoad-6.);
    mixed.Tick(1);
    CHECK(mixed.s.Arrivals()==2 && mixed.s.result==Result::Reached);
    Run tooLate;
    tooLate.Start();
    tooLate.game.Command(0,tooLate.s.revision,Action::Dismount);
    tooLate.Tick(107);
    tooLate.war.health=0;
    tooLate.Tick(1);
    CHECK(tooLate.s.result==Result::Destroyed && tooLate.s.people[0].dead);
}

void Mantle()
{
    Run r;
    r.Start();
    r.tank.Place();
    auto& s=r.s;
    auto& man=r.war.units[0];
    auto& f=s.feet[0];
    auto jump=[&](double yaw) {
        r.game.Move(1,s.revision,{0.,0.,yaw});
        r.game.Command(1,s.revision,Action::Jump);
    };
    man.p=Surface(0.,2.12);
    r.tank.hull.speed=4.;
    jump(-Pi*.5);
    CHECK(!f.Busy() && f.support==Support::Ground);
    r.tank.hull.speed=0.;
    jump(-Pi*.5);
    r.Tick(63);
    CHECK(f.task==Task::Climb && man.p.z>Height(0,2.)+.22 && f.remaining>.5);
    r.SnapshotTest(1);
    r.Tick(74);
    CHECK(!f.Busy() && f.support==Support::Deck && f.stance==Stance::Crouch);
    r.game.Command(1,s.revision,Action::Posture,{2.});
    const double start=f.anchor.x;
    r.game.Move(1,s.revision,{1.});
    r.Tick(34);
    CHECK(f.anchor.x>start+.07 && f.Riding() && man.prone);
    jump(-Pi*.5);
    r.Tick(144);
    CHECK(f.support==Support::Roof && (man.p-r.tank.hull.position).z>2.4);
    const Vec aboard=f.anchor;
    r.tank.Place(Route(23.),RouteHeading(23.));
    r.Tick(1);
    CHECK((man.p-r.tank.hull.Point(aboard)).Length()<.03);
    for (int i=0;i<15;++i) {r.game.Move(1,s.revision,{0.,1.,r.tank.hull.yaw});r.Tick(20);}
    CHECK(f.support==Support::Ground && s.people[1].Alive());
    jump(0.);
    r.Tick(18);
    CHECK(f.support==Support::Air);
    r.Tick(80);
    CHECK(f.support==Support::Ground);
}

void LightGun()
{
    Run r;
    r.Start();
    const auto& gun=r.war.units[FirstGun];
    CHECK(gun.kind==Unit::Pak38 && r.war.count==FirstGun+2);
    r.tank.Place();
    const auto strike=[&]() {
        r.war.Incoming(r.tank,gun,r.tank.hull.Point({1.66,-1.42,1.27}),r.tank.hull.Right()*800.);
        r.Tick(1);
    };
    strike();
    CHECK(r.war.health>=MaxHealth-40 && r.war.health<MaxHealth && r.s.people[0].Alive());
    strike();
    CHECK(r.war.health>0 && r.s.result==Result::NoCrew);
}

void Emplacements()
{
    Run r(6);
    std::array<std::array<bool,GunSites.size()>,GunSites.size()> drawn{};
    bool adjacent=false;
    for (int i=0;i<4096;++i)
    {
        r.game.Restart(true);
        bool clear=true;
        int previous=-1;
        for (int j=0;j<GunCount;++j)
        {
            const auto& soldier=r.war.units[j];
            const auto& gun=r.war.units[FirstGun+j];
            int site=-1;
            for (int k=0;k<int(GunSites.size());++k)
                if (std::abs(gun.road-GunSites[k].road)<=GunSiteSpread) site=k;
            CHECK(gun.kind==Unit::Pak38 && site>previous);
            if (j && previous>=0 && site>=0)
            {
                drawn[previous][site]=true;
                const auto gap=(gun.p-r.war.units[FirstGun].p).Length();
                CHECK(gap>=7.);
                adjacent|=gap<14.;
            }
            previous=site;
            const Vec behind=gun.p-Direction(gun.aim)*1.38+Direction(gun.aim).Right()*.63;
            const bool spawn=ClearGround(r.world,soldier.p,.233) && r.s.NearGun(r.war,j)==j &&
                             !r.world.Trace(soldier.p+Vec{0,0,1.1},gun.Breech()).hit;
            const bool leave=ClearGround(r.world,behind,.233);
            const Vec aim=Route(gun.road-29.)+Vec{0,0,1.39};
            const auto shot=r.war.Trace(r.world,gun.Breech(),aim,{},false,FirstGun+j);
            const bool sight=ClearGround(r.world,gun.p,1.25) &&
                             !r.world.Trace(gun.Breech(),aim).hit && shot.actor<FirstGun &&
                             Art::FoliageView(r.world,gun.Breech(),aim)>=.35;
            if (!spawn || !leave || !sight)
                std::printf("Battery %d at %.3f m, seed %u: spawn %d, exit %d, sight %d\n",
                    j,gun.road,r.s.seed,spawn,leave,sight);
            clear&=spawn && leave && sight;
        }
        CHECK(clear && ClearGround(r.world,r.war.units[2].p,.233));
        auto& walker=r.s.feet[1];
        auto& person=r.war.units[1];
        // Match the real room's deployment probe across random carriage angles.
        auto backing=walker;
        auto retreat=person;
        const Input stepBack{-1.,0.,walker.yaw};
        for (int t=0;t<44;++t)
            Walk(r.world,r.war,r.tank,retreat,backing,stepBack,Step);
        CHECK(backing.travel>.15);
        const Vec away=person.p-r.war.units[FirstGun+1].p;
        const double side=away.Dot(Direction(walker.yaw).Right())>0. ? 1. : -1.;
        const Input stepAside{0.,side,walker.yaw,walker.pitch};
        for (int t=0;t<40;++t)
            Walk(r.world,r.war,r.tank,person,walker,stepAside,Step);
        CHECK(walker.travel>.14);
    }
    CHECK(adjacent);
    for (int i=0;i<int(GunSites.size());++i)
        for (int j=i+1;j<int(GunSites.size());++j) CHECK(drawn[i][j]);
    for (int metre=150;metre<220;++metre)
        CHECK((Lane(metre)-Route(metre)).Length()<.001 && ClearGround(r.world,Lane(metre),1.5));
}

void RouteTest()
{
    double previous=0.;
    for (int seed:{1104,731,71,4001,37,31337,552,919})
    {
        Run r(2,seed);
        auto& s=r.s;
        r.Start();
        const double road=r.war.units[FirstGun].road;
        CHECK(std::abs(road-previous)>.0001);
        previous=road;
        int next=int(StartRoad),hits=0;
        const bool mined=seed==731;
        if (mined) {s.used=1;s.mines[0]={Route(22.,1.2),true,0.};}
        int brakes=0,gateStart=-1,gateEnd=-1;
        while (!s.Finished())
        {
            auto& h=r.tank.hull;
            const Vec p=h.position;
            if (gateStart<0 && RoadAt(p)>=TrailX) gateStart=s.ticks;
            if (gateEnd<0 && RoadAt(p)>=246.+46.*Pi-TrailX) gateEnd=s.ticks;
            while (next<int(FinishRoad) && (Lane(next)-p).FlatSq()<Square(5.)) ++next;
            const Vec v=Lane(next)-p;
            const double steering=Clamp((Wrap(std::atan2(v.y,v.x)-h.yaw)-.14*h.yawRate)*4.7,-1.,1.);
            Orders cmd;
            cmd.driver={.7,steering};
            if (s.people[0].OnFoot())
            {
                const Input tools=ReachTrack(r.tank,r.war,r.war.units[3],s.feet[3]);
                r.game.Move(0,s.revision,tools);
                if (!(r.war.damage&TrackFault)) r.game.Command(0,s.revision,Action::Transfer,{0.});
            }
            if (r.war.damage&TrackFault)
            {
                if (!s.people[0].OnFoot()) r.game.Command(0,s.revision,Action::Dismount);
                cmd.driver={0.,0.,true};
                ++brakes;
            }
            r.game.Sample(0,s.revision,cmd);
            r.Tick(1);
            for (const auto& event:r.tank.events) hits+=event.type==EventType::Strike;
        }
        std::printf("Ambush route %d: %.2f s, %d impacts, %.1f m, repair %.2f s. Guns at %.0f and %.0f m.\n",
            seed,s.ticks*Step,hits,r.tank.hull.distance,brakes*Step,road,r.war.units[FirstGun+1].road);
        CHECK(s.result==Result::Reached && !hits && s.Seconds()>15);
        // The footpath is narrow but continuous. A defender who starts as
        // the Sherman passes the entrance should beat it to the far side.
        if (seed==1104)
        {
            Enemy walker;
            walker.p=Route(TrailX);
            Foot foot;
            foot.kit=Kit::Launcher;
            Input run{1.,0.,Pi*.5};
            run.sprint=true;
            int ticks=0;
            while (walker.p.y<Route(TrailX).y+92. && ticks<4500)
            {
                Walk(r.world,r.war,r.tank,walker,foot,run,Step);
                ++ticks;
            }
            CHECK(ticks<4500 && foot.travel>=92. && gateStart>=0 && gateEnd>gateStart+ticks);
            std::printf("Forest shortcut: launcher %.2f s, Sherman loop %.2f s.\n",
                ticks*Step,(gateEnd-gateStart)*Step);
        }
        // This route gets a mechanic in place during the five-second
        // quiet period, then spends five seconds working on the track.
        CHECK(!mined || (brakes>=999 && brakes<=1001));
        r.SnapshotTest(1);
    }
}
void PracticeRun()
{
    Field field;
    field.Generate();
    Sherman tank;
    Battle battle;
    Practice drill(field,tank,battle);
    auto& s=drill.match.state;
    const auto drive=[&](int steps) {
        for (int i=0;i<steps;++i) drill.Advance({0.,0.,s.feet[0].yaw,s.feet[0].pitch});
    };
    for (int layout:{1,24,13451,52373,654621})
    {
        drill.Start(layout);
        CHECK(s.Fighting() && s.Valid(1) && s.Can(0,0) && s.Can(2,2) && s.NearGun(battle,0)==0);
        const auto at=tank.hull.position;
        const Vec man=FootEye(battle.units[0],s.feet[0]);
        CHECK((man-at).Length()>21. && (man-at).Length()<58.);
        CHECK(!field.Trace(man,tank.hull.Point({0,0,1.61})).hit);
        drill.hold=true;
        drive(395);
        CHECK(battle.Outside() && tank.hull.distance==0.);
        drill.hold=false;
        drive(400);
        CHECK(tank.hull.distance>4. && s.people[1].Alive());
        drill.Start(layout);
        CHECK(!drill.hold && s.ticks==0 && (at-tank.hull.position).Length()<.00001);
        drive(500);
        drill.match.Kill(0);
        drive(200);
        CHECK(!s.Can(2,0) && s.Blocked(0));
        drive(600);
        CHECK(s.Can(2,0) && !s.Blocked(0));
        drive(RoundTicks);
        CHECK(s.result==Result::Reached && s.people[1].Alive());
    }
    // Practice starts with the same sight picture but a different angle
    // on the hull for each layout. Exercise both outcomes of a first hit.
    bool tookCover=false, remainedOutside=false;
    for (int layout=1;layout<=48;++layout)
    {
        drill.Start(layout);
        drill.hold=true;
        const auto& foot=s.feet[0];
        Input sight{0.,0.,foot.yaw,foot.pitch};
        sight.aiming=true;
        for (int i=0;i<133;++i) drill.Advance(sight);
        CHECK(battle.Outside() && tank.hull.distance==0.);
        drill.match.Command(Practice::Defender,s.revision,Action::FireFoot);
        drive(92);
        CHECK(foot.rockets==RocketCount-1 && tank.hull.distance==0.);
        if (s.people[Practice::Observer].dead) continue;
        CHECK(battle.Outside()==s.people[0].Alive());
        if (s.people[0].dead) tookCover=true;
        else remainedOutside=true;
    }
    CHECK(tookCover && remainedOutside);
}
void All()
{
    Roster();
    Briefings();
    March();
    Strikes();
    Bailout();
    DirectRocket();
    RocketContacts();
    FootPace();
    CrouchSprint();
    Mantle();
    LightGun();
    Emplacements();
    PracticeRun();
    RouteTest();
}
}
