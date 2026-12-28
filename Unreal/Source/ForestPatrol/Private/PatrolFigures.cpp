#include "PatrolFigures.h"
#include "PatrolScene.h"
#include "PatrolMode.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ProceduralMeshComponent.h"

namespace Patrol::View
{
namespace
{
FTransform Convert(const Art::Human::Joint& Joint)
{
    return FTransform(FRotationMatrix::MakeFromXZ(Axis(Joint.r.x),Axis(Joint.r.z)).ToQuat(),Cm(Joint.p));
}

Art::Mesh EquipmentMesh(Art::Human::Prop Choice)
{
    using P=Art::Human::Prop;
    using K=Ambush::Kit;
    switch (Choice)
    {
        case P::Rifle: return Art::Equipment(K::Rifle);
        case P::MP40: return Art::Equipment(K::MP40);
        case P::Pistol: return Art::Equipment(K::Pistol);
        case P::Thompson: return Art::Equipment(K::Thompson);
        case P::Mine: return Art::Equipment(K::Mine);
        default: break;
    }
    Art::Mesh Part;
    if (Choice==P::Glasses)
    {
        Part.Tube({.051,-.059,0.},{.051,.059,0.},.0091,0x494533,10);
        Part.Tube({.014,0.,0.},{.101,0.,0.},.0112,0x2c2d29,10);
        Part.Tube({.013,0.,0.},{.037,0.,0.},.014,0x151616,14);
        for (double S:{-1.,1.})
        {
            const double Y=.032*S;
            Part.Tube({0.,Y,0.},{.052,Y,0.},.0163,0x1a1c1a,14,.019);
            Part.Tube({-.005,Y,0.},{.009,Y,0.},.021,0x302f2c,14);
            Part.Tube({.021,Y,0.},{.073,Y*1.44,0.},.024,0x393d34,16,.032);
            Part.Tube({.067,Y*1.44,0.},{.141,Y*1.44,0.},.0285,0x252821,16,.0346);
            Part.Tube({.129,Y*1.44,0.},{.147,Y*1.44,0.},.0362,0x161616,16);
            Part.Tube({.147,Y*1.44,0.},{.148,Y*1.44,0.},.03,0x20373d,16);
            Part.Tube({.148,Y*1.44,.009},{.149,Y*1.44,.009},.009,0x45636a,12);
        }
    }
    else if (Choice==P::Spanner)
    {
        Part.Beam({-.31,0.,0.},{-.034,0.,0.},.024,.013,0x5e5d54);
        Part.Tube({-.302,0.,-.009},{-.302,0.,.009},.023,0x696b64,12);
        Part.Tube({-.027,0.,-.014},{-.027,0.,.014},.034,0x73746c,12);
        for (double S:{-1.,1.}) Part.Beam({-.03,.02*S,0.},{.022,.031*S,0.},.019,.026,0x84857d);
    }
    return Part;
}
}

void Uniform::Load(APatrolTank& Owner,bool American,bool Loose)
{
    FString Name=American?TEXT("SK_Commander"):TEXT("SK_Otto");
    if (Loose) Name+=TEXT("_Loose");
    const FString Path=FString::Printf(TEXT("/Game/Patrol/Characters/%s/SkeletalMeshes/%s.%s"),*Name,*Name,*Name);
    Mesh=LoadObject<USkeletalMesh>(nullptr,*Path);
    if (!ensureAlwaysMsgf(Mesh,TEXT("Missing %s. Run Build.ps1 Assets."),*Path)) return;
    Owner.Resources.Add(Mesh);
    const auto& Skeleton=Mesh->GetRefSkeleton();
    bool Valid=true;
    const auto Bone=[&](const FString& Label)
    {
        const int32 Id=Skeleton.FindBoneIndex(FName(*Label));
        if (Id<=0 || Skeleton.GetParentIndex(Id)!=0) Valid=false;
        return Id;
    };
    Head=Bone(TEXT("Head"));
    Blink=Bone(TEXT("Blink"));
    Spine=Bone(TEXT("Spine"));
    Pack=Bone(TEXT("Pack"));
    Flap=Bone(TEXT("Flap"));
    Neck=American?Bone(TEXT("Neck")):INDEX_NONE;
    Rig=American?INDEX_NONE:Bone(TEXT("Rig"));
    Weapon=American?INDEX_NONE:Bone(TEXT("Weapon"));
    for (int I=0;I<2;++I)
    {
        auto& S=Sides[I];
        const FString End=I?TEXT("R"):TEXT("L");
        S.Eye=Bone(TEXT("Eye")+End);
        S.Arm=Bone(TEXT("Arm")+End);
        S.Elbow=Bone(TEXT("Elbow")+End);
        S.Fore=Bone(TEXT("Fore")+End);
        S.Hand=Bone(TEXT("Hand")+End);
        S.Thigh=Bone(TEXT("Thigh")+End);
        S.Knee=Bone(TEXT("Knee")+End);
        S.Shin=Bone(TEXT("Shin")+End);
        S.Boot=Bone(TEXT("Boot")+End);
        S.Loose=American?INDEX_NONE:Bone(TEXT("Loose")+End);
        if (American) for (int J=0;J<20;++J)
            S.Fingers[J]=Bone(FString::Printf(TEXT("Finger%s%d%d"),*End,J/4,J%4));
    }
    if (!ensureAlwaysMsgf(Valid,TEXT("Incomplete character skeleton %s"),*Name)) Mesh=nullptr;
}

void Uniform::Apply(UPoseableMeshComponent& Target,const Art::Human::Pose& Pose) const
{
    auto& Joints=Target.BoneSpaceTransforms;
    if (!ensure(Joints.Num()==Mesh->GetRefSkeleton().GetNum())) return;
    Joints[0]=FTransform::Identity;
    Joints[Head]=Convert(Pose.head);
    Joints[Blink]=Convert(Pose.blink);
    Joints[Spine]=Convert(Pose.spine);
    Joints[Pack]=Convert(Pose.pack);
    Joints[Flap]=Convert(Pose.flap);
    if (Pose.american) Joints[Neck]=Convert(Pose.neck);
    else
    {
        Joints[Rig]=Convert(Pose.rig);
        Joints[Weapon]=Pose.launcher ? Convert(Pose.weapon) :
            FTransform(FQuat::Identity,Cm(Pose.spine.p),FVector::ZeroVector);
    }
    for (int I=0;I<2;++I)
    {
        const auto& S=Sides[I];
        const auto& L=Pose.limb[I];
        Joints[S.Eye]=Convert(L.eye);
        Joints[S.Arm]=Convert(L.arm);
        Joints[S.Elbow]=Convert(L.elbow);
        Joints[S.Fore]=Convert(L.fore);
        Joints[S.Hand]=Convert(L.hand);
        Joints[S.Thigh]=Convert(L.thigh);
        Joints[S.Knee]=Convert(L.knee);
        Joints[S.Shin]=Convert(L.shin);
        Joints[S.Boot]=Convert(L.boot);
        if (Pose.american)
            for (int J=0;J<20;++J) Joints[S.Fingers[J]]=Convert(L.fingers[J]);
        else Joints[S.Loose]=Convert(L.loose);
    }
    Target.MarkRefreshTransformDirty();
    Target.RefreshBoneTransforms();
}

void Figure::Hide()
{
    if (!Shown) return;
    if (Body) Body->SetVisibility(false);
    if (Gear) Gear->SetVisibility(false);
    Motion={};
    Shown=false;
}

void Scene::Dress(Figure& Player,const Art::Human::Pose& Person,const FTransform& Base,bool Loose)
{
    const auto& Model=Wardrobe[(Loose?2:0)+(Person.american?1:0)];
    if (!Player.Body)
    {
        auto* Component=NewObject<UPoseableMeshComponent>(&Owner);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetCanEverAffectNavigation(false);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetGenerateOverlapEvents(false);
        Component->SetReceivesDecals(false);
        // Allow a prone soldier, a hatch operator or a reaching arm to
        // extend beyond the upright import bounds.
        Component->bComponentUseFixedSkelBounds=true;
        Component->SetSkinnedAssetAndUpdate(Model.Mesh);
        Component->SetBoundsScale(Loose?12.f:1.92f);
        Component->RegisterComponent();
        Player.Body=Component;
    }
    if (Player.Body->GetSkinnedAsset()!=Model.Mesh)
    {
        Player.Body->SetSkinnedAssetAndUpdate(Model.Mesh);
        // The pieces can settle well away from the original upright bounds.
        Player.Body->SetBoundsScale(Loose?12.f:1.92f);
    }
    Player.Body->SetWorldTransform(Base);
    Model.Apply(*Player.Body,Person);
    if (!Player.Shown) Player.Body->SetVisibility(true);
    if (Person.prop!=Art::Human::Prop::Empty)
    {
        if (!Player.Gear) Player.Gear=Procedural(Art::SurfaceType::Paint,true);
        if (Player.Held!=Person.prop) DrawMesh(Player.Gear,EquipmentMesh(Person.prop));
        Player.Held=Person.prop;
        Player.Gear->SetWorldTransform(Convert(Person.weapon)*Base);
        Player.Gear->SetVisibility(true);
    }
    else if (Player.Gear) Player.Gear->SetVisibility(false);
    Player.Shown=true;
}
}
