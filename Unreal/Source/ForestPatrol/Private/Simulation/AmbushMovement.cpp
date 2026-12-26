#include "Ambush.h"

namespace Patrol::Ambush
{
void AddBarricades(Field& world)
{
    if (world.objects.empty() || world.objects.back().barricade) return;
    // Stacks of freshly felled timber close the logging cut and the road
    // behind the start. The Sherman can still flank on either shoulder.
    for (int side=0;side<2;++side)
    {
        const double x=side ? Crossing(47.) : -81., y=side ? 47. : 46.+Bend(x);
        for (int row=0;row<2;++row) for (int n=-1;n<=1;++n)
        {
            const int index=world.Add(Kind::Logs,x+n*4.3+(row ? .72 : 0.),y+row*2.2-.96,.025*n,1.14);
            auto& prop=world.objects[index];
            prop.broken=prop.barricade=true;
        }
    }
}

double RoadAt(Vec p)
{
    const double y=p.y-Bend(p.x)-46.;
    if (p.x>123.) return 123.+46.*(std::atan2(y,p.x-123.)+Pi*.5);
    if (p.x< -35.)
    {
        const double angle=std::atan2(-35.-p.x,std::abs(y));
        return y>0. ? 281.+Pi*46.+angle*46. : -35.-angle*46.;
    }
    return y>0. ? 246.+Pi*46.-p.x : p.x;
}

double Foot::EyeHeight() const
{
    return stance==Stance::Prone ? EyeProne : stance==Stance::Crouch ? EyeCrouch : EyeStand;
}
double Foot::Duration() const
{
    switch(task)
    {
        case Task::Plant: return PlantSeconds;
        case Task::Mount: return MountFieldGun;
        case Task::Leave: return LeaveFieldGun;
        case Task::Reload: return kit==Kit::Launcher ? RocketLoad : RifleLoad;
        case Task::Equip: return .68;
        default: return 0.;
    }
}
Vec FootEye(const Enemy& man,const Foot& body)
{
    return man.p+Direction(body.yaw).Right()*body.lean+Vec{0,0,body.EyeHeight()-.14*std::abs(body.lean)};
}
Vec GunEye(const Enemy& gun)
{
    return gun.Breech()-Direction(gun.aim,gun.elevation)*.6+Vec{0,0,.19};
}
Vec MinePoint(const Enemy& man)
{
    const Vec p=man.p+Direction(man.aim)*.8;
    return Surface(p.x,p.y);
}

static bool Touch(Vec p,Vec base,double yaw,double x,double y,double radius)
{
    const Vec delta=p-base, axis=Direction(yaw);
    return Square(std::max(0.,std::abs(axis.Dot(delta))-x))+
        Square(std::max(0.,std::abs(axis.Right().Dot(delta))-y)) < radius*radius;
}

bool ClearGround(const Field& world,Vec p,double radius)
{
    bool free=p.x>MinX+2. && p.x<MaxX-2. && p.y>MinY+2. && p.y<MaxY-2.;
    world.Nearby(p,6.3+radius,[&](int,const Prop& prop) {
        if (!free || prop.kind==Kind::Bush || prop.kind==Kind::Sapling || prop.kind==Kind::Target) return;
        double x=prop.radius,y=prop.radius;
        switch (prop.kind)
        {
            case Kind::Cottage: x=4.25*prop.scale; y=3.45*prop.scale; break;
            case Kind::Logs: x=2.18*prop.scale; y=1.05*prop.scale; break;
            case Kind::Fence: x=1.36; y=.10; break;
            default: break;
        }
        if (Touch(p,prop.base,prop.yaw,x,y,radius)) free=false;
    });
    return free;
}
bool CanPlant(const Field& world,const State& state,Vec point)
{
    if (state.used>=MineCount || (point-Route(StartRoad)).FlatSq()<Square(36.) ||
        (point-Route(FinishRoad)).FlatSq()<Square(19.) || !ClearGround(world,point,.24)) return false;
    for (auto& m:state.mines) if (m.active && (m.p-point).FlatSq()<Square(4.5)) return false;
    return true;
}
double WeaponSway(const Foot& body,double clock,bool side)
{
    if (body.gun>=0) return 0.;
    const double phase=side ? .21 : 1.76;
    const double weight=body.stance==Stance::Stand ? 1. : body.stance==Stance::Prone ? .27 : .58;
    const double shake=std::min(1.,body.velocity.Length()*.56);
    const double amplitude=(.00265+.004*(1.-body.breath)+.009*shake+.019*body.shock)*weight;
    return amplitude*(.65*std::sin(clock*3.+phase)+.35*std::sin(clock*5.14+phase*2.7));
}

void Walk(const Field& world,const Battle& battle,const Sherman& tank,Enemy& man,
          Foot& body,const Input& input,double dt)
{
    body.yaw=Wrap(input.yaw);
    body.pitch=Clamp(input.pitch,-1.31,1.31);
    const Vec f=Direction(body.yaw), r=f.Right();
    const bool forced=body.task==Task::Plant || body.task==Task::Mount;
    const bool canRun=!body.Busy() && !input.aiming && body.stance==Stance::Stand &&
        input.sprint && input.forward>.15 && !body.winded;
    body.running=canRun && body.breath>0.;
    body.winded=std::max(0.,body.winded-dt);
    body.ads=Approach(body.ads,input.aiming && !body.Busy() && body.kit!=Kit::Mine ? 1. : 0.,
        dt/(body.kit==Kit::Launcher ? .48 : .29));
    const double lean=body.stance==Stance::Prone || body.running || forced ? 0. : input.lean*.295;
    const Vec head=man.p+Vec{0,0,body.EyeHeight()};
    body.lean=Approach(body.lean,lean,dt*1.45);
    if (std::abs(body.lean)>.001 && world.Trace(head,head+r*(body.lean*1.52)).hit) body.lean=0.;
    const bool steady=input.steady && body.ads>.95 && !body.winded;
    body.breath=Clamp(body.breath+dt*(body.running ? -.116 : steady ? -.24 : .134));
    if (body.breath==0.) body.winded=2.65;
    double speed=body.stance==Stance::Prone ? .87 : body.stance==Stance::Crouch ? 1.92 :
        body.running ? 5.16 : 3.24;
    if (body.task==Task::Reload) speed*=.42;
    if (body.kit==Kit::Launcher) speed*=.94;
    speed*=1.-body.ads*.63;
    if (input.forward<0.) speed*=.72;
    const Vec axes=f*input.forward+r*input.side;
    const Vec desired=axes*(speed/std::max(1.,axes.Length()));
    body.velocity=forced ? Vec{} : body.velocity+(desired-body.velocity)*(1.-std::exp(-dt*14.));
    const Vec start=man.p;
    const auto travel=[&](Vec step)
    {
        if (step.FlatSq()<1.e-11) return;
        Vec q=man.p+step;
        if (!ClearGround(world,q,.233)) return;
        if (Touch(q,tank.hull.position,tank.hull.yaw,2.84,1.41,.215) &&
            (q-tank.hull.position).FlatSq()<(man.p-tank.hull.position).FlatSq()) return;
        for (int i=FirstGun;i<battle.count;++i)
        {
            const auto& gun=battle.units[i];
            if (Touch(q,gun.p,gun.aim,1.02,1.23,.21) && (q-gun.p).FlatSq()<(man.p-gun.p).FlatSq()) return;
        }
        q.z=Height(q.x,q.y);
        if (q.z-man.p.z>.10+std::sqrt(step.FlatSq())*.85) return;
        man.p=q;
    };
    travel({body.velocity.x*dt,0.,0.});
    travel({0.,body.velocity.y*dt,0.});
    const double distance=std::sqrt((man.p-start).FlatSq());
    body.travel+=distance;
    man.travelled=body.travel;
    man.drive=distance/std::max(.00001,dt);
    man.yaw=man.aim=body.yaw;
    man.elevation=body.pitch;
    man.lean=body.lean;
    man.prone=body.stance==Stance::Prone;
    man.intent=body.stance==Stance::Stand ? Maneuver::Hold : Maneuver::Crouched;
}
}
