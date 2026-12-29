#include "Art/Cookoff.h"

namespace Patrol::Art
{
void Cookoff::Advance(bool wreck,double dt)
{
    if (!wreck)
    {
        primed=true;
        previous=age=-1.;
        return;
    }
    if (age<0.) age=primed?0.:Duration;
    previous=age;
    age=std::min(Duration,age+std::max(0.,dt));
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

// The flash opens into separate tongues. Their tips cool, billow and lean
// upward after the initial pressure has vented.
void VentFire(Mesh& flame,Mesh& smoke,Vec eye,const Cookoff::Vent& nozzle,
    const Cookoff::Vent& origin,double t,double strength,Random dice)
{
    const double size=.32+.68*strength;
    const Vec up{0.,0.,1.};
    const Vec flow=origin.axis;
    const double hot=1.-Smooth(.036,.21,t);
    Wisp(flame,eye,nozzle.p+nozzle.axis*(.17*size),nozzle.axis,.46*size,.84*size,
        0xffcc73,0xff6412,hot*.86);
    for (int i=0;i<19;++i)
    {
        const double age=t-dice.Range(0.,.17);
        const double life=dice.Range(.23,.54)*(.73+.27*size);
        const double speed=dice.Range(5.9,14.1);
        const Vec curl=Direction(dice.Range(-Pi,Pi));
        const double offset=dice.Range(.09,.59);
        const double width=dice.Range(.15,.39)*size;
        if (age<0. || age>life) continue;
        const double k=age/life;
        const Vec axis=Unit(flow+curl*(offset*(.44+k))+up*(k*.67));
        const Vec p=origin.p+axis*(size*speed*(1.-std::exp(-4.5*age))/4.5)+curl*.076;
        const double heat=(1.-k*k)*(.91-.44*k);
        const Color core=Mix(0xffce6c,0xe13705,k);
        const Vec swirl=Unit(axis+curl.Right()*(k*std::sin(age*18.+i)));
        const double r=width*(.7+1.24*k);
        Wisp(flame,eye,p,swirl,r,size*(.66+.11*k),core,Mix(0xff7614,0xc72104,k),heat*.43,.83);
        Wisp(flame,eye,p+curl*(r*.53),swirl,r*1.38,r*1.53,0xf03805,0x9a1e07,heat*.29);
    }
    for (int i=0;i<14;++i)
    {
        const double age=t-dice.Range(.044,.31);
        const double life=dice.Range(1.14,2.62);
        const double speed=dice.Range(1.12,3.15);
        const Vec curl=Direction(dice.Range(-Pi,Pi));
        const double breadth=dice.Range(.19,.72);
        const double radius=dice.Range(.41,.88);
        const double light=dice.Range(.65,1.23);
        if (age<0. || age>=life) continue;
        const double k=age/life;
        const Vec p=origin.p+(flow*speed+curl*breadth)*(size*(1.-std::exp(-4.7*age)))+
            (up*1.95+Vec{.53,.12,0})*age+curl*(.45*k);
        const Color soot=Tint(Mix(0x7c401d,0x302f2d,Smooth(0.,.33,age)),light);
        const double width=radius*size*(.55+1.76*k);
        Wisp(smoke,eye,p,Unit(up+curl*.47),width,width*1.28,soot,Tint(soot,1.42),
            .69*Smooth(0.,.13,age)*Square(1.-k));
    }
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

Cookoff::Light Cookoff::Draw(Mesh& flames,Mesh& smoke,const Field& field,Vec camera,uint32_t seed) const
{
    Light result;
    if (!Active()) return result;
    // A guttering flame connects the bursts. The engine fire continues once
    // the last drifting embers of the ammunition have gone out.
    const double glow=Smooth(.56,.81,age)*(1.-Smooth(4.1,6.82,age));
    const double flutter=.76+.11*std::sin(age*34.)+.13*std::cos(age*17.);
    if (glow>0.)
    {
        const double height=glow*flutter;
        const Vec n=Unit(roof.axis+Vec{.12*std::sin(age*13.),.09*std::cos(age*23.),.33});
        Wisp(flames,camera,roof.p+n*(.18*height),n,.268,.32*height+.081,
            0xff8723,0xff3807,glow*.53,.74);
        for (int i=0;i<6;++i)
        {
            const double k=std::fmod(age*(2.58+.17*i)+i*.382,1.);
            const Vec swirl=Direction(i*3.81+age*2.1);
            const Vec axis=Unit(n+swirl*(.36*k));
            const Vec p=roof.p+swirl*.12+axis*((.14+.87*k)*height);
            Wisp(flames,camera,p,axis,.105+.035*k,.22+.09*k,0xff7b16,0xcb2e08,
                glow*(.76-.66*k)*Smooth(0.,.23,k)*(1.-Smooth(.72,1.,k)),.72);
        }
        result={roof.p+roof.axis*.32,.058*height};
    }
    for (size_t i=0;i<charges.size();++i)
    {
        const auto c=charges[i];
        const double t=age-c.time;
        if (t<0. || t>2.94) continue;
        const auto& vent=c.side?side:roof;
        const double pulse=c.power*std::exp(-t*6.3)*(.86+.14*std::cos(t*46.));
        if (pulse>result.intensity) result={vent.p+vent.axis*.45,pulse};
        const uint32_t bits=0x9373bc61u+uint32_t(i)*173651u+seed*437489u;
        VentFire(flames,smoke,camera,vent,sources[i],t,c.power,Random{bits});
        Sparks(flames,camera,field,sources[i],t,c.power,Random{bits^0x7cd8f309u});
    }
    return result;
}
}
