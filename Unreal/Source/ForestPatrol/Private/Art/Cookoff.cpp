#include "Art/Cookoff.h"

namespace Patrol::Art
{
void Cookoff::Advance(bool wreck,double dt,int ticks)
{
    if (!wreck)
    {
        if (flight.seed) flight={};
        primed=true;
        previous=age=-1.;
        return;
    }
    if (age<0.) age=primed?0.:(ticks>=0?ticks*Step:Duration);
    previous=age;
    age=std::min(Duration,age+std::max(0.,dt));
    // Follow fast-forward and the authority, with just enough interpolation
    // for frames between packets. Never repeat a charge on a late packet.
    if (ticks>=0)
        age=std::max(previous,Clamp(age,ticks*Step,ticks*Step+.032));
}

double Cookoff::HatchAt(double time)
{
    // Blow the gunner's lid onto its stop, bounce, then stay open. Express
    // travel in radians so the hinge never goes through the turret roof.
    const double t=time-charges.front().time+.065;
    return 2.49*Smooth(0.,.135,t)-.54*Smooth(.135,.242,t)
           +.24*Smooth(.242,.36,t)-.09*Smooth(.36,.48,t);
}

Vec Cookoff::Roof(Patrol::Unit type)
{
    if (type==Patrol::Unit::Sherman) return {-.034,-.477,.962};
    const double w=Stats(type).width*(type==Patrol::Unit::Tiger?.358:type==Patrol::Unit::Luchs?.34:.333);
    return {-.54,-w*.36,Stats(type).height-Stats(type).bodyHeight+.194};
}

void Cookoff::Place(Vent top,Vent seam)
{
    roof=top;
    side=seam;
    for (size_t i=0;i<charges.size();++i)
        if (Fired(charges[i])) sources[i]=charges[i].side?side:roof;
}

namespace
{
// Stretch a textured card in the plane of the view along the actual direction
// of travel. Looking down a jet or spark should reveal its round cross section.
void Wisp(Mesh& mesh,Vec camera,Vec p,Vec along,double width,double height,
    Color base,Color tip,double alpha,double taper=1.)
{
    if (alpha<.004) return;
    const Vec sight=camera-p;
    const auto opacity=Color(255.*Clamp(alpha)*Smooth(.08,.56,sight.Length()))<<24;
    if (!opacity) return;
    const Vec normal=Unit(sight),across=Cross(along,normal);
    const double span=across.Length();
    const Vec x=span>.0001?across*(width/span):Unit(Cross(std::abs(normal.z)>.98?Vec{0,1,0}:Vec{0,0,1},normal))*width;
    const Vec y=Cross(normal,x)*(1.+(height/width-1.)*span);
    mesh.Card(p-x-y,p+x-y,p+x*taper+y,p-x*taper+y,base|opacity,tip|opacity,normal);
}

// Evaluate drag and gravity at the current time. In slow motion the same
// sparks trace the same arcs, with shorter trails as they lose speed.
void Sparks(Mesh& flame,Vec eye,const Field& field,const Cookoff::Vent& vent,
    double time,double power,Random dice)
{
    const int count=int(26.+power*76.);
    for (int i=0;i<count;++i)
    {
        const double age=time-dice.Range(0.,.24);
        const bool heavy=i%9==0;
        const double speed=dice.Range(3.8,heavy?10.3:17.8)*(.58+power*.42);
        const Vec spread=Direction(dice.Range(-Pi,Pi),dice.Range(-.51,1.24));
        const Vec v=Unit(vent.axis*dice.Range(.41,1.68)+spread)*speed;
        const double drag=heavy?.53:1.58;
        const double life=dice.Range(.25,1.07)+(heavy?.89:0.);
        const double radius=dice.Range(.004,.011)*(heavy?1.49:1.);
        if (age<0. || age>=life) continue;
        const Vec fall{0,0,-9.81/drag};
        const double decay=std::exp(-drag*age);
        const Vec velocity=fall+(v-fall)*decay;
        const Vec p=vent.p+fall*age+(v-fall)*((1.-decay)/drag);
        if (p.z<field.Elevation(p)) continue;
        const double k=age/life;
        const double fade=(1.-Smooth(.13,1.,k))*(.76+.21*std::sin(i*1.9+age*59.));
        const Vec axis=Unit(velocity);
        const Color hot=Mix(0xffdd7f,0xff450e,Smooth(.02,.59,k));
        const double tail=radius+velocity.Length()*(heavy?.009:.007);
        Wisp(flame,eye,p,axis,radius*2.46,tail+.014,0xe33204,0xff730c,.148*fade);
        Wisp(flame,eye,p,axis,radius,tail,0xec4a08,hot,fade,1.28);
    }
}
}

// Flame height and the cooling wake are independent. A charge throws a
// short jet from the mouth of the vent. Once the charge is spent, its top
// continues upward while the bottom lifts off and air mixes into the gas.
Cookoff::Flow Cookoff::Jet(bool seam,uint32_t seed) const
{
    Flow jet;
    if (!Active()) return jet;
    const double idle=seam?0.:Smooth(charges.front().time,.87,age)*(1.-Smooth(4.03,6.01,age));
    jet.height=idle*(.99+.14*std::cos(age*17.));
    jet.heat=.75*idle;
    jet.width=seam?.64:.72;
    for (size_t i=0;i<charges.size();++i)
    {
        const auto c=charges[i];
        const double t=age-c.time;
        if (c.side!=seam || t<=0. || t>2.3) continue;
        const double strength=c.power;
        const double peak=seam?1.+3.85*strength:1.31+7.58*strength*strength;
        const double size=1.+.048*std::sin(i*4.1+seed*17.7);
        const double life=.39+.51*strength;
        const double u=t/life;
        const double front=peak*size*(1.-std::exp(-5.83*t));
        const double smokeFront=(front*.91+2.62*t)*(1.-Smooth(.82,2.28,t));
        jet.smoke=std::max(jet.smoke,smokeFront);
        if (u>=1.) continue;
        const double pressure=Smooth(0.,.065,t)*(1.-Smooth(.46,.99,u));
        const double tail=Smooth(.51,1.,u);
        const double height=front*(1.-tail*.034);
        if (height<=jet.height) continue;
        jet.height=height;
        jet.lift=front*tail*.56;
        jet.heat=pressure;
        jet.power=strength*pressure;
        jet.width=(seam?.55:.72)+strength*pressure*.28;
    }
    if (!seam && flight.Loose(age))
        jet.width*=1.+.57*Smooth(TurretFlight::Release,TurretFlight::Release+.13,age);
    return jet;
}

Cookoff::Flow Cookoff::Bed(double clock,double age,bool breach)
{
    const double start=Smooth(.04,.42,age);
    const double flicker=.93+.11*std::sin(clock*12.6)+.07*std::sin(clock*19.83);
    Flow flame;
    flame.height=(breach?.95:1.88)*start*flicker;
    flame.width=breach?.49:.91;
    flame.heat=start*(breach?.76:.95);
    flame.smoke=breach?1.27*start:11.2*(1.-std::exp(-age*.81));
    return flame;
}

Cookoff::Light Cookoff::Draw(Mesh& sparks,const Field& field,Vec camera,uint32_t seed) const
{
    Light result;
    if (!Active()) return result;
    // Each ignition starts with a sharp flash. The hot column keeps the
    // steel lit while it burns and the light climbs above the hatch.
    for (const bool seam:{false,true})
    {
        const auto& vent=seam?side:roof;
        const auto jet=Jet(seam,seed);
        const double glow=jet.heat*(.03+.56*jet.power)*(.88+.12*std::sin(41.*age));
        if (glow>result.intensity)
            result={vent.p+vent.axis*(.29+.064*jet.height),glow};
    }
    for (size_t i=0;i<charges.size();++i)
    {
        const auto c=charges[i];
        const double t=age-c.time;
        if (t<0. || t>2.2) continue;
        const auto& vent=c.side?side:roof;
        const double pulse=c.power*std::exp(-t*8.1);
        if (pulse>result.intensity) result={vent.p+vent.axis*.45,pulse};
        const uint32_t bits=0x9373bc61u+uint32_t(i)*173651u+seed*437489u;
        Sparks(sparks,camera,field,sources[i],t,c.power,Random{bits^0x7cd8f309u});
    }
    return result;
}
}
