#include "PatrolScene.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"

namespace Patrol::View
{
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

void Scene::Puff(Vec Place, Vec Velocity, double Size, double Lifetime, Art::Color Color, bool Hot, bool Muzzle)
{
    if (Clouds.Num()>=224) return;
    Clouds.Add(Plume{Place,Velocity,0.,Lifetime,Size,Color,Hot,Muzzle});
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
        F.V=F.V*std::exp(-(F.Steel?.67:1.97)*Delta);
        F.Life-=Delta;
        const double Ground=Height(F.P.x,F.P.y)+Pit.Offset(F.P);
        if (F.P.z<Ground && F.Steel && F.V.z<-1.8)
        {
            F.P.z=Ground+.017;
            F.V={F.V.x*.51,F.V.y*.51,-F.V.z*.29};
        }
        if (F.P.z<Ground || F.Life<=0.) { Flecks.RemoveAtSwap(I); continue; }
        if (F.Steel)
        {
            const Vec D=Direction(22.*F.Life,14.*F.Life)*F.Size;
            Steel.Beam(F.P-D,F.P+D,F.Size*.89,F.Size*.41,I%3 ? 0x302924 : 0x65533b);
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

void Scene::OnEvent(const Field& Land, const Sherman& Tank, const Battle& War, const Event& What)
{
    if (What.type==EventType::CommanderLost || (What.type==EventType::SmallArms && What.amount>0))
    {
        const bool Commander=What.type==EventType::CommanderLost;
        if (Commander)
        {
            FallStyle=What.amount;
            if (FallStyle==RocketStrike)
            {
                Casualty Loss;
                Loss.p=What.point-Vec{0.,0.,1.46};
                Loss.heading=Tank.hull.yaw+Tank.gun.bearing;
                Loss.impulse=What.direction;
                Loss.cause=Fall::Blast;
                FallenCrew.AddDefaulted_GetRef().Start(Loss,509u,&Land,Art::Layer::Captain);
            }
        }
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
        const bool Bright=SinceBurst>.32 || BeltCursor%3==0;
        Belt[BeltCursor%5].Start(Source,What.point,Bright);
        BeltCursor=(BeltCursor+1)%15;
        SinceBurst=0.;
        if (FiredFrom(What.amount)==Mount::Roof) RoofRecoil=.022;
        Puff(Source,{.04,.05,.46},.161,.053,0xffad3c,true);
        Puff(Source,{.17,.13,.33},.091,.41,0xafafa8);
        if ((What.amount&3)==2)
            for (int I=0;I<6 && Flecks.Num()<192;++I)
                Flecks.Add(Fragment{What.point,Direction(What.direction+3.14+Seed.Range(-1.,1.),Seed.Range(.03,1.4))
                    *Seed.Range(2.2,8.),.183,.014,false});
        if ((What.amount&3)==1) Puff(What.point,{.01,.02,.84},.242,.51,0x897557);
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
        if (What.type==EventType::CrewLost) Afterblast=.71;
        Scatter(What.point+Vec{0,0,1.14},What.direction,Burst::Armor,true);
        for (int I=0; I<31; ++I)
        {
            const Vec V=Direction(Seed.Range(0.,2.*Pi),Seed.Range(.21,1.52))*Seed.Range(1.7,7.9);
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
            if (!HE) continue;
            Puff(What.point,V*1.16,Seed.Range(.73,1.64),Seed.Range(.08,.25),I%2?0xff6a18:0xffda79,true);
            Puff(Surface(What.point.x,What.point.y),V*.69,Seed.Range(.46,1.2),Seed.Range(.55,1.49),0x715a3b);
        }
        if (HE)
        {
            Light->SetWorldLocation(Cm(What.point));
            FlashTime=.125;
            Stamp(Craters,CraterCursor,36,What.point,What.direction,.91,Pit);
        }
        return;
    }
    if (!Shot && What.amount!=int(Burst::Ground))
    {
        const Burst Response=Burst(What.amount);
        const bool Bounce=Response==Burst::Ricochet, HE=Response==Burst::HighExplosive;
        // Keep the pyrotechnics tied to the type of impact. Only kinetic
        // penetrations gain the extra close-range burst of incandescent metal.
        const bool Kinetic=!Bounce && !HE && (What.index<0 ||
            (What.index<War.count && War.units[What.index].kind!=Unit::Rocket));
        const Vec OriginPoint=What.index>=0 && What.index<War.count?War.units[What.index].p:Tank.hull.position;
        const double Force=Kinetic?1.+.42*(1.-Smooth(8.,125.,(OriginPoint-What.point).Length())):1.;
        const Vec Out=Direction(What.direction+Pi);
        const Vec P=What.point+Out*.08;
        Light->SetWorldLocation(Cm(P+Out*.19));
        FlashTime=(Bounce?.073:.128)*Force;
        Scatter(P,What.direction,Response);
        for (int I=0;I<(Bounce?4:HE?26:int(12*Force));++I)
        {
            const Vec V=Direction(Seed.Range(-Pi,Pi),Seed.Range(-.2,1.43))*Seed.Range(.98,5.4)+Out*.84;
            Puff(P,V*.74,Seed.Range(.24,HE?1.3:.73),Seed.Range(.55,HE?2.35:1.45),
                Bounce?0xaba594:Art::Tint(0x493d33,Seed.Range(.65,1.57)));
            Puff(P,V*Force,Seed.Range(.31,HE?1.62:.94)*Force,Seed.Range(.09,Bounce?.137:.26),
                I%2?0xff7c13:0xffdc7d,true);
        }
        return;
    }
    const Vec Forward=EnemyFire ? Direction(What.direction) : Shot ? Tank.Axis() : Vec{0,0,1};
    const Vec Origin = What.point + Forward * .085;
    Light->SetWorldLocation(Cm(Origin));
    FlashTime = Shot ? .072 : .13;
    const double Altitude = Origin.z - Height(Origin.x,Origin.y);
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

void Scene::Effects(Vec Camera, double Delta)
{
    FlashTime = std::max(0.,FlashTime-Delta);
    Light->SetIntensity(float(Clamp(FlashTime*12.)*76000.));
    Art::Mesh Mist, Flames;
    for (int I=Clouds.Num()-1; I>=0; --I)
    {
        Plume& Cloud = Clouds[I];
        Cloud.Age += Delta;
        if (Cloud.Age >= Cloud.Life)
        {
            Clouds.RemoveAtSwap(I);
            continue;
        }
        const double T = Cloud.Age / Cloud.Life;
        Cloud.Position = Cloud.Position + Cloud.Velocity*Delta;
        Cloud.Velocity = Cloud.Velocity*std::exp(-2.65*Delta)+Vec{.38,.066,.49}*Delta;
        const Vec P = Cloud.Position;
        const Vec Normal = Art::Unit(Camera-P);
        const Vec X = Art::Unit(Normal.Right());
        const Vec Y = Art::Cross(Normal,X);
        const double Angle = T*.54+Cloud.Life*8.;
        const double Size = Cloud.Size*(Cloud.Hot ? .48+.86*T : .55+2.16*T);
        const Vec A = (X*std::cos(Angle)+Y*std::sin(Angle))*Size;
        const Vec B = (X*(-std::sin(Angle))+Y*std::cos(Angle))*Size;
        // Near the sight an impact should briefly obscure the target, then
        // clear as the cloud passes the observer.
        const double Strength=(Cloud.Hot ? .92 : Cloud.Life<1. ? .26 : .55)
            *(.086+.914*Smooth(.39,3.5,(Camera-P).Length()))
            *(Interior && Cloud.Muzzle ? (Cloud.Hot?.034:.142) : 1.);
        const uint32 Alpha = uint32(Clamp(255.*Strength*Square(1.-T),1.,255.));
        const Art::Color Tint = (Alpha<<24) | Cloud.Color;
        auto& Plumes = Cloud.Hot ? Flames : Mist;
        Plumes.Card(P-A-B,P+A-B,P+A+B,P-A+B,Tint,Tint,Normal);
    }
    Tracers(Flames,Camera,Delta);
    DrawMesh(Flashes,Flames);
    DrawMesh(Smoke,Mist);
}
}
