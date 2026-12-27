#include "PatrolRuntime.h"
#include "PatrolMode.h"
#include "Components/PointLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "ProceduralMeshComponent.h"

namespace Patrol::View
{
void Scene::Roadblock(const Ambush::State* State)
{
    if (!State && !Roadside) return;
    if (!Roadside)
    {
        Roadside=Procedural(Art::SurfaceType::Paint);
        DrawMesh(Roadside,Art::Waymarkers());
    }
    Roadside->SetVisibility(State!=nullptr);
    AirRaid(State);
    if (State && State->launcher.rounds)
    {
        if (!DroppedTube)
        {
            DroppedTube=Procedural(Art::SurfaceType::Paint);
            DrawMesh(DroppedTube,Art::Equipment(Ambush::Kit::Launcher));
        }
        DroppedTube->SetVisibility(true);
        DroppedTube->SetWorldTransform(Transform({State->launcher.p+Vec{0,0,.195},.71,.022,-1.37}));
    }
    else if (DroppedTube) DroppedTube->SetVisibility(false);
    for (int I=0;I<Ambush::MineCount;++I)
    {
        auto*& Device=Explosives[I];
        if (!State || !State->mines[I].active)
        {
            if (Device) Device->SetVisibility(false);
            continue;
        }
        if (!Device)
        {
            Device=Procedural(Art::SurfaceType::Paint);
            DrawMesh(Device,Art::BuriedMine());
        }
        const Vec P=State->mines[I].p;
        Device->SetVisibility(true);
        const double Grade=std::atan((Height(P.x+.16,P.y)-Height(P.x-.16,P.y))/.32);
        const double Bank=std::atan((Height(P.x,P.y-.16)-Height(P.x,P.y+.16))/.32);
        Device->SetWorldTransform(Transform({P-Vec{0,0,.018},0.,Grade,Bank}));
    }
}

void Scene::Hands(const Ambush::Foot* Body,const FTransform& Camera,const Art::Handling& Motion)
{
    const int Item=Body && Body->gun<0 && Body->kit!=Ambush::Kit::Glasses ? int(Body->kit) : -1;
    if (ItemShown>=0 && ItemShown!=Item)
    {
        Equipment[ItemShown]->SetVisibility(false);
        Sleeves->SetVisibility(false);
    }
    ItemShown=Item;
    if (Item<0) return;
    auto*& Weapon=Equipment[Item];
    if (!Weapon)
    {
        Weapon=Procedural(Art::SurfaceType::Paint,false);
        DrawMesh(Weapon,Art::Equipment(Body->kit));
    }
    if (!Sleeves) Sleeves=Procedural(Art::SurfaceType::Paint,false);
    Weapon->SetVisibility(Body->task!=Ambush::Task::Climb && Body->task!=Ambush::Task::Repair);
    Sleeves->SetVisibility(true);
    const Art::Pose Pose=Art::Carry(*Body,Motion);
    FTransform Arms=Camera;
    // Keep the foreground clear of the 4 cm near plane while approaching
    // a tree or wall. The muzzle ray is resolved independently in metres.
    Arms.SetScale3D(FVector(.374));
    Weapon->SetWorldTransform(Transform(Pose)*Arms);
    Sleeves->SetWorldTransform(Arms);
    DrawMesh(Sleeves,Art::Operate(*Body,Motion,Pose));
}

void Scene::EnterSeat(const Sherman& Tank,int From,int To,bool Blocked,double Progress)
{
    const int Target=To;
    const FTransform Mount=Cabin(Tank,From,To);
    const bool Exit=Target==Ambush::ExitSeat;
    if (Exit || SeatShown==Ambush::ExitSeat)
    {
        // The exterior body is a closed casting. Show the interior walls
        // until the camera clears its rim, then restore the outer surface.
        const bool Inside=Exit && Progress<.721;
        Parts[int(Art::Part::Body)]->SetVisibility(!Inside || From!=0);
        Parts[int(Art::Part::Turret)]->SetVisibility(!Inside || From==0);
        if (Exit && From==2) Lid->SetVisibility(false);
    }
    if (SeatShown!=Target)
    {
        if (Target<0)
        {
            Crewman->SetVisibility(false);
            Bulkhead->SetVisibility(false);
            Lamp->SetIntensity(0.f);
        }
        else
        {
            if (!Bulkhead)
            {
                Bulkhead=Procedural(Art::SurfaceType::Paint);
                Crewman=Procedural(Art::SurfaceType::Paint);
                Lamp=NewObject<UPointLightComponent>(&Owner);
                Lamp->SetMobility(EComponentMobility::Movable);
                Lamp->SetLightColor(FLinearColor(1.f,.776f,.498f));
                Lamp->SetAttenuationRadius(298.f);
                Lamp->SetCastShadows(true);
                Lamp->SetSourceRadius(8.f);
                Lamp->RegisterComponent();
            }
            DrawMesh(Bulkhead,Art::Compartment(Target));
            Bulkhead->SetVisibility(true);
            Crewman->SetVisibility(true);
            Lamp->SetWorldLocation(Mount.TransformPosition(Cm({.29,.43,1.52})));
            Lamp->SetLightColor(FLinearColor(1.f,.776f,.498f));
            Lamp->SetIntensity(32.f);
        }
        SeatShown=Target;
    }
    if (Target<0) return;
    Bulkhead->SetWorldTransform(Mount);
    Crewman->SetWorldTransform(Mount);
    if (Exit)
    {
        const double Open=Smooth(.457,.635,Progress);
        Bulkhead->SetVisibility(Progress<.721);
        Lamp->SetWorldLocation(Mount.TransformPosition(Cm({.29+.59*Open,.43-.51*Open,1.52+.286*Open})));
        Lamp->SetIntensity(float((22.+71.*Open)*(1.-Smooth(.596,.721,Progress))));
    }
    DrawMesh(Crewman,Blocked?Art::ClearStation(Progress):Art::Clamber(From,To,Progress));
}
}

void FPatrolRuntime::AmbushVisuals(double Dt)
{
    using namespace Patrol;
    const bool Active=Ambushing && Page==EPanel::Game;
    Sound.Dive(Active && Raid.air.Spent() && !Raid.Finished()?(Raid.ticks-Raid.air.called)*Step:-1.,
        !ViewingFoot() && !AtRoof());
    Scenery.Roadblock(Active?&Raid:nullptr);
    const bool Held=Active && ViewingFoot() && (!Out() || SpectatingSquad()) &&
        !Raid.Finished() && !MovingSeat() && !Raid.Briefing();
    const bool Pull=Held && EyeBody().task==Ambush::Task::Climb;
    if (Pull && !Gripping) Sound.Vault();
    Gripping=Pull;
    if (KickTime>0. && (KickTime+=Dt)>1.23) KickTime=0.;
    Ambush::Foot Driver;
    const bool Service=Page==EPanel::Game && Servicing() && !War.Finished() && War.WorkingOutside();
    Driver.kit=Ambush::Kit::Pistol;
    Driver.task=Ambush::Task::Repair;
    Driver.remaining=TrackSeconds-War.repair;
    const auto* Hands=Service?&Driver:Held?&EyeBody():nullptr;
    const bool Working=Hands && Hands->task==Ambush::Task::Repair && Hands->remaining<TrackSeconds;
    if (!Working) ToolBeat=0.;
    else if ((ToolBeat-=Dt)<=0.) { Sound.Rustle(); ToolBeat=.77; }
    Scenery.Hands(Hands,FTransform(Lens.Rotation,Lens.Location),
        {AimBlend,Stride,TurnLag,LiftLag,KickTime,Clock});
    const bool InCabin=Shifting() || (Active && MovingSeat() && !Raid.Finished());
    const double Progress=InCabin?SeatProgress():0.;
    Scenery.EnterSeat(Tank,FromSeat(),InCabin?ToSeat():-1,Clearing(),Progress);
    if (InCabin && Progress>.135 && !Exerted)
    {
        Exerted=true;
        if (Clearing()) Sound.Exert();
        else Sound.Vault();
    }
    if (!Active || Raid.Finished()) return;
    if (Out()) { LostTime+=Dt; if (!Held || FastForward) return; }
    if (InCabin || (!Raid.Fighting() && !Raid.Deploying())) return;
    const Vec Ear=Patrol::View::Metres(Lens.Location);
    for (int I=0;I<Ambush::Capacity;++I)
    {
        const auto& Body=Raid.feet[I];
        const bool Local=Held && EyeMan()==I;
        const auto& Person=War.units[I];
        if (!Person.Up() || Body.gun>=0) continue;
        const double Cadence=Body.running?.892:Body.stance==Ambush::Stance::Stand?.714:.513;
        double& Previous=Local?StepsAt:OtherSteps[I];
        if (Body.travel<Previous) Previous=Body.travel;
        if (Body.travel-Previous<Cadence) continue;
        Previous=Body.travel;
        const double Distance=Local?0.:(Ear-Person.p).Length();
        if (Local || Held || (Mode==EPatrolView::Commander && War.Outside()))
            Sound.Walk(Local?++Footfalls:++NearbySteps,Body.velocity.Length(),Person.p,Distance);
    }
}
