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

    // Traverse the whole effect with a view straight down the vent and a
    // side view. The geometry budget is independent of the display rate.
    fire={};
    fire.Advance(false,0.);
    size_t peak=0;
    for (int step=0;step<232;++step)
    {
        fire.Advance(true,1./30.);
        fire.Place(roof,seam);
        Art::Mesh flames,smoke;
        auto lamp=fire.Draw(flames,smoke,land,roof.p+(step%2?Vec{0.,0.,8.}:Vec{7.,-4.,0.}),1);
        peak=std::max(peak,flames.vertices.size());
        bool valid=lamp.intensity>=0. && lamp.intensity<=1.;
        for (const auto* mesh:{&flames,&smoke})
        {
            valid&=mesh->vertices.size()<2400 && mesh->indices.size()*2==mesh->vertices.size()*3;
            for (const auto& v:mesh->vertices)
                valid&=std::abs(v.Normal().Length()-1.)<.001 && (v.Point()-base).Length()<35. && (v.color>>24)>0;
        }
        CHECK(valid);
        if (fire.age<.55 || !fire.Active())
            CHECK(flames.vertices.empty() && smoke.vertices.empty() && !lamp.intensity);
        if (step==69) CHECK(lamp.intensity>.52 && !smoke.vertices.empty() && !flames.vertices.empty());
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
