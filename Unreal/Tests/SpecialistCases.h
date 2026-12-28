#pragma once

namespace Patrol::Ambush::SquadChecks
{
void SpecialistKits()
{
    for (int role:{-1,-2,-3,0,1,2})
    {
        Scenario test(17,false,role);
        CHECK(test.s.feet[0].specialty==(role<0?Specialty(-role-1):Specialty::Engineer));
        int rockets=0, engineers=0, scouts=0;
        for (int i=0;i<DefenderCount;++i)
        {
            const auto& f=test.s.feet[i];
            rockets+=f.rockets;
            engineers+=f.Allows(Kit::Mine);
            scouts+=f.Allows(Kit::Glasses);
            CHECK(f.Allows(Kit::Launcher)==(f.specialty==Specialty::AntiTank));
            CHECK(f.Personal()==(f.Allows(Kit::Glasses)?Kit::MP40:Kit::Rifle));
        }
        CHECK(rockets==RocketCount && engineers==1 && scouts==1);
    }
    Checks::Run r(6);
    r.Start();
    auto& s=r.s;
    const int at=s.AtRole(3), engineer=s.AtRole(4), scout=s.AtRole(5);
    const auto select=[&](int who,Kit kit){ r.game.Command(who,s.revision,Action::Equip,{double(kit)}); };
    select(scout,Kit::Mine);
    select(engineer,Kit::Glasses);
    select(at,Kit::MP40);
    CHECK(!s.feet[0].Busy() && !s.feet[1].Busy() && !s.feet[2].Busy());
    s.feet[0].rockets=2;
    s.feet[0].loaded=false;
    r.war.units[0].p=Route(21.);
    r.war.units[1].p=Route(36.);
    r.game.Kill(at);
    CHECK(!s.feet[0].rockets && s.launcher.rounds==2 && !s.launcher.loaded);
    r.game.Command(engineer,s.revision,Action::Salvage);
    CHECK(!s.feet[1].rockets && s.launcher.rounds==2);
    r.SnapshotTest(engineer);
    Frame read;
    int receiver=-1;
    CHECK(read.Decode(r.SnapshotTest(0),receiver) && !read.state.launcher.rounds);
    r.war.units[1].p=Route(21.7);
    r.game.Command(engineer,s.revision,Action::Salvage);
    CHECK(!s.launcher.rounds && s.feet[1].rockets==2 && !s.feet[1].loaded && s.feet[1].kit==Kit::Launcher);
    CHECK(s.feet[1].Allows(Kit::Mine) && !s.feet[2].Allows(Kit::Launcher));
    r.SnapshotTest(engineer);
    r.game.Kill(engineer);
    CHECK(s.launcher.rounds==2);
    r.SnapshotTest(scout);
}

void RadioAndBomb()
{
    Checks::Run r(6);
    r.Start();
    auto& s=r.s;
    const int scout=s.AtRole(5);
    auto& f=s.feet[2];
    const Vec p=Route(28.);
    r.war.units[2].p=p;
    r.tank.Place(Route(55.),RouteHeading(55.));
    r.game.Command(scout,s.revision,Action::Equip,{double(Kit::Glasses)});
    Input cmd;
    cmd.aiming=true;
    cmd.pitch=1.28;
    cmd.yaw=RouteHeading(28.);
    const auto advance=[&](int ticks) {
        for (int i=0;i<ticks;++i) { r.game.Move(scout,s.revision,cmd);r.Tick(1); }
    };
    advance(100);
    CHECK(f.Optics() && f.ads>.9);
    cmd.tool=true;
    advance(144);
    CHECK(!s.air.Spent() && !f.radio);
    const Vec axis=r.tank.hull.position+Vec{0.,0.,1.13}-FootEye(r.war.units[2],f);
    cmd.yaw=std::atan2(axis.y,axis.x);
    cmd.pitch=std::atan2(axis.z,std::sqrt(axis.FlatSq()));
    advance(11);
    CHECK(f.radio>.05 && !s.air.Spent());
    r.game.Command(scout,s.revision,Action::FireFoot);
    CHECK(s.Marked() && !s.air.Spent());
    Frame read;
    int receiver=-1;
    CHECK(read.Decode(r.SnapshotTest(0),receiver) && !read.state.Marked() && !read.state.feet[2].radio);
    CHECK(read.Decode(r.SnapshotTest(scout),receiver) && read.state.Marked() && read.state.feet[2].radio);
    cmd.tool=false;
    advance(2);
    CHECK(!f.radio);
    cmd.tool=true;
    const int pressed=s.ticks;
    advance(15);
    const auto target=f.transmission;
    cmd.yaw=Wrap(cmd.yaw+1.);
    advance(99);
    CHECK(!s.air.Spent());
    advance(1);
    CHECK(s.air.Incoming(s.ticks) && (target-s.air.target).Length()<.001);
    CHECK((target-r.tank.hull.position).Length()<3.5);
    const int called=s.air.called;
    CHECK(called-pressed==115 && s.air.Until(called)==2085);
    CHECK(s.air.SirenAge(called)<0.);
    advance(135);
    CHECK(s.air.called==called && !f.radio);
    r.SnapshotTest(scout);
    r.game.Kill(scout);
    r.Tick(pressed+1500-s.ticks);
    CHECK(!r.world.crater.active && s.air.Until(s.ticks)==700 && s.air.SirenAge(s.ticks)<0.);
    r.Tick(149);
    CHECK(!r.world.crater.active && s.air.SirenAge(s.ticks)<0.);
    r.Tick(1);
    CHECK(s.air.SirenAge(s.ticks)==0. && s.air.Until(s.ticks)==550);
    r.Tick(549);
    CHECK(!r.world.crater.active && s.air.Until(s.ticks)==1);
    r.Tick(1);
    CHECK(s.ticks-pressed==2200 && s.air.SirenAge(s.ticks)==5.5);
    CHECK(r.world.crater.active && r.war.health>0 && r.war.health<MaxHealth);
    CHECK(!s.air.Incoming(s.ticks) && s.air.Spent());
    CHECK(r.world.crater.Offset(target)<-1. && r.world.crater.Drag(target)>.1);
    const auto hp=r.war.health;
    r.Tick(100);
    CHECK(r.war.health==hp && !s.Marked());
    CHECK(read.Decode(r.SnapshotTest(0),receiver) && read.state.air.Basin(s.ticks).active);
    r.game.Init(329);
    CHECK(!r.world.crater.active && !r.s.air.Spent());
}

void GunStations()
{
    Checks::Run r(6);
    r.Start();
    auto& s=r.s;
    const int driver=s.AtStation(0), gunner=s.AtStation(1), commander=s.AtStation(2);
    Orders held;
    held.bow=held.coax=true;
    BowAim fine;
    fine.Move(140.,-40.,true);
    held.driver.sight.Move(140.,-40.,false);
    CHECK(fine.yaw>0. && fine.pitch<0. && fine.yaw<held.driver.sight.yaw*.3);
    fine.Move(20000.,-20000.,false);
    CHECK(fine.Valid() && fine.yaw==BowAim::Arc && fine.pitch==BowAim::Low);
    fine.Move(-20000.,20000.,false);
    CHECK(fine.Valid() && fine.yaw==-BowAim::Arc && fine.pitch==BowAim::High);
    r.game.Sample(commander,s.revision,held);
    r.game.Sample(s.AtRole(3),s.revision,held);
    r.Tick(4);
    CHECK(!r.tank.hull.sight.yaw && !r.tank.hull.sight.pitch);
    CHECK(r.war.coax.rounds==Browning::BeltSize && r.war.bow.rounds==Browning::BeltSize);
    Orders bogus=held;
    bogus.driver.sight.pitch=BowAim::High+.01;
    r.game.Sample(driver,s.revision,bogus);
    r.Tick(2);
    CHECK(!r.tank.hull.sight.pitch && r.war.bow.rounds==Browning::BeltSize);
    const auto before=r.war.GunMuzzle(r.tank,Mount::Bow);
    const double turret=r.tank.gun.bearing;
    r.game.Sample(driver,s.revision,held);
    r.Tick(13);
    CHECK(r.war.coax.rounds==Browning::BeltSize && r.war.bow.rounds==Browning::BeltSize-2);
    CHECK(r.tank.hull.sight.yaw==held.driver.sight.yaw && r.tank.hull.sight.pitch==held.driver.sight.pitch);
    CHECK((r.war.GunMuzzle(r.tank,Mount::Bow)-before).Length()>.044);
    CHECK(std::abs(r.tank.gun.bearing-turret)<.001 && !r.tank.hull.speed);
    r.SnapshotTest(gunner);
    r.game.Sample(driver,s.revision,{});
    r.game.Sample(gunner,s.revision,held);
    r.Tick(60);
    const int remaining=r.war.coax.rounds;
    CHECK(!r.tank.hull.sight.yaw && !r.tank.hull.sight.pitch);
    CHECK(remaining<Browning::BeltSize-2 && r.war.bow.rounds==Browning::BeltSize-2);
    r.Tick(50);
    CHECK(remaining==r.war.coax.rounds && r.war.mg.rounds==RoofGun::BeltSize && !r.tank.gun.shots);
    {
        const BowAim left{-.095,-.126}, right{.075,-.126};
        const auto a=r.war.SightBow(r.world,r.tank,left);
        const auto b=r.war.SightBow(r.world,r.tank,right);
        CHECK(a.hit && b.hit && (b.point-a.point).Dot(r.tank.hull.Right())>1.);
        Orders crippled;
        crippled.driver={1.,1.,false,left};
        r.war.damage|=TrackFault;
        r.war.Prepare(r.tank,crippled);
        CHECK(!crippled.driver.throttle && !crippled.driver.steer && crippled.driver.brake);
        CHECK(crippled.driver.sight.yaw==left.yaw && crippled.driver.sight.pitch==left.pitch);
        r.war.damage=0;
    }
    r.war.bow.rounds=1;
    r.game.Sample(driver,s.revision,held);
    r.Tick(39);
    CHECK(!r.war.bow.rounds && r.war.bow.loading>3.);
    r.SnapshotTest(gunner);
    r.Tick(450);
    CHECK(r.war.bow.rounds==Browning::BeltSize && r.war.bow.spare==2 && r.war.coax.rounds==remaining);
}

void Suppression()
{
    Scenario t;
    t.Alone();
    auto& w=t.war;
    auto& m=w.units[0];
    // This test measures decay after one isolated volley. The driver can
    // now return fire independently even with the turret reloading.
    w.bow.rounds=w.bow.spare=w.coax.rounds=w.coax.spare=0;
    const Vec head=m.p+Vec{0.,0.,1.43};
    auto pass=[&](bool incoming,double strength=.35) {
        w.PassingFire(t.land,t.tank,head+Vec{-9.,.4,0.},head+Vec{64.,.4,0.},incoming,strength,3.15);
    };
    pass(false);
    CHECK(w.pressure[0]==0. && !w.exposedShock);
    pass(true);
    CHECK(w.pressure[0]>.3 && w.pressure[0]<.36);
    t.StepFor(1);
    CHECK(t.s.feet[0].shock>.28);
    pass(true,.55);
    pass(true,.55);
    t.StepFor(1);
    CHECK(t.s.feet[0].shock>.96 && m.Up());
    t.StepFor(225);
    CHECK(!t.s.feet[0].shock && !w.pressure[0]);
    w.PassingFire(t.land,t.tank,head+Vec{-7.,5.6,0.},head+Vec{70.,5.6,0.},true,.55,5.1);
    CHECK(!w.pressure[0]);
    const int trunk=t.land.Add(Kind::Cottage,head.x,head.y+4.);
    const Vec wall=t.land.objects[trunk].base;
    w.PassingFire(t.land,t.tank,wall+Vec{0.,6.,1.4},wall+Vec{0.,2.,1.4},true,.55,10.);
    CHECK(!w.pressure[0]);
    t.land.objects[trunk].broken=true;
    w.PassingFire(t.land,t.tank,wall+Vec{0.,6.,1.4},wall+Vec{0.,2.,1.4},true,.55,10.);
    CHECK(w.pressure[0]>.05);
}

void PassingRounds()
{
    Scenario r;
    r.Alone();
    auto& w=r.war;
    auto& man=w.units[0];
    const auto p=r.tank.hull.position;
    man.p=Surface(p.x+12.,p.y+1.35);
    const auto head=man.p+Vec{0.,0.,1.43};
    // The shot continues far down the road. It misses both the body and
    // the ground here, but a close pass should still affect the defender.
    w.RifleShot(r.land,r.tank,3,head+Vec{-6.,.64,0.},{1.,0.,0.});
    const double rifle=w.pressure[0];
    CHECK(rifle>.25 && rifle<.36 && man.Up());
    CHECK((r.tank.events.back().point-head).Length()>4.);
    w.pressure={};
    w.OperateSecondary(r.land,r.tank,Mount::Bow,true);
    CHECK(man.Up() && w.pressure[0]>.12 && w.bow.rounds==Browning::BeltSize-1);
    w.pressure={};
    w.hatchOpen=true;
    w.hatch=1.;
    w.mg.state=MountState::Manned;
    w.mg.elevation=-.125;
    w.OperateMG(r.land,r.tank,{0.,-.125,true});
    CHECK(man.Up() && w.pressure[0]>rifle && w.mg.rounds==RoofGun::BeltSize-1);
    CHECK(!w.exposedShock);
    const auto ear=w.CommanderEye(r.tank);
    w.RifleShot(r.land,r.tank,0,ear+Vec{10.,.62,0.},{-1.,0.,0.});
    CHECK(w.commanderAlive && w.exposedShock>.2);
    w.exposedShock=w.hatch=0.;
    w.hatchOpen=false;
    w.mg={};
    w.RifleShot(r.land,r.tank,0,ear+Vec{10.,.62,0.},{-1.,0.,0.});
    CHECK(!w.exposedShock && w.commanderAlive);
}

void DiveWarning()
{
    // The siren conveys no coordinates. With the spotter down the same
    // road and noise must produce the same manoeuvre, even for a direct hit.
    Scenario front,behind;
    for (Scenario* run:{&front,&behind})
    {
        run->ClearRoad();
        run->match.Kill(run->s.AtStation(2));
        run->tank.Place(Route(12.),0.);
        run->s.ticks=DiveTicks-SirenTicks-50;
        run->s.air={Lane(run==&front?32.:-10.),0,run==&front?.35:Pi+.35};
    }
    for (int n=0;n<SirenTicks+49;++n)
    {
        front.squad.Advance({});
        behind.squad.Advance({});
        CHECK((front.tank.hull.position-behind.tank.hull.position).FlatSq()<1.e-9);
    }
    CHECK(front.tank.hull.speed>3. && behind.tank.hull.speed>3.);
    for (bool hidden:{false,true})
    {
        Scenario sight;
        sight.ClearRoad();
        sight.tank.Place(Route(12.),0.);
        sight.war.hatchOpen=true;
        sight.war.hatch=1.;
        sight.s.ticks=DiveTicks-SirenTicks-50;
        sight.s.air={Lane(32.),0,.35};
        const auto p=sight.tank.hull.position;
        if (hidden) sight.land.Add(Kind::Spruce,p.x+6.,p.y);
        sight.StepFor(72);
        CHECK(sight.tank.hull.speed>0.);
        sight.StepFor(246);
        CHECK(hidden ? sight.tank.hull.speed>=0. : sight.tank.hull.speed<-.6);
    }
}

void CraterPassage()
{
    for (int at:{68,176,206,340})
    {
        Scenario trial(at==340?921:at+20,true);
        trial.ClearRoad();
        trial.s.air={Lane(at),0,.54};
        trial.StepFor(DiveTicks-SirenTicks);
        if (at==68) CHECK(trial.tank.hull.speed>1. && !trial.land.crater.active);
        trial.StepFor(SirenTicks);
        if (at==68) CHECK(std::abs(trial.tank.hull.speed)>.5);
        std::printf("Crater at %d m. Distance at impact %.2f m, %d HP.\n",at,
            std::sqrt((trial.tank.hull.position-Lane(at)).FlatSq()),trial.war.health);
        trial.StepFor(RoundTicks);
        CHECK(trial.land.crater.active && trial.s.result==Result::Reached && trial.s.Arrivals()==3);
        CHECK(trial.s.ticks<RoundTicks-1000 && trial.war.health==MaxHealth);
    }
}

void WreckInCrater()
{
    // At a round-ending impact the final packet must carry the resting
    // pose. If someone escaped, the actual hull keeps falling every tick.
    for (bool outside:{false,true}) for (Vec offset:{Vec{},Vec{1.5,0,0},Vec{0,-1.2,0}})
    {
        Checks::Run r(6,62);
        r.Start();
        r.tank.Place(Lane(88.),RouteHeading(88.));
        auto& s=r.s;
        if (outside)
        {
            const int driver=s.AtStation(0);
            r.game.Command(driver,s.revision,Action::Dismount);
            r.Tick(520);
            CHECK(s.people[driver].OnFoot() && s.people[driver].Alive());
            r.war.units[3].p=Route(115.,7.);
            s.feet[3].support=Support::Ground;
        }
        const auto start=r.tank.hull;
        r.war.health=1;
        s.ticks=DiveTicks-1;
        s.air={r.world.Ground(start.Point(offset)),0,start.yaw};
        Art::CraterLanding landing;
        landing.Present(r.tank,r.world.crater,false,Step);
        double first=0.,early=0.,last=0.;
        for (int i=0;i<160;++i)
        {
            r.Tick(1);
            const auto& display=landing.Present(r.tank,r.world.crater,s.Finished(),Step);
            last=start.position.z-display.hull.position.z;
            if (i==0) first=last;
            if (i==22) early=last;
        }
        const auto& h=r.tank.hull;
        CHECK(r.world.crater.active && !r.war.health && s.Finished()!=outside);
        CHECK(s.ticks==DiveTicks+(outside?159:0));
        CHECK(std::abs(first)<.003 && early>.12 && early<.36 && last>.62);
        CHECK(std::abs(start.position.z-h.position.z-last)<.01);
        CHECK((start.position-h.position).FlatSq()<Square(.02) && !h.speed && !h.yawRate);
        if (offset.x) CHECK(h.pitch.value<start.pitch.value-.21);
        if (offset.y) CHECK(h.roll.value<start.roll.value-.16);
        if (!offset.x && !offset.y) CHECK(last>.94 && last<1.27);
        Frame frame;
        int id=-1;
        CHECK(frame.Decode(r.SnapshotTest(1),id) && std::abs(frame.scene.hull.position.z-h.position.z)<.02);
        CHECK(std::abs(frame.scene.hull.pitch.value-h.pitch.value)<.01);
        CHECK(std::abs(frame.scene.hull.roll.value-h.roll.value)<.01);
        // A respawn or a different map must not inherit the wreck animation.
        r.tank.Place(Lane(42.),RouteHeading(42.));
        CHECK(&landing.Present(r.tank,{},false,Step)==&r.tank);
    }
    // A direct hit on the last tick may leave a healthy tank alive.
    Checks::Run timed(6);
    timed.Start();
    timed.tank.Place(Lane(88.),RouteHeading(88.));
    const auto initial=timed.tank.hull.position;
    timed.s.ticks=RoundTicks-1;
    timed.s.air={timed.world.Ground(initial),RoundTicks-DiveTicks,0.};
    timed.Tick(1);
    CHECK(timed.s.result==Result::Time && timed.war.health==MaxHealth-49);
    CHECK(initial.z-timed.tank.hull.position.z>.94);
    CHECK(timed.war.wear.count==2 && timed.war.wear.spots[1].turret);
    timed.SnapshotTest(1);

    Sherman far;
    far.Place(Lane(58.),RouteHeading(58.));
    const auto h=far.hull;
    far.SettleInCrater({Lane(88.),true},true);
    CHECK(far.hull.position.z==h.position.z && far.hull.pitch.value==h.pitch.value);
}

void DangerAtTrack()
{
    Scenario t;
    t.Alone();
    auto& s=t.s;
    t.war.units[0].p=Route(300.);
    t.StepFor(793);
    CHECK(s.people[0].OnFoot() && s.feet[3].task==Task::Repair && t.squad.mechanic==0);
    t.match.Kill(0);
    t.StepFor(1020);
    CHECK(t.squad.repairLoss>0 && t.squad.safeAfter>s.ticks);
    for (const auto& p:s.people)
        if (p.Alive() && !p.Defender()) CHECK(!p.OnFoot() && p.next!=ExitSeat);
    t.match.Kill(s.AtRole(1));
    const int last=s.AtRole(2);
    CHECK(s.Count(false,true)==1 && last>=0);
    t.StepFor(741);
    CHECK(t.squad.escaping && s.people[last].OnFoot());
    CHECK(s.feet[5].task!=Task::Repair && s.feet[5].travel>4. && (t.war.damage&TrackFault));

    Scenario ears;
    ears.Alone();
    auto& g=ears.s;
    auto& intruder=ears.war.units[0];
    intruder.p=Route(300.);
    ears.StepFor(800);
    const auto mechanic=ears.war.units[3].p;
    const auto away=Direction(ears.tank.hull.yaw).Right()*ears.war.wear.TrackSide();
    intruder.p=ears.land.Ground(mechanic+away*6.4);
    g.feet[0].stance=Stance::Crouch;
    g.feet[0].travel=2.;
    ears.StepFor(11);
    CHECK(ears.squad.heardUntil<g.ticks);
    g.feet[0].stance=Stance::Stand;
    g.feet[0].travel=3.;
    ears.StepFor(11);
    CHECK(ears.squad.heardUntil>g.ticks && ears.squad.safeAfter>g.ticks);
}

void Specialists()
{
    SpecialistKits();
    RadioAndBomb();
    GunStations();
    Suppression();
    PassingRounds();
    DiveWarning();
    CraterPassage();
    WreckInCrater();
    DangerAtTrack();
}
}
