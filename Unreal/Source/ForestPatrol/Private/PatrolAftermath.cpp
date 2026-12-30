#include "PatrolRuntime.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

using namespace Patrol;
using namespace Patrol::Ambush;

// The room has already signed off on the result. This last fall only
// belongs to the player who walked under the turret after the whistle.
// Never change the roster, replay samples or outcome in this view.
void FPatrolRuntime::AftermathImpact()
{
    const auto& Fire=Scenery.Cookoffs()[0];
    const auto& Toss=Fire.flight;
    if (!Toss.Loose(Fire.age) || Fire.previous>=Toss.End() || Fire.age<=Fire.previous) return;
    if (!Roam.Active && !OnFoot()) return;
    Enemy Man=Roam.Active?Roam.Walker:War.units[Player().Man()];
    Man.player=true;
    const auto& Body=Roam.Active?Roam.Body:Soldier();
    Man.prone=Body.stance==Stance::Prone || Body.down;
    Man.intent=Body.stance==Stance::Crouch?Maneuver::Crouched:Maneuver::Hold;
    Man.working=Body.gun>=0;
    Man.aim=Body.yaw;
    Vec Motion;
    // Cover every fixed step between displayed frames, even at low FPS.
    for (double At=std::max(Fire.previous,TurretPath::Release);At<Fire.age;At+=Step)
    {
        const double End=std::min(At+Step,Fire.age);
        if (!Toss.Crushes(Unit::Sherman,End,Man,0,Motion)) continue;
        Man.CasualtyAt(0,Toss.At(End).p,Motion,false,true);
        auto Loss=Man.fallen[0];
        Loss.p=Man.p;
        Roam.Crushed=MakeUnique<Art::Fallen>();
        Roam.Crushed->Start(Loss,137u*Player().Man()+271u,&Land,
            Man.tanker?Art::Layer::Tanker:Art::Layer::Count,
            Body.support!=Support::Ground?Art::Fallen::Origin::Elevated:Art::Fallen::Origin::Ground,Man.prone);
        Roam.Active=false;
        StartLoss();
        return;
    }
}

void FPatrolRuntime::AftermathInput(APlayerController& PC,double Dt)
{
    const auto held=[&](FKey Key){ return PC.IsInputKeyDown(Key); };
    const auto pressed=[&](FKey Key){ return PC.WasInputKeyJustPressed(Key); };
    const double Forward=double(held(EKeys::W))-double(held(EKeys::S));
    const double Side=double(held(EKeys::D))-double(held(EKeys::A));
    const bool Moving=Forward || Side || pressed(EKeys::SpaceBar) || pressed(EKeys::C) || pressed(EKeys::Z);
    auto& Man=Roam.Walker;
    auto& Body=Roam.Body;
    if (!Roam.Active)
    {
        // Let the player watch the hit through the same optic. The first
        // movement key steps off the field gun or out of the vehicle.
        if (!Moving && (!OnFoot() || Soldier().gun>=0 || DeathTime<.65)) return;
        const auto& Hull=Tank.hull;
        if (OnFoot())
        {
            Man=War.units[Player().Man()];
            const auto& Original=Soldier();
            Body.stance=Original.stance;
            Body.kit=Original.kit;
            Body.specialty=Original.specialty;
            Body.rockets=Original.rockets;
            Body.ads=Original.ads;
            Body.support=Original.support;
            Body.anchor=Original.Riding()?Hull.Inverse(Man.p-Hull.position):Original.anchor;
            Body.vertical=Original.vertical;
            Body.travel=Original.travel;
            if (Original.gun>=0)
            {
                const auto& Gun=War.units[FirstGun+Original.gun];
                FootInput.yaw=Gun.aim;
                FootInput.pitch=Gun.elevation;
                for (double Distance : {2.16,2.75,3.4})
                {
                    const Vec P=Gun.p-Direction(Gun.aim)*Distance+Direction(Gun.aim).Right()*.63;
                    if (ClearGround(Land,P,.34)) { Man.p=Surface(P.x,P.y); break; }
                }
            }
        }
        else
        {
            const double Preferred=Player().station==0?-1.:1.;
            bool Found=false;
            for (double Radius:{2.32,3.38,4.56,5.92}) for (double Sign:{Preferred,-Preferred})
            {
                if (Found) break;
                for (double X:{.21,1.79,-1.9,2.9,-3.25})
                {
                    const Vec P=Hull.Point({X,Sign*Radius,0.});
                    if (!ClearGround(Land,P,.38)) continue;
                    bool Free=true;
                    for (int I=FirstGun;I<War.count;++I)
                        if ((P-War.units[I].p).FlatSq()<Square(1.96)) Free=false;
                    if (!Free) continue;
                    Man.p=Surface(P.x,P.y);
                    Found=true;
                    break;
                }
            }
            if (!Found) return;
            FootInput.yaw=Lens.Rotation.Yaw*Deg;
            FootInput.pitch=0.;
            Body.kit=Kit::Pistol;
            Body.rockets=0;
        }
        Body.yaw=FootInput.yaw;
        Body.pitch=FootInput.pitch;
        Roam.Active=true;
        View(EPatrolView::Foot);
        StepsAt=Stride=Body.travel;
        StanceEye=Body.EyeHeight();
        if (!OnFoot() || Soldier().gun>=0) Body.ads=AimBlend=0.;
    }

    double DX=0.,DY=0.;
    PC.GetInputMouseDelta(DX,DY);
    FootInput.yaw=Wrap(FootInput.yaw+DX*.00218+(double(held(EKeys::Right))-double(held(EKeys::Left)))*Dt*1.36);
    FootInput.pitch=Clamp(FootInput.pitch+DY*.00218+(double(held(EKeys::Up))-double(held(EKeys::Down)))*Dt*.78,-1.31,1.31);
    Ambush::Input WalkInput{Forward,Side,FootInput.yaw,FootInput.pitch};
    WalkInput.sprint=held(EKeys::LeftShift)||held(EKeys::RightShift);
    if (!Body.Busy() && Body.support!=Support::Air)
    {
        if (pressed(EKeys::C)) Body.stance=Body.stance==Stance::Crouch?Stance::Stand:Stance::Crouch;
        if (pressed(EKeys::Z)) Body.stance=Body.stance==Stance::Prone?Stance::Stand:Stance::Prone;
        if (pressed(EKeys::SpaceBar)) Jump(Land,Tank,Man,Body);
    }
    Roam.Accumulated+=Dt;
    while (Roam.Accumulated>=Step)
    {
        Walk(Land,War,Tank,Man,Body,WalkInput,Step);
        if (Body.Busy() && (Body.remaining=std::max(0.,Body.remaining-Step))<=1.e-7)
            Body.task=Task::None;
        Roam.Accumulated-=Step;
    }
    if (Body.travel-StepsAt>Body.StepLength())
    {
        StepsAt=Body.travel;
        Sound.Walk(++Footfalls,Body.velocity.Length(),Man.p,0.);
    }
}
