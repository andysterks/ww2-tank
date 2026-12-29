#pragma once

#include "Art/Cookoff.h"

namespace CookoffChecks
{
using namespace Patrol;
using Burn=Art::Cookoff;

static void Run()
{
    // The first frame of a late join has no ignition cue. Its lid has
    // already settled. A duplicated destruction notification is harmless.
    Burn old;
    old.Advance(true,.01);
    CHECK(!old.Active() && old.Hatch()>1.9);
    old.primed=true;
    old.Advance(true,.01);
    CHECK(!old.Active());
    old.Advance(false,.01);
    CHECK(old.Hatch()==0. && !old.Active());

    Field land;
    const auto base=land.Ground({});
    const Burn::Vent roof{base+Vec{0.,0.,2.79},{0,0,1}};
    const Burn::Vent seam{base+Vec{0.,-1.,1.65},Art::Unit({-.32,-.74,.19})};
    for (const int hz:{20,30,60,144})
    {
        Burn fire;
        fire.Advance(false,0.);
        std::array<int,Burn::charges.size()> count{};
        double peak=0.;
        for (int frame=1;frame<=hz*8;++frame)
        {
            fire.Advance(true,1./hz);
            fire.Place(roof,seam);
            peak=std::max(peak,fire.Hatch());
            for (size_t i=0;i<count.size();++i)
            {
                const auto c=Burn::charges[i];
                if (!fire.Fired(c)) continue;
                ++count[i];
                CHECK(fire.age>=c.time && fire.age<c.time+1./hz+.000001);
                CHECK((fire.sources[i].p-(c.side?seam:roof).p).Length()<.00001);
            }
            if (frame==hz*2)
            {
                const auto pause=fire.age;
                fire.Advance(true,0.);
                CHECK(fire.age==pause);
                for (auto c:Burn::charges) CHECK(!fire.Fired(c));
            }
        }
        for (auto n:count) CHECK(n==1);
        CHECK(!fire.Active() && peak>fire.Hatch()+.26 && peak<2.51);
    }
    Burn fire;
    fire.primed=true;
    fire.Advance(true,.73);
    fire.Place(roof,seam);
    const auto born=fire.sources[0];
    const auto saved=fire;
    fire.Advance(true,.04);
    fire.Place({roof.p+Vec{.05,.18,-.2},roof.axis},seam);
    CHECK((fire.sources[0].p-born.p).Length()<.0001 && fire.roof.p.z<born.p.z);
    CHECK(saved.age<fire.age && (saved.roof.p-roof.p).Length()<.0001);

    // Walk the entire burn in slow and fast clients. The hottest part of
    // the main jet should arrive above the hatch well after ignition. The
    // shorter side vent and the slower cooling wake have separate clocks.
    for (const int hz:{20,30,60,144})
    {
        fire={};
        fire.Advance(false,0.);
        double peak=0.,peakTime=0.,side=0.,first=0.;
        bool contained=true,detached=false,cooling=false;
        for (int frame=1;frame<=hz*8;++frame)
        {
            fire.Advance(true,1./hz);
            const auto main=fire.Jet(false,0);
            const auto secondary=fire.Jet(true,0);
            for (const auto& body:{main,secondary,Burn::Bed(fire.age,fire.age,false),Burn::Bed(fire.age,fire.age,true)})
            {
                const auto box=body.Bounds();
                contained&=box.x>=body.width && box.y>body.height && box.y>body.smoke &&
                    box.z>=0. && body.heat>=0. && body.heat<=1. && body.height>=0. && body.lift>=0.;
            }
            if (main.heat>.79 && main.height>peak) { peak=main.height; peakTime=fire.age; }
            if (fire.age<1.44) first=std::max(first,main.height);
            side=std::max(side,secondary.height);
            detached|=main.lift>.7 && main.heat>.12;
            cooling|=main.smoke>5. && main.heat<.21;
            if (fire.age<=Burn::charges.front().time || !fire.Active())
                contained&=!main.height && !secondary.height && !main.smoke && !secondary.smoke;
        }
        CHECK(contained);
        CHECK(detached);
        CHECK(cooling);
        CHECK(peak>7. && peak<9.6 && peakTime>2.51 && peakTime<Burn::ReplayTail);
        CHECK(first>4. && first<peak && side>1. && side<4.);
        const auto tail=Burn::Bed(9.,fire.age,false);
        CHECK(tail.height<2.4 && tail.smoke>8.);
    }

    // Only sparks use the particle mesh. It stays finite when viewed from
    // the side and straight down the hatch.
    fire={};
    fire.Advance(false,0.);
    size_t peak=0;
    for (int step=0;step<232;++step)
    {
        fire.Advance(true,1./30.);
        fire.Place(roof,seam);
        Art::Mesh sparks;
        auto lamp=fire.Draw(sparks,land,roof.p+(step%2?Vec{0.,0.,8.}:Vec{7.,-4.,0.}),1);
        peak=std::max(peak,sparks.vertices.size());
        bool valid=lamp.intensity>=0. && lamp.intensity<=1.;
        valid&=sparks.vertices.size()<1800 && sparks.indices.size()*2==sparks.vertices.size()*3;
        for (const auto& v:sparks.vertices)
            valid&=std::abs(v.Normal().Length()-1.)<.001 && (v.Point()-base).Length()<35. && (v.color>>24)>0;
        CHECK(valid);
        if (fire.age<.55 || !fire.Active())
            CHECK(sparks.vertices.empty() && !lamp.intensity);
        if (step==69) CHECK(lamp.intensity>.52 && !sparks.vertices.empty());
    }
    CHECK(peak>380);
    for (const auto type:{Unit::Panzer,Unit::Luchs,Unit::Tiger,Unit::Panther})
    {
        const Vec p=Burn::Roof(type);
        CHECK(p.z>0. && p.z<1.78 && p.y<0.);
        CHECK(!Art::EnemyShape(type,Art::Layer::BurntLid).vertices.empty());
        Enemy wreck;
        wreck.kind=type;
        wreck.hp=0;
        wreck.p=base;
        for (const auto aim:{0.,Pi*.5,Pi})
        {
            wreck.aim=aim;
            Art::Formation rig;
            Art::Assemble(wreck,rig);
            CHECK(rig[int(Art::Layer::Barrel)].empty());
            const auto barrel=rig[int(Art::Layer::BurntBarrel)].at(0);
            const auto deck=rig[int(Art::Layer::BurntHull)].at(0);
            const double angle=deck.pitch*std::cos(aim);
            const double span=Stats(type).length*.5-1.03;
            const double lip=deck.p.z+Stats(type).bodyHeight+(span+1.03)*std::sin(angle);
            CHECK(barrel.p.z+std::sin(barrel.pitch)*span>lip+.092);
        }
    }
    for (const auto type:{Unit::Rocket,Unit::Gun88,Unit::Pak38})
        CHECK(Art::EnemyShape(type,Art::Layer::BurntLid).vertices.empty());
}
}
