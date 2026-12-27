#include "PatrolScene.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "ProceduralMeshComponent.h"

namespace Patrol::View
{
void Scene::AirRaid(const Ambush::State* State)
{
    const double Time=State && State->air.Spent() ? -State->air.Until(State->ticks)*Step : 99.;
    const bool Visible=State && !State->Finished() && State->air.SirenAge(State->ticks)>=0. && Time<3.15;
    if (!Visible)
    {
        if (Stuka)
        {
            Stuka->SetVisibility(false);
            Rotor->SetVisibility(false);
            Bomb->SetVisibility(false);
        }
        return;
    }
    if (!Stuka)
    {
        Stuka=Procedural(Art::SurfaceType::Paint);
        Rotor=Procedural(Art::SurfaceType::Paint,false);
        Bomb=Procedural(Art::SurfaceType::Paint);
        DrawMesh(Stuka,Art::DiveBomber());
        DrawMesh(Rotor,Art::Propeller());
        DrawMesh(Bomb,Art::AirBomb());
    }
    const auto Run=Art::Dive(State->air,Time);
    const FTransform Plane=Transform(Run.plane);
    Stuka->SetWorldTransform(Plane);
    Rotor->SetWorldTransform(Transform({{3.97,0.,.026},0.,0.,Time*94.2})*Plane);
    Bomb->SetWorldTransform(Transform(Run.bomb));
    Stuka->SetVisibility(true);
    Rotor->SetVisibility(true);
    Bomb->SetVisibility(Time<0.);
}

void Scene::Excavate(const Crater& Basin)
{
    // Only rebuild the affected tiles. The apron includes neighbouring
    // normals so a strike on a tile boundary leaves no lighting seam.
    const auto Touched=[](Vec Center,const Crater& Area) {
        if (!Area.active) return false;
        const Vec V=Area.center-Center;
        return std::abs(V.x)<=Art::TileWidth*.5+7.2 && std::abs(V.y)<=Art::TileWidth*.5+7.2;
    };
    for (int Row=0;Row<Art::TileRows;++Row) for (int Col=0;Col<Art::TileCols;++Col)
    {
        const Vec Center{MinX+Art::TileWidth*(Col+.5),MinY+Art::TileWidth*(Row+.5)};
        if (Touched(Center,Pit) || Touched(Center,Basin))
            DrawMesh(Terrain[Row][Col],Art::Terrain(Col,Row,Basin));
    }
    for (const auto& Item:Buried)
        Item.Mesh->UpdateInstanceTransform(Item.Index,Item.Pose,true,true,true);
    Buried.Reset();
    Pit=Basin;
    if (!Pit.active)
    {
        if (Debris) Debris->SetVisibility(false);
        return;
    }
    // Keep the same instance IDs for replay. Clear only the blast footprint.
    auto Bury=[&](UInstancedStaticMeshComponent* Mesh,bool Restore) {
        const auto Ids=Mesh->GetInstancesOverlappingSphere(Cm(Pit.center),685.f,true);
        for (int32 Id:Ids)
        {
            FTransform Pose;
            if (!Mesh->GetInstanceTransform(Id,Pose,true) ||
                (Metres(Pose.GetLocation())-Pit.center).FlatSq()>Square(5.63)) continue;
            if (Restore) Buried.Add(Displaced{Mesh,Id,Pose});
            Pose.SetScale3D(FVector(.0001));
            Pose.AddToTranslation(FVector(0.,0.,-381.));
            Mesh->UpdateInstanceTransform(Id,Pose,true,false,true);
        }
        if (Ids.Num()) Mesh->MarkRenderStateDirty();
    };
    for (auto* Group:Cover) Bury(Group,true);
    Bury(Marks,false);
    Bury(Craters,false);
    if (!Debris) Debris=Procedural(Art::SurfaceType::Bark);
    DrawMesh(Debris,Art::Rubble(Pit));
    Debris->SetVisibility(true);
    for (int I=0;I<81;++I)
    {
        const double A=Seed.Range(-Pi,Pi);
        const Vec Axis=Direction(A);
        const Vec P=Pit.center+Axis*Seed.Range(.12,3.7);
        const Vec V=Direction(A,Seed.Range(.34,1.55))*Seed.Range(4.5,13.4);
        if (I<24) Puff(P,V*.55,Seed.Range(1.23,3.1),Seed.Range(.16,.54),I%2?0xff9328:0xffd575,true);
        Puff(P,V*.73,Seed.Range(.83,2.57),Seed.Range(2.27,5.47),Art::Tint(0x554030,Seed.Range(.56,1.31)));
        if (Flecks.Num()<192) Flecks.Add(Fragment{P,V*1.34,2.45,Seed.Range(.018,.117),false});
    }
}
}
