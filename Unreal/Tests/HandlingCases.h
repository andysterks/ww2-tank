#pragma once
#include "Art/AmbushArt.h"

namespace Patrol::Ambush::HandlingChecks
{
void KitWeight()
{
    Field land;
    Battle war;
    Sherman tank;
    tank.Place(Route(-24.));
    const auto move=[&](Foot& body,const Input& input,int ticks)
    {
        Enemy man;
        man.p=Route(0.);
        for (int i=0;i<ticks;++i) Walk(land,war,tank,man,body,input,Step);
    };

    Input go;
    go.forward=1.;
    for (auto stance:{Stance::Stand,Stance::Crouch,Stance::Prone})
    {
        Foot full;
        full.stance=stance;
        Foot free=full;
        free.specialty=Specialty::Engineer;
        free.rockets=0;
        free.kit=Kit::Rifle;
        Foot rifle=full;
        rifle.kit=Kit::Rifle;
        move(full,go,200);
        move(free,go,200);
        move(rifle,go,200);
        CHECK(std::abs(full.travel/free.travel-.9)<.001 && std::abs(rifle.travel-full.travel)<.001);
    }
    go.sprint=true;
    Foot heavy;
    move(heavy,go,200);
    CHECK(heavy.running && std::abs(heavy.velocity.x-4.25*.85)<.001);
    CHECK(std::abs(1.-heavy.breath-.116*2.*1.25)<.0001 && heavy.exertion==1.);
    double speed=heavy.velocity.x;
    for (int rounds=RocketCount-1;rounds>=0;--rounds)
    {
        Foot lighter;
        lighter.kit=Kit::Rifle;
        lighter.rockets=rounds;
        move(lighter,go,200);
        CHECK(lighter.velocity.x>speed && lighter.velocity.x<4.25 && lighter.breath>heavy.breath);
        speed=lighter.velocity.x;
        lighter.specialty=Specialty::Engineer;
        CHECK((lighter.LoadFraction()>0.)==(rounds>0));
    }
    move(heavy,{},400);
    CHECK(heavy.exertion==0. && heavy.breath==1.);

    Foot held;
    Input aim;
    aim.aiming=true;
    aim.sprint=aim.steady=true;
    move(held,aim,78);
    CHECK(!held.running && held.steady==1. && held.breath<1.);
    move(held,aim,403);
    CHECK(held.winded>0. && held.steady==0. && held.exertion>.7);
    aim.sprint=aim.steady=false;
    move(held,aim,340);
    CHECK(held.strain==1.);
    move(held,{},315);
    CHECK(held.strain==0. && held.steady==0.);
}

void Breathing()
{
    const auto total=[](Foot f)
    {
        double sum=0.;
        for (int i=0;i<500;++i)
            for (bool side:{false,true}) sum+=Square(WeaponSway(f,i*Step,side));
        return std::sqrt(sum);
    };
    Foot f;
    f.kit=Kit::Launcher;
    const double base=total(f);
    CHECK(base>0.);
    f.kit=Kit::Rifle;
    CHECK(std::abs(base/total(f)-1.40)<1.e-6);
    f.kit=Kit::Launcher;
    f.steady=1.;
    CHECK(std::abs(total(f)/base-.32)<1.e-6);
    f.shock=1.;
    CHECK(total(f)>4.*base);
    f.shock=f.steady=0.;
    f.stance=Stance::Crouch;
    CHECK(std::abs(total(f)/base-.58)<1.e-6);
    f.stance=Stance::Stand;
    f.strain=1.;
    CHECK(total(f)>base*2.);
    f.strain=0.;
    f.exertion=1.;
    CHECK(total(f)>base*2.);
    f.gun=0;
    CHECK(total(f)==0.);
    f.gun=-1;
    f.kit=Kit::Glasses;
    CHECK(total(f)==0.);
}

void Cloud()
{
    LaunchSmoke launch{{14.,0.,1.37},0.,27};
    CHECK(!launch.Active(26) && launch.Active(27) && launch.Active(1226) && !launch.Active(1227));
    const auto peak=launch.Volume(1.),late=launch.Volume(8.);
    CHECK(peak.center.x<launch.origin.x && peak.radius>2. && peak.height>1.2);
    CHECK(late.center.z>peak.center.z+2. && late.density<peak.density*.5);
    const Vec a=peak.center-Vec{7.,0.,0.},b=peak.center+Vec{7.,0.,0.};
    CHECK(peak.Transmission(a,b)<.06 && std::abs(peak.Transmission(a,b)-peak.Transmission(b,a))<1.e-8);
    CHECK(peak.Transmission(a,a)==1. && peak.Transmission(a,a+Vec{1.,0.,0.})==1.);
    const Vec rise{0.,0.,peak.height*1.05};
    CHECK(peak.Transmission(a+rise,b+rise)==1. && peak.Transmission(peak.center,b)>.1);
    CHECK(launch.Volume(12.).Transmission(a,b)==1.);
    State state;
    state.smoke[0]=launch;
    state.ticks=127;
    CHECK(state.SmokeView(a,b)==peak.Transmission(a,b));
    state.ticks=1227;
    CHECK(state.SmokeView(a,b)==1.);
    Art::Mesh first,replay;
    Art::LaunchPlume(first,launch,1.,a);
    Art::LaunchPlume(replay,launch,1.,a);
    CHECK(first.vertices.size()>=80 && first.indices==replay.indices);
    bool same=first.vertices.size()==replay.vertices.size();
    for (size_t i=0;same && i<first.vertices.size();++i)
    {
        const auto& v=first.vertices[i];
        const auto& w=replay.vertices[i];
        same=(v.Point()-w.Point()).Length()==0. && v.color==w.color &&
            (v.color>>24)>0 && std::abs(v.Normal().Length()-1.)<1.e-5;
    }
    CHECK(same);
    Art::Mesh expired;
    Art::LaunchPlume(expired,launch,12.,a);
    CHECK(expired.vertices.empty());
}

void Locate()
{
    for (int scene=0;scene<3;++scene)
    {
        SquadChecks::Scenario r;
        r.Alone();
        const auto hull=r.tank.hull.position;
        const auto behind=Surface(hull.x-37.,hull.y);
        // Nobody in front of the tank. Does the AI see a plume there?
        r.war.units[0].p=behind;
        const Vec plume=Surface(hull.x+(scene==1?-32.:32.),hull.y)+Vec{0,0,1.49};
        if (scene==2) r.land.Add(Kind::Cottage,hull.x+14.,hull.y);
        r.s.smoke[0]={plume,Pi,r.s.ticks};
        const auto& search=r.squad.smokeSearch;
        r.StepFor(21);
        CHECK(search.fired<0);
        r.StepFor(150);
        CHECK(!r.squad.contacts[0].clear && r.squad.target!=0);
        if (scene)
        {
            CHECK(search.fired<0 && search.burst<0);
            continue;
        }
        CHECK(search.fired>=0 && search.burst>=search.observed+72);
        CHECK((search.point-plume).Length()<4. && (search.point-behind).Length()>50.);
        const Vec fixed=search.point;
        r.war.units[0].p=Surface(behind.x,behind.y+7.);
        r.StepFor(220);
        CHECK((fixed-search.point).Length()==0.);
        r.StepFor(300);
        CHECK(!search.Recent(r.s.ticks));
    }
}

void Sights()
{
    Checks::Run r;
    r.Start();
    auto& f=r.s.feet[0];
    Input aim;
    aim.aiming=true;
    aim.yaw=.41;
    aim.pitch=.73;
    for (int i=0;i<140;++i) { r.game.Move(1,r.s.revision,aim); r.Tick(1); }
    CHECK(f.ads==1. && !f.shock);
    const double yaw=f.yaw+WeaponSway(f,r.war.elapsed,true);
    const double pitch=f.pitch+WeaponSway(f,r.war.elapsed,false);
    CHECK(std::abs(yaw-f.yaw)+std::abs(pitch-f.pitch)>.002);
    r.game.Command(1,r.s.revision,Action::FireFoot);
    const auto& man=r.war.units[0];
    const Vec v=man.velocity;
    // The only allowed deviation from the sight is the existing dispersion.
    CHECK(man.inFlight && std::abs(std::atan2(v.y,v.x)-yaw)<=.000661);
    CHECK(std::abs(std::atan2(v.z,std::sqrt(v.FlatSq()))-pitch)<=.000661);
    CHECK(r.s.smoke[0].Active(r.s.ticks));
    r.Tick(LaunchSmoke::Lifetime);
    const auto bytes=r.SnapshotTest(0);
    Frame copy;
    int slot=-1;
    CHECK(copy.Decode(bytes,slot) && copy.state.smoke[0].fired<0);
}

void HoldPosition()
{
    // A manually held Sherman in the specialist test must stay put. An
    // active defender on foot does not otherwise stop an automatic driver.
    SquadChecks::Scenario r(2,false,-3);
    r.s.ready=1;
    r.squad.hold=true;
    const Vec origin=r.tank.hull.position;
    r.StepFor(200);
    CHECK(r.squad.hold && (r.tank.hull.position-origin).FlatSq()<.001);
    r.squad.hold=false;
    r.StepFor(200);
    CHECK((r.tank.hull.position-origin).FlatSq()>1.);
}

void FollowUp()
{
    // This layout offers a second clear shot after the covered reload.
    SquadChecks::Scenario r(13,true,-2);
    r.squad.SkipBriefing();
    const auto& mate=r.squad.defenders[1];
    const auto& man=r.war.units[1];
    while (!r.s.Finished() && r.s.ticks<5400 &&
        (man.shots!=1 || mate.lastAligned+1!=r.s.ticks || mate.lastAligned-mate.lockedSince<80)) r.StepFor(1);
    CHECK(man.shots==1 && mate.lastAligned+1==r.s.ticks);
    const int interrupted=r.s.ticks;
    r.s.feet[1].shock=.56;
    r.StepFor(95);
    CHECK(man.shots==1 && (mate.lastAligned<interrupted || mate.lockedSince>interrupted));
    while (!r.s.Finished() && r.s.ticks<7200 && man.shots<2) r.StepFor(1);
    CHECK(man.shots==2 && mate.lockedSince>interrupted && r.s.ticks-mate.lockedSince>=100);
}

void All()
{
    KitWeight();
    Breathing();
    Cloud();
    Locate();
    Sights();
    HoldPosition();
    FollowUp();
}
}
