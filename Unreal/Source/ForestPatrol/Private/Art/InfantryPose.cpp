#include "Art/CharacterPose.h"

namespace Patrol::Art::Human
{
void Motion::Advance(const Enemy& man,const Ambush::Foot* foot,Vec base,int index,double dt,const Field* land)
{
    const Vec delta=base-previous;
    const bool snap=!initialized || delta.Length()>2.5 || dt>.25;
    const bool fixed=FieldGun(man.kind) || (foot && foot->gun>=0);
    const bool onKnee=fixed || man.working || man.Low() || man.prone || (foot && foot->task==Ambush::Task::Plant);
    const bool fast=!fixed && ((foot && foot->running) || std::abs(man.drive)>GroundTravel.sprint*.89);
    const double distance=std::sqrt(delta.FlatSq());
    const double speed=snap || dt<.0001 ? std::abs(man.drive) : std::max(distance/dt,std::abs(man.drive));
    auto ease=[&](double& value,double target,double rate)
    {
        value=snap ? target : Approach(value,target,dt*rate);
    };
    ease(low,onKnee?1.:0.,3.4);
    ease(crawl,man.prone && !fixed && !man.working?1.:0.,2.38);
    ease(moving,fixed?0.:Smooth(.08,.77,speed),7.);
    ease(sprint,fast?1.:0.,4.6);
    ease(sight,man.flash>0. || man.recoil>0. ? 1. : foot ? Clamp(foot->ads) : man.sees ? 1. : .12,6.);
    // Keep long weapons across the chest when close to a solid face.
    // Use the same eye as the sight line so the arms unfold on a lean.
    bool blocked=false;
    if (land && foot && !fixed && !man.prone && !man.working && man.flash<=0. && man.recoil<=0.)
    {
        const Vec eye=Ambush::FootEye(man,*foot);
        const auto hit=land->Trace(eye,eye+Direction(man.aim,man.elevation)*1.23);
        blocked=hit.index>=0 && land->objects[hit.index].Solid();
    }
    ease(screened,blocked?1.:0.,blocked?5.:8.);
    if (snap)
    {
        time=.493*index;
        step=index*1.79;
        travel=Direction(man.aim);
    }
    else if (distance>.0001)
    {
        travel=Normal(Mix(travel,{delta.x/distance,delta.y/distance,0.},Clamp(dt*13.)),Direction(man.aim));
        using Gait=Ambush::Foot;
        const double upright=Gait::WalkingStep+(Gait::RunningStep-Gait::WalkingStep)*sprint;
        const double down=Gait::CrouchingStep+(Gait::CrawlingStep-Gait::CrouchingStep)*crawl;
        step+=Pi*distance/(upright+(down-upright)*low);
    }
    time+=dt;
    yaw=man.aim;
    initialized=true;
    previous=base;
}

namespace
{
void Feet(Pose& p,Vec base,const Motion& m,bool ground,bool jump)
{
    const double crouch=Smooth(0.,1.,m.low);
    const double crawl=Smooth(0.,1.,m.crawl);
    const double dropping=crouch*(1.-m.moving*.94);
    const double stride=(.33+m.sprint*.185-.137*crouch)*m.moving;
    const Vec f=Direction(m.yaw);
    const Vec line{m.travel.Dot(f),m.travel.Dot(f.Right()),0.};
    const Basis belt=Turn(.38*std::atan2(p.spine.r.x.y,p.spine.r.x.x),1.21*crawl);
    for (int i=0;i<2;++i)
    {
        const double s=i ? 1. : -1.;
        const double cycle=m.step+i*Pi;
        const double swing=std::sin(cycle), lift=std::max(0.,std::cos(cycle));
        const double toe=Smooth(.23,.98,dropping);
        const Vec hip=p.spine.p+belt.Apply({.001,s*.096,-.008});
        Vec boot=Mix({-.009-.051*s,s*.153,.091},
            i ? Vec{-.627,.196,.218} : Vec{.233,-.176,.091},dropping);
        boot=boot+line*(swing*stride)+Up*((.111+.116*m.sprint)*lift*m.moving);
        double tip=i ? 1.403*toe : 0.;
        tip+=.54*lift*m.moving+.095*m.moving*swing;
        if (jump)
        {
            boot=boot+Vec{.16*s,0.,.163-.065*s};
            tip+=.437-.237*s;
        }
        Vec proneBoot=hip+Vec{-.748+.08*swing*m.moving,s*(.081+.062*swing*m.moving),0.};
        proneBoot.z=.137+.048*m.moving*lift;
        boot=Mix(boot,proneBoot,crawl);
        if (ground)
        {
            const Vec at=base+f*boot.x+f.Right()*boot.y;
            boot.z+=Clamp(Height(at.x,at.y)-Height(base.x,base.y),-.053,.093);
        }
        const Vec leg=boot-hip;
        if (leg.Length()>.836) boot=hip+Normal(leg)*.836;
        const Vec pole=Mix(Vec{1.,s*(.36+.23*dropping),i?-1.61*dropping:.127*dropping},
            Vec{.17,s*.84,-.26},crawl);
        p.Leg(i,hip,{boot,Turn(s*.17+(i?.232*toe:0.),tip*(1.-crawl)+1.16*crawl,-s*.47*crawl)},pole);
    }
    p.FoldSkirt();
}

struct Grasp
{
    Joint hand;
    Vec pole;
    double open=0.;
};

// Both palms follow a single rigid weapon. Fit the weapon to the reachable
// volume first, then solve for the elbows. This also handles steep aim angles.
void Carry(Pose& p,const Grasp (&hands)[2])
{
    for (int pass=0;pass<3;++pass)
        for (int i=0;i<2;++i)
        {
            const double s=i?1.:-1.;
            const Joint hand=hands[i].hand;
            const Vec shoulder=p.spine.Point({.008,s*(p.american?.201:.193),.468});
            const Vec wrist=p.weapon.Point(hand.Point({-.084,.024*s,-.019}));
            const Vec reach=wrist-shoulder;
            if (reach.Length()>.574) p.weapon.p=p.weapon.p-Normal(reach)*(reach.Length()-.574);
        }
    for (int i=0;i<2;++i)
    {
        const Grasp& g=hands[i];
        const Joint hand=p.weapon.Child(g.hand.p,g.hand.r);
        p.Arm(i,hand,g.pole,g.open);
    }
}

void Work(Pose& p,const Motion& m,bool repair,bool climb,bool fixed,int member)
{
    const double swing=std::sin(m.time*8.16);
    if (repair)
    {
        p.prop=Prop::Spanner;
        p.weapon={{.485,.102,.593+.008*swing},Turn(.16,1.09+.52*swing)};
    }
    for (int i=0;i<2;++i)
    {
        const double s=i?1.:-1.;
        const Vec pole{-.58,.55*s,-1.};
        if (repair && i)
        {
            p.Arm(i,p.weapon.Child({-.237,0.,0.},Turn(0.,-.63)),pole);
            continue;
        }
        const Vec shoulder=p.spine.Point({.008,.195*s,.468});
        const double push=fixed ? member?.091:-.091 : 0.;
        const Vec offset=climb ? Vec{.437,-s*.051,.112} : Vec{.383,-s*.033+push,-.154+.026*swing};
        p.Arm(i,{shoulder+offset,Turn(-s*.43,.45,1.12*s)},pole,climb?.71:.32);
    }
}

void Glasses(Pose& p,double screened)
{
    p.prop=Prop::Glasses;
    const Joint raised{p.Eyes()+p.head.r.x*.031,p.head.r};
    const Joint lowered{p.spine.Point({.236,0.,.432}),Turn(0.,.41)};
    p.weapon=Blend(raised,lowered,screened);
    Grasp hands[2];
    for (int i=0;i<2;++i)
    {
        const double s=i ? 1. : -1.;
        hands[i]={{{.051,s*.07,-.013},Turn(.26*s,.05,s*.05)},p.head.r.Apply({.874,.49*s,-.64}),.12};
    }
    Carry(p,hands);
}

void Explosive(Pose& p,const Motion& m,double plant)
{
    p.prop=Prop::Mine;
    p.weapon={Mix(p.spine.Point({.364,0.,.241}),{.47,0.,.068},plant),
        Turn(0.,.23*(1.-plant)+.02*std::sin(m.time*4.))};
    Grasp hands[2];
    for (int i=0;i<2;++i)
    {
        const double s=i ? 1. : -1.;
        hands[i]={{{-.05,.148*s,0.},Turn(-.52*s,.32,-.93*s)},{-.68,s*.71,-.59},.46};
    }
    Carry(p,hands);
}

void Aim(Pose& p,Ambush::Kit kit,const Motion& m,double elevation,double kick,double reload,double switchKit)
{
    using K=Ambush::Kit;
    Grasp hands[2];
    const double carry=1.-m.sight;
    const double moving=m.moving,prone=m.crawl;
    const double stride=std::sin(m.step),breath=std::sin(1.77*m.time);
    const double reach=Smooth(.06,.25,reload)*(1.-Smooth(.66,.95,reload));
    const double busy=std::max(reach,switchKit);
    const double drop=carry*(.186+.116*moving+.186*m.sprint)*(1.-prone)+.38*busy;
    const double down=drop-elevation+.043*moving*stride-.035*kick;
    const double drift=(.027*stride*moving-.016*breath)*carry;
    const double pull=.029*kick;
    const double tucked=Smooth(.0,1.,m.screened)*(1.-prone);
    hands[0].pole={-.06,-.56,-1.};
    hands[1].pole=p.spine.r.Apply({-.56,.654,-1.});
    if (kit==K::Launcher)
    {
        p.launcher=true;
        const Basis tube=Turn(drift+1.12*tucked,down+.14*tucked,-.011-.018*m.low);
        const Vec pad=p.spine.Point({.022,.194,.576})+Vec{.024,0.,.02+.007*m.sight};
        p.weapon={pad-tube.x*pull,tube};
        hands[1].hand={{.255,0.,-.137},Turn(-.04)};
        hands[0].hand={{.523,-.037,-.143},Turn(.36)};
        hands[0].hand.p=Mix(hands[0].hand.p,{.132,-.171,-.079},reach);
    }
    else
    {
        const bool rifle=kit==K::Rifle,pistol=kit==K::Pistol,mp40=kit==K::MP40;
        p.prop=rifle?Prop::Rifle:pistol?Prop::Pistol:mp40?Prop::MP40:Prop::Thompson;
        const double sweep=carry*(.241+.428*moving)*(1.-prone)+busy*.412;
        const Basis axis=Turn(drift-sweep,down,-.102*carry-.41*busy);
        const Vec eye=p.Eyes()+p.head.r.y*.031;
        const Vec stock=p.spine.Point({.131,.152,.51});
        const Vec aim=eye+axis.x*(pistol?.01:.079);
        const Vec rest=stock+Vec{-.048,.001,-.037-.091*moving-.058*busy};
        p.weapon={Mix(aim,rest,Clamp(carry+busy*.67))-axis.x*pull,axis};
        if (!pistol && tucked>0.)
        {
            const Joint across{p.spine.Point({.106,.166,.436}),Turn(-1.24,.32,-.134)};
            p.weapon=Blend(p.weapon,across,tucked);
        }
        if (rifle)
        {
            hands[1].hand={{.192,.003,-.095},Turn(-.19,.46,.09)};
            hands[0].hand={{.363,-.013,-.084},Turn(.46,-.412,1.279)};
            hands[1].hand.p=Mix(hands[1].hand.p,{.33,.064,.033+.082*std::sin(Pi*reload)},reach);
        }
        else if (pistol)
        {
            hands[1].hand={{.476,0.,-.105},Turn(-.19,.25)};
            hands[0].hand={{.47,-.042,-.133},Turn(.24,.15,-.39)};
        }
        else
        {
            hands[1].hand={{mp40?.242:.27,0.,-.114},Turn(-.19,.31)};
            hands[0].hand={{mp40?.429:.53,-.012,mp40?-.128:-.093},Turn(.46,mp40?-.167:-.322,mp40?.3:1.31)};
        }
        if (!rifle) hands[0].hand.p=Mix(hands[0].hand.p,{pistol?.461:.427,-.033,-.19-.144*std::sin(Pi*reload)},reach);
    }
    if (prone>.25)
        for (auto& hand:hands)
            hand.pole=Mix(hand.pole,Vec{-.23,hand.pole.y*1.53,-.713},prone);
    Carry(p,hands);
}
}

Pose Infantry(const Enemy& man,int member,const Ambush::Foot* foot,const Motion& m)
{
    using K=Ambush::Kit;
    using T=Ambush::Task;
    const T task=foot ? foot->task : T::None;
    const double progress=task!=T::None ? Clamp(1.-foot->remaining/std::max(.001,foot->Duration())) : 0.;
    const bool fixed=FieldGun(man.kind) || (foot && foot->gun>=0);
    const bool repair=man.working || task==T::Repair;
    const bool climb=task==T::Climb;
    const bool jump=foot && foot->support==Ambush::Support::Air;
    const bool gun=(!man.rifle && (!member || !(man.members&1)));
    const K kit=foot ? foot->kit : man.tanker ? (man.captain?K::Thompson:K::Pistol) : gun?K::Launcher:K::Rifle;
    Pose p;
    p.american=man.tanker;
    const double knee=Smooth(0.,1.,m.low);
    const double prone=Smooth(0.,1.,m.crawl);
    const double lean=man.lean;
    const double walk=m.moving,run=m.sprint;
    const double breath=std::sin(1.57*m.time+.52);
    const double phase=std::sin(m.step);
    const double lift=walk*(.031+.029*run);
    const double blink=1.-Smooth(.013,.097,std::abs(std::remainder(m.time-1.143,2.962)));
    const double plant=task==T::Plant ? Smooth(.04,.78,progress) : 0.;
    const double kick=Clamp(man.flash*10.+man.recoil*16.);
    const double pitch=Clamp(man.elevation,-.97,1.12);
    const double aim=Clamp(m.sight+.51*kick);
    const double turn=kit==K::Launcher?.392:kit==K::Glasses?.027:kit==K::Mine?.024:.298;
    const double brace=kit==K::Launcher && !fixed && !repair && !climb ?
        .94*Smooth(0.,1.,m.screened)*(1.-prone) : 0.;
    const double yaw=(turn-.14*run+.118*phase*walk)*(1.-prone)+brace;
    const double sway=walk*.043*std::cos(m.step)+.019*breath;
    const double rock=repair?.115+.047*std::sin(8.16*m.time):.56*plant;
    const double tuck=.112+.291*knee+.158*walk+.094*run+rock-.213*pitch-.026*kick+.006*breath;
    const double bend=tuck*(1.-prone)+prone*(1.216-.057*pitch+.031*phase*walk);
    const double roll=.027+.036*knee-sway-1.093*lean;
    const double forward=std::sin(Pi*knee);
    const double up=.878-.445*knee+.133*walk*knee+.0038*breath+lift*(std::abs(phase)-.68);
    const Vec hip=Mix({-.042-.074*knee+.037*forward,-.022+.048*knee+sway+.31*lean,up},
        {-.649+.018*walk*phase,.024*phase*walk,.157+.009*walk*phase},prone);
    const Basis trunk=Turn(yaw,bend,roll);
    const double glance=(!walk && !foot && !man.sees) ? -.13*std::sin(.82*m.time) : 0.;
    const double headPitch=.061+.06*knee+.15*forward+.42*plant-.82*pitch+.023*walk*phase-.073*aim;
    const Basis look=Turn(glance-.78*brace,headPitch,roll*.62);
    p.Torso({hip,trunk},look,breath,blink,.094+.18*aim-.194*prone,-.086-.198*aim);
    Feet(p,man.Soldier(member),m,!foot || foot->support==Ambush::Support::Ground,jump);
    if (fixed || repair || climb) Work(p,m,repair,climb,fixed,member);
    else if (kit==K::Glasses) Glasses(p,Smooth(0.,1.,m.screened));
    else if (kit==K::Mine) Explosive(p,m,plant);
    else Aim(p,kit,m,pitch,kick,task==T::Reload?progress:0.,task==T::Equip?std::sin(Pi*progress):0.);
    return p;
}
}
