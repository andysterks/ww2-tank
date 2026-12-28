#include "Art/CharacterPose.h"

namespace Patrol::Art::Human
{
Joint Cradle(double raised,double pitch,double recoil)
{
    // Relative to the centre of the hatch and the current traverse. Sweep
    // the unloaded receiver around the opening before the hands take hold.
    constexpr Vec parked{-.772-CupolaPivot.x,-.05-CupolaPivot.y,3.023-CupolaHeight};
    const double slide=Smooth(.013,.72,raised);
    const double arc=std::atan2(parked.y,parked.x)*(1.-slide);
    const double radius=std::sqrt(parked.FlatSq())*(1.-slide)+.64*slide+.094*std::sin(Pi*slide);
    const Basis axis=Turn(0.,-pitch);
    const double height=parked.z+(3.175-CupolaHeight-parked.z)*slide+.335*std::max(0.,std::sin(pitch));
    return {Direction(arc)*radius+Up*height-axis.x*recoil,axis};
}

Pose Commander(double hatch,double raised,double pitch,double recoil,double time,double collapse,int fallStyle)
{
    Pose p;
    p.american=true;
    const double breath=std::sin(time*Pi*.5+.52);
    const double look=std::sin(time*1.09)*.48+.12*std::sin(time*2.1);
    const double settle=Smooth(.56,.995,raised);
    const double lower=Smooth(.01,.28,raised);
    const double down=Smooth(.07,.75,collapse);
    const double shock=std::sin(Pi*Smooth(0.,.21,collapse));
    const double final=Smooth(.64,1.02,collapse);
    const double release=Smooth(.023,.32,collapse);
    const double sweep=(fallStyle==1?-1.34:fallStyle==2?.65:-.42)*down;
    const double slump=(fallStyle==1?1.18:fallStyle==2?1.24:1.16)*down-.154*shock-.077*std::sin(Pi*final);
    const double emerge=Smooth(.31,.97,hatch);
    const double adjust=std::sin(Pi*raised);
    const double yaw=sweep+.22*look*(1.-lower)-.24*adjust;
    const double bend=.094+.12*settle+.062*adjust+.007*breath-.23*pitch+slump;
    const double roll=.009*breath+.018*settle+.123*down;
    const Basis trunk=Turn(yaw,bend,roll);
    const Basis face=Turn(sweep+look*(1.-lower)-.42*adjust,
        -.03+.112*settle+.31*adjust-.83*pitch+1.54*down-.11*shock,roll*.61-.22*down);
    const double flex=.094+.08*settle+.058*adjust+.005*breath;
    const double blink=std::max(release,1.-Smooth(.022,.105,std::abs(std::remainder(time-.86,3.341))));
    p.Torso({{},trunk},face,breath,blink,flex,.065*settle);
    const Joint mount=Cradle(raised,pitch,recoil);
    const Joint steady=Cradle(1.,pitch,0.);
    const Vec eye=steady.Point({-.618,0.,.184});
    const double eyeHeight=(3.36-CupolaHeight)*Smooth(.33,1.,hatch)-.238*(1.-emerge);
    const Vec neutral{0.,.009*breath,eyeHeight+.004*breath-.041*adjust};
    const Vec target=Mix(neutral,eye,settle)-mount.r.x*(recoil*.26);
    const Vec hip=Mix(target-p.Eyes(),Vec{-.038,.012,.047-.024*final},down);
    p.Torso({hip,trunk},face,breath,blink,flex,.065*settle);
    for (auto& limb:p.limb) limb.eye.r=Blend(face,mount.r,settle);
    // Keep binoculars at the eyes while scanning, then lower them to the
    // jacket. The near glove leads the far one on both changes of grip.
    const double glass=emerge*(1.-lower)*(1.-release);
    p.weapon=Blend(p.spine.Child({.219,0.,.261},Turn(0.,.93)),{p.Eyes()+face.x*.031,face},glass);
    if (raised<.297 && release<.99 && emerge>.08) p.prop=Prop::Glasses;
    for (int i=0;i<2;++i)
    {
        const double s=i?1.:-1.;
        const double hold=Smooth(i?.348:.233,i?.562:.475,raised);
        const double reach=Smooth(i?.511:.596,i?.798:.912,raised);
        const double arc=std::sin(Pi*reach);
        const double angle=s*(i?.846:.984);
        const Vec rim=Turn(angle).Apply({.367,0.,.0681});
        const Vec grip=mount.Point({-.356,.091*s,-.028});
        const Vec curve=Vec{-.006,.042*s,.068}*arc+Up*(.023*std::sin(Pi*Smooth(0.,.167,reach)));
        const Basis edge=Turn((angle-s*.512)*(1.-reach),.22*(1.-reach)-pitch*reach-.363*arc,s*1.48*(1.-reach));
        const Basis palm=edge*Turn(s*(-.294*reach+.46*arc+.187*(1.-reach)),
                                   -.119*reach-.216*arc*reach,s*.018*reach);
        const Joint optics=p.weapon.Child({.051,s*.07,-.013},Turn(.26*s,.05,s*.05));
        Joint hand=Blend(optics,{Mix(rim,grip,reach)+curve,palm},hold);
        const double loose=Smooth(i?.12:.03,i?.83:.67,collapse);
        const Vec shoulder=p.spine.Point({.008,.201*s,.468});
        const Vec hanging=shoulder+Turn(sweep).Apply({.315,.183*s,-.214+.032*std::sin(15.*collapse)*(1.-final)});
        hand=Blend(hand,{hanging,Turn(sweep,.73,-.46*s)},loose);
        const Vec aiming=trunk.Apply({-.53+.27*reach,.46*s,-.96+.18*arc});
        const Vec pole=Mix(aiming,face.Apply({.875,.48*s,-.61}),glass);
        const double curl=hold*(1.-Smooth(.61,1.,reach));
        p.Arm(i,hand,pole,Clamp(.83*curl+.72*loose+.13*(1.-hold)),curl,Clamp(120.*recoil));
        const Vec leg=hip+Turn(yaw*.42).Apply({.001,.096*s,-.008});
        p.Leg(i,leg,{leg+Vec{.043,s*.051,-.805},Turn(.18*s)},{1.,s*.24,0.});
    }
    return p;
}
}
