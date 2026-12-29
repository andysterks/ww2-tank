#include "Art/AmbushArt.h"

namespace Patrol::Art
{
// Recreate lobes from the shot, independent of frame rate and the transient
// dust/flash pool. A replay can begin halfway through a visible plume.
void LaunchPlume(Mesh& mist,const Ambush::LaunchSmoke& shot,double age,Vec camera)
{
    const auto cloud=shot.Volume(age);
    if (shot.fired<0 || cloud.density<=0.) return;
    Random dice{0x8c73d6e5u ^ uint32_t(shot.fired)};
    const Vec back=Direction(shot.yaw)*-1.;
    const double spread=1.-std::exp(-2.8*age);
    const double peel=Smooth(1.2,9.,age);
    // The loose grains at the outside curl off more quickly than the
    // dense central cloud. All variation is relative to the launch axis.
    for (int i=0;i<65;++i)
    {
        // A rolling cap catches the sky light. The cooler, denser core
        // hangs low over the firing position and breaks up in the wind.
        const double azimuth=dice.Range(-Pi,Pi);
        const bool rim=i>=25, wisp=i>=46;
        const double z=dice.Range(-.78,wisp?.99:.79);
        const double radius=wisp?dice.Range(.8,1.09):rim?dice.Range(.53,.97):dice.Range(.04,.55);
        const double radial=radius*std::sqrt(1.-z*z);
        const double phase=azimuth+age*dice.Range(-.27,.27);
        const double curl=phase*3.+.87*age+z*4.;
        const Vec push=back*(radial*std::cos(phase))+back.Right()*(radial*std::sin(phase));
        const Vec p=cloud.center+push*(cloud.radius*(.55+.45*spread+.11*std::sin(curl)))+
            Vec{0,0,cloud.height*(z+.12*std::cos(curl)+peel*(wisp?.33:.08))};
        const double roll=dice.Range(-.54,.54)+age*dice.Range(-.27,.27);
        const double size=dice.Range(.73,1.21)*(wisp?.24:rim?.39:.61)*(1.-peel*.22);
        const double light=dice.Range(.81,1.13);
        const double distance=(camera-p).Length();
        const double opacity=cloud.density*(wisp?.27:rim?.48:.52)*Smooth(.04,.57,distance);
        const Color alpha=Color(Clamp(opacity)*255.+.5)<<24;
        if (!alpha) continue;
        const double lit=.47+.59*z+.21*peel+.12*push.y+.058*std::sin(curl);
        const Color shade=Mix(0x6c655c,0xe8e8e1,lit);
        const Vec n=Unit(camera-p);
        const Vec x=std::abs(n.z)>.9999 ? Vec{1,0,0} : Unit(n.Right());
        const Vec y=Cross(n,x);
        const Vec a=(x*std::cos(roll)+y*std::sin(roll))*(cloud.radius*size);
        const Vec b=(y*std::cos(roll)-x*std::sin(roll))*(cloud.height*size*(wisp?.74:1.16));
        mist.Card(p-a-b,p+a-b,p+a+b,p-a+b,alpha|Tint(shade,light*.78),alpha|Tint(shade,light*1.14),n);
    }
}
}
