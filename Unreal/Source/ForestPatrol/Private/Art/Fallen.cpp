#include "Art/Fallen.h"
#include "Art/Forest.h"
#include "Art/Spatter.h"

namespace Patrol::Art
{
void Fallen::ContactPlane::Sample(Vec p,const Crater& pit)
{
    const double u=p.x*TerrainSteps,v=p.y*TerrainSteps;
    const int i=int(std::floor(u)),j=int(std::floor(v));
    const bool east=u-i>=v-j;
    if (normal.z>0. && x==i && y==j && lower==east) return;
    x=i; y=j; lower=east;
    base=TerrainVertex(i,j,pit);
    const Vec diagonal=TerrainVertex(i+1,j+1,pit)-base;
    normal=Unit(east ? Cross(TerrainVertex(i+1,j,pit)-base,diagonal) :
        Cross(diagonal,TerrainVertex(i,j+1,pit)-base));
}

void Fallen::Join(int a,int b)
{
    joints[count++]={a,b,(points[a].p-points[b].p).Length()};
}

void Fallen::Structure()
{
    count=0;
    Join(0,1);
    Join(4,5);
    if (!shattered) { Join(1,2); Join(0,2); }
    for (int a:{6,12})
    {
        if (!shattered)
        {
            Join(0,a); Join(1,a); Join(a,2);
            Join(1,a+3); Join(0,a+3); Join(a+3,2);
        }
        Join(a,a+1); Join(a+1,a+2);
        Join(a+3,a+4); Join(a+4,a+5);
    }
    if (!shattered) { Join(6,12); Join(9,15); }
}

void Fallen::Surroundings(const Field& land,Vec center)
{
    obstacles.clear();
    land.Nearby(center,23.,[&](int, const Prop& prop) {
        if (!prop.Solid()) return;
        const bool house=prop.kind==Kind::Cottage, logs=prop.kind==Kind::Logs;
        const double x=house?4.25*prop.scale:logs?2.18*prop.scale:prop.radius;
        const double y=house?3.45*prop.scale:logs?1.05*prop.scale:prop.radius;
        obstacles.push_back({prop.base,Direction(prop.yaw),x,y,prop.base.z+prop.height,
            Square(std::sqrt(x*x+y*y)+.19),prop.Tree()});
    });
}

void Fallen::Scatter(Vec direction)
{
    const Vec scatter=Unit(gaze.y*.35+direction.Right()*std::copysign(1.,gaze.x.Dot(direction)));
    // The rolling point carries the same frame for the rig and first-person lens.
    angular={spin*.35,-3.9-.062*std::abs(spin),spin*.118};
    points[2].v=points[2].v+Vec{0.,0.,1.51}+scatter*(spin<0.?1.25:-1.25);
    for (int a:{6,12})
    {
        const double side=a==6?-1.:1.;
        for (int j=a;j<a+6;++j)
        {
            const bool arm=j>=a+3;
            points[j].v=points[j].v+scatter*((arm?4.9:4.4)*side)+Vec{0.,0.,arm?3.3:1.93}-direction*(arm?2.8:3.3);
        }
    }
}

void Fallen::Wake()
{
    if (Resting())
    {
        for (auto& pt:points) pt.v={};
        angular={};
        remainder=0.;
    }
    restAt=time+Casualty::Duration;
}

// Find the entry point on the joint spheres and along the links between
// them. Only the original, unobstructed shot segment can touch a body.
void Fallen::Intersect(Vec from,Vec to,Contact& closest) const
{
    const Vec ray=to-from;
    const double sq=ray.Dot(ray);
    if (sq<1.e-8) return;
    const auto sphere=[&](int node,Vec center,double r) {
        const Vec toward=center-from;
        const double t=ray.Dot(toward)/sq;
        const Vec d=toward-ray*t;
        const double half=r*r-d.Dot(d);
        if (half<0.) return;
        const double h=std::sqrt(half/sq);
        const double at=std::max(0.,t-h);
        if (t+h>=0. && at<closest.along) closest={from+ray*at,node,at};
    };
    for (int i=0;i<int(points.size());++i)
    {
        if (i>=3 && i<6) continue; // Loose equipment is not tissue.
        sphere(i,points[i].p,points[i].r);
    }
    for (int j=0;j<count;++j)
    {
        const auto& joint=joints[j];
        const int a=joint.a,b=joint.b;
        // Exclude invisible diagonals used only to stiffen the torso.
        if (a==4 || (b!=a+1 && !(a==0 && (b==6 || b==12)) && !(a==1 && (b==9 || b==15)))) continue;
        const Node& start=points[a];
        const Node& end=points[b];
        const Vec edge=end.p-start.p,rel=from-start.p;
        const Vec side=edge-ray*(edge.Dot(ray)/sq);
        const double t=Clamp(rel.Dot(side)/std::max(1.e-9,side.Dot(side)));
        sphere(t<.5?a:b,start.p+edge*t,start.r+(end.r-start.r)*t);
    }
}

void Fallen::Jolt(const Contact& hit,Vec direction,double force)
{
    if (hit.node<0 || hit.node>=int(points.size())) return;
    Wake();
    const Vec kick=Unit(direction)*Clamp(force,.25,3.6);
    const Vec lift{0.,0.,.39*force};
    for (auto& pt:points)
    {
        const double weight=1.-Smooth(.09,.49,(hit.p-pt.p).Length());
        pt.v=pt.v+(kick+lift)*weight;
        if (pt.v.Length()>12.) pt.v=Unit(pt.v)*12.;
    }
    if (shattered && hit.node==2) angular=angular+Human::Cross(hit.p-points[2].p,kick)*9.;
}

bool Fallen::Blast(const Field& land,Vec source,double radius,Vec& impact)
{
    // A direct blast can create a casualty and its blast event in the same
    // frame. Only a subsequent explosion should impart another impulse.
    if (shattered && time==0.) return false;
    // A remote blast must not break an intact body through solid cover.
    const Vec center=(points[0].p+points[1].p)*.5;
    const Vec delta=center-source;
    const double distance=delta.Length();
    if (distance>=radius || land.Trace(source+Vec{0,0,.12},center).hit) return false;
    impact=center;
    Wake();
    Surroundings(land,center);
    const Vec horizontal=Human::Normal({delta.x,delta.y,0.},gaze.x);
    const double strength=1.-.53*Smooth(.28,radius,distance);
    const Vec push=(horizontal*4.5+Vec{0,0,5.85})*strength;
    if (!shattered)
    {
        gaze=BodyPose().head.r;
        shattered=true;
        Structure();
        Scatter(horizontal);
    }
    for (int i=0;i<int(points.size());++i)
    {
        auto& n=points[i];
        const double weight=1.-Smooth(radius,radius+1.75,(n.p-source).Length());
        if (weight<=0.) continue;
        n.v=n.v+(push+Human::Normal(n.p-center)*1.42)*weight;
        if (n.v.Length()>10.8) n.v=Unit(n.v)*10.8;
    }
    return true;
}

Human::Joint Fallen::Eyes() const
{
    const auto pose=BodyPose();
    Human::Joint eyes{Location()+pose.Eyes(),pose.head.r};
    ContactPlane face;
    face.Sample(eyes.p,crater);
    const double gap=face.Distance(eyes.p);
    if (gap<.125) eyes.p=eyes.p+face.normal*(.125-gap);
    return eyes;
}

void Fallen::Start(const Casualty& loss,uint32_t seed,const Field* land,Layer clothing,Origin origin,bool prone)
{
    *this=Fallen{};
    if (land) crater=land->crater;
    kit=clothing;
    const bool crew=kit!=Layer::Count;
    const bool launcher=loss.tube && !crew,crouched=loss.crouching && !prone;
    shattered=loss.cause==Fall::Blast;
    tube=launcher;
    spin=(seed&1 ? 1. : -1.)*(6.1+(seed%7)*.89);
    if (land) Surroundings(*land,loss.p);
    gaze=Human::Turn(loss.heading);
    Random random{seed};
    const Vec front=Direction(loss.heading), side=front.Right(), up{0,0,1};
    const bool thrown=shattered || loss.cause==Fall::Thrown;
    const Vec push=Direction(loss.impulse);
    const double speed=shattered ? random.Range(3.6,6.) : thrown ? 2.8 : .71;
    const Vec launch=loss.cause==Fall::Crushed ? push*.4-up*2.7 :
        push*speed+up*(shattered ? random.Range(3.1,5.9) : thrown ? 2.3 : .12);
    // Network casualties store a base map position. A crewman thrown from
    // the hatch already has an absolute launch height above the Sherman.
    const Vec start=land && origin==Origin::Ground ? land->Ground(loss.p) : loss.p;
    const Vec hip=prone ? start-front*.467+up*.184 : start+up*(crouched?.46:.875);
    auto node=[&](int id,double x,double y,double z,double size) {
        // A prone or incapacitated casualty is already on the ground.
        // Keep the hips behind the aiming point and the forearms forward.
        Vec at=hip+front*x+side*y+up*z;
        if (prone)
        {
            const bool arm=id>=6 && (id-6)%6>=3;
            const double offset=arm?x+.19:(id==4 || id==5)?x:0.;
            const double height=id==2?.205:id==3?.302:arm?.032:id<6?.091:-.05;
            at=hip+front*(z+offset)+side*y+up*height;
            if (id==0) at=hip;
        }
        points[id]={at,launch+Direction(random.Range(-Pi,Pi),random.Range(-.8,.8))
            *random.Range(.07,thrown?2.8:.42)+push*z*(thrown?2.7:1.32),size};
    };
    node(0,0,0,0,.154);
    node(1,.04,0,.43,.174);
    node(2,.074,0,.691,.117);
    node(3,.085,0,.832,.118);
    const double length=kit==Layer::Mechanic?.398:kit==Layer::Binoculars?.148:kit==Layer::Tanker?.221:.77;
    node(4,crew?.157:launcher?-.62:-.08,.19,.52,crew?.037:.067);
    node(5,crew?.157+length:launcher?.922:.79,.19,.52,crew?.037:.059);
    // Release the helmet and weapon. A close detonation separates limbs
    // at joints, leaving their remaining joints free to flex on landing.
    points[3].v=points[3].v+up*(thrown ? 3.95 : .74)+side*random.Range(-2.24,2.24);
    points[4].v=points[4].v+side*(thrown?3.09:.63);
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
        if (!thrown)
        {
            // Let the knees and forearms splay as the body loses support.
            for (int j:{a+1,a+2}) points[j].v=points[j].v+side*(s*.38);
            for (int j:{a+4,a+5}) points[j].v=points[j].v+side*(s*1.14);
        }
    }
    Structure();
    if (shattered) Scatter(push);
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
    // Soft ground grips as the initial tumble loses energy.
    const double bed=Smooth(.96,2.18,Casualty::Duration-(restAt-time));
    std::array<Vec,18> previous;
    std::array<bool,18> contacted{};
    for (size_t i=0;i<points.size();++i)
    {
        Node& n=points[i];
        previous[i]=n.p;
        n.v.z-=9.81*Step;
        n.p=n.p+n.v*Step;
    }
    const double unfold=Smooth(.16,.73,time);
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
        if (!shattered)
        {
            // A chain of freely rotating joints can fold a boot right back
            // through the hip. Limit knee flexion as the crouch unfolds.
            const auto separate=[&](int a,int b,double reach) {
                Vec& first=points[a].p;
                Vec& second=points[b].p;
                const Vec delta=first-second;
                if (delta.Dot(delta)>=reach*reach) return;
                const Vec correction=Unit(delta)*(.5*(reach-delta.Length()));
                first=first+correction;
                second=second-correction;
            };
            // A shoulder can roll over a forearm. Leave enough space beside
            // the ribcage for the sleeve instead of folding through the body.
            const Vec across=Unit(points[15].p-points[9].p);
            for (int elbow:{10,16})
            {
                const Vec out=across*(elbow==10?-1.:1.);
                for (int j:{elbow,elbow+1})
                {
                    const double gap=(points[j].p-points[1].p).Dot(out);
                    if (gap<.241) points[j].p=points[j].p+out*((.241-gap)*.67);
                }
            }
            separate(7,13,.21);
            separate(8,14,.20);
            for (int knee:{7,13})
            {
                separate(0,knee+1,.33+.29*unfold);
                separate(1,knee,.50+.09*unfold);
                separate(1,knee+1,.71+.32*unfold);
            }
        }
        for (size_t i=0;i<points.size();++i)
        {
            Node& n=points[i];
            if (pass%2) Collide(n,previous[i]);
            n.floor.Sample(n.p,crater);
            const double depth=n.r-n.floor.Distance(n.p);
            if (depth>0.)
            {
                contacted[i]=true;
                const Vec normal=n.floor.normal;
                n.p=n.p+normal*depth;
                // Bed the joint into the soil. Resolve static friction using
                // the normal correction so a loaded joint can stay at rest.
                const Vec movement=n.p-previous[i];
                const Vec slip=movement-normal*movement.Dot(normal);
                const double length=slip.Length();
                // A hard landing spends part of its impact on rebound. Keep
                // lateral inertia until the slower rolling and resting phase.
                const double grip=shattered ? 1.-.69*Smooth(.46,2.,-n.v.Dot(normal)) : 1.;
                if (length<=(.72+.53*bed)*depth*grip) n.p=n.p-slip;
                else n.p=n.p-slip*((.34+.41*bed)*depth*grip/length);
            }
        }
    }
    for (size_t i=0;i<points.size();++i)
    {
        Node& n=points[i];
        const Vec motion=(n.p-previous[i])*(1./Step);
        const bool soil=n.floor.Distance(n.p)<=n.r+.001 || (shattered && contacted[i]);
        const bool ledge=!soil && n.v.z<0. && motion.z>=-.001;
        if (shattered && i==2)
        {
            // Translate rolling velocity into angular motion on contact.
            if (soil || ledge)
            {
                const Vec axis=soil?n.floor.normal:Vec{0.,0.,1.};
                const double impact=std::max(0.,-n.v.Dot(axis));
                const Vec roll=Human::Cross(axis,motion)*(1./n.r);
                angular=angular*(impact>1.?.56:.81)+gaze.Inverse(roll)*.093;
            }
            angular=angular*.995;
            if (angular.Length()>7.) angular=Unit(angular)*7.;
            gaze=gaze*Human::Turn(angular.z*Step,angular.y*Step,angular.x*Step);
        }
        if (!soil && !ledge) { n.v=motion*.997; continue; }
        // Gravity can carry the body down a bank. Friction opposes sliding
        // across it and rebound is perpendicular to the surface.
        const Vec normal=soil ? n.floor.normal : Vec{0.,0.,1.};
        const double speed=motion.Dot(normal),impact=n.v.Dot(normal);
        const Vec slide=motion-normal*speed;
        const bool gear=i>=3 && i<=5;
        const double rebound=shattered ? (gear?.49:i==2?.405:.37)*Smooth(.53,1.46,-impact) :
            (impact<-1.1?.19:0.);
        const double bounce=std::max(0.,-impact*rebound);
        const double settle=shattered?Smooth(2.62,3.48,Casualty::Duration-(restAt-time)):0.;
        const double drag=(shattered && bounce>.1?.965:.887)*(1.-.59*settle);
        n.v=slide*drag+normal*std::max(bounce,speed);
    }
}

bool Fallen::Advance(double seconds,const Crater& current)
{
    if (crater.active==current.active && (!current.active || (crater.center-current.center).FlatSq()<1.e-10))
        return Advance(seconds);
    const auto nearby=[](Vec p,const Crater& pit) {
        return pit.active && (p-pit.center).FlatSq()<Square(Crater::Radius+1.2);
    };
    bool touched=false;
    for (Node& n:points)
    {
        if (!nearby(n.p,current) && !nearby(n.p,crater)) continue;
        touched=true;
        n.floor={};
        n.floor.Sample(n.p,current);
        // A rising lip lifts a resting joint without adding launch velocity.
        const double depth=n.r-n.floor.Distance(n.p);
        if (depth>0.) n.p.z+=depth/n.floor.normal.z;
    }
    crater=current;
    if (touched)
    {
        if (Resting())
        {
            for (Node& n:points) n.v={};
            remainder=0.;
        }
        restAt=time+Casualty::Duration;
    }
    return Advance(seconds) || touched;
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
    const Vec shoulder=shattered ? Vec{0.,1.,0.} : p(15)-p(9);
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
    if (!shattered) m.Tube(p(1),p(2),.081,trim,7);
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
        else if (kit==Layer::Binoculars)
        {
            for (double s:{-1.,1.}) m.Tube(p(4)+axis*(s*.052),p(5)+axis*(s*.052),.036,boot,9);
        }
        else if (kit!=Layer::Commander)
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
        if (shattered) m.Ellipsoid(p(a),{.108,.101,.086},0x592619,7,4);
        if (shattered) m.Ellipsoid(p(a+3),{.091,.089,.076},0x57261a,7,4);
    }
    DrawGround(m);
}

void Fallen::DrawGround(Mesh& m) const
{
    if (time<=.27) return;
    const auto stain=[&](int index,double r)
    {
        const Node& node=points[index];
        const double gap=node.floor.Distance(node.p);
        if (!node.floor.normal.z || gap>node.r+.026) return;
        const Vec normal=node.floor.normal;
        const Vec center=node.p-normal*gap;
        const Vec slope{normal.x,normal.y,0.};
        const double reach=r*Smooth(.27,2.25,time);
        BloodPool(m,center,slope,reach,spin,crater);
    };
    stain(1,.39);
    if (shattered)
    {
        stain(spin<0.?6:12,.18);
        stain(spin<0.?15:9,.132);
    }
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
    // The visible bones have fixed lengths. If IK folds a knee or elbow
    // into a bank, rotate the bend around the limb axis until it just clears
    // the terrain, keeping both the planted extremity and joint lengths.
    const auto lift=[&](int index,Vec root,Vec tip,Vec joint,Vec& bend) {
        ContactPlane plane=points[index].floor;
        plane.Sample(points[0].p+joint,crater);
        const double gap=plane.Distance(points[0].p+joint);
        if (gap>=points[index].r-.001) return false;
        const Vec axis=Normal(tip-root,Up);
        const Vec arc=joint-root-axis*(joint-root).Dot(axis);
        const Vec rise=plane.normal-axis*plane.normal.Dot(axis);
        const double radius=arc.Length(),scale=rise.Length();
        if (scale<.001 || radius<.001) return false;
        const Vec vertical=rise*(1./scale),lateral=Human::Cross(axis,vertical);
        const double h=Clamp(arc.Dot(vertical)+(points[index].r-gap)/scale,-radius,radius);
        bend=vertical*h+lateral*std::copysign(std::sqrt(std::max(0.,radius*radius-h*h)),arc.Dot(lateral));
        return true;
    };
    const Basis trunk=Upright(p(1),shattered ? Right : p(15)-p(9));
    const Basis head=Upright(p(2)-p(1),trunk.y)*Turn(.19*Smooth(.04,.48,time),.144);
    result.Torso({{},trunk},shattered?trunk:head,0.,1.,.105,-.023);
    if (shattered)
    {
        const Human::Joint previous=result.head;
        result.head={p(2),gaze};
        for (auto* attachment:{&result.blink,&result.limb[0].eye,&result.limb[1].eye})
        {
            attachment->p=result.head.Point(previous.r.Inverse(attachment->p-previous.p));
            attachment->r=gaze;
        }
    }
    for (int i=0;i<2;++i)
    {
        const double s=i?1.:-1.;
        const int a=6+i*6;
        const Vec hip=shattered ? p(a) : trunk.y*(.096*s);
        const Vec ankle=hip+Normal(p(a+2)-hip,trunk.z*(-1.))*std::min(.834,(p(a+2)-hip).Length());
        const Basis boot=Upright(p(a+1)-ankle,trunk.y)*Turn(s*.21,.084);
        Vec knee=p(a+1)-hip+trunk.x*.019;
        result.Leg(i,hip,{ankle,boot},knee);
        if (lift(a+1,hip,ankle,result.limb[i].knee.p,knee)) result.Leg(i,hip,{ankle,boot},knee);
        const Vec shoulder=result.spine.Point({.008,s*(result.american?.201:.193),.468});
        const Vec offset=shattered ? p(a+3)-shoulder : Vec{};
        const Vec root=shoulder+offset;
        const Vec axis=Normal(p(a+5)-p(a+4),trunk.x);
        const Vec lateral=Normal(Human::Cross(trunk.z,axis),trunk.y);
        const Basis palm{axis,lateral,Human::Cross(axis,lateral)};
        const Vec reach=p(a+5)-root;
        const Vec wrist=root+Normal(reach,trunk.x)*std::min(.571,reach.Length());
        const Vec hand=wrist-palm.Apply({-.084,.024*s,-.019});
        Vec elbow=p(a+4)-root+trunk.y*(s*.04);
        result.Arm(i,{hand,palm},elbow,.76,0.,0.,offset);
        if (lift(a+4,root,wrist,result.limb[i].elbow.p,elbow))
            result.Arm(i,{hand,palm},elbow,.76,0.,0.,offset);
    }
    result.FoldSkirt();
    const Vec barrel=Normal(p(5)-p(4),Forward);
    const Vec side=Normal(barrel.Right(),Forward);
    const Basis gun{barrel,side,Human::Cross(barrel,side)};
    result.launcher=tube;
    if (tube) result.weapon={p(4)+barrel*.62,gun};
    else if (kit==Layer::Binoculars)
    {
        result.prop=Human::Prop::Glasses;
        result.weapon={p(4),gun};
    }
    else if (kit!=Layer::Commander)
    {
        result.prop=kit==Layer::Mechanic ? Human::Prop::Spanner : kit==Layer::Captain ? Human::Prop::Thompson :
            kit==Layer::Tanker ? Human::Prop::Pistol : Human::Prop::Rifle;
        const double offset=kit==Layer::Mechanic?.28:kit==Layer::Tanker?-.441:.13;
        result.weapon={p(4)+barrel*offset,gun*Turn(0.,0.,1.387)};
    }
    return result;
}
}
