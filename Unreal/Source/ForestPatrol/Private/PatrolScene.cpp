#include "PatrolScene.h"
#include "PatrolMode.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace Patrol::View
{
using Art::Pose;
using Art::SurfaceType;

void Scene::Sky()
{
    auto* Sun = NewObject<UDirectionalLightComponent>(&Owner);
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetWorldRotation(FRotator(-50.,40.,0.));
    Sun->SetLightColor(FLinearColor(1.f,.865f,.662f));
    Sun->SetIntensity(8.3f);
    Sun->SetAtmosphereSunLight(true);
    Sun->SetLightSourceAngle(1.8f);
    Sun->SetDynamicShadowDistanceMovableLight(9800.f);
    Sun->SetDynamicShadowCascades(4);
    Sun->SetShadowBias(.41f);
    Sun->ContactShadowLength = .025f;
    Sun->RegisterComponent();

    auto* Air = NewObject<USkyAtmosphereComponent>(&Owner);
    Air->RegisterComponent();
    auto* Fog = NewObject<UExponentialHeightFogComponent>(&Owner);
    Fog->SetFogInscatteringColor(FLinearColor(.41f,.5f,.49f));
    Fog->SetFogDensity(.083f);
    Fog->SetFogHeightFalloff(.21f);
    Fog->SetStartDistance(1550.f);
    Fog->SetDirectionalInscatteringColor(FLinearColor(.33f,.269f,.18f));
    Fog->SetDirectionalInscatteringStartDistance(740.f);
    Fog->SetDirectionalInscatteringExponent(6.f);
    Fog->SetVolumetricFog(true);
    Fog->SetVolumetricFogDistance(8100.f);
    Fog->SetVolumetricFogExtinctionScale(.45f);
    Fog->RegisterComponent();

    auto* SkyLight = NewObject<USkyLightComponent>(&Owner);
    SkyLight->SetMobility(EComponentMobility::Movable);
    SkyLight->SetRealTimeCapture(false);
    SkyLight->SetLowerHemisphereColor(FLinearColor(.125f,.112f,.089f));
    SkyLight->SetIntensity(1.82f);
    SkyLight->RegisterComponent();
    SkyLight->RecaptureSky();

    Light = NewObject<UPointLightComponent>(&Owner);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetCastShadows(false);
    Light->SetIntensity(0.f);
    Light->SetAttenuationRadius(1280.f);
    Light->SetLightColor(FLinearColor(1.f,.436f,.083f));
    Light->RegisterComponent();

    // The wreck's glow must not borrow the light used for muzzle flashes.
    Firelight=NewObject<UPointLightComponent>(&Owner);
    Firelight->SetMobility(EComponentMobility::Movable);
    Firelight->SetCastShadows(false);
    Firelight->SetIntensity(0.f);
    Firelight->SetAttenuationRadius(167.f);
    Firelight->SetSourceRadius(9.f);
    Firelight->SetLightColor(FLinearColor(1.f,.203f,.044f));
    Firelight->RegisterComponent();

    VentLight=NewObject<UPointLightComponent>(&Owner);
    VentLight->SetMobility(EComponentMobility::Movable);
    VentLight->SetCastShadows(false);
    VentLight->SetIntensity(0.f);
    VentLight->SetAttenuationRadius(825.f);
    VentLight->SetSourceRadius(16.f);
    VentLight->SetLightColor(FLinearColor(1.f,.268f,.036f));
    VentLight->RegisterComponent();

    DeckLight=NewObject<UPointLightComponent>(&Owner);
    DeckLight->SetMobility(EComponentMobility::Movable);
    DeckLight->SetCastShadows(false);
    DeckLight->SetIntensity(0.f);
    DeckLight->SetAttenuationRadius(298.f);
    DeckLight->SetSourceRadius(12.f);
    DeckLight->SetLightColor(FLinearColor(1.f,.247f,.032f));
    DeckLight->RegisterComponent();
}

static FTransform Standing(const Prop& Obj, double Visibility = 1.)
{
    const double Slope = Obj.kind == Kind::Fence ?
        std::atan((Height(Obj.base.x+1.,Obj.base.y)-Height(Obj.base.x-1.,Obj.base.y))*.5) : 0.;
    FTransform Result = Transform({Obj.base,Obj.yaw,Slope,0.,Obj.scale});
    if (Visibility < 1.)
    {
        const double S = Obj.scale * std::max(.001,Visibility);
        Result.SetScale3D(FVector(S,S,S));
    }
    return Result;
}

void Scene::Populate(const Field& Land)
{
    for (int Row=0; Row<Art::TileRows; ++Row)
        for (int Col=0; Col<Art::TileCols; ++Col)
        {
            Terrain[Row][Col]=Procedural(SurfaceType::Floor);
            DrawMesh(Terrain[Row][Col],Art::Terrain(Col,Row));
        }

    Objects.SetNum(int32(Land.objects.size()));
    // Preserve the simulation's stable obstacle IDs even when one tree has
    // two visible layers. No collision shapes are required for instancing.
    for (int KindId=0; KindId<=int(Kind::Cottage); ++KindId)
    {
        const Kind Type = Kind(KindId);
        const int Variations = KindId <= int(Kind::Bush) ? 4 : 1;
        for (int Variant=0; Variant<Variations; ++Variant)
        {
            TArray<FTransform> Poses;
            const auto Shape = Art::Scenery(Type,Variant);
            const double Range = Type==Kind::Bush || Type==Kind::Sapling ? 84. : 170.;
            auto* Solid = Batch(Shape.hard, SurfaceType::Bark, false, Range);
            auto* Leaves = Batch(Shape.foliage, Shape.leafType, false, Range);
            for (int32 I=0; I<Objects.Num(); ++I)
            {
                const auto& Obj = Land.objects[I];
                if (Obj.kind != Type || I%Variations != Variant) continue;
                const int32 Index = Poses.Add(Standing(Obj));
                Objects[I] = {Solid,Leaves,Index};
            }
            if (Solid) Solid->AddInstances(Poses,false,false,false);
            if (Leaves) Leaves->AddInstances(Poses,false,false,false);
        }
    }
    WireMesh = Procedural(SurfaceType::Bark);
    DrawMesh(WireMesh, Art::Wires(Land));

    std::vector<Vec> Groups[3];
    Art::CoverPositions(Groups[0],Groups[1],Groups[2]);
    for (int Group=0; Group<3; ++Group)
    {
        for (int Variant=0; Variant<4; ++Variant)
        {
            const auto Model = Group == 0 ? Art::GrassTuft(Variant) : Group == 1 ? Art::FlowerPatch(Variant) : Art::Pebbles(Variant);
            auto* Component = Batch(Model,Group==0 ? SurfaceType::Grass : SurfaceType::Solid,false,Group==0 ? 61. : 43.);
            Cover[Group*4+Variant]=Component;
            Component->SetCastShadow(false);
            TArray<FTransform> Poses;
            for (size_t I=Variant; I<Groups[Group].size(); I+=4)
            {
                const auto P = Groups[Group][I];
                Poses.Add(Transform({P,Seed.Range(0.,2.*Pi),0.,0.,Seed.Range(.48,1.18)}));
            }
            Component->AddInstances(Poses,false,false,false);
        }
    }
}

void Scene::Start(const Field& Land, const Sherman& Tank)
{
    const TCHAR* Names[] = {TEXT("Paint"),TEXT("Floor"),TEXT("Bark"),TEXT("Needles"),TEXT("Leaves"),
        TEXT("Grass"),TEXT("Smoke"),TEXT("Flash"),TEXT("Solid"),TEXT("Fire")};
    static_assert(UE_ARRAY_COUNT(Names)==int(SurfaceType::Count));
    for (int Id=0; Id<int(SurfaceType::Count); ++Id)
    {
        const FString Path = FString::Printf(TEXT("/Game/Patrol/M_%s.M_%s"),Names[Id],Names[Id]);
        Materials[Id] = LoadObject<UMaterialInterface>(nullptr,*Path);
        ensureAlwaysMsgf(Materials[Id],TEXT("Missing Forest Patrol material %s. Run Build.ps1 Assets."),*Path);
        Owner.Resources.Add(Materials[Id]);
    }
    Wardrobe[0].Load(Owner,false);
    Wardrobe[1].Load(Owner,true);
    Wardrobe[2].Load(Owner,false,true);
    Wardrobe[3].Load(Owner,true,true);
    Sky();
    Art::Animate(Tank,Gear);
    for (int Id=0; Id<Art::PartCount; ++Id)
    {
        const auto Part=Art::Part(Id);
        auto Shape=Art::MakePart(Part);
        if (Part==Art::Part::Body || Part==Art::Part::Turret) CacheArmor(Shape,Part);
        Parts[Id] = Fitting(MoveTemp(Shape),Part);
        TArray<FTransform> Poses;
        for (const Pose& Position : Gear[Id]) Poses.Add(Transform(Position));
        Parts[Id]->AddInstances(Poses,false,false,false);
    }
    Populate(Land);

    Smoke = Procedural(SurfaceType::Smoke,false);
    Lid=Fitting(Art::CommanderHatch(),Art::Part::Turret);
    for (int I=0; I<2; ++I)
    {
        CrewLids[I]=Fitting(Art::CrewHatch(I==0?.337:.324),Art::Part::Turret);
        CrewLids[I]->AddInstance(FTransform::Identity);
    }
    Lookout=Batch(Art::Observer(),SurfaceType::Paint,true);
    Receiver=Fitting(Art::RoofReceiver(),Art::Part::Gun);
    Pedestal=Fitting(Art::Pintle(),Art::Part::Gun);
    Receiver->AddInstance(FTransform::Identity);
    Pedestal->AddInstance(FTransform::Identity);
    Lid->AddInstance(FTransform::Identity);
    Lookout->AddInstance(FTransform::Identity);
    Lookout->SetVisibility(false);
    Shards=Procedural(SurfaceType::Paint,false);
    SoilStains=Procedural(SurfaceType::Paint,false);
    HatchStains=Procedural(SurfaceType::Paint,false);
    FallenMesh = Procedural(SurfaceType::Paint);
    Flashes = Procedural(SurfaceType::Flash,false);
    Flashes->SetTranslucentSortPriority(2);
    Art::Mesh Print, Crater;
    Print.Box({0,0,0},{.118,.422,.009},0x513928);
    Print.Box({0,0,.005},{.047,.384,.008},0x38281b);
    Marks = Batch(Print, SurfaceType::Solid,false,78.);
    Marks->SetCastShadow(false);
    Crater.Ellipsoid({0,0,-.041},{.95,.77,.112},0x32251b,15,5);
    for (int I=0; I<19; ++I)
    {
        const double A = 2.*Pi*I/19.;
        Crater.Ellipsoid(Direction(A)*Seed.Range(.62,.91),{.253,.138,Seed.Range(.097,.195)},
            Art::Tint(0x65452f,Seed.Range(.7,1.17)),5,4,A+Pi*.5);
    }
    Craters = Batch(Crater,SurfaceType::Bark,false);
    Art::Mesh Hole;
    Hole.Ellipsoid({0,0,-.009},{.086,.047,.019},0x614630,11,3);
    Hole.Ellipsoid({-.009,0,.005},{.059,.032,.009},0x211a14,10,3);
    for (int I=0;I<6;++I)
    {
        const double A=I*2.4;
        Hole.Ellipsoid({.078*std::cos(A),.047*std::sin(A),.001},
            {.019,.011,.014},I%2?0x563c24:0x816141,5,3);
    }
    Holes=Batch(Hole,SurfaceType::Bark,false,105.);
    Holes->SetCastShadow(false);
}

bool Scene::HasStains(bool Hatch) const
{
    return (Hatch?HatchStains:SoilStains)->GetNumSections()>0;
}

void Scene::EnterReplay(const Field& Stage)
{
    auto Saved=MakeUnique<Aftermath>();
    Saved->People=MoveTemp(FallenCrew);
    FMemory::Memcpy(Saved->Slots,FallenSlots,sizeof(FallenSlots));
    Saved->Hatch=HatchFall;
    Saved->Driver=DriverFall;
    Saved->Style=FallStyle;
    Saved->Age=CrewTime;
    Saved->Collapse=Collapse;
    Saved->Blood=MoveTemp(Blood);
    Saved->Fires=Fires;
    Saved->Smoke=MoveTemp(Clouds);
    Saved->Pieces=MoveTemp(Flecks);
    Saved->Seed=Seed;
    Saved->Stained=HasStains(true);
    Saved->HatchDirection=HatchDirection;
    const auto Save=[](const UInstancedStaticMeshComponent* Part,TArray<FTransform>& Poses)
    {
        Poses.SetNum(Part->GetInstanceCount());
        for (int I=0;I<Poses.Num();++I) Part->GetInstanceTransform(I,Poses[I]);
    };
    Save(Marks,Saved->Tracks);
    Save(Craters,Saved->CraterMarks);
    Save(Holes,Saved->BulletMarks);
    Reset(Stage);
    Live=MoveTemp(Saved);
}

void Scene::FrameSubject(Vec Focus)
{
    if (!Live) return;
    Live->Cut|=(Live->Focus-Focus).FlatSq()>Square(5.);
    Live->Focus=Focus;
}

void Scene::LeaveReplay(const Field& Land)
{
    if (!Live) return;
    auto Saved=MoveTemp(Live);
    Reset(Land);
    FallenCrew=MoveTemp(Saved->People);
    FMemory::Memcpy(FallenSlots,Saved->Slots,sizeof(FallenSlots));
    HatchFall=Saved->Hatch;
    DriverFall=Saved->Driver;
    FallStyle=Saved->Style;
    CrewTime=Saved->Age;
    Collapse=Saved->Collapse;
    Blood=MoveTemp(Saved->Blood);
    Fires=Saved->Fires;
    Clouds=MoveTemp(Saved->Smoke);
    Flecks=MoveTemp(Saved->Pieces);
    Seed=Saved->Seed;
    LastEyeLoss=-2; // Rebuild settled bodies, including the local death view.
    HatchDirection=Saved->HatchDirection;
    if (Saved->Stained) DrawMesh(HatchStains,Art::HatchSpatter(HatchDirection,FallStyle==RocketStrike));
    DrawMesh(SoilStains,Blood.Ground());
    if (Saved->Tracks.Num()) Marks->AddInstances(Saved->Tracks,false,false,false);
    if (Saved->CraterMarks.Num()) Craters->AddInstances(Saved->CraterMarks,false,false,false);
    if (Saved->BulletMarks.Num()) Holes->AddInstances(Saved->BulletMarks,false,false,false);
}

void Scene::Reset(const Field& Land)
{
    Live.Reset();
    for (int32 I=0; I<Objects.Num(); ++I)
    {
        auto& Item = Objects[I];
        const double NewVisibility = Land.objects[I].broken ? 0. : 1.;
        if (Item.Fall >= 0. || Item.Visibility != NewVisibility) Item.Move(Standing(Land.objects[I],NewVisibility));
        Item.Fall = -1.;
        Item.Visibility = NewVisibility;
    }
    Concealed.Reset();
    Changing.Reset();
    Clouds.Reset();
    Flecks.Reset();
    DrawMesh(Shards,{});
    Blood={};
    DrawMesh(SoilStains,{});
    DrawMesh(HatchStains,{});
    BrokenSide=0;
    ShowWreck(false);
    RoofRecoil=0.;
    CrewTime=0.;
    Station.Hide();
    Mechanic.Hide();
    for (auto& Row:Troops) for (auto& Man:Row) Man.Hide();
    Collapse=-1.;
    Fires={};
    TurretShift=FTransform::Identity;
    for (int I=0;I<=MaxEnemies;++I) HideRing(I);
    ActiveBurners=0;
    EndVolumes({});
    VentLight->SetIntensity(0.f);
    FallStyle=0;
    if (FallenLookout) FallenLookout->SetVisibility(false);
    if (Repairman) Repairman->SetVisibility(false);
    for (auto& Shell:Shots) Shell={};
    for (auto& Bullet:Bullets) Bullet={};
    for (auto& Tracer:Belt) Tracer={};
    SinceBurst=1.;
    BeltCursor=0;
    for (auto& State:Damage)
    {
        for (auto* Skin:State.Skin) if (Skin) DrawMesh(Skin,{});
        State.Wreck=false;
        State.Last={};
        State.Heat=State.SmokeTime=State.Drift=0.;
        State.Leaking[0]=State.Leaking[1]=false;
    }
    for (auto& Person:FallenViews) Person.Hide();
    FallenCrew.Reset();
    EyeLoss=LastEyeLoss=-1;
    HatchFall=DriverFall=0;
    CommanderWasAlive=true;
    HatchEyes=FTransform::Identity;
    for (auto& Row:FallenSlots) for (auto& Used:Row) Used=0;
    DrawMesh(FallenMesh,{});
    DrawMesh(WireMesh,Art::Wires(Land));
    Marks->ClearInstances();
    Craters->ClearInstances();
    Holes->ClearInstances();
    PendingHits.Reset();
    LastPrint[0] = LastPrint[1] = FlashTime = Exhaust = 0.;
    MarkCursor = CraterCursor = GroundCursor = 0;
    Light->SetIntensity(0.f);
}

// Only the local presentation trims obstructing trees. Shells still trace
// the complete forest and the same obstacles remain solid for every seat.
void Scene::Uncover(const Field& Land, Vec Position, Vec Camera, bool Overhead, double Delta)
{
    TArray<int32> Next;
    if (Live)
    {
        Position=Live->Focus;
        if (Live->Cut) Delta=1.;
        Live->Cut=false;
    }
    if (Overhead)
    {
        const Vec Ray = Camera - Position;
        Land.Nearby(Position,std::sqrt(Ray.FlatSq())+7.,[&](int Id, const Prop& Obj) {
            const bool NearLens=Live && (Obj.kind==Kind::Bush || Obj.kind==Kind::Rock || Obj.kind==Kind::Logs);
            if (!Obj.Tree() && Obj.kind != Kind::Cottage && Obj.kind != Kind::Post && !NearLens) return;
            const Vec V = Obj.base - Position;
            const double T = Clamp((V.x*Ray.x+V.y*Ray.y)/std::max(.001,Ray.FlatSq()));
            const double Radius = Obj.kind == Kind::Cottage ? 6. : Obj.kind == Kind::Post ? .74 :
                Obj.kind==Kind::Sapling ? 1.48 : Obj.kind==Kind::Spruce ? 3.6 : 4.;
            const double Width = NearLens?Obj.radius+.24:Radius*Obj.scale + 1.68*(1.-T) + 1.21*Smooth(.52,1.,T);
            if (NearLens && (T<.08 || Position.z+T*Ray.z>Obj.base.z+Obj.height+.27)) return;
            if ((V-Ray*T).FlatSq() > Square(Width)) return;
            if (Position.z + T*Ray.z < Obj.base.z+Obj.height+1.61)
                Next.Add(Id);
        });
    }
    for (int Id : Next)
    {
        Instance& Item = Objects[Id];
        if (Item.Visibility == 0.) continue;
        Item.Visibility = Approach(Item.Visibility,0.,Delta*8.);
        Item.Move(Standing(Land.objects[Id],Item.Visibility));
    }
    for (int Id : Concealed)
    {
        if (Land.objects[Id].broken || Next.Find(Id)!=INDEX_NONE) continue;
        Instance& Item = Objects[Id];
        Item.Visibility = Approach(Item.Visibility,1.,Delta*5.);
        Item.Move(Standing(Land.objects[Id],Item.Visibility));
        if (Item.Visibility < 1.) Next.Add(Id);
    }
    Concealed = MoveTemp(Next);
}

void Scene::Update(const Field& Land, const Sherman& Tank, Vec Camera, bool Overhead, double Delta,
    const Ambush::State* Raid,double Subframe)
{
    if (Pit.active!=Land.crater.active || (Land.crater.active && (Land.crater.center-Pit.center).FlatSq()>.00001))
        Excavate(Land.crater);
    Interior=!Overhead;
    const Chassis& H = Tank.hull;
    Owner.SetActorLocationAndRotation(Cm(H.position),FRotator(H.pitch.value/Deg,H.yaw/Deg,H.roll.value/Deg),false,nullptr,ETeleportType::TeleportPhysics);
    Art::Animate(Tank,Gear,BurntOut?Clamp(Fires[0].age*.74):0.);
    if (BrokenSide || StrikeFinish.Bent())
    {
        // A running tank still has a continuous, working track. Only a
        // wreck or an actual track fault should look like a thrown belt.
        const int Side=BrokenSide?BrokenSide:StrikeFinish.Side();
        const bool Rear=StrikeFinish.Bent() && !StrikeFinish.Front() && StrikeFinish.Side()==Side;
        for (auto& P:Gear[int(Art::Part::Shoe)])
        {
            if (P.p.y*Side<=0. || P.p.z<=.6) continue;
            const double X=Rear?-P.p.x:P.p.x;
            const double Drop=BrokenSide ? Smooth(1.3,2.54,X) :
                .14*Smooth(.58,1.42,X)*(1.-Smooth(1.5,2.38,X));
            P.p.z-=Drop*.47;
            P.p.y+=Drop*Side*.23;
            P.roll=Drop*Side*.54;
        }
    }
    TArray<FTransform,TInlineAllocator<Art::ShoeCount*2>> Poses;
    for (int Id=1; Id<Art::PartCount; ++Id)
    {
        Poses.Reset();
        const bool Moves=Id==int(Art::Part::Turret) || Id==int(Art::Part::Mantlet) || Id==int(Art::Part::Gun);
        for (const Pose& Position : Gear[Id])
            Poses.Add(Moves?Transform(Position)*TurretShift:Transform(Position));
        Parts[Id]->BatchUpdateInstancesTransforms(0,MakeArrayView(Poses),false,true,true);
    }

    Uncover(Land,H.position+Vec{0,0,1.42},Camera,Overhead,Delta);
    for (int K=Changing.Num()-1; K>=0; --K)
    {
        const int32 Id = Changing[K];
        auto& Item = Objects[Id];
        const Prop& Obj = Land.objects[Id];
        Item.Fall += Delta;
        const bool Crushed = Obj.kind==Kind::Bush;
        const double T = Clamp(Item.Fall/(Crushed?.31:Obj.Tree()?.9:.61));
        const double Angle = 1.56*T*T;
        const Vec FallAxis = Direction(Item.Direction)*Angle;
        const FQuat Fall(Axis(FallAxis.Right()).GetSafeNormal(),Angle);
        FTransform PoseNow = Standing(Obj,Crushed ? 1.-T : 1.);
        if (!Crushed)
        {
            PoseNow.SetRotation(Fall * PoseNow.GetRotation());
            PoseNow.AddToTranslation(FVector(0,0,-15.*T));
        }
        Item.Move(PoseNow);
        if (T >= 1.) Changing.RemoveAtSwap(K);
    }
    Trails(Tank,Delta);
    Effects(Land,Camera,Delta,Raid,Subframe);
}
}
