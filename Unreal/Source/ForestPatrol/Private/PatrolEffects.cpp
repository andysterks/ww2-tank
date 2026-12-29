#include "PatrolScene.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"

namespace Patrol::View
{

// Box faces point inward. Each visible pixel integrates the gas up to the
// nearest opaque surface. This keeps the barrel, hatch and trees in front.
void Scene::FlameVolume(Art::Cookoff::Vent Port,const Art::Cookoff::Flow& Shape,
    double Clock,FlameSource Model,int Variation)
{
    if (Shape.height<.02 && Shape.smoke<.02) return;
    if (ActiveBurners==Burners.Num())
    {
        auto& New=Burners.AddDefaulted_GetRef();
        New.Shell=Procedural(Art::SurfaceType::Fire,false);
        New.Shader=New.Shell->CreateDynamicMaterialInstance(0);
        New.Shell->SetTranslucentSortPriority(1);
        Art::Mesh Box;
        Box.Box({0,0,.5},{2.,2.,1.},0xffffff);
        for (size_t I=0;I<Box.indices.size();I+=3) std::swap(Box.indices[I],Box.indices[I+1]);
        DrawMesh(New.Shell,Box);
    }
    auto& Proxy=Burners[ActiveBurners++];
    Proxy.Mouth=Port.p;
    Proxy.DeckGlow=Model==FlameSource::Deck ? Shape.heat*Shape.height : 0.;
    const auto AxisZ=Axis(Port.axis);
    const FQuat Spin=FQuat::FindBetweenNormals(FVector::UpVector,AxisZ);
    const auto Bounds=Shape.Bounds();
    const FTransform Space(Spin,Cm(Port.p-Port.axis*Bounds.z),FVector(Bounds.x,Bounds.x,Bounds.y+Bounds.z));
    Proxy.Shell->SetWorldTransform(Space);
    if (!Proxy.Shell->IsVisible()) Proxy.Shell->SetVisibility(true);
    auto* Mat=Proxy.Shader;
    Mat->SetVectorParameterValue(TEXT("VentAxis"),FLinearColor(AxisZ.X,AxisZ.Y,AxisZ.Z));
    Mat->SetVectorParameterValue(TEXT("Travel"),FLinearColor(Shape.height,Shape.lift,Shape.width));
    Mat->SetVectorParameterValue(TEXT("Fuel"),FLinearColor(Shape.heat,Shape.smoke,Shape.power));
    Mat->SetVectorParameterValue(TEXT("FireClock"),FLinearColor(Clock,Variation,int(Model)));
    Mat->SetVectorParameterValue(TEXT("Bounds"),FLinearColor(Bounds.x,Bounds.y,Bounds.z));
}

void Scene::EndVolumes(Vec Camera)
{
    // Only light the nearest wreck's engine bay. The short-lived pressure
    // jet and the hot edge of a torn hatch have independent lights.
    double Nearest=48.;
    double Intensity=0.;
    for (int32 I=0;I<Burners.Num();++I)
    {
        const auto& Burner=Burners[I];
        if (I>=ActiveBurners)
        {
            if (Burner.Shell->IsVisible()) Burner.Shell->SetVisibility(false);
            continue;
        }
        const Vec Eye=Camera-Burner.Mouth;
        Burner.Shader->SetVectorParameterValue(TEXT("EyeMetres"),FLinearColor(Eye.x,Eye.y,Eye.z));
        if (Burner.DeckGlow>0. && Eye.Length()<Nearest)
        {
            Nearest=Eye.Length();
            Intensity=Burner.DeckGlow*2650.*(1.-Smooth(33.,48.,Nearest));
            DeckLight->SetWorldLocation(Cm(Burner.Mouth+Vec{0.,0.,.41}));
        }
    }
    DeckLight->SetIntensity(float(Intensity));
}

static void Stamp(UInstancedStaticMeshComponent* Marks, int32& Cursor, int32 MaxCount, Vec P, double Heading, double Size,const Crater& Pit)
{
    const Vec X = Direction(Heading)*.13, Y = X.Right();
    const auto Floor=[&](Vec V) { return Height(V.x,V.y)+Pit.Offset(V); };
    const double Pitch = std::atan((Floor(P+X)-Floor(P-X))/.26);
    const double Roll = -std::atan((Floor(P+Y)-Floor(P-Y))/.26);
    const FTransform T = Transform({{P.x,P.y,Floor(P)+.013},Heading,Pitch,Roll,Size});
    if (Marks->GetInstanceCount() < MaxCount) Marks->AddInstance(T);
    else Marks->UpdateInstanceTransform(Cursor,T,false,true,true);
    Cursor = (Cursor+1)%MaxCount;
}

void Scene::Puff(Vec Place, Vec Velocity, double Size, double Lifetime, Art::Color Color, bool Hot, bool Muzzle,
    double Delay,double Stretch,double Density)
{
    if (Clouds.Num()>=224) return;
    Clouds.Add(Plume{Place,Velocity,-Delay,Lifetime,Size,Color,Hot,Muzzle,Stretch,Density});
}

void Scene::ThrowEarth(Vec P,Vec V,double Size,double Life,bool Wood)
{
    if (Flecks.Num()>=192) return;
    Flecks.Add(Fragment{P,V,Life,Size,false,Art::Tint(Wood?0xbb8e5b:0x503825,Seed.Range(.44,1.33))});
}

void Scene::StrikeSurface(const Impact& Hit)
{
    Vec P=Hit.P;
    const double Size=Hit.Heavy?1.:.83;
    if (Hit.Ground)
    {
        // The Stuka may have changed the road between firing and impact.
        P.z=Height(P.x,P.y)+Pit.Offset(P)+.026;
        Stamp(Holes,GroundCursor,160,P,Hit.Angle,Seed.Range(.85,1.27)*Size,Pit);
    }
    const Vec Axis=Direction(Hit.Angle)*(Hit.Ground?1.:-1.);
    const auto Color=Hit.Ground?0x9f805a:0xb09269;
    const Vec V=Axis*.72+Vec{0.,0.,Hit.Ground?2.18:.39};
    if (Hit.Ground)
    {
        // A dark, narrow core of soil in front of a light spray remains
        // readable on both the sunlit road and the shadowed forest floor.
        Puff(P,Axis*.56+Vec{0,0,1.84},.245*Size,.52,0x563b27,false,false,0.,1.68,4.6);
        Puff(P,Axis*1.54+Vec{0,0,2.14},.395*Size,.89,0xcfad7b,false,false,.029,1.15,3.74);
    }
    Puff(P,Axis*1.23+Vec{0.,0.,.47},.32*Size,.48,Art::Tint(Color,.8),false,false,0.,.63,2.7);
    for (int I=0;I<4;++I)
    {
        const Vec Kick=V*Seed.Range(.39,1.8)+Axis.Right()*Seed.Range(-.54,.54);
        Puff(P,Kick*Size,Seed.Range(.135,.245)*Size,Seed.Range(.35,.87),Art::Tint(Color,Seed.Range(.76,1.18)),
            false,false,I*.012,Seed.Range(1.,1.8),2.34);
        ThrowEarth(P,Kick*(1.48*Size)+Vec{0,0,1.06},Seed.Range(.014,.042)*Size,.78,!Hit.Ground);
    }
}

void Scene::Detonate(const Field& Land,const Event& What)
{
    const Burst Type=Burst(What.amount);
    const bool AirStrike=Type==Burst::AirBomb, Mine=Type==Burst::Mine;
    const double Scale=AirStrike?2.26:Mine?1.23:1.;
    const Vec P=What.point+Vec{0,0,.093};
    const bool Ground=AirStrike || Mine || P.z-Land.Elevation(P)<(Type==Burst::InfantryHE?1.85:.89);
    const Vec Base=AirStrike ? P : Land.Ground(P)+Vec{0,0,.075};
    const Vec Incoming=Direction(What.direction);
    Light->SetWorldLocation(Cm(P+Vec{0,0,.39*Scale}));
    FlashTime=AirStrike?.124:.086;
    if (Ground && !AirStrike) Stamp(Craters,CraterCursor,36,Base,What.direction,.99*Scale,Pit);

    // A brief hot core. The blast wave and the soil outlive the flash.
    for (int I=0;I<8;++I)
    {
        const Vec V=Direction(Seed.Range(-Pi,Pi),Seed.Range(.08,1.39))*Seed.Range(2.6,9.7);
        Puff(P+V*.026,V*Scale,Seed.Range(.56,1.43)*Scale,Seed.Range(.071,.154),
            I<2?0xffc171:0xea590e,true,false,0.,1.,I<2?.92:.47);
    }
    if (Ground)
    {
        // Keep the dust collar close to the ground and break it up at the edges.
        for (int I=0;I<22;++I)
        {
            const Vec D=Direction(What.direction+I*2.4+Seed.Range(-.29,.29));
            const Vec V=D*Seed.Range(6.7,14.)+Vec{0.,0.,Seed.Range(.39,1.92)};
            Puff(Base+D*Seed.Range(.06,.53)*Scale,V*Scale,Seed.Range(.72,1.33)*Scale,
                Seed.Range(.91,1.97),Art::Tint(0x998162,Seed.Range(.7,1.19)),false,false,
                Seed.Range(0.,.07),Seed.Range(.32,.57),1.61);
        }
        // Broken earth is ejected in uneven jets, biased along the incoming round.
        for (int I=0;I<(AirStrike?13:8);++I)
        {
            const Vec V=Direction(Seed.Range(-Pi,Pi),Seed.Range(.41,1.46))*Seed.Range(6.1,15.)+
                Incoming*(AirStrike||Mine?0.:1.07);
            for (int J=0;J<4;++J)
            {
                const double Fraction=.37+.21*J;
                Puff(Base,V*(Fraction*Scale),(.88-.155*J)*Scale,Seed.Range(.62,1.33),
                    Art::Tint(0x503b2c,Seed.Range(.51,1.27)),false,false,.009*J,1.35,2.28);
                ThrowEarth(Base+Vec{0,0,.19},V*(Fraction*std::sqrt(Scale))+Vec{0,0,1.7},
                    Seed.Range(.029,.092)*Scale,Seed.Range(1.34,2.75));
            }
        }
    }
    // Delayed rolling smoke drifts upward after the dirt separates.
    for (int I=0;I<(AirStrike?31:18);++I)
    {
        const Vec V=Direction(Seed.Range(-Pi,Pi),Seed.Range(.29,1.58))*Seed.Range(2.38,7.6);
        const Vec Kick=V-Incoming*(Ground?.09:1.65);
        Puff(P+Kick*.061,Kick*Scale,Seed.Range(.75,1.53)*Scale,Seed.Range(1.73,3.71)+(AirStrike?1.69:0.),
            Art::Tint(I%3?0x474441:0x635d53,Seed.Range(.65,1.3)),false,false,
            Seed.Range(.025,.255),Seed.Range(.91,1.32),1.39);
    }
}

void Scene::Scatter(Vec Point,double Angle,Burst Response,bool Wreck)
{
    const bool Bounce=Response==Burst::Ricochet;
    const Vec Out=Direction(Angle+Pi), Across=Out.Right();
    const double Sign=Seed.Unit()>.5 ? 1. : -1.;
    const int Count=Wreck ? 79 : Bounce ? 23 : 47;
    for (int I=0;I<Count && Flecks.Num()<192;++I)
    {
        const bool Steel=I%(Wreck?3:5)==0;
        const double Spin=Seed.Range(-.65,Pi+.65);
        const Vec V=Bounce ? Out*Seed.Range(.83,4.3)+Across*(Sign*Seed.Range(5.,18.))+Vec{0,0,Seed.Range(1.,7.)} :
            Out*Seed.Range(Wreck?-3.:.8,7.6)+Across*(std::cos(Spin)*Seed.Range(1.8,11.))
                +Vec{0,0,std::sin(Spin)*Seed.Range(1.9,Wreck?14.:8.9)};
        Flecks.Add(Fragment{Point,V,Steel?1.69:Seed.Range(.176,.84),Steel ?
            Seed.Range(.042,Wreck?.269:.122):Seed.Range(.011,.039),Steel});
    }
}

void Scene::Tracers(Art::Mesh& Flames,Vec Camera,double Delta)
{
    auto Show=[&](Art::Flight& Trail) { Trail.Paint(Flames,Camera); Trail.Age(Delta); };
    for (auto& Round:Shots) Show(Round);
    for (auto& Bullet:Bullets) Show(Bullet);
    for (auto& Tracer:Belt) Tracer.Paint(Flames,Camera,Delta);
    SinceBurst+=Delta;
    Art::Mesh Steel;
    for (int I=Flecks.Num()-1;I>=0;--I)
    {
        auto& F=Flecks[I];
        const Vec Old=F.P;
        F.V.z-=9.81*Delta;
        F.P=F.P+F.V*Delta;
        F.V=F.V*std::exp(-(F.Soil?.79:F.Steel?.67:1.97)*Delta);
        F.Life-=Delta;
        const double Ground=Height(F.P.x,F.P.y)+Pit.Offset(F.P);
        if (F.P.z<Ground && (F.Steel||F.Soil) && F.V.z<-1.8)
        {
            F.P.z=Ground+.017;
            F.V={F.V.x*.51,F.V.y*.51,-F.V.z*.29};
        }
        if (F.P.z<Ground || F.Life<=0.) { Flecks.RemoveAtSwap(I); continue; }
        if (F.Soil)
        {
            const double R=F.Size*Clamp(6.*F.Life);
            const Vec D=Direction(17.*F.Life,21.*F.Life)*R;
            Steel.Beam(F.P-D,F.P+D,R*1.31,R*.97,F.Soil);
        }
        else if (F.Steel)
        {
            // Give fragments from the same impact different tumble rates.
            const double Phase=F.Size*103.;
            const Vec D=Direction(Phase+(13.+9.*std::sin(Phase))*F.Life,
                Phase*1.31+(9.+7.*std::cos(Phase))*F.Life)*F.Size*Clamp(F.Life*6.);
            Steel.Beam(F.P-D,F.P+D,F.Size*(.71+.23*std::sin(Phase)),F.Size*.32,
                std::cos(Phase)>0.?0x302924:0x65533b);
        }
        else
        {
            const double R=F.Size*Clamp(F.Life*5.5);
            const Vec Start=Old-F.V*.016;
            Art::Streak(Flames,Start,F.P,Camera,R*1.3,0x39d93609,0xffffcf53);
            Art::Glow(Flames,F.P,Camera,R*1.54,0xffffe089);
        }
    }
    DrawMesh(Shards,Steel);
}

void Scene::HitRemains(const Field& Land,const Sherman& Tank,const Battle& War,const Event& What)
{
    if (!FallenCrew.Num()) return;
    if (What.type==EventType::Blast && Explosive(Burst(What.amount)))
    {
        for (int32 I=0;I<FallenCrew.Num();++I)
        {
            Vec ImpactPoint;
            if (FallenCrew[I].Blast(Land,What.point,What.amount==int(Burst::AirBomb)?3.7:2.15,ImpactPoint))
                Blood.Spray(ImpactPoint,What.direction,true,uint32(I+71)*127u);
        }
        return;
    }
    const bool MG=What.type==EventType::MachineGun;
    if (!MG && (What.type!=EventType::SmallArms || What.index<0 || What.index>=War.count)) return;
    const Vec From=MG?War.GunMuzzle(Tank,FiredFrom(What.amount)):War.units[What.index].SmallArmsMuzzle();
    Art::Fallen::Contact Touch;
    int32 Hit=-1;
    for (int32 I=0;I<FallenCrew.Num();++I)
    {
        const double Limit=Touch.along;
        FallenCrew[I].Intersect(From,What.point,Touch);
        if (Touch.along<Limit) Hit=I;
    }
    if (Hit<0) return;
    const double Force=MG?(FiredFrom(What.amount)==Mount::Roof?3.2:2.18):1.46;
    FallenCrew[Hit].Jolt(Touch,What.point-From,Force);
    Blood.Spray(Touch.p,What.direction,false,uint32(Hit*73+Touch.node*13+193));
}

void Scene::OnEvent(const Field& Land, const Sherman& Tank, const Battle& War, const Event& What)
{
    HitRemains(Land,Tank,War,What);
    if (What.type==EventType::CommanderLost || (What.type==EventType::SmallArms && What.amount>0))
    {
        const bool Commander=What.type==EventType::CommanderLost;
        if (Commander)
        {
            FallStyle=What.amount;
            const bool Blast=FallStyle==RocketStrike;
            Blood.Spray(What.point,What.direction,Blast,509u,Tank.hull.Forward()*Tank.hull.speed);
            HatchDirection=What.direction-Tank.hull.yaw-Tank.gun.bearing;
            DrawMesh(HatchStains,Art::HatchSpatter(HatchDirection,Blast));
            if (FallStyle==RocketStrike)
            {
                Casualty Loss;
                Loss.p=What.point-Vec{0.,0.,1.46};
                Loss.heading=Tank.hull.yaw+Tank.gun.bearing;
                Loss.impulse=What.direction;
                Loss.cause=Fall::Blast;
                // The roof gun stays on its mount. Only hand-held optics
                // should come loose from a lookout above the cupola.
                const auto HatchKit=Station.Held==Art::Human::Prop::Glasses ? Art::Layer::Binoculars : Art::Layer::Commander;
                HatchFall=FallenCrew.Num()+1;
                FallenCrew.AddDefaulted_GetRef().Start(Loss,509u,&Land,HatchKit,Art::Fallen::Origin::Elevated);
            }
        }
        // A nonfatal rifle wound has no fall record. A fatal one will
        // spawn its spray exactly once from the casualty in Opposition.
        else if (What.amount==1) Blood.Spray(What.point,What.direction,false,431u);
        const Vec Axis=Direction(What.direction);
        for (int I=0; I<(Commander?26:7); ++I)
        {
            const Vec V=Direction(Seed.Range(-Pi,Pi),Seed.Range(-.42,1.32))*Seed.Range(.72,3.25);
            Puff(What.point,V+Axis*Seed.Range(.44,2.42),Seed.Range(.066,Commander?.32:.22),
                Seed.Range(.16,Commander?.51:.39),Art::Tint(0xa71b11,Seed.Range(.54,1.24)));
        }
        if (Commander) return;
    }
    if (What.type==EventType::MachineGun)
    {
        const Vec Source=War.GunMuzzle(Tank,FiredFrom(What.amount));
        if (What.amount&BeltWound) Blood.Spray(What.point,What.direction,false,701u+uint32(BeltCursor));
        const bool Bright=SinceBurst>.32 || BeltCursor%3==0;
        auto& Trace=Belt[BeltCursor%5];
        Trace.Start(Source,What.point,Bright);
        BeltCursor=(BeltCursor+1)%15;
        SinceBurst=0.;
        if (FiredFrom(What.amount)==Mount::Roof) RoofRecoil=.022;
        Puff(Source,{.04,.05,.46},.161,.053,0xffad3c,true);
        Puff(Source,{.17,.13,.33},.091,.41,0xafafa8);
        if ((What.amount&3)==2)
            for (int I=0;I<6 && Flecks.Num()<192;++I)
                Flecks.Add(Fragment{What.point,Direction(What.direction+3.14+Seed.Range(-1.,1.),Seed.Range(.03,1.4))
                    *Seed.Range(2.2,8.),.183,.014,false});
        if ((What.amount&3)==1 && PendingHits.Num()<12)
        {
            // Resolve all three mounts at the end of tracer flight. A burst
            // into a tree throws chips without stamping holes in the road.
            PendingHits.Add(Impact{What.point,What.direction,Trace.duration,
                std::abs(What.point.z-Land.Elevation(What.point))<.16,FiredFrom(What.amount)==Mount::Roof});
        }
        return;
    }
    if (What.type==EventType::SmallArms && What.index>=0 && What.index<War.count)
    {
        const Vec Source=War.units[What.index].SmallArmsMuzzle();
        auto& Tracer=Bullets[What.index];
        Tracer.Fire(Source,true);
        Tracer.Visit(What.point,true);
        Puff(Source,{.12,.03,.18},.32,.095,0xffab37,true);
        return;
    }
    if (What.type == EventType::Crack)
    {
        Instance& Item = Objects[What.index];
        Item.Fall = 0.;
        Item.Direction = What.direction;
        Changing.Add(What.index);
        if (Land.objects[What.index].kind == Kind::Post) DrawMesh(WireMesh,Art::Wires(Land));
        for (int I=0; I<8; ++I)
            Puff(What.point+Vec{0,0,.5},Direction(Seed.Range(0.,2.*Pi),Seed.Range(.3,1.48))*Seed.Range(.8,3.7),
                 Seed.Range(.19,.45),Seed.Range(.51,1.49),0x8d7651);
    }
    const bool EnemyFire=What.type==EventType::EnemyShot;
    const bool Shot=What.type==EventType::Shot || EnemyFire;
    if (What.type==EventType::Destroyed || What.type==EventType::CrewLost)
    {
        const bool Crew=What.type==EventType::CrewLost;
        const bool TankFire=Crew || (What.index>=0 && What.index<War.count && War.units[What.index].Tank());
        if (TankFire) Fires[Crew?0:What.index+1].primed=true;
        Scatter(What.point+Vec{0,0,1.14},What.direction,Burst::Armor,true);
        for (int I=0; I<(TankFire?12:31); ++I)
        {
            const Vec V=Direction(Seed.Range(0.,2.*Pi),Seed.Range(.21,1.52))*Seed.Range(1.7,7.9);
            // On a vehicle the flare grows out of the hull in Scene::Vent.
            if (TankFire)
            {
                Puff(What.point+Vec{0.,0.,1.35},V*.48,Seed.Range(.85,1.68),Seed.Range(.85,1.92),0x463f34);
                continue;
            }
            Puff(What.point+Vec{0.,0.,1.2},V*1.18,Seed.Range(.96,2.6),Seed.Range(.22,.68),I%2 ? 0xff6a10 : 0xffbd38,true);
            Puff(What.point+Vec{0.,0.,1.35},V*.56,Seed.Range(1.3,2.4),Seed.Range(1.6,3.1),0x413b34);
        }
        return;
    }
    if (!Shot && What.type!=EventType::Blast) return;
    if (What.index>=-1 && What.index<MaxEnemies)
    {
        auto& Tracer=Shots[What.index+1];
        if (Shot) Tracer.Fire(What.point);
        else Tracer.Visit(What.point,true);
    }
    const bool Muzzle=Shot && !EnemyFire;
    if (!Shot && (What.amount==int(Burst::InfantryAP) || What.amount==int(Burst::InfantryHE)))
    {
        // A through-shot produces a brief spray in the direction of travel.
        // HE throws soil and kit outwards, clearing before the men land.
        const bool HE=What.amount==int(Burst::InfantryHE);
        const Vec Axis=Direction(What.direction);
        for (int I=0;I<(HE?13:5);++I)
        {
            const Vec V=Direction(Seed.Range(0.,Pi*2.),Seed.Range(-.47,1.32))*Seed.Range(.77,HE?6.3:1.84);
            Puff(What.point,V+Axis*(HE?.48:3.4),Seed.Range(.14,HE?.76:.33),Seed.Range(.18,HE?.81:.49),
                Art::Tint(0x631f14,Seed.Range(.56,1.14)));
        }
        if (!HE) return;
    }
    if (!Shot && Explosive(Burst(What.amount)))
    {
        Detonate(Land,What);
        return;
    }
    if (!Shot && What.amount!=int(Burst::Ground))
    {
        const Burst Response=Burst(What.amount);
        const bool Bounce=Response==Burst::Ricochet;
        // Keep the pyrotechnics tied to the type of impact. Only kinetic
        // penetrations gain the extra close-range burst of incandescent metal.
        const bool Kinetic=!Bounce && (What.index<0 ||
            (What.index<War.count && War.units[What.index].kind!=Unit::Rocket));
        const Vec OriginPoint=What.index>=0 && What.index<War.count?War.units[What.index].p:Tank.hull.position;
        const double Force=Kinetic?1.+.42*(1.-Smooth(8.,125.,(OriginPoint-What.point).Length())):1.;
        const Vec Out=Direction(What.direction+Pi);
        const Vec P=What.point+Out*.08;
        Light->SetWorldLocation(Cm(P+Out*.19));
        FlashTime=(Bounce?.073:.128)*Force;
        Scatter(P,What.direction,Response);
        for (int I=0;I<(Bounce?4:int(12*Force));++I)
        {
            const Vec V=Direction(Seed.Range(-Pi,Pi),Seed.Range(-.2,1.43))*Seed.Range(.98,5.4)+Out*.84;
            Puff(P,V*.74,Seed.Range(.24,.73),Seed.Range(.55,1.45),
                Bounce?0xaba594:Art::Tint(0x493d33,Seed.Range(.65,1.57)));
            Puff(P,V*Force,Seed.Range(.31,.94)*Force,Seed.Range(.09,Bounce?.137:.26),
                I%2?0xff7c13:0xffdc7d,true);
        }
        return;
    }
    const Vec Forward=EnemyFire ? Direction(What.direction) : Shot ? Tank.Axis() : Vec{0,0,1};
    const Vec Origin = What.point + Forward * .085;
    Light->SetWorldLocation(Cm(Origin));
    FlashTime = Shot ? .072 : .13;
    if (EnemyFire && What.index>=0 && What.index<War.count &&
        War.units[What.index].player && War.units[What.index].kind==Unit::Rocket)
    {
        // A brief rear jet scatters leaf litter and lifts dust locally.
        // The lasting white cloud is reconstructed from the match frame.
        const Vec Tube=What.point-Forward*1.84;
        for (int I=0;I<16;++I)
        {
            const Vec Jet=Direction(What.direction+Pi+Seed.Range(-.38,.38),Seed.Range(-.19,.22));
            Vec Ground=Tube+Jet*Seed.Range(.22,2.58);
            Ground.z=Land.Elevation(Ground)+.035;
            if (I<7)
            {
                Puff(Tube,Jet*Seed.Range(9.,19.),Seed.Range(.46,.81),Seed.Range(.085,.16),0xffab48,true);
                Puff(Ground,Jet*Seed.Range(1.,4.7)+Vec{0,0,1.35},Seed.Range(.52,.95),
                    Seed.Range(.81,1.78),0x958068);
            }
            if (Flecks.Num()<192)
                Flecks.Add(Fragment{Ground,Jet*Seed.Range(1.2,6.2)+Vec{0,0,Seed.Range(1.7,5.4)},
                    Seed.Range(.4,1.12),Seed.Range(.012,.036),false,Art::Tint(I%3?0x71622f:0x4b3623,Seed.Range(.51,1.36))});
        }
        Puff(Origin,Forward*11.,.53,.094,0xffd799,true);
        return;
    }
    const double Altitude = Origin.z - Land.Elevation(Origin);
    if (!Shot && Altitude < .91)
        Stamp(Craters,CraterCursor,36,Origin,What.direction,Seed.Range(.86,1.17),Pit);

    for (int I=0; I<(Shot?17:34); ++I)
    {
        const Vec Axis3D = Direction(Seed.Range(0.,2.*Pi),Seed.Range(Shot?-.81:.12,1.32));
        const Vec Speed = Axis3D * Seed.Range(.9,Shot?3.4:5.2) + Forward * Seed.Range(1.,Shot?5.4:3.);
        const double Size = Seed.Range(.28,Shot?.83:1.26);
        Puff(Origin,Speed,Size,Seed.Range(1.18,Shot?2.86:3.36),
            Shot ? 0xc2b79d : Art::Tint(0x685543,Seed.Range(.55,1.38)),false,Muzzle);
        if (I%2 == 0)
            Puff(Origin,Speed*2.2,Size*1.59,Seed.Range(.075,Shot?.125:.219),I%4 ? 0xff500b : 0xffbb4b,true,Muzzle);
    }
    if (Shot && !EnemyFire)
    {
        for (double Side : {-1.,1.})
        {
            const Vec P = Tank.hull.Point({1.19,Side*TrackHalf,.109});
            Puff(P,Tank.hull.Right()*(Side*1.56)+Vec{0,0,.34},.7,1.16,0xa68255);
        }
    }
}

void Scene::Trails(const Sherman& Tank, double Delta)
{
    const Chassis& H = Tank.hull;
    for (int Side=0; Side<2; ++Side)
    {
        // Interpolate missing prints on a long render frame. Measure distance
        // per track so the inside shoe barely marks the soil in a tight turn.
        const double Travel = H.tracks[Side]-LastPrint[Side];
        const double Sign = Travel < 0. ? -1. : 1.;
        const int Count = std::min(12,int(std::abs(Travel)/PitchLink));
        for (int I=0; I<Count; ++I)
        {
            LastPrint[Side] += Sign*PitchLink;
            const Vec P = H.Point({-Sign*1.93-(H.tracks[Side]-LastPrint[Side]),Side?TrackHalf:-TrackHalf,.086});
            Stamp(Marks,MarkCursor,840,P,H.yaw,1.,Pit);
            if (Seed.Unit() < .194*Clamp(std::abs(H.speed)/3.))
            {
                const Vec Speed = Vec{0.,0.,Seed.Range(.24,.69)}-H.Forward()*(.14*H.speed);
                Puff(P,Speed,Seed.Range(.24,.53),Seed.Range(.59,1.64),0x9b7f62);
            }
        }
    }
    Exhaust -= Delta;
    if (Exhaust <= 0.)
    {
        const double Power = Clamp((H.rpm-620.)/1600.);
        Exhaust = .195-Power*.133;
        const Vec Point = H.Point({-2.94,Seed.Range(-.59,.59),1.07});
        Puff(Point,H.Forward()*(-.56-Power)+Vec{0.,.13,.31},.156+.13*Power,.91,0x514d48);
    }
}

void Scene::Effects(const Field& Land,Vec Camera, double Delta,const Ambush::State* Raid,double Subframe)
{
    for (int I=PendingHits.Num()-1; I>=0; --I)
        if ((PendingHits[I].Delay-=Delta)<=0.)
        {
            StrikeSurface(PendingHits[I]);
            PendingHits.RemoveAtSwap(I);
        }
    FlashTime = std::max(0.,FlashTime-Delta);
    Light->SetIntensity(float(Clamp(FlashTime*12.)*76000.));
    Art::Mesh Mist, Flames;
    for (int I=Clouds.Num()-1; I>=0; --I)
    {
        Plume& Cloud = Clouds[I];
        Cloud.Age += Delta;
        if (Cloud.Age<0.) continue;
        if (Cloud.Age >= Cloud.Life)
        {
            Clouds.RemoveAtSwap(I);
            continue;
        }
        const double T = Cloud.Age / Cloud.Life;
        const double Dt=std::min(Cloud.Age,Delta);
        const double Drag=std::exp(-2.65*Dt);
        Cloud.Position = Cloud.Position + Cloud.Velocity*((1.-Drag)/2.65);
        Cloud.Velocity = Cloud.Velocity*Drag+Vec{.38,.066,.49}*Dt;
        const Vec P = Cloud.Position;
        const Vec Normal = Art::Unit(Camera-P);
        const Vec X = Art::Unit(Normal.Right());
        const Vec Y = Art::Cross(Normal,X);
        const double Angle=Cloud.Hot && Cloud.Stretch>1.5 ? (T-.5)*.36 :
            (T*.54+Cloud.Life*8.)*(Cloud.Stretch<.75?.015:1.);
        const double Size = Cloud.Size*(Cloud.Hot ? .48+.86*T : .55+2.16*T);
        const Vec A = (X*std::cos(Angle)+Y*std::sin(Angle))*Size;
        const Vec B = (X*(-std::sin(Angle))+Y*std::cos(Angle))*(Size*Cloud.Stretch);
        // Near the sight an impact should briefly obscure the target, then
        // clear as the cloud passes the observer.
        const double Strength=Cloud.Density*(Cloud.Hot ? .92 : Cloud.Life<1. ? .26 : .55)
            *(.086+.914*Smooth(.39,3.5,(Camera-P).Length()))
            *(Interior && Cloud.Muzzle ? (Cloud.Hot?.034:.142) : 1.);
        const uint32 Alpha = uint32(Clamp(255.*Strength*Square(1.-T),1.,255.));
        const Art::Color Tint = (Alpha<<24) | Cloud.Color;
        auto& Plumes = Cloud.Hot ? Flames : Mist;
        Plumes.Card(P-A-B,P+A-B,P+A+B,P-A+B,Tint,Tint,Normal);
    }
    // These bursts have their own bounded geometry. A large bomb can fill
    // both transient particle pools before the first charge ignites.
    EndVolumes(Camera);
    Art::Cookoff::Light Glow;
    for (size_t I=0;I<Fires.size();++I)
    {
        if (!Fires[I].Active()) continue;
        const auto BurstLight=Fires[I].Draw(Flames,Land,Camera,uint32(I));
        if (BurstLight.intensity>Glow.intensity) Glow=BurstLight;
    }
    if (Glow.intensity>0.) VentLight->SetWorldLocation(Cm(Glow.p));
    VentLight->SetIntensity(float(Glow.intensity*90500.));
    Tracers(Flames,Camera,Delta);
    DrawMesh(Flashes,Flames);
    if (Raid)
        for (const auto& Launch:Raid->smoke)
            if (Launch.Active(Raid->ticks))
                Art::LaunchPlume(Mist,Launch,(Raid->ticks-Launch.fired)*Step+Subframe,Camera);
    Blood.DrawAir(Mist,Camera);
    DrawMesh(Smoke,Mist);
}
}
