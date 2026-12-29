#pragma once

namespace Patrol::Ambush::CasualtyChecks
{
void HitLocations()
{
    Enemy man;
    man.player=true;
    man.kind=Unit::Rocket;
    man.hp=SoldierHealth;
    for (int i=0;i<4;++i) CHECK(!man.Wound(0,SmallArm::Pistol,HitZone::Arm,5.) && !man.down);
    CHECK(man.hp==1);
    CHECK(!man.Wound(0,SmallArm::Pistol,HitZone::Leg,5.) && man.down);
    CHECK(man.Wound(0,SmallArm::Pistol,HitZone::Chest,5.) && !man.hp);
    for (SmallArm gun:{SmallArm::Pistol,SmallArm::MP40,SmallArm::Thompson,SmallArm::Rifle,
                       SmallArm::Browning30,SmallArm::Browning50})
    {
        CHECK(BulletDamage(gun,HitZone::Chest,9.)>BulletDamage(gun,HitZone::Arm,9.));
        CHECK(BulletDamage(gun,HitZone::Leg,9.)<SoldierHealth);
        CHECK(BulletDamage(gun,HitZone::Head,162.)>=SoldierHealth);
    }
    CHECK(BulletDamage(SmallArm::Browning50,HitZone::Chest,40.)>=SoldierHealth);
    CHECK(BulletDamage(SmallArm::Browning50,HitZone::Chest,168.)<SoldierHealth);
    CHECK(BulletDamage(SmallArm::Rifle,HitZone::Arm,25.)<SoldierHealth);
    CHECK(BulletDamage(SmallArm::Pistol,HitZone::Chest,5.)*2<SoldierHealth);

    Field land;
    Sherman t;
    t.Place(Route(14.),0.);
    Battle w;
    const Vec pos=t.hull.position;
    w.count=1;
    auto& victim=w.units[0];
    victim.kind=Unit::Rocket;
    victim.members=1;
    victim.hp=SoldierHealth;
    victim.p=land.Ground(pos+Vec{12.,0.,0.});
    victim.player=true;
    victim.aim=0.;
    const auto line=[&](double y,double z) {
        const auto start=victim.p+Vec{-4.,y,z};
        const auto c=w.Trace(land,start,start+Vec{8.,0.,0.},{},true);
        CHECK(c.hit && c.actor==0);
        return c.zone;
    };
    CHECK(line(0.,1.59)==HitZone::Head);
    CHECK(line(0.,1.12)==HitZone::Chest);
    CHECK(line(.233,1.12)==HitZone::Arm);
    CHECK(line(0.,.35)==HitZone::Leg);
    victim.prone=true;
    CHECK(line(0.,.39)==HitZone::Chest); // rear shot meets the back first
    CHECK(line(0.,.48)==HitZone::Head);
    victim.hp=victim.members=0;
    auto steel=[&](SmallArm gun,double elevation) {
        t.events.clear();
        w.RifleShot(land,t,0,t.hull.Point({14.,0.,elevation}),t.hull.Forward()*-1.,gun);
        for (const Event& e:t.events) if (e.type==EventType::SmallArms) return e.amount;
        return 100;
    };
    for (SmallArm gun:{SmallArm::Pistol,SmallArm::MP40,SmallArm::Rifle,SmallArm::Browning30,SmallArm::Browning50})
    {
        const int result=steel(gun,1.15);
        CHECK(OnSteel(result) && ImpactWeapon(result)==gun);
        CHECK(steel(gun,4.)==0);
    }
    land.Add(Kind::Cottage,pos.x+8.,pos.y);
    CHECK(steel(SmallArm::Rifle,1.15)==0);
}

void Treatment()
{
    Checks::Run r(6);
    r.Start();
    auto& s=r.s;
    const int me=s.AtRole(3), friendSlot=s.AtRole(4);
    auto& f=s.feet[0];
    auto& ally=s.feet[1];
    auto& man=r.war.units[0];
    const Vec p=r.tank.hull.position;
    man.p=r.world.Ground(p+Vec{15.,0.,0.});
    auto& mate=r.war.units[1];
    mate.p=r.world.Ground(man.p+Vec{0.,1.53,0.});
    const auto hold=[&](int slot,int ticks,bool active=true) {
        Input in;
        in.aid=active;
        for (int n=0;n<ticks;++n) { r.game.Move(slot,s.revision,in); r.Tick(1); }
    };
    CHECK(!man.Wound(0,SmallArm::Pistol,HitZone::Arm,3.));
    r.Tick(1);
    CHECK(f.bleed==BleedTicks-1 && !f.down && f.bandage && f.condition==10);
    CHECK(s.AidTarget(r.war,r.world,me)==0);
    hold(me,125);
    CHECK(f.Treating() && f.patient==0 && f.care==125 && f.bandage);
    r.SnapshotTest(me);
    r.SnapshotTest(s.AtRole(0));
    CHECK(s.AidTarget(r.war,r.world,friendSlot)==-1);
    hold(me,1,false);
    CHECK(!f.Treating() && !f.care && f.bandage);
    hold(me,DressTicks-1);
    CHECK(f.bandage && f.bleed);
    hold(me,1);
    CHECK(!f.bandage && !f.bleed && man.hp==10 && !f.Treating());
    CHECK(!man.Wound(0,SmallArm::Pistol,HitZone::Chest,3.));
    r.Tick(1);
    CHECK(f.condition==5 && f.bleed && s.AidTarget(r.war,r.world,me)<0);
    CHECK(s.AidTarget(r.war,r.world,friendSlot)==0);
    hold(friendSlot,70);
    CHECK(ally.patient==0 && ally.bandage);
    mate.p.x+=4.;
    hold(friendSlot,1);
    CHECK(!ally.Treating() && ally.bandage);
    hold(friendSlot,1,false);
    mate.p.x-=4.;
    CHECK(!man.Wound(0,SmallArm::Pistol,HitZone::Leg,3.));
    CHECK(!man.Wound(0,SmallArm::Pistol,HitZone::Leg,3.));
    r.Tick(1);
    CHECK(f.down && f.bleed==RescueTicks-1 && !s.Mobile(s.people[me]));
    const Vec before=man.p;
    r.game.Command(me,s.revision,Action::FireFoot);
    r.game.Move(me,s.revision,{1.,0.});
    r.Tick(18);
    CHECK((man.p-before).Length()<.02 && man.prone && !man.shots);
    hold(friendSlot,LiftTicks-1);
    CHECK(f.down && ally.Treating() && ally.bandage);
    r.SnapshotTest(friendSlot);
    r.SnapshotTest(s.AtRole(0));
    hold(friendSlot,1);
    CHECK(!f.down && !f.bleed && !ally.bandage && !f.bandage && !man.down);
    CHECK(man.hp==4 && f.stance==Stance::Prone && s.Mobile(s.people[me]));
    CHECK(man.Wound(0,SmallArm::Rifle,HitZone::Head,5.));
    r.Tick(1);
    CHECK(s.people[me].dead && !f.down && !f.bleed && s.Valid(me));
    r.SnapshotTest(me);
    // A soldier still able to walk expires at exactly thirty seconds.
    CHECK(!mate.Wound(0,SmallArm::Pistol,HitZone::Arm,3.));
    r.Tick(BleedTicks-1);
    CHECK(!s.people[friendSlot].dead && ally.bleed==1);
    r.Tick(1);
    CHECK(s.people[friendSlot].dead && !ally.bleed && !ally.down);
}

void Hatches()
{
    Checks::Run r(6);
    r.Start();
    auto& s=r.s;
    auto& w=r.war;
    auto& t=r.tank;
    const int commander=s.AtRole(2), driver=s.AtRole(0);
    const auto action=[&](int slot,Action a,double arg=0.) { r.game.Command(slot,s.revision,a,{arg}); };
    action(commander,Action::Hatch);
    r.Tick(105);
    action(commander,Action::Mount);
    r.Tick(245);
    CHECK(w.mg.Manned());
    const int belt=w.mg.rounds;
    action(commander,Action::Dismount);
    CHECK(!w.mg.Busy() && s.people[commander].next==ExitSeat && s.people[commander].transfer<.45);
    r.Tick(39);
    CHECK(s.people[commander].OnFoot() && s.feet[5].support==Support::Roof && w.mg.rounds==belt);
    CHECK(s.lids[2].open && s.lids[2].lift==1. && !w.Exposed());
    CHECK(s.NearbyLid(t,w.units[5].p)==2);
    action(commander,Action::Hatch);
    r.Tick(50);
    CHECK(!s.lids[2].open && std::abs(s.lids[2].lift-.5)<.001);
    r.SnapshotTest(driver);
    r.Tick(50);
    CHECK(!s.lids[2].lift);
    action(driver,Action::Dismount);
    r.Tick(50);
    CHECK(s.lids[0].open && std::abs(s.lids[0].lift-.5)<.001 && !s.lids[1].open);
    r.Tick(125);
    const Vec here=t.hull.Inverse(w.units[3].p-t.hull.position);
    CHECK(s.people[driver].OnFoot() && s.feet[3].support==Support::Deck);
    CHECK((here-StationHatch(t,0).landing).Length()<.15 && here.x>1.5);
    r.Tick(195);
    CHECK(s.lids[0].lift==1. && s.NearbyLid(t,w.units[3].p)==0);
    action(driver,Action::Hatch);
    r.Tick(110);
    CHECK(!s.lids[0].open && !s.lids[0].lift);
    action(driver,Action::Transfer,0.);
    r.Tick(120);
    CHECK(s.lids[0].open && s.lids[0].lift==1.);
    r.Tick(66);
    CHECK(s.Can(driver,0) && !s.lids[0].open && s.lids[0].lift>.8);
    r.Tick(102);
    CHECK(!s.lids[0].lift && !s.lids[2].lift);
    r.SnapshotTest(commander);
}

void Aftermath()
{
    Field land;
    const Vec p=Surface(12.,-5.);
    Art::Fallen body;
    body.Start({p,0.,.28,Fall::Shot},413,&land,Art::Layer::Count,Art::Fallen::Origin::Ground,true);
    CHECK(body.Eyes().p.z-p.z<.56);
    body.Advance(4.);
    CHECK(body.Resting() && !body.Fragmented());
    const Vec start=body.Location();
    Art::Fallen::Contact miss;
    body.Intersect(start+Vec{-3.,0.,2.},start+Vec{3.,0.,2.},miss);
    CHECK(miss.node<0);
    Art::Fallen::Contact hit;
    body.Intersect(start+Vec{0.,0.,2.},start-Vec{0.,0.,.16},hit);
    CHECK(hit.node>=0);
    body.Jolt(hit,{1.,0.,.015},2.8);
    CHECK(!body.Resting());
    body.Advance(.12);
    CHECK((body.Location()-start).Length()>.001);
    body.Advance(4.);
    Vec point;
    const Vec last=body.Location();
    CHECK(!body.Blast(land,p+Vec{7.,0.,0.},2.,point) && !body.Fragmented());
    CHECK(body.Blast(land,land.Ground(last),2.,point) && body.Fragmented() && !body.Resting());
    CHECK((body.Location()-last).Length()<.0001);
    double height=0.;
    bool contact=false, bounced=false;
    for (int i=0;i<400;++i)
    {
        body.Advance(Step);
        const Vec at=body.Location()+body.BodyPose().head.p;
        const double h=at.z-land.Elevation(at);
        height=std::max(height,h);
        if (height>1. && h<.185) contact=true;
        if (contact && h>.24) bounced=true;
    }
    CHECK(body.Resting() && height>1. && bounced);
}

void SquadFire()
{
    // Put the only enemy off the bow centreline. Check actual rounds fired,
    // not just the decision flags. The coax can fire during a main reload.
    // Isolate each mount so the first burst cannot kill the only
    // target before the other gunner has had a chance to fire.
    for (Mount mount:{Mount::Bow,Mount::Coax}) for (int blocked=0;blocked<=1;++blocked)
    {
        SquadChecks::Scenario r;
        r.Alone();
        auto& idle=mount==Mount::Bow?r.war.coax:r.war.bow;
        idle.rounds=idle.spare=0;
        auto& target=r.war.units[0];
        target.p=r.land.Ground(target.p+Vec{0.,2.25,0.});
        if (blocked) r.land.Add(Kind::Cottage,r.tank.hull.position.x+16.,target.p.y);
        r.tank.gun.reload=6.;
        bool bow=false,coax=false;
        for (int i=0;i<422;++i)
        {
            r.StepFor(1);
            for (const Event& event:r.tank.events)
            {
                if (event.type!=EventType::MachineGun) continue;
                bow|=FiredFrom(event.amount)==Mount::Bow;
                coax|=FiredFrom(event.amount)==Mount::Coax;
            }
        }
        CHECK(!r.tank.gun.shots && bow==(!blocked && mount==Mount::Bow) && coax==(!blocked && mount==Mount::Coax));
    }
}

void BreakContact()
{
    int launched=0, reloads=0, completed=0;
    bool interrupted=false, changedAngle=false;
    for (int seed=1;seed<=4;++seed)
    {
        SquadChecks::Scenario r(seed,true,-2);
        r.squad.SkipBriefing();
        const auto& mate=r.squad.defenders[1];
        const auto& f=r.s.feet[1];
        const auto& man=r.war.units[1];
        int shot=-1;
        bool loading=false, ready=false;
        Vec original;
        // A casualty before the reload is legitimate. Reloading at the
        // firing point never is. Include one interruption and a second shot.
        for (int tick=0;tick<11500 && !r.s.Finished() && man.Up();++tick)
        {
            r.StepFor(1);
            for (const auto& e:r.tank.events) if (e.type==EventType::EnemyShot && e.index==1)
            {
                if (shot<0) original=man.p;
                else if (ready) changedAngle=(man.p-original).FlatSq()>Square(3.65);
                ++launched;
                shot=tick;
                CHECK(mate.relocating && !f.loaded && f.task!=Task::Reload);
            }
            if (shot<0) continue;
            if (ready && changedAngle) break;
            if (f.task==Task::Reload && !loading)
            {
                ++reloads;
                loading=true;
                CHECK((man.p-mate.firedFrom).FlatSq()>Square(3.65));
                CHECK(mate.screened>=0 && r.s.Clock()-mate.screened>=32);
                CHECK(f.stance!=Stance::Stand && !f.running && f.velocity.Length()<.28);
                const auto eye=FootEye(man,f);
                CHECK(r.land.Trace(eye,mate.threat).hit);
                CHECK(r.land.Trace(eye,mate.threat+Vec{0,0,1.28}).hit);
            }
            if (loading && !interrupted && seed==2)
            {
                r.s.feet[1].shock=.9;
                r.StepFor(1);
                CHECK(f.task!=Task::Reload && !f.loaded && mate.relocating && mate.screened<0);
                interrupted=true;
            }
            if (loading && f.loaded)
            {
                ++completed;
                if (seed!=3) break;
                ready=true;
            }
            if (f.task!=Task::Reload) loading=false;
        }
    }
    CHECK(launched>=3 && reloads>=2 && completed>=2);
    CHECK(interrupted && changedAngle);
}

void Run()
{
    HitLocations();
    Treatment();
    Hatches();
    Aftermath();
    SquadFire();
    BreakContact();
}
}
