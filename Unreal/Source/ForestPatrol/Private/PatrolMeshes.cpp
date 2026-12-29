#include "PatrolScene.h"
#include "Components/PointLightComponent.h"
#include "PatrolMode.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "MeshDescriptionBuilder.h"
#include "ProceduralMeshComponent.h"
#include "StaticMeshAttributes.h"

namespace Patrol::View
{
static FColor LinearBytes(Art::Color Color)
{
    // Vertex colours arrive as normalised bytes in the material. Convert
    // the palette from sRGB once. A zero high byte denotes opaque colours.
    const FColor Palette(uint8(Color>>16),uint8(Color>>8),uint8(Color),uint8(Color>>24) ? uint8(Color>>24) : 255);
    return FLinearColor::FromSRGBColor(Palette).ToFColor(false);
}

static FVector Tangent(const FVector& Normal)
{
    const FVector Ref = FMath::Abs(Normal.Z) < .93 ? FVector::UpVector : FVector::RightVector;
    return FVector::CrossProduct(Ref, Normal).GetSafeNormal();
}

static void Setup(UPrimitiveComponent* Primitive)
{
    Primitive->SetMobility(EComponentMobility::Movable);
    Primitive->SetCanEverAffectNavigation(false);
    Primitive->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Primitive->SetGenerateOverlapEvents(false);
    Primitive->SetReceivesDecals(false);
}

UStaticMesh* Scene::BuildShape(const Art::Mesh& Shape,Art::SurfaceType Material)
{
    UStaticMesh* Asset = NewObject<UStaticMesh>(&Owner, NAME_None, RF_Transient);
    UMaterialInterface* Shader = Materials[int(Material)];
    Asset->GetStaticMaterials().Add(FStaticMaterial(Shader,TEXT("Surface")));
    FMeshDescription Data;
    FStaticMeshAttributes Attributes(Data);
    Attributes.Register();
    FMeshDescriptionBuilder Builder;
    Builder.SetMeshDescription(&Data);
    Builder.SetNumUVLayers(1);
    const FPolygonGroupID Group = Builder.AppendPolygonGroup(TEXT("Surface"));
    TArray<FVertexInstanceID> Instances;
    Instances.Reserve(int32(Shape.vertices.size()));
    for (const auto& V : Shape.vertices)
    {
        const auto Id = Builder.AppendInstance(Builder.AppendVertex(Cm(V.Point())));
        const FVector N = Axis(V.Normal());
        Builder.SetInstanceTangentSpace(Id,N,Tangent(N),1.f);
        Builder.SetInstanceUV(Id,FVector2D(V.u,V.v),0);
        // BuildFromMeshDescriptions encodes to sRGB when packing its stream.
        const FLinearColor C = FLinearColor::FromSRGBColor(LinearBytes(V.color));
        Builder.SetInstanceColor(Id,FVector4f(C.R,C.G,C.B,C.A));
        Instances.Add(Id);
    }
    const auto& I = Shape.indices;
    for (size_t K=0; K<I.size(); K+=3)
        Builder.AppendTriangle(Instances[I[K]],Instances[I[K+2]],Instances[I[K+1]],Group);

    UStaticMesh::FBuildMeshDescriptionsParams Params;
    Params.bFastBuild = true;
    Params.bCommitMeshDescription = false;
    Params.bMarkPackageDirty = false;
    Params.bBuildSimpleCollision = false;
    Asset->BuildFromMeshDescriptions({&Data}, Params);
    return Asset;
}

UInstancedStaticMeshComponent* Scene::Batch(const Art::Mesh& Shape, Art::SurfaceType Material, bool AttachToTank, double Range)
{
    if (Shape.vertices.empty()) return nullptr;
    auto* Asset=BuildShape(Shape,Material);
    auto* Shader=Materials[int(Material)];
    auto* Component = NewObject<UInstancedStaticMeshComponent>(&Owner);
    Setup(Component);
    if (AttachToTank) Component->SetupAttachment(Owner.GetRootComponent());
    Component->SetStaticMesh(Asset);
    Component->SetMaterial(0,Shader);
    if (Range > 0.) Component->SetCullDistances(int32(Range*82.), int32(Range*100.));
    Component->RegisterComponent();
    return Component;
}

// Cache both finishes at scene creation. No mesh building or asset loading
// on the frame that the Stuka hits, and the next match restores the paint.
UInstancedStaticMeshComponent* Scene::Fitting(Art::Mesh Shape,Art::Part Part)
{
    auto* Item=Batch(Shape,Art::SurfaceType::Paint,true);
    Art::BurnFinish(Shape,Part);
    auto* Ruin=BuildShape(Shape,Art::SurfaceType::Paint);
    Owner.Resources.Add(Item->GetStaticMesh());
    Owner.Resources.Add(Ruin);
    Finishes.Add(FinishPair{Item,Item->GetStaticMesh(),Ruin});
    return Item;
}

void Scene::CacheArmor(const Art::Mesh& Shape,Art::Part Part)
{
    const auto Store=[&](const Art::Mesh& Model)
    {
        auto* Asset=BuildShape(Model,Art::SurfaceType::Paint);
        Owner.Resources.Add(Asset);
        return Asset;
    };
    const bool Body=Part==Art::Part::Body;
    auto Burnt=Shape;
    Art::BurnFinish(Burnt,Part);
    for (int I=0;I<(Body?Art::BlastArmor::Quarters:Art::BlastArmor::Sectors);++I)
    {
        auto Rupture=Burnt;
        Art::TearCasting(Rupture,Part,I);
        if (Body)
        {
            TornHull[I]=Store(Rupture);
            auto Dent=Shape;
            Art::BuckleGuard(Dent,I);
            Buckled[I]=Store(Dent);
            Art::BurnFinish(Dent,Part);
            BurntGuards[I]=Store(Dent);
        }
        else TornTurret[I]=Store(Rupture);
    }
}

void Scene::ShowWreck(bool Wreck,Art::BlastArmor Hit)
{
    if (Wreck==BurntOut && StrikeFinish==Hit) return;
    for (const auto& Pair:Finishes)
    {
        auto* Shape=Wreck?Pair.Burnt:Pair.Paint;
        if (Hit.Bent() && Pair.Panel==Parts[int(Art::Part::Body)])
        {
            if (Hit.Torn()) Shape=TornHull[Hit.panel];
            else Shape=Wreck?BurntGuards[Hit.panel]:Buckled[Hit.panel];
        }
        if (Hit.Torn() && Pair.Panel==Parts[int(Art::Part::Turret)]) Shape=TornTurret[Hit.crown];
        if (Pair.Panel->GetStaticMesh()!=Shape) Pair.Panel->SetStaticMesh(Shape);
    }
    BurntOut=Wreck;
    StrikeFinish=Hit;
    if (!Hit.Torn()) Firelight->SetIntensity(0.f);
}

#if WITH_EDITOR
bool Scene::ShowsTurretLoss(int Index) const
{
    const auto& Fire=Fires[Index];
    if (!Fire.flight.Loose(Fire.age) || !Rings[Index].Seat || !Rings[Index].Seat->IsVisible() ||
        !Rings[Index].Basket->IsVisible()) return false;
    const auto At=Fire.flight.At(Fire.age);
    const auto* Casting=Index?Opponents[Index-1].Pieces[int(Art::Layer::BurntTurret)]:Parts[int(Art::Part::Turret)];
    const auto* Tube=Index?Opponents[Index-1].Pieces[int(Art::Layer::BurntBarrel)]:Parts[int(Art::Part::Gun)];
    FTransform A,B;
    return Casting && Tube && Casting->GetInstanceTransform(0,A,true) && Tube->GetInstanceTransform(0,B,true)
        && (Metres(A.GetLocation())-At.p).Length()<.03 && (Metres(B.GetLocation())-At.p).Length()<1.5
        && (Metres(Rings[Index].Basket->GetComponentLocation())-At.p).Length()<.03
        && (Metres(Rings[Index].Seat->GetComponentLocation())-At.p).Length()>2.;
}

bool Scene::ShowsBlast(Art::BlastArmor Expected) const
{
    if (Expected!=StrikeFinish || (Firelight->Intensity>0.f)!=Expected.Torn()) return false;
    // Rewind and restart reuse the volume components. An intact tank
    // may have a small leak, but must never keep a wreck's engine fire.
    bool Deck=false;
    for (int32 I=0;I<Burners.Num();++I)
    {
        const auto& Proxy=Burners[I];
        if (Proxy.Shell->IsVisible()!=(I<ActiveBurners)) return false;
        if (I<ActiveBurners)
        {
            if (!Proxy.Shader) return false;
            Deck|=Proxy.DeckGlow>0.;
        }
    }
    if ((Fires[0].age>.15 && !Deck) || (!BurntOut && (Deck || DeckLight->Intensity>0.f))) return false;
    const UStaticMesh* Hull=Parts[int(Art::Part::Body)]->GetStaticMesh();
    const UStaticMesh* Top=Parts[int(Art::Part::Turret)]->GetStaticMesh();
    if (Expected.Torn())
        return Hull==TornHull[Expected.panel] && Top==TornTurret[Expected.crown] &&
            CrewLids[0]->IsVisible()==(Expected.panel!=0);
    if (Expected.Bent()) return Hull==(BurntOut?BurntGuards[Expected.panel]:Buckled[Expected.panel]);
    const auto& Body=Finishes[int(Art::Part::Body)];
    const auto& Tower=Finishes[int(Art::Part::Turret)];
    return Hull==(BurntOut?Body.Burnt:Body.Paint) && Top==(BurntOut?Tower.Burnt:Tower.Paint);
}
#endif

UProceduralMeshComponent* Scene::Procedural(Art::SurfaceType Material, bool Cast)
{
    auto* Component = NewObject<UProceduralMeshComponent>(&Owner);
    Setup(Component);
    Component->SetCastShadow(Cast);
    Component->SetMaterial(0,Materials[int(Material)]);
    Component->RegisterComponent();
    return Component;
}

void DrawMesh(UProceduralMeshComponent* Component, const Art::Mesh& Shape)
{
    if (Shape.vertices.empty())
    {
        if (Component->GetNumSections()) Component->ClearAllMeshSections();
        return;
    }
    TArray<FVector> Points, Normals;
    TArray<FVector2D> UV;
    TArray<FColor> Colors;
    TArray<int32> Triangles;
    TArray<FProcMeshTangent> Tangents;
    const int32 Count = int32(Shape.vertices.size());
    Points.Reserve(Count);
    Normals.Reserve(Count);
    UV.Reserve(Count);
    Colors.Reserve(Count);
    Tangents.Reserve(Count);
    for (const auto& V : Shape.vertices)
    {
        Points.Add(Cm(V.Point()));
        Normals.Add(Axis(V.Normal()));
        UV.Emplace(V.u,V.v);
        Colors.Add(LinearBytes(V.color));
        Tangents.Emplace(Tangent(Normals.Last()),false);
    }
    const auto& I = Shape.indices;
    Triangles.Reserve(int32(I.size()));
    for (size_t K=0; K<I.size(); K+=3)
    {
        Triangles.Add(I[K]);
        Triangles.Add(I[K+2]);
        Triangles.Add(I[K+1]);
    }
    Component->CreateMeshSection(0,Points,Triangles,Normals,UV,Colors,Tangents,false);
}

void Instance::Move(const FTransform& Position) const
{
    if (Solid) Solid->UpdateInstanceTransform(Index,Position,false,true,true);
    if (Leaves) Leaves->UpdateInstanceTransform(Index,Position,false,true,true);
}
}
