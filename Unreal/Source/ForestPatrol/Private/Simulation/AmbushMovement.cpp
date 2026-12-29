#include "Ambush.h"

namespace Patrol::Ambush
{
void AddBarricades(Field& world)
{
    if (world.objects.empty() || world.objects.back().barricade) return;
    // Keep the shared scenery indices stable. Only hide these trees, rocks
    // and bushes in Ambush. The narrow trail cuts across the long switchback.
    for (auto& prop:world.objects)
    {
        const double y=prop.base.y-Bend(TrailX);
        if (y>2.6 && y<89.4 && std::abs(prop.base.x-TrailX)<1.28+prop.radius &&
            (prop.Tree() || prop.kind==Kind::Rock || prop.kind==Kind::Bush)) prop.footpath=true;
        const double s=RoadAt(prop.base);
        if (s>154. && s<218. && (prop.base-Route(s)).FlatSq()<Square(5.+GroundTravel.shoulder+prop.radius))
            prop.footpath=true;
        // Small roadside clearings give each random emplacement a usable
        // sight line without making its presence obvious on the crew map.
        if (prop.Tree() || prop.kind==Kind::Bush || prop.kind==Kind::Rock)
        {
            for (double turnout:{71.,87.,103.,290.,306.,323.})
                if (std::abs(s-turnout)<6. && (prop.base-Route(s)).FlatSq()<Square(8.32+prop.radius))
                    prop.footpath=true;
            // Leave the same opening even when the bend gun wasn't drawn.
            if (!GroundTravel.timberGates && s>142. && s<164. &&
                (prop.base-Route(s)).FlatSq()<Square(8.32+prop.radius)) prop.footpath=true;
        }
    }
    auto logs=[&](Vec p,double bearing,double scale) {
        auto& prop=world.objects[world.Add(Kind::Logs,p.x,p.y,bearing,scale)];
        prop.broken=prop.barricade=true;
    };
    for (double sign:{-1.,1.})
    {
        // A pedestrian gap cut through the log stack is too tight for tracks.
        logs({TrailX+sign*3.05,46.+Bend(TrailX)},.02*sign,1.);
        // Older clients still draw the alternating stacks across the bend.
        if (!GroundTravel.timberGates) continue;
        const double s=sign<0.?FirstGate:SecondGate;
        const double across=RouteHeading(s)+Pi*.5;
        for (double d:{1.52,5.11,8.7,-7.45})
            logs(Route(s)+Direction(across)*((d+std::copysign(GroundTravel.shoulder,d))*sign),across,1.);
    }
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

Vec Lane(double road)
{
    if (!GroundTravel.timberGates) return Route(road);
    // Follow the gaps on the old map only.
    const double offset=2.84*(Smooth(FirstGate-19.,FirstGate-2.,road)
        -2.*Smooth(FirstGate+1.,SecondGate-1.,road)+Smooth(SecondGate+2.,SecondGate+19.,road));
    const Vec p=Route(road)+Direction(RouteHeading(road)).Right()*offset;
    return Surface(p.x,p.y);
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
double Foot::LoadFraction() const
{
    // The tube weighs about as much as all three rounds. The AT operator
    // keeps the empty tube. A teammate who salvages it discards it when empty.
    if (!rockets && kit!=Kit::Launcher && !(kit==Kit::Rifle && specialty==Specialty::AntiTank)) return 0.;
    return .53+.47*Clamp(double(rockets)/RocketCount);
}
double Foot::Duration() const
{
    switch(task)
    {
        case Task::Plant: return PlantSeconds;
        case Task::Mount: return MountFieldGun;
        case Task::Leave: return LeaveFieldGun;
        case Task::Reload: return kit==Kit::Launcher ? (GroundTravel.legacyAmbush?4.8:RocketLoad) :
            kit==Kit::Pistol?1.89:Automatic(kit)?2.41:RifleLoad;
        case Task::Equip: return .68;
        case Task::Climb: return ClimbSeconds;
        case Task::Repair: return TrackSeconds;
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
    if (body.gun>=0 || body.kit==Kit::Glasses) return 0.;
    const double weight=body.stance==Stance::Stand ? 1. : body.stance==Stance::Prone ? .27 : .58;
    const double shake=std::min(1.,body.velocity.Length()*.56);
    if (GroundTravel.legacyAmbush)
    {
        const double phase=side ? .21 : 1.76;
        const double amplitude=(.00265+.004*(1.-body.breath)+.009*shake+.019*body.shock)*weight;
        return amplitude*(.65*std::sin(clock*3.+phase)+.35*std::sin(clock*5.14+phase*2.7));
    }
    // A slow breathing loop with a small, faster hand tremor. Changing
    // stamina changes the envelope, never the phase of an in-progress aim.
    const double cycle=clock*1.67+.12*std::sin(.83*clock)+body.travel*.036;
    const double loop=side ? std::sin(cycle) : std::sin(2.*cycle+.11);
    const double tremor=std::sin(clock*9.15+(side?.16:2.31));
    const double mass=body.kit==Kit::Launcher?1.4:1.;
    const double strain=body.kit==Kit::Launcher?Smooth(.21,1.,body.strain):0.;
    const double held=1.-.68*body.steady*(1.-body.shock);
    const double amplitude=(.00395+.0056*(1.-body.breath)+.0068*body.exertion+
        .007*strain+.009*shake+.024*body.shock)*mass*held*weight;
    return amplitude*((.89-.22*body.shock)*loop+(.11+.22*body.shock)*tremor);
}

static Vec DeckEdge(Vec local)
{
    return {Clamp(local.x,-2.65,2.14),Clamp(local.y,-1.23,1.23),DeckHeight};
}
bool AtHull(const Sherman& tank,Vec p)
{
    const Vec local=tank.hull.Inverse(p-tank.hull.position);
    return local.z>-.95 && local.z<3.05 && (local-DeckEdge(local)).FlatSq()<Square(1.68);
}
bool FacingHull(const Sherman& tank,const Enemy& man,const Foot& body)
{
    if (!AtHull(tank,man.p) || body.gun>=0 || body.support==Support::Air ||
        body.support==Support::Roof || body.task==Task::Climb) return false;
    const Vec local=tank.hull.Inverse(man.p-tank.hull.position);
    const Vec target=body.Riding()?Vec{RingX,0,RoofHeight}:DeckEdge(local);
    const Vec delta=target-local;
    return delta.Dot(Direction(body.yaw-tank.hull.yaw))>.45*std::sqrt(delta.FlatSq());
}
bool Jump(const Field& world,const Sherman& tank,Enemy& man,Foot& body)
{
    if (body.Busy() || body.gun>=0 || body.support==Support::Air || body.jumpWait>0.) return false;
    const auto& h=tank.hull;
    if (FacingHull(tank,man,body))
    {
        if (!body.Riding() && (std::abs(h.speed)>GrabSpeed || std::abs(h.yawRate)>.35)) return false;
        const Vec here=h.Inverse(man.p-h.position);
        Vec end=DeckEdge(here);
        if (body.Riding())
        {
            const Vec center{RingX,0.,RoofHeight};
            if ((here-center).FlatSq()>Square(2.03)) return false;
            end=center+(here-center)*.27;
            end.z=RoofHeight;
        }
        else
        {
            if (end.z-here.z>2.23 || !ClearGround(world,h.Point(end),.2)) return false;
            // Stay outside the rotating turret on the first pull.
            if (std::abs(here.y)>1.4) end.y=std::copysign(1.285,here.y);
            else end.x=here.x<0.?-2.26:1.91;
        }
        body.anchor=here;
        body.reach=end;
        body.task=Task::Climb;
        body.remaining=body.Duration();
        body.velocity={};
        body.stance=Stance::Crouch;
        body.running=false;
        body.lean=body.ads=0.;
        body.breath=Clamp(body.breath-.13);
        return true;
    }
    if (body.stance==Stance::Prone || body.breath<.1 || body.Riding()) return false;
    body.breath-=.1;
    body.support=Support::Air;
    body.vertical=3.06;
    body.jumpWait=.79;
    return true;
}

static void OnArmor(const Field& world,const Chassis& hull,Enemy& man,Foot& body,double dt)
{
    Vec pos=body.anchor;
    if (body.task==Task::Climb)
    {
        const double t=Clamp(1.-(body.remaining-dt)/ClimbSeconds);
        // Approach the lip, pull up, then swing a knee across the edge.
        pos=pos+(body.reach-pos)*(.15*Smooth(0.,.22,t)+.85*Smooth(.49,.94,t));
        pos.z=body.anchor.z+(body.reach.z-body.anchor.z)*
            (.23*Smooth(0.,.22,t)+.77*Smooth(.24,.82,t))+.125*std::sin(Pi*Smooth(.42,1.,t));
        if (t>=1.-1.e-7)
        {
            body.anchor=body.reach;
            body.support=body.reach.z>2.?Support::Roof:Support::Deck;
            body.jumpWait=.15;
        }
    }
    else
    {
        const Vec step=hull.Inverse(body.velocity)*dt;
        pos=pos+Vec{step.x,step.y,0.};
        const Vec ring{RingX,0.,0.};
        if (body.support==Support::Roof && (pos-ring).FlatSq()>Square(1.04))
        {
            body.support=Support::Deck;
            pos.z=DeckHeight;
        }
        if (body.support==Support::Deck)
        {
            const Vec rel=pos-ring;
            const double d=std::sqrt(Square(rel.x/1.49)+Square(rel.y/1.247));
            if (d<1. && d>.0001) pos={RingX+rel.x/d,rel.y/d,DeckHeight};
        }
        if (!ClearGround(world,hull.Point(pos),.22)) pos=body.anchor;
        if (std::abs(pos.y)>1.425 || pos.x< -2.787 || pos.x>2.365)
        {
            body.support=Support::Air;
            if (std::abs(pos.y)>1.425) pos.y=std::copysign(1.68,pos.y);
            else pos.x=std::copysign(3.12,pos.x);
            body.vertical=-.49;
        }
        body.travel+=std::sqrt((pos-body.anchor).FlatSq());
        body.anchor=pos;
    }
    man.p=hull.Point(pos);
}

void Walk(const Field& world,const Battle& battle,const Sherman& tank,Enemy& man,
          Foot& body,const Input& input,double dt)
{
    body.yaw=Wrap(input.yaw);
    body.pitch=Clamp(input.pitch,-1.31,1.31);
    const Vec f=Direction(body.yaw), r=f.Right();
    body.jumpWait=std::max(0.,body.jumpWait-dt);
    const bool forced=body.task==Task::Plant || body.task==Task::Mount || body.task==Task::Climb || body.task==Task::Repair;
    // Sprint doubles as standing up from a crouch. Keep a steady aim and
    // deliberate actions such as placing a mine or repairing a track intact.
    if (body.stance==Stance::Crouch && input.sprint && !input.aiming && !input.tool &&
        !body.Busy() && body.support!=Support::Air && body.gun<0)
        body.stance=Stance::Stand;
    const bool canRun=!body.Busy() && !input.aiming && body.stance==Stance::Stand &&
        input.sprint && input.forward>.15 && !body.winded && body.support==Support::Ground;
    body.running=canRun && body.breath>0.;
    body.winded=std::max(0.,body.winded-dt);
    body.ads=Approach(body.ads,(input.aiming || body.Optics()) && !body.Busy() && body.kit!=Kit::Mine ? 1. : 0.,
        dt/(body.kit==Kit::Launcher ? .48 : .29));
    const double lean=body.stance==Stance::Prone || body.running || forced ? 0. : input.lean*.295;
    const Vec head=man.p+Vec{0,0,body.EyeHeight()};
    body.lean=Approach(body.lean,lean,dt*1.45);
    if (std::abs(body.lean)>.001 && world.Trace(head,head+r*(body.lean*1.52)).hit) body.lean=0.;
    const bool steady=input.steady && body.ads>.95 && !body.winded;
    const double load=GroundTravel.legacyAmbush?0.:body.LoadFraction();
    body.breath=Clamp(body.breath+dt*(body.running ? -.116*(1.+.25*load) : steady ? -.24 : .134));
    if (body.breath==0.) body.winded=2.65;
    if (!GroundTravel.legacyAmbush)
    {
        const bool brace=steady && !body.winded && body.kit!=Kit::Glasses;
        body.steady=Approach(body.steady,brace?1.:0.,dt*(brace?4.2:5.6));
        // A depleted hold rebounds as the sights unbrace. It takes about
        // four seconds to catch your breath after an all-out dash.
        body.exertion=Clamp(body.exertion+dt*(body.running?.71:brace?.21:-.26));
        const bool raised=body.kit==Kit::Launcher && body.ads>.9 && !body.Busy();
        body.strain=Clamp(body.strain+dt*(raised?.135:-.36));
    }
    double speed=body.stance==Stance::Prone ? GroundTravel.crawl : body.stance==Stance::Crouch ? GroundTravel.crouch :
        body.running ? GroundTravel.sprint : GroundTravel.walk;
    if (body.task==Task::Reload) speed*=.42;
    if (body.Riding()) speed=std::min(speed,1.69);
    speed*=GroundTravel.legacyAmbush?(body.kit==Kit::Launcher?.94:1.):1.-load*(body.running?.15:.10);
    if (body.support==Support::Ground) speed*=1.-.27*world.crater.Drag(man.p);
    speed*=1.-body.ads*.63;
    if (input.forward<0.) speed*=.72;
    const Vec axes=f*input.forward+r*input.side;
    const Vec desired=axes*(speed/std::max(1.,axes.Length()));
    // Build speed over the first few steps and brake more quickly than we
    // accelerate. Turning in mid-air should not reverse a jump on the spot.
    const bool slowing=body.velocity.Dot(desired)<body.velocity.FlatSq();
    const double rate=body.support==Support::Air ? GroundTravel.air : slowing ? GroundTravel.brake : GroundTravel.accelerate;
    body.velocity=forced ? Vec{} : body.velocity+(desired-body.velocity)*(1.-std::exp(-dt*rate));
    const double before=body.travel;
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
        if (body.support!=Support::Air) q.z=world.Elevation(q);
        if (q.z-man.p.z>.10+std::sqrt(step.FlatSq())*.85) return;
        man.p=q;
    };
    if (body.Riding() || body.task==Task::Climb) OnArmor(world,tank.hull,man,body,dt);
    else
    {
        const Vec start=man.p;
        travel({body.velocity.x*dt,0.,0.});
        travel({0.,body.velocity.y*dt,0.});
        if (body.support==Support::Air)
        {
            man.p.z+=dt*(body.vertical-4.905*dt);
            body.vertical-=9.81*dt;
            const double floor=world.Elevation(man.p);
            if (man.p.z<=floor)
            {
                man.p.z=floor;
                body.vertical=0.;
                body.support=Support::Ground;
            }
        }
        else body.travel+=std::sqrt((man.p-start).FlatSq());
    }
    man.travelled=body.travel;
    man.drive=(body.travel-before)/std::max(.00001,dt);
    man.yaw=man.aim=body.yaw;
    man.elevation=body.pitch;
    man.lean=body.lean;
    man.prone=body.stance==Stance::Prone;
    man.intent=body.stance==Stance::Stand ? Maneuver::Hold : Maneuver::Crouched;
}
}
