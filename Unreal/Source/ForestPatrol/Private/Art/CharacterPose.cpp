#include "Art/CharacterPose.h"

namespace Patrol::Art::Human
{
Basis Turn(double yaw,double bend,double roll)
{
    const Vec front=Direction(yaw,-bend),side=Direction(yaw).Right();
    const Vec vertical=Cross(front,side);
    const double c=std::cos(roll),s=std::sin(roll);
    return {front,side*c+vertical*s,vertical*c-side*s};
}

Basis Upright(Vec axis,Vec lateral)
{
    const Vec z=Normal(axis);
    const Vec side=std::abs(z.y)<.85 ? Right : Forward;
    const Vec x=Normal(Cross(lateral,z),Normal(Cross(side,z)));
    return {x,Cross(z,x),z};
}

Basis Blend(Basis a,Basis b,double t)
{
    if (t<=0.) return a;
    if (t>=1.) return b;
    return Upright(Mix(a.z,b.z,t),Mix(a.y,b.y,t));
}

void Pose::Torso(Joint body,const Basis& look,double breath,double blinkAmount,double flex,double lean)
{
    spine=flap=rig=body;
    pack=body.Child({-.0015*breath,0.,.0024*breath},Turn(.008*breath,.008*breath));
    const Basis arc=Turn(0.,flex,lean);
    // The neck starts at the collar. Place the eyes by settling the entire
    // torso, keeping the distance from collar to skull fixed as the gun lifts.
    const Vec pivot=american ? Vec{.004,0.,.544}+arc.z*.124 : Vec{.021,0.,.548}+arc.z*.127;
    head={body.Point(pivot),look};
    const Vec direction=body.r.Inverse(look.x);
    const Basis shaft=body.r*arc*Turn(.31*std::atan2(direction.y,direction.x));
    const Basis muscle=Blend(look,shaft,.731);
    const Vec nape{-.022,0.,-.0475};
    neck={head.Point(nape)-muscle.Apply(nape),muscle};
    blink=head.Child(Vec{.0008,0.,-.0079}*blinkAmount);
    for (int i=0;i<2;++i)
    {
        const double s=i ? 1. : -1.;
        limb[i].eye=head.Child(american ? Vec{.086553,.030953*s,.035691} :
            Vec{.085555,.030969*s,.036753},Turn(-.021*s));
    }
}

namespace
{
// A stable bend plane keeps elbows outside the stock and knees on the
// correct side of each planted boot even when the limb is at full reach.
void Solve(Joint& upper,Joint& lower,Joint& middle,Vec root,Vec end,Vec pole,
           double first,double second,bool leg)
{
    const Vec axis=Normal(end-root,Up*(-1.));
    const Vec normal=Normal(pole-axis*axis.Dot(pole),Upright(axis,Right).x);
    const double length=Clamp((end-root).Length(),std::abs(first-second)+.001,first+second-.0009);
    const double along=(first*first+length*length-second*second)/(2.*length);
    const Vec joint=root+axis*along+normal*std::sqrt(std::max(0.,first*first-along*along));
    const Vec a=Normal(root-joint), b=Normal(joint-end);
    const Vec right=Normal(Cross(a,b)*(leg ? 1. : -1.),Right);
    upper={root,Upright(a,right)};
    middle={joint,Upright(a+b,right)};
    lower={joint,Upright(b,right)};
}

// Glove centre lines in millimetres. Blend the direction of each phalanx
// before applying its length so the fingers never telescope on the handle.
void Fingers(Side& arm,double s,double spread,double rest,double pressure)
{
    constexpr double delay[]={.072,.036,-.023,-.064,-.073};
    constexpr double start[]={7.5,10.,6.5,1.};
    constexpr double endScale[]={.828,.89,.78,.662};
    constexpr double height[]={4.14,1.49,-.32,-2.35};
    const auto place=[&](Vec v) { return Vec{v.x,s*v.y,v.z}*.001; };
    for (int f=0;f<5;++f)
    {
        const double flex=Clamp(spread+delay[f]*4.*spread*(1.-spread));
        const Vec root=f==4 ? Vec{-57,13,15} : Vec{start[f],f==1?38.:37.,33.-21.1*f};
        const double z=root.z;
        const double fan=1.42-f;
        const Vec curled[]={root,{29.,24.,z+1.},{36.,-2.,z+3.},{23.,-27.,z+4.}};
        const Vec straight[]={root,{36.,37.,z+2.+1.7*fan},{61.,30.,z+3.7*fan},{78.,20.,z-2.+5.6*fan}};
        const Vec thumb[]={root,{-47,-17,33},{-33,-41,38},{-16,-57,24}};
        const Vec open[]={root,{-45,-18,20},{-34,-38,37},{-31,-65,40}};
        const Vec* closed=f==4 ? thumb : curled;
        const Vec* raised=f==4 ? open : straight;
        Vec p[4]={root};
        for (int j=0;j<3;++j)
        {
            constexpr double offset[]={.024,.087,.18}, lift[]={0.,.046,.076};
            const double angle=f==4 ? flex : flex-rest*offset[j]+lift[j]*std::sin(Pi*flex);
            const Vec a=closed[j+1]-closed[j],b=raised[j+1]-raised[j];
            double len=a.Length();
            if (f<4 && j==2) len*=endScale[f];
            if (f==2 && j<2) len*=j==0?.984:.96;
            if (f==3 && j<2) len*=j==0?1.043:.89;
            const Vec grip=f==3 && j==0 ? Vec{29.,-12.,1.} : a;
            p[j+1]=p[j]+Normal(Mix(Normal(grip),Normal(b),angle))*len;
        }
        if (f==4)
        {
            p[2]=p[2]+Vec{3.,-2.,-2.}*pressure;
            p[3]=p[3]+Vec{6.,-4.,-8.}*pressure;
        }
        else for (int j=1;j<=3;++j)
        {
            constexpr double tip[]={0.,.4,.79,1.};
            p[j].x+=tip[j]*height[f]*(1.-flex);
        }
        for (int j=0;j<4;++j)
        {
            const Vec x=Normal(place(p[std::min(3,j+1)]-p[std::max(0,j-1)]));
            const Vec y=Normal(x.Right(),Right);
            arm.fingers[4*f+j]=arm.hand.Child(place(p[j]),{x,y,Cross(x,y)});
        }
    }
}
}

void Pose::Arm(int i,Joint grip,Vec bend,double spread,double rest,double press,Vec offset)
{
    auto& arm=limb[i];
    const double s=i ? 1. : -1.;
    const Vec shoulder=spine.Point({.008,(american?.201:.193)*s,.468})+offset;
    const Vec wrist=grip.Point({-.084,.024*s,-.019});
    Solve(arm.arm,arm.fore,arm.elbow,shoulder,wrist,bend,.306,.271,false);
    arm.hand=grip;
    arm.loose=grip.Child(Vec{.037,.019*s,-.005}*spread);
    if (american) Fingers(arm,s,spread,rest,press);
}

void Pose::Leg(int i,Vec hip,Joint boot,Vec bend)
{
    auto& leg=limb[i];
    Solve(leg.thigh,leg.shin,leg.knee,hip,boot.p,bend,.416,.421,true);
    leg.boot=boot;
}

void Pose::FoldSkirt()
{
    const double folded=Smooth(-.273,.127,spine.r.Inverse(limb[0].knee.p-spine.p).z);
    flap=spine.Child(Vec{.084,-.147,.178}*folded,Turn(-.145*folded,-.145*folded,.11*folded));
    rig=spine.Child(Vec{.014,-.006,.034}*folded,Turn(0.,-.152*folded,.116*folded));
}
}
