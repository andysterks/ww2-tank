#pragma once

#include "CoreMinimal.h"
#include "Art/CharacterPose.h"

class APatrolTank;
class UPoseableMeshComponent;
class USkeletalMesh;
class UProceduralMeshComponent;

namespace Patrol::View
{
// One flat reference skeleton per uniform. Resolve names once, and apply
// the joint palette in one pass per actor, regardless of the selected LOD.
struct Uniform
{
    USkeletalMesh* Mesh=nullptr;
    int32 Head,Neck,Blink,Spine,Pack,Flap,Rig,Weapon;
    struct Side
    {
        int32 Eye,Arm,Elbow,Fore,Hand,Loose,Thigh,Knee,Shin,Boot;
        int32 Fingers[20];
    };
    Side Sides[2];
    void Load(APatrolTank& Owner,bool American,bool Loose=false);
    void Apply(UPoseableMeshComponent& Target,const Art::Human::Pose& Pose) const;
};

struct Figure
{
    UPoseableMeshComponent* Body=nullptr;
    UProceduralMeshComponent* Gear=nullptr;
    Art::Human::Motion Motion;
    Art::Human::Prop Held=Art::Human::Prop::Empty;
    bool Shown=false;
    void Hide();
};
}
