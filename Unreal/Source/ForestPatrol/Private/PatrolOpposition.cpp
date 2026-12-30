#include "PatrolScene.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"

namespace Patrol::View
{
void Scene::Armor(DamageView& State,Unit Kind,const Wear& Hits,int Health,uint8 Faults,
    const FTransform& Hull,const FTransform& Top,double Dt)
{
    const bool Wreck=!Health;
    const bool ShermanHull=Kind==Unit::Sherman;
    const bool Rebuild=State.Last!=Hits || State.Wreck!=Wreck;
    if (Rebuild)
    {
        State.Last=Hits;
        State.Wreck=Wreck;
        State.Heat=1.;
        State.SmokeTime=0.;
    }
    State.Heat=std::max(0.,State.Heat-Dt*.74);
    State.SmokeTime-=Dt;
    for (int I=0;I<2;++I)
    {
        auto*& Skin=State.Skin[I];
        const auto& Parent=I?Top:Hull;
        if (Rebuild)
        {
            // German wrecks have dedicated burnt models. Live vehicles keep
            // the original hull and a close-fitting scorch layer per part.
            const auto Burn=Wreck && !ShermanHull ? Art::DamageSkin{} : Art::Damage(Kind,Hits,I!=0,Wreck);
            if (!Skin && !Burn.surface.vertices.empty()) Skin=Procedural(Art::SurfaceType::Paint,false);
            if (Skin) DrawMesh(Skin,Burn.surface);
            State.Leaking[I]=Burn.breached;
            State.Vent[I]=Burn.vent;
        }
        if (!Skin) continue;
        if (!Skin->IsVisible()) Skin->SetVisibility(true);
        Skin->SetWorldTransform(Parent,false,nullptr,ETeleportType::TeleportPhysics);
        if (!Wreck && State.Leaking[I] && State.SmokeTime<=0. && State.Heat>0.)
        {
            const Vec P=Metres(Parent.TransformPosition(Cm(State.Vent[I])));
            Puff(P,{.28,.27,Seed.Range(1.6,3.9)},.21+.126*State.Heat,.98,0x372f27);
            Puff(P,{0.,0.,.061},.131+.11*State.Heat,.23,0xff6717,true);
        }
    }
    if (State.SmokeTime<=0.) State.SmokeTime=.067;
    if (FieldGun(Kind) || Wreck) return;
    const auto& Spec=Stats(Kind);
    const double Severity=1.-double(Health)/Spec.hp;
    const bool Engine=Faults&EngineFault;
    if (!Engine && !Hits.Pierced() && Severity<.43) return;
    const Vec P=Metres(Hull.TransformPosition(Cm({-.343*Spec.length,-.58,Spec.bodyHeight+.081})));
    if (Severity>.67 || Engine)
    {
        auto Leak=Art::Cookoff::Bed(CrewTime,1.,true);
        Leak.height*=.72;
        Leak.width*=.80;
        Leak.smoke=0.;
        FlameVolume({P,{0.,0.,1.}},Leak,CrewTime,FlameSource::Leak,136+int(Kind));
    }
    State.Drift-=Dt;
    if (State.Drift>0.) return;
    const double Density=Engine ? .86 : std::max(.27,Severity);
    State.Drift=Seed.Range(.113,.167)/(Density+.35);
    const auto Tint=Art::Mix(0x797972,0x21201d,Clamp(Density*1.21+Seed.Range(-.13,.13)));
    Puff(P,{.31,-.72,Seed.Range(2.1,3.2)+Density*4.8},(.43+Density*.71)*Seed.Range(.76,1.22),
        Seed.Range(1.65,2.41)+Density*1.3,Tint);
}

void Scene::HideRing(int Index)
{
    auto& R=Rings[Index];
    if (!R.Seat || !R.Seat->IsVisible()) return;
    R.Seat->SetVisibility(false);
    R.Basket->SetVisibility(false);
}

FTransform Scene::ReleaseTurret(int Index,Unit Kind,const Wear& Hits,const Field& Land,const FTransform& Mounted,TurretPath::Frame Mount)
{
    auto& Fire=Fires[Index];
    auto& Flight=Fire.flight;
    if (Fire.age>=0.) Flight.Prepare(Kind,Hits,Land,Mount,Fire.age);
    if (!Flight.Loose(Fire.age))
    {
        HideRing(Index);
        return Mounted;
    }
    const auto Frame=Flight.At(Fire.age);
    const FTransform Free(FRotationMatrix::MakeFromXZ(Axis(Frame.x),Axis(Frame.z)).ToQuat(),Cm(Frame.p));
    auto& R=Rings[Index];
    if (!R.Seat || R.Kind!=Kind)
    {
        if (!R.Seat)
        {
            R.Seat=Procedural(Art::SurfaceType::Paint,false);
            R.Basket=Procedural(Art::SurfaceType::Paint,false);
        }
        R.Kind=Kind;
        Art::Mesh Seat,Basket;
        Art::TurretFlight::BuildRings(Kind,Seat,Basket);
        DrawMesh(R.Seat,Seat);
        DrawMesh(R.Basket,Basket);
    }
    if (!Index) R.Seat->SetWorldTransform(Mounted);
    R.Basket->SetWorldTransform(Free);
    R.Seat->SetVisibility(true);
    R.Basket->SetVisibility(true);
    if (Flight.Landed(Fire.previous,Fire.age))
    {
        Random Dust{Flight.seed};
        for (int I=0;I<18;++I)
        {
            const Vec D=Direction(Dust.Range(-Pi,Pi));
            const Vec P=Land.Ground(Flight.strike+D*Dust.Range(.12,.93))+Vec{0,0,.075};
            const Vec V=D*Dust.Range(.96,3.47)+Vec{0,0,Dust.Range(.33,1.56)};
            if (I%3==0) ThrowEarth(P,V+Vec{0,0,Dust.Range(.48,1.44)},Dust.Range(.028,.089),.76);
            Puff(P,V,Dust.Range(.34,.91),Dust.Range(.54,1.44),Art::Tint(0x967d5a,Dust.Range(.69,1.08)),
                 false,false,Dust.Range(0.,.084),.77,2.59);
        }
    }
    return Free;
}

void Scene::Vent(int Index,Unit Kind,const FTransform& Hull,const FTransform& Top)
{
    auto& Fire=Fires[Index];
    if (Fire.age<0.) return;
    const auto Port=[](const FTransform& Frame,Vec P,Vec Axis)
    {
        return Art::Cookoff::Vent{Metres(Frame.TransformPosition(Cm(P))),
            Art::Unit(Metres(Frame.TransformVector(Cm(Axis))))};
    };
    const auto Roof=Fire.flight.Loose(Fire.age) ? Port(Top,{0.,0.,-.16},{.02,-.03,1.}) :
        Port(Top,Art::Cookoff::Roof(Kind),{-.075,.124,1.});
    const auto& Spec=Stats(Kind);
    const bool Torn=Kind==Unit::Sherman && StrikeFinish.Torn();
    const auto Seam=Torn ?
        Port(Hull,StrikeFinish.InQuarter({1.38,-.82,1.48}),StrikeFinish.InQuarter({.25,-.68,.81})) :
        Port(Top,{-.31,-.33*Spec.width,.048},{-.41,-1.,.42});
    const Vec Up{0.,0.,1.};
    if (Fire.age<.45)
    {
        const double T=Fire.age;
        const Art::Cookoff::Flow Flare{.69+2.61*Smooth(0.,.19,T),0.,
            .86+1.55*Smooth(0.,.105,T),1.-Smooth(.09,.45,T),0.,0.};
        const Vec Center=Metres(Hull.TransformPosition(Cm({-.41,0.,Spec.bodyHeight-.13})));
        FlameVolume({Center,Up},Flare,T,FlameSource::Flare,Index+93);
    }
    if (Fire.Active())
    {
        Fire.Place(Roof,Seam);
        if (Fire.flight.Loose(Fire.age))
        {
            const double Since=Fire.age-Art::TurretFlight::Release;
            auto Glow=Art::Cookoff::Bed(CrewTime,Since,true);
            Glow.height*=1.18;
            Glow.width*=1.29;
            Glow.heat*=1.-Smooth(3.8,5.1,Since);
            FlameVolume(Port(Top,{-.32,.16,-.31},{-.1,.34,1.}),Glow,CrewTime,FlameSource::Leak,Index+145);
        }
        FlameVolume({Roof.p,Art::Unit(Roof.axis+Up*.79)},Fire.Jet(false,Index),Fire.age,FlameSource::Roof,Index);
        FlameVolume({Seam.p,Art::Unit(Seam.axis+Up*.29)},Fire.Jet(true,Index),Fire.age,FlameSource::Seam,Index+29);
    }

    // Lower, lingering engine fire and a separate flame inside a torn deck.
    const double Y=Torn && !StrikeFinish.Front()?-.64*StrikeFinish.Side():-.46;
    const Vec Rear=Metres(Hull.TransformPosition(Cm({-.343*Spec.length,Y,Spec.bodyHeight+.032})));
    FlameVolume({Rear,Up},Art::Cookoff::Bed(CrewTime,Fire.age,false),CrewTime,FlameSource::Deck,Index+51);
    if (Torn)
    {
        const auto Hole=Port(Hull,StrikeFinish.InQuarter({1.455,-.884,1.226}),Up);
        FlameVolume(Hole,Art::Cookoff::Bed(CrewTime,Fire.age,true),CrewTime,FlameSource::Leak,78);
    }
}

void Scene::InsideFire(const Chassis& Hull)
{
    Firelight->SetWorldLocation(Cm(Hull.Point(StrikeFinish.InQuarter({1.481,-.862,1.54}))));
    Firelight->SetIntensity(float(2430.+std::sin(CrewTime*14.2)*385.+std::sin(CrewTime*32.8)*263.));
}

void Scene::Opposition(const Field& Land, const Battle& War, const Sherman& Tank, bool ObserverView, double Dt,
    int Operator,int Gun,const Ambush::State* Raid)
{
    const auto& H=Tank.hull;
    const FTransform Hull=Transform({H.position,H.yaw,H.pitch.value,H.roll.value});
    const FTransform BearingPose=Transform({{RingX,0,TurretBase},Tank.gun.bearing});
    const FTransform Mounted=BearingPose*Hull;
    BrokenSide=(War.damage&TrackFault) ? War.wear.TrackSide() : 0;
    ShowWreck(!War.health,Art::BlastArmor::From(War.wear,!War.health,Tank.gun.bearing));
    if (BurntOut && !BrokenSide && StrikeFinish.Bent()) BrokenSide=StrikeFinish.Side();
    ActiveBurners=0;
    CrewTime+=Dt;
    const auto Timer=[&](int Index)
    {
        return Live || War.Finished() ? -1 : War.wrecks[Index].ticks;
    };
    Fires[0].Advance(BurntOut,Dt,Timer(0));
    const FTransform Top=ReleaseTurret(0,Unit::Sherman,War.wear,Land,Mounted,TurretPath::Mount(Tank));
    const bool Detached=Fires[0].flight.Loose(Fires[0].age);
    const FTransform Ring=Detached?Top.GetRelativeTransform(Hull):BearingPose;
    TurretShift=Detached?BearingPose.Inverse()*Ring:FTransform::Identity;
    Armor(Damage[0],Unit::Sherman,War.wear,War.health,War.damage,Hull,Top,Dt);
    Vent(0,Unit::Sherman,Hull,Mounted);
    // The hinged door is mounted on the turret. Look through the glass
    // without drawing the observer's own face or visor in front of the lens.
    // The driver pivots with the hull. Both turret doors follow the ring.
    const double PatrolLift=War.mechanic?Clamp((DoorSeconds-std::abs(War.door))/Ambush::LidSeconds):0.;
    const double Front=Raid?Raid->lids[0].lift:PatrolLift;
    const double Rear=Raid?Raid->lids[1].lift:0.;
    CrewLids[0]->UpdateInstanceTransform(0,Transform({{1.646,-.563-.337,1.797},0.,0.,-Smooth(0.,1.,Front)*2.13}),false,true,true);
    const double GunnerAngle=std::max(Smooth(0.,1.,Rear)*2.04,Fires[0].Hatch());
    CrewLids[1]->UpdateInstanceTransform(0,Transform({{-.034,-.477-.324,.973},0.,0.,-GunnerAngle})*Ring,false,true,true);
    // The driver's separate lid is lost with the front-left roof plate.
    CrewLids[0]->SetVisibility(!(StrikeFinish.Torn() && StrikeFinish.Front() && StrikeFinish.Side()<0));
    CrewLids[1]->SetVisibility(true);
    const double Lift=Raid?std::max(Raid->lids[2].lift,War.hatch):War.hatch;
    const double Swing=Smooth(0.,1.,Lift)*3.018;
    const FTransform Hinge=Transform({{-.331,.749,CupolaHinge},0.,0.,Swing})*Ring;
    HatchStains->SetWorldTransform(Top);
    Lid->UpdateInstanceTransform(0,Hinge,false,true,true);
    Lid->SetVisibility(!ObserverView || War.Outside());
    if (StrikeFinish.Torn()) InsideFire(H);
    const double Amount=War.mg.Raised();
    const double Traverse=Tank.gun.bearing+Amount*Wrap(War.mg.bearing-Tank.gun.bearing);
    const double Pitch=Amount*War.mg.elevation;
    const Vec Centre=Vec{RingX,0.,CupolaHeight}+Direction(Tank.gun.bearing)*CupolaPivot.x+
        Direction(Tank.gun.bearing).Right()*CupolaPivot.y;
    const FTransform Seat=Transform({Centre,Traverse})*TurretShift;
    const Vec Mount=Art::Human::Cradle(Amount,Pitch,0.).p;
    const Vec GunPosition=Art::Human::Cradle(Amount,Pitch,RoofRecoil).p;
    Pedestal->UpdateInstanceTransform(0,Transform({Mount})*Seat,false,true,true);
    Receiver->UpdateInstanceTransform(0,Transform({GunPosition,0.,Pitch})*Seat,false,true,true);
    // The first-person station has its own protected view through the blocks.
    Receiver->SetVisibility(!ObserverView || War.Outside());
    Pedestal->SetVisibility(!ObserverView || War.Outside());
    const bool Up=War.commanderAlive && War.hatch>.31 && !ObserverView;
    const bool Down=!War.commanderAlive && War.hatch>.57 && FallStyle!=RocketStrike;
    const bool Skinned=HasUniforms();
    if (Down) Collapse=std::max(0.,Collapse)+Dt;
    else Collapse=-1.;
    if (War.commanderAlive && !CommanderWasAlive) { HatchFall=0; FallStyle=0; }
    CommanderWasAlive=War.commanderAlive;
    if (Up || Down)
    {
        const auto Pose=Art::Human::Commander(War.hatch,Amount,Pitch,RoofRecoil,CrewTime,Collapse,FallStyle);
        if (Down) HatchEyes=FTransform(FRotationMatrix::MakeFromXZ(Axis(Pose.head.r.x),Axis(Pose.head.r.z)).ToQuat(),
            Cm(Pose.Eyes()))*Seat*Hull;
        if (Skinned && !ObserverView) Dress(Station,Pose,Seat*Hull);
        else Station.Hide();
    }
    else Station.Hide();
    RoofRecoil=std::max(0.,RoofRecoil-Dt*.28);
    Lookout->SetVisibility(Up && !Skinned);
    if (Up && !Skinned)
    {
        const Vec Eyes=H.Inverse(War.CommanderEye(Tank)-H.position);
        Lookout->UpdateInstanceTransform(0,Transform({Eyes-Vec{0,0,.598},Traverse})*TurretShift,false,true,true);
    }
    if (Down && !Skinned)
    {
        if (!FallenLookout) FallenLookout=Procedural(Art::SurfaceType::Paint,false);
        if (Collapse<1.04+Dt) DrawMesh(FallenLookout,Art::FallenObserver(Collapse,FallStyle));
        const Vec Pivot{CupolaPivot.x,CupolaPivot.y,CupolaHeight-TurretBase-.028};
        FallenLookout->SetWorldTransform(Transform({Pivot})*Top);
    }
    if (FallenLookout) FallenLookout->SetVisibility(Down && !ObserverView && !Skinned);
    const bool Fix=War.mechanic && Operator!=-2;
    if (Fix && Skinned)
    {
        const double D=Smooth(0.,DoorSeconds,std::abs(War.door));
        Enemy Man;
        Man.kind=Unit::Rocket;
        Man.working=Man.player=Man.tanker=true;
        Man.p=War.servicePoint*(1.-D)+H.Point({1.62,-.56,1.56})*D+Vec{0.,0.,1.09*std::sin(D*Pi)};
        Man.aim=H.yaw-War.mechanic*Pi*.5;
        Mechanic.Motion.Advance(Man,nullptr,Man.p,0,Dt);
        Dress(Mechanic,Art::Human::Infantry(Man,0,nullptr,Mechanic.Motion),Transform({Man.p,Man.aim}));
    }
    else if (Fix)
    {
        if (!Repairman)
        {
            Repairman=Procedural(Art::SurfaceType::Paint,false);
            auto Mesh=Art::TankerPart(Art::Layer::Mechanic);
            const auto Leg=Art::EnemyShape(Unit::Rocket,Art::Layer::Leg);
            for (double S:{-1.,1.}) Mesh.Append(Leg,{0.,S*.115,0.},S*.34,.59);
            DrawMesh(Repairman,Mesh);
        }
        const double D=Smooth(0.,DoorSeconds,std::abs(War.door));
        const Vec Pos=War.servicePoint*(1.-D)+H.Point({1.62,-.56,1.56})*D;
        Repairman->SetWorldTransform(Transform({Pos+Vec{0.,0.,.503+1.09*std::sin(D*Pi)},
            H.yaw-War.mechanic*Pi*.5,-.217+.075*std::sin(War.repair*8.16)}));
    }
    else Mechanic.Hide();
    if (Repairman) Repairman->SetVisibility(Fix && !Skinned);
    if (Tank.gun.inFlight) Shots[0].Visit(Tank.gun.projectile);
    bool UpdateFallen=LastEyeLoss!=EyeLoss;
    LastEyeLoss=EyeLoss;
    if (!War.DriverLost()) DriverFall=0;
    else if (!DriverFall)
    {
        DriverFall=FallenCrew.Num()+1;
        FallenCrew.AddDefaulted_GetRef().Start(War.driverLoss,813u,&Land,Art::Layer::Mechanic);
        UpdateFallen=true;
    }
    for (int Id=0; Id<MaxEnemies; ++Id)
    {
        Defender& D=Opponents[Id];
        const Enemy& E=War.units[Id];
        if (E.inFlight) Shots[Id+1].Visit(E.projectile);
        if (Id<War.count && !E.Tank()) for (int I=0;I<2;++I)
        {
            auto Loss=E.fallen[I];
            if (Loss.cause==Fall::None || FallenSlots[Id][I]) continue;
            FallenSlots[Id][I]=FallenCrew.Num()+1;
            const auto Kit=!E.tanker?Art::Layer::Count:(E.working || (D.Last.tanker && D.Last.working))?
                Art::Layer::Mechanic:E.captain?Art::Layer::Captain:Art::Layer::Tanker;
            // The actor still records deck/jump height. The compact fall
            // record only stores horizontal coordinates.
            const bool Elevated=Raid && E.player && Id<Ambush::Capacity &&
                Raid->feet[Id].support!=Ambush::Support::Ground;
            if (Elevated) Loss.p.z=E.p.z;
            // Replicated falls also cover the machine guns and shell blasts.
            // Don't replay an old burst when joining a match in progress.
            if (Loss.age<.35 && Loss.cause!=Fall::Crushed)
            {
                const Vec Base=Elevated?Loss.p:Land.Ground(Loss.p);
                const double HeightAtHit=E.prone?.31:Loss.crouching?.76:1.24;
                Blood.Spray(Base+Vec{0.,0.,HeightAtHit},Loss.impulse,Loss.cause==Fall::Blast,uint32(Id*137+I*26+747));
            }
            FallenCrew.AddDefaulted_GetRef().Start(Loss,uint32(Id*137+I+271),&Land,Kit,
                Elevated?Art::Fallen::Origin::Elevated:Art::Fallen::Origin::Ground,E.prone);
            UpdateFallen=true;
        }
        const Vec Sight=Live ? Live->Focus : Operator>=0 ? War.units[Operator].p : Tank.hull.position;
        const bool Visible=Id<War.count && Id!=Operator && Id!=Gun && (E.p-Sight).FlatSq()<Square(158.);
        // Drive third-person poses from the same replicated actors as the
        // local game. Clear a pooled figure when its seat or life changes.
        if (Skinned) for (int I=0;I<2;++I)
        {
            auto& Soldier=Troops[Id][I];
            const bool Present=E.kind==Unit::Rocket ? (E.members&(1<<I))!=0 :
                FieldGun(E.kind) && E.members && E.fallen[I].cause==Fall::None;
            if (!Visible || !E.Up() || !Present)
            {
                Soldier.Hide();
                continue;
            }
            const auto* Foot=Raid && E.player && Id<Ambush::Capacity ? &Raid->feet[Id] : nullptr;
            const Vec Base=E.Soldier(I);
            Soldier.Motion.Advance(E,Foot,Base,Id*2+I,Dt,&Land);
            Dress(Soldier,Art::Human::Infantry(E,I,Foot,Soldier.Motion),Transform({Base,E.aim}));
        }
        // A single world can now run both mission sets. The same index can
        // refer to a Panzer, a soldier or a field gun in the next match.
        if (D.Built && D.Last.kind!=E.kind && Id<War.count)
        {
            for (auto* Component:D.Pieces) if (Component) Component->DestroyComponent();
            D=Defender{};
        }
        auto& Fire=Fires[Id+1];
        if (Id<War.count && E.Tank())
            Fire.Advance(!E.Up(),Visible?Dt:Art::Cookoff::Duration,Timer(Id+1));
        else if (Fire.age>=0. || Fire.primed) Fire={};
        if (!Visible || !E.Tank()) HideRing(Id+1);
        if (!Visible)
        {
            if (D.Visible)
            {
                for (auto* Mesh : D.Pieces) if (Mesh) Mesh->SetVisibility(false);
                for (auto* Skin:Damage[Id+1].Skin) if (Skin) Skin->SetVisibility(false);
            }
            D.Visible=false;
            continue;
        }
        if (!D.Built)
        {
            if (!Skinned || E.kind!=Unit::Rocket) for (int I=0; I<Art::EnemyParts; ++I)
                D.Pieces[I]=Batch(Art::EnemyShape(E.kind,Art::Layer(I)),Art::SurfaceType::Paint,false,164.);
            D.Built=true;
        }
        if (!D.Visible)
            for (auto* Mesh : D.Pieces) if (Mesh) Mesh->SetVisibility(true);
        const bool Burning=E.kind!=Unit::Rocket && !E.Up();
        const bool Abandoned=FieldGun(E.kind) && E.fallen[0].cause==Fall::Shot &&
            E.fallen[1].cause==Fall::Shot && !E.wear.count;
        if (Burning && FieldGun(E.kind) && !Abandoned)
        {
            // Only the carriage burns on a destroyed field gun. No hatch
            // jet, secondary charge or engine light on an emplacement.
            const Vec P=E.p-Direction(E.yaw)*(Stats(E.kind).length*.34)+Vec{0.,0.,.83};
            auto Coals=Art::Cookoff::Bed(CrewTime,1.,true);
            Coals.smoke=4.2;
            FlameVolume({P,{0.,0.,1.}},Coals,CrewTime,FlameSource::Leak,194+Id);
        }
        if (std::abs(E.drive)>1.4 && E.Tank() && Seed.Unit()<Dt*6.)
            Puff(E.p+Direction(E.yaw)*(E.drive>0.?2.6:-2.6)+Vec{0,0,.32},
                 {0.,.16,.52},.821,.72,0x96785a);
        const Enemy& Last=D.Last;
        const auto Held=Raid && Id<Ambush::DefenderCount && Raid->feet[Id].gun<0 ?
            Raid->feet[Id].kit : Ambush::Kit::Rifle;
        const bool BaseChanged=!D.Visible || E.hp!=Last.hp || E.members!=Last.members || E.damage!=Last.damage || E.wear!=Last.wear || E.travelled!=Last.travelled ||
            (E.p-Last.p).Length()>.003 || Last.yaw!=E.yaw || E.intent!=Last.intent;
        const bool Changed=BaseChanged || Held!=D.Held || Last.aim!=E.aim || Last.elevation!=E.elevation || Last.recoil!=E.recoil ||
            Last.rifle!=E.rifle || Last.prone!=E.prone || Last.lean!=E.lean || Last.working!=E.working;
        if (Changed)
        {
            Art::Assemble(E,D.Rig,!Skinned);
            D.Held=Held;
            const bool Glasses=Held==Ambush::Kit::Glasses;
            if (!Skinned && (Glasses || Held==Ambush::Kit::MP40))
            {
                using L=Art::Layer;
                D.Rig[int(L::Loader)].swap(D.Rig[int(Glasses?L::Binoculars:L::Scout)]);
                D.Rig[int(L::ProneRifle)].swap(D.Rig[int(Glasses?L::ProneBinoculars:L::ProneScout)]);
            }
        }
        FTransform Thrown=FTransform::Identity;
        const bool WasLoose=D.Loose;
        D.Loose=false;
        if (E.kind!=Unit::Rocket)
        {
            const auto Base=Burning ? Art::Layer::BurntHull : Art::Layer::Hull;
            const auto Head=Burning ? Art::Layer::BurntTurret : Art::Layer::Turret;
            const auto RootPose=Transform(D.Rig[int(Base)].front());
            const auto Attached=Transform(D.Rig[int(Head)].front());
            const auto TurretPose=E.Tank()?ReleaseTurret(Id+1,E.kind,E.wear,Land,Attached,TurretPath::Mount(E)):Attached;
            D.Loose=Fire.flight.Loose(Fire.age);
            if (D.Loose)
            {
                Thrown=TurretPose;
                Rings[Id+1].Seat->SetWorldTransform(Transform({{0,0,Stats(E.kind).bodyHeight}})*RootPose);
            }
            Armor(Damage[Id+1],E.kind,E.wear,E.hp,E.damage,RootPose,TurretPose,Dt);
            if (E.Tank())
            {
                Vent(Id+1,E.kind,RootPose,Attached);
                auto* CoverPlate=D.Pieces[int(Art::Layer::BurntLid)];
                if (!Burning)
                {
                    if (CoverPlate->IsVisible()) CoverPlate->SetVisibility(false);
                }
                else if (Changed || D.Loose || WasLoose || Fire.Hatch()!=Art::Cookoff::HatchAt(Fire.previous))
                {
                    const auto HingePoint=Art::Cookoff::Roof(E.kind)+Vec{0.,-.3,.016};
                    const auto Plate=Transform({HingePoint,0.,0.,-Fire.Hatch()})*TurretPose;
                    if (!CoverPlate->GetInstanceCount()) CoverPlate->AddInstance(Plate);
                    else CoverPlate->UpdateInstanceTransform(0,Plate,false,true,true);
                    CoverPlate->SetVisibility(true);
                }
            }
        }
        if (!Changed && !WasLoose && !D.Loose) continue;
        TArray<FTransform,TInlineAllocator<212>> Poses;
        for (int I=0; I<Art::EnemyParts; ++I)
        {
            auto* Component=D.Pieces[I];
            if (!Component || I==int(Art::Layer::BurntLid)) continue;
            if (!BaseChanged && (I==int(Art::Layer::Disc) || I==int(Art::Layer::Hull) || I==int(Art::Layer::Link))) continue;
            const bool Moves=I==int(Art::Layer::BurntTurret) || I==int(Art::Layer::BurntBarrel);
            if (!Changed && !Moves) continue;
            Poses.Reset();
            if (D.Loose && Moves)
            {
                // Use the same local trunnion as the moving contact mesh.
                const auto& Spec=Stats(E.kind);
                const bool Tube=I==int(Art::Layer::BurntBarrel);
                Poses.Add(Tube?Transform({{1.03,0.,.42*(Spec.height-Spec.bodyHeight)},0.,-.005})*Thrown:Thrown);
            }
            else for (const auto& Item : D.Rig[I]) Poses.Add(Transform(Item));
            if (Component->GetInstanceCount()!=Poses.Num())
            {
                Component->ClearInstances();
                if (!Poses.IsEmpty()) Component->AddInstances(TArray<FTransform>(Poses),false,false,false);
            }
            else if (!Poses.IsEmpty()) Component->BatchUpdateInstancesTransforms(0,MakeArrayView(Poses),false,true,true);
        }
        D.Last=E;
        D.Visible=true;
    }
    for (int32 I=0;I<FallenCrew.Num();++I)
    {
        auto& Person=FallenCrew[I];
        const bool Changed=Person.Advance(Dt,Land.crater);
        UpdateFallen|=Changed;
        if (Skinned)
        {
            if (I>=FallenViews.Num()) FallenViews.AddDefaulted();
            if (I==EyeLoss) FallenViews[I].Hide();
            else if (Changed || !FallenViews[I].Shown)
                Dress(FallenViews[I],Person.BodyPose(),FTransform(Cm(Person.Location())),Person.Fragmented());
        }
    }
    if (Blood.Advance(Dt,Land.crater)) DrawMesh(SoilStains,Blood.Ground());
    if (UpdateFallen)
    {
        Art::Mesh Remains;
        for (int32 I=0;I<FallenCrew.Num();++I)
        {
            const auto& Person=FallenCrew[I];
            if (Skinned || I==EyeLoss) Person.DrawGround(Remains);
            else Person.Draw(Remains);
        }
        DrawMesh(FallenMesh,Remains);
    }
}
}
