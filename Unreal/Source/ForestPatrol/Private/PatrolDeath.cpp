#include "PatrolRuntime.h"

using namespace Patrol;

bool FPatrolRuntime::DeathView() const
{
    if (Ambushing) return Out() && !SpectatingSquad();
    // A dedicated Patrol crewman stays with his fall until he chooses
    // to watch. A solo player can still operate the surviving stations.
    if (!Online || Page!=EPanel::Game || !Watching()) return false;
    if (LostDriver()) return Mode==EPatrolView::Driver || Mode==EPatrolView::Overhead;
    return !War.commanderAlive && (Mode==EPatrolView::Commander || Mode==EPatrolView::Overhead);
}

void FPatrolRuntime::StartLoss()
{
    if (LossActive) return;
    LostTime=0.;
    LossActive=true;
    LossIndex=FollowSlot=FollowMan=-1;
    FastForward=Chart=false;
    Order={};
    FootInput={};
    const auto& H=Tank.hull;
    const auto Hull=Patrol::View::Transform({H.position,H.yaw,H.pitch.value,H.roll.value});
    LossStart=FTransform(Lens.Rotation,Lens.Location);
    // Station changes use a hidden compartment below the map. A casualty
    // there must stay with the actual hull when that compartment disappears.
    if (!OnFoot() && (Mode==EPatrolView::Interior || Mode==EPatrolView::Overhead))
    {
        const int Station=Ambushing?Player().station:(LostDriver()?0:2);
        const Vec Origin=Station==0?H.Point({1.879,-.553,1.979}):
            Station==2?H.Point({RingX,0.,3.21}):Tank.Pivot()+Tank.Axis()*.63;
        LossStart=FTransform(Patrol::View::Axis(Station==0?H.Forward():Tank.Axis()).Rotation(),Patrol::View::Cm(Origin));
        // Start at the crew member, never interpolate from the overhead
        // camera or the separate interior set through solid geometry.
        Lens.Location=LossStart.GetLocation();
        Lens.Rotation=LossStart.GetRotation().Rotator();
        Mode=EPatrolView(Station+1);
    }
    LossLocal=LossStart.GetRelativeTransform(Hull);
    LossFOV=Lens.FOV;
    KickTime=Flash=AimBlend=0.;
}

void FPatrolRuntime::FallCamera(double Dt)
{
    using namespace Patrol::View;
    if (!LossActive) StartLoss();
    const bool Foot=OnFoot();
    const int Station=Ambushing?Player().station:(LostDriver()?0:2);
    const bool Hatch=!Foot && Station==2;
    if (LossIndex<0 && LostDriver()) LossIndex=Scenery.DriverLoss();
    if (LossIndex<0 && (Foot || (Hatch && LostTime<.55)))
        LossIndex=Scenery.LossFor(Foot?Player().Man():-1);
    Scenery.EyeLoss=LossIndex;
    if (Roam.Crushed) Roam.Crushed->Advance(Dt,Land.crater);
    const auto* Body=Roam.Crushed?Roam.Crushed.Get():Scenery.RemainsAt(LossIndex);
    const bool Air=Body && Body->Fragmented();
    FTransform Desired=LossStart;
    if (Body)
    {
        const auto Head=Body->Eyes();
        FVector Face=Axis(Head.r.x), Up=Axis(Head.r.z);
        // A face resting against the dirt would fill the screen with soil.
        // Turn it slightly to the side only on contact, preserving the tumble.
        const double Gap=Head.p.z-Land.Elevation(Head.p);
        const double Bank=(1.-Smooth(.14,.44,Gap))*Smooth(.24,.67,-Head.r.x.z);
        if (Bank>0.)
        {
            const FVector Along=FVector(Face.X,Face.Y,0.).GetSafeNormal(UE_SMALL_NUMBER,
                FVector(Up.X,Up.Y,0.).GetSafeNormal(UE_SMALL_NUMBER,FVector::ForwardVector));
            const FVector Look=(Along+FVector::UpVector*.053).GetSafeNormal();
            Face=FMath::Lerp(Face,Look,Bank).GetSafeNormal();
        }
        Desired=FTransform(FRotationMatrix::MakeFromXZ(Face,Up).ToQuat(),Cm(Head.p));
    }
    else if (Hatch && Scenery.HasHatchEyes())
    {
        Desired=Scenery.HatchEyes;
        auto At=Desired.GetLocation();
        At.Z=FMath::Max(At.Z,Cm(Tank.hull.Point({RingX,0.,CupolaHeight+.13})).Z);
        Desired.SetLocation(At);
        // The helmet comes to rest against the turret. Let the view tip
        // towards the side of the rim instead of filling it with steel.
        // At full slump the visor points down, so the crown gives a stable
        // direction along the roof even as the visor crosses vertical.
        const FVector Up=FVector::UpVector;
        const FVector Face=Desired.GetUnitAxis(EAxis::X);
        const double Contact=Smooth(.26,.88,LostTime)*Smooth(.42,.91,-Face.Z);
        if (Contact>0.)
        {
            const FVector Crown=Desired.GetUnitAxis(EAxis::Z);
            const FVector Across=(Crown-Up*Crown.Z).GetSafeNormal();
            const FVector Rest=(Across-Up*.15).GetSafeNormal();
            const FQuat Rot=Desired.GetRotation();
            const FQuat Tip=FQuat(Rest,.28)*FQuat::FindBetweenNormals(Face,Rest)*Rot;
            Desired.SetRotation(FQuat::Slerp(Rot,Tip,Contact));
        }
    }
    else if (!Foot)
    {
        const auto& H=Tank.hull;
        const FTransform Hull=Transform({H.position,H.yaw,H.pitch.value,H.roll.value});
        const double Weight=Smooth(.025,.94,LostTime);
        Desired=LossLocal*Hull;
        const FQuat Tip=FRotator(-17.*Weight,3.*Weight,(Station==0?-1.:1.)*39.*Weight).Quaternion();
        Desired.SetRotation(Desired.GetRotation()*Tip);
        Desired.AddToTranslation(-Hull.GetUnitAxis(EAxis::Z)*(Weight*9.));
    }
    // Reuse the real physics step, then damp only the camera. Quaternions
    // avoid the +/-180 degree roll jump when the head crosses vertical.
    const double Follow=1.-std::exp(-Dt*(Air?27.:19.));
    const double Turn=1.-std::exp(-Dt*(Air?12.:10.5));
    Lens.Location=FMath::Lerp(Lens.Location,Desired.GetLocation(),Follow);
    if (Body)
    {
        const Vec Here=Metres(Lens.Location);
        Lens.Location.Z=FMath::Max(Lens.Location.Z,(Land.Elevation(Here)+.115)*100.);
    }
    Lens.Rotation=FQuat::Slerp(Lens.Rotation.Quaternion(),Desired.GetRotation(),Turn).Rotator();
    const double Wide=2.*std::atan(std::tan(31.*Deg)*Width/Height)/Deg;
    Lens.FOV=Lens.DesiredFOV=float(LossFOV+(Wide-LossFOV)*Smooth(.02,.43,LostTime));
    auto& Post=Lens.PostProcessSettings;
    Post.WeightedBlendables.Array.Reset();
    Post.VignetteIntensity=.62f;
    Post.ColorSaturation=FVector4(1.,1.,.99,1.-.31*Smooth(.13,1.1,LostTime));
}
