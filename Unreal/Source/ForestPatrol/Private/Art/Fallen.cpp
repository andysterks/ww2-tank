#include "Art/Fallen.h"

namespace Patrol::Art
{
void Fallen::Join(int a,int b)
{
    joints[count++]={a,b,(points[a].p-points[b].p).Length()};
}

void Fallen::Start(const Casualty& loss,uint32_t seed,const Field* land,Layer clothing)
{
    *this=Fallen{};
    kit=clothing;
    const bool crew=kit!=Layer::Count;
    const bool launcher=loss.tube && !crew,crouched=loss.crouching;
    shattered=crew && loss.cause==Fall::Blast;
    tube=launcher;
    spin=(seed&1 ? 1. : -1.)*(6.1+(seed%7)*.89);
    if (land) land->Nearby(loss.p,13.,[&](int, const Prop& prop) {
        if (!prop.Solid()) return;
        const bool house=prop.kind==Kind::Cottage, logs=prop.kind==Kind::Logs;
        const double x=house?4.25*prop.scale:logs?2.18*prop.scale:prop.radius;
        const double y=house?3.45*prop.scale:logs?1.05*prop.scale:prop.radius;
        obstacles.push_back({prop.base,Direction(prop.yaw),x,y,prop.base.z+prop.height,
            Square(std::sqrt(x*x+y*y)+.19),prop.Tree()});
    });
    Random random{seed};
    const Vec front=Direction(loss.heading), side=front.Right(), up{0,0,1};
    const bool close=loss.cause==Fall::Blast, thrown=close || loss.cause==Fall::Thrown;
    const Vec push=Direction(loss.impulse);
    const double speed=close ? random.Range(3.6,6.) : thrown ? 2.8 : .71;
    const Vec launch=loss.cause==Fall::Crushed ? push*.4-up*2.7 :
        push*speed+up*(close ? random.Range(3.1,5.9) : thrown ? 2.3 : .12);
    const Vec hip=loss.p+up*(crouched?.46:.875);
    auto node=[&](int id,double x,double y,double z,double size) {
        points[id]={hip+front*x+side*y+up*z,launch+Direction(random.Range(-Pi,Pi),random.Range(-.8,.8))
            *random.Range(.07,thrown?2.8:.42)+push*z*(thrown?2.7:1.32),size};
    };
    node(0,0,0,0,.154);
    node(1,.04,0,.43,.174);
    node(2,.074,0,.691,.117);
    node(3,.085,0,.832,.118);
    const double length=kit==Layer::Mechanic?.398:kit==Layer::Tanker?.221:.77;
    node(4,crew?.157:launcher?-.62:-.08,.19,.52,crew?.037:.067);
    node(5,crew?.157+length:launcher?.922:.79,.19,.52,crew?.037:.059);
    Join(0,1); Join(1,2); Join(0,2); Join(4,5);
    // Release the helmet and weapon. A close detonation separates limbs
    // at joints, leaving their remaining joints free to flex on landing.
    points[3].v=points[3].v+up*(thrown ? 3.95 : .74)+side*random.Range(-2.24,2.24);
    points[4].v=points[4].v+side*(thrown?3.09:.63);
    if (close)
    {
        looseArm=random.Unit()<.5 ? 0 : 1;
        if (launcher || seed%3!=0) looseLeg=1-looseArm;
    }
    for (int i=0;i<2;++i)
    {
        const double s=i ? 1. : -1.;
        const int a=6+6*i;
        node(a,0,.092*s,.008,.105);
        node(a+1,crouched?.34:.06,.11*s,crouched?-.15:-.388,.094);
        node(a+2,crouched?.068:.014,.14*s,crouched?-.384:-.783,.083);
        node(a+3,.034,.19*s,.409,.091);
        node(a+4,.12,.296*s,.17,.071);
        node(a+5,.346,.167*s,.329,.058);
        if (!shattered && i!=looseLeg) { Join(0,a); Join(1,a); Join(a,2); }
        else for (int j=a;j<a+3;++j)
            points[j].v=points[j].v+side*(4.4*s)+up*1.93-push*3.3;
        if (!shattered && i!=looseArm) { Join(1,a+3); Join(0,a+3); Join(a+3,2); }
        else for (int j=a+3;j<a+6;++j)
            points[j].v=points[j].v+side*(4.9*s)+up*3.3-push*2.8;
        Join(a,a+1); Join(a+1,a+2);
        Join(a+3,a+4); Join(a+4,a+5);
    }
    if (!shattered && looseLeg<0) Join(6,12);
    if (looseArm<0) Join(9,15);
    if (loss.age>0.) Advance(loss.age);
}

// Bodies and kit bounce off the solid trunk or wall. Only use the crown
// and foliage collision for the ballistic simulation, never for a fall.
void Fallen::Collide(Node& n,Vec last)
{
    for (const Obstacle& o:obstacles)
    {
        const Vec d=n.p-o.base;
        if (d.FlatSq()>o.bound || n.p.z>=o.top+n.r) continue;
        if (o.trunk)
        {
            const double r=o.x+n.r, l=std::sqrt(d.FlatSq());
            if (l>=r) continue;
            const Vec away=l<.0001 ? o.axis : Vec{d.x/l,d.y/l,0.};
            n.p=n.p+away*(r-l);
            continue;
        }
        const double x=d.Dot(o.axis), y=d.Dot(o.axis.Right());
        const double dx=o.x+n.r-std::abs(x),dy=o.y+n.r-std::abs(y);
        if (dx<=0. || dy<=0.) continue;
        if (last.z>=o.top+n.r-.015 || o.top+n.r-n.p.z<std::min(dx,dy))
            n.p.z=o.top+n.r;
        else if (dx<dy) n.p=n.p+o.axis*std::copysign(dx,x);
        else n.p=n.p+o.axis.Right()*std::copysign(dy,y);
    }
}

void Fallen::Integrate()
{
    std::array<Vec,18> previous;
    for (size_t i=0;i<points.size();++i)
    {
        Node& n=points[i];
        previous[i]=n.p;
        n.v.z-=9.81*Step;
        n.p=n.p+n.v*Step;
    }
    for (int pass=0;pass<6;++pass)
    {
        for (int i=0;i<count;++i)
        {
            const Joint& j=joints[i];
            Vec& a=points[j.a].p;
            Vec& b=points[j.b].p;
            const Vec d=b-a;
            const Vec correction=d*(.5-.5*j.length/std::max(1.e-6,d.Length()));
            a=a+correction;
            b=b-correction;
        }
        for (size_t i=0;i<points.size();++i)
        {
            Node& n=points[i];
            if (pass%2) Collide(n,previous[i]);
            n.p.z=std::max(n.p.z,Height(n.p.x,n.p.y)+n.r);
        }
    }
    for (size_t i=0;i<points.size();++i)
    {
        Node& n=points[i];
        const bool landed=n.p.z<=Height(n.p.x,n.p.y)+n.r+.001 ||
            (n.v.z<0. && n.p.z>=previous[i].z-.00001);
        const double bounce=landed && n.v.z<-1.1 ? n.v.z*-.19 : 0.;
        n.v=(n.p-previous[i])*((landed ? .836 : .997)/Step);
        if (landed) n.v.z=std::max(bounce,n.v.z);
    }
}

bool Fallen::Advance(double seconds)
{
    if (Resting()) return false;
    remainder+=seconds;
    bool moved=time==0.;
    while (remainder+1.e-9>=Step && !Resting())
    {
        Integrate();
        remainder-=Step;
        time+=Step;
        moved=true;
    }
    return moved;
}

void Fallen::Draw(Mesh& m) const
{
    auto p=[&](int i) { return points[i].p; };
    const bool crew=kit!=Layer::Count;
    const Color coat=crew?0x948256:0x616955, trim=crew?0x756340:0x737762, boot=0x302b25, leather=crew?0x60452e:0x4b3728;
    const Vec spine=Unit(p(1)-p(0)), weapon=Unit(p(5)-p(4));
    const Vec shoulder=looseArm==0 ? p(15)-p(1) : p(1)-p(9);
    const Vec face=Unit(Cross(shoulder,spine)), side=Cross(spine,face);
    m.Tube(p(0)-spine*.076,p(0)+spine*.16,.188,coat,10,.145);
    m.Tube(p(0)+spine*.15,p(1)+spine*.078,.145,coat,10,.187);
    m.Tube(p(0)+spine*.116,p(0)+spine*.179,.164,leather,10);
    m.Tube(p(1)+spine*.046,p(1)+spine*.119,.137,trim,9,.101);
    if (!crew) m.Beam(p(0)-face*.173+spine*.201,p(1)-face*.182+spine*.045,.273,.191,0x756944);
    for (double s:{-1.,1.})
    {
        const Vec web=p(0)+face*.124+side*(.087*s)+spine*.137;
        if (!crew) m.Tube(web,p(1)+face*.151+side*(.121*s)+spine*.045,.024,leather,6);
        m.Beam(web-spine*.019,web+spine*.067,.102,.065,crew?trim:leather);
    }
    m.Tube(p(1),p(2),.081,trim,7);
    m.Ellipsoid(p(2),{.106,.109,.146},0x987355,8,5);
    m.Ellipsoid(p(2)+spine*.074,{.107,.112,.085},0x59452d,8,5);
    const double turn=spin*(1.-std::exp(-1.45*time));
    const Vec cap=Direction(turn,.5*Pi+turn);
    if (crew)
    {
        // The leather tank helmet and padded ear cups stay with the head.
        const Vec shell=p(2)-face*.032+spine*.081;
        m.Ellipsoid(shell,{.144,.142,.134},leather,14,7);
        for (double s:{-1.,1.})
        {
            const Vec ear=p(2)+side*(.112*s)-face*.021;
            m.Tube(ear,ear+side*(.046*s),.087,leather,10,.078);
            const Vec lens=p(2)+face*.116+side*(.051*s)+spine*.044;
            m.Tube(lens,lens+face*.024,.044,boot,10);
            m.Tube(lens+face*.024,lens+face*.029,.035,0x565b52,10);
        }
        const Vec axis=std::abs(weapon.z)<.95?Unit(Cross(weapon,{0.,0.,1.})):Vec{1.,0,0};
        if (kit==Layer::Mechanic)
        {
            m.Tube(p(4),p(5),.023,0x545951,10);
            m.Tube(p(5)-axis*.057,p(5)+axis*.057,.047,0x73766b,10);
        }
        else
        {
            const bool smg=kit==Layer::Captain;
            m.Beam(p(4),p(5),smg?.044:.05,.046,0x343730);
            const Vec grip=p(4)+weapon*(smg?.306:.041);
            m.Beam(grip,grip+axis*.119-weapon*.034,.049,.055,leather);
            if (smg)
            {
                m.Beam(p(4),p(4)+weapon*.26,.068,.081,leather);
                m.Beam(grip+weapon*.134,grip+weapon*.134+axis*.214,.052,.06,boot);
            }
        }
    }
    else
    {
        m.Tube(p(3)-cap*.067,p(3)-cap*.034,.168,0x474b39,12,.152);
        m.Tube(p(3)-cap*.034,p(3)+cap*.061,.147,0x555b45,12,.12);
        m.Tube(p(3)+cap*.061,p(3)+cap*.095,.12,0x555b45,12,.068);
        m.Tube(p(3)-cap*.07,p(3)-cap*.067,.138,0x241f18,12);
        m.Tube(p(4),p(5),tube?.066:.027,0x363932,8);
        if (tube)
        {
            for (double t : {.09,.91,1.47})
                m.Tube(p(4)+weapon*t,p(4)+weapon*(t+.046),.087,0x64664b,8);
            m.Beam(p(4)+weapon*.98,p(4)+weapon*1.04,.295,.273,0x88865b);
        }
        else m.Beam(p(4),p(4)+weapon*.48,.089,.099,0x764f37);
    }
    for (int i=0;i<2;++i)
    {
        const int a=6+i*6;
        m.Tube(p(a),p(a+1),.109,coat,8,.091);
        m.Tube(p(a+1),p(a+2),.091,trim,8,.066);
        m.Ellipsoid(p(a+1),{.097,.09,.095},coat,7,4);
        const Vec shin=Unit(p(a+2)-p(a+1));
        m.Tube(p(a+2)-shin*.163,p(a+2)+shin*.044,.079,boot,7);
        m.Ellipsoid(p(a+2),{.129,.087,.078},boot,8,4,std::atan2(shin.y,shin.x));
        m.Tube(p(a+3),p(a+4),.098,coat,8,.071);
        m.Tube(p(a+4),p(a+5),.074,trim,8,.052);
        m.Ellipsoid(p(a+5),{.059,.055,.068},crew?leather:0xa07454,7,4);
        if (looseLeg==i) m.Ellipsoid(p(a),{.108,.101,.086},0x592619,7,4);
        if (looseArm==i) m.Ellipsoid(p(a+3),{.091,.089,.076},0x57261a,7,4);
    }
    DrawGround(m);
}

void Fallen::DrawGround(Mesh& m) const
{
    auto p=[&](int i) { return points[i].p; };
    // Only leave a patch where a body has actually come to rest on soil.
    const auto stain=[&](int index,double r)
    {
        const Vec q=p(index);
        if (q.z-Height(q.x,q.y)>points[index].r+.026 || time<.27) return;
        const double reach=r*Smooth(.27,2.25,time);
        const auto at=[&](Vec v) { return Surface(v.x,v.y)+Vec{0,0,.018}; };
        const auto rim=[&](int i) {
            const double a=2.*Pi*(i%20)/20.;
            return at(q+Vec{std::cos(a),.73*std::sin(a),0.}*(reach*(1.+.163*std::cos(7.*a+spin))));
        };
        for (int i=0;i<20;++i) m.Tri(at(q),rim(i),rim(i+1),0x49251b);
    };
    stain(1,.39);
    if (looseLeg>=0) stain(6+looseLeg*6,.18);
    if (looseArm>=0) stain(9+looseArm*6,.132);
}

// Reuse the simulated joints, impulse and contact points for every LOD.
// Only the pose changes here. The physical aftermath remains deterministic
// for a late joiner and for someone who watched the original hit.
Human::Pose Fallen::BodyPose() const
{
    using namespace Human;
    Human::Pose result;
    result.american=kit!=Layer::Count;
    const auto p=[&](int i){ return points[i].p-points[0].p; };
    const Vec shoulders=looseArm==0 ? p(15)-p(1) : looseArm==1 ? p(1)-p(9) : p(15)-p(9);
    const Basis trunk=Upright(p(1),shattered ? Right : shoulders);
    const Basis head=Upright(p(2)-p(1),trunk.y)*Turn(.19*Smooth(.04,.48,time),.144);
    result.Torso({{},trunk},head,0.,1.,.105,-.023);
    for (int i=0;i<2;++i)
    {
        const double s=i?1.:-1.;
        const int a=6+i*6;
        const Vec hip=shattered || looseLeg==i ? p(a) : trunk.y*(.096*s);
        const Vec ankle=hip+Normal(p(a+2)-hip,trunk.z*(-1.))*std::min(.834,(p(a+2)-hip).Length());
        const Basis boot=Upright(p(a+1)-ankle,trunk.y)*Turn(s*.21,.084);
        result.Leg(i,hip,{ankle,boot},p(a+1)-hip+trunk.x*.019);
        const Vec shoulder=result.spine.Point({.008,s*(result.american?.201:.193),.468});
        const Vec offset=shattered || looseArm==i ? p(a+3)-shoulder : Vec{};
        const Vec root=shoulder+offset;
        const Vec axis=Normal(p(a+5)-p(a+4),trunk.x);
        const Vec lateral=Normal(Human::Cross(trunk.z,axis),trunk.y);
        const Basis palm{axis,lateral,Human::Cross(axis,lateral)};
        const Vec reach=p(a+5)-root;
        const Vec wrist=root+Normal(reach,trunk.x)*std::min(.571,reach.Length());
        const Vec hand=wrist-palm.Apply({-.084,.024*s,-.019});
        result.Arm(i,{hand,palm},p(a+4)-root+trunk.y*(s*.04),.76,0.,0.,offset);
    }
    result.FoldSkirt();
    const Vec barrel=Normal(p(5)-p(4),Forward);
    const Vec side=Normal(barrel.Right(),Forward);
    const Basis gun{barrel,side,Human::Cross(barrel,side)};
    result.launcher=tube;
    if (tube) result.weapon={p(4)+barrel*.62,gun};
    else
    {
        result.prop=kit==Layer::Mechanic ? Human::Prop::Spanner : kit==Layer::Captain ? Human::Prop::Thompson :
            kit==Layer::Tanker ? Human::Prop::Pistol : Human::Prop::Rifle;
        const double offset=kit==Layer::Mechanic?.28:kit==Layer::Tanker?-.441:.13;
        result.weapon={p(4)+barrel*offset,gun*Turn(0.,0.,1.387)};
    }
    return result;
}
}
