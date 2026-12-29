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
        if (State.Leaking[I] && State.SmokeTime<=0. && State.Heat>0.)
        {
            const Vec P=Metres(Parent.TransformPosition(Cm(State.Vent[I])));
            Puff(P,{.28,.27,Seed.Range(1.6,3.9)},.21+.126*State.Heat,.98,0x372f27);
            Puff(P,{0.,0.,.061},.131+.11*State.Heat,.23,0xff6717,true);
        }
    }
    if (State.SmokeTime<=0.) State.SmokeTime=.067;
    if (FieldGun(Kind) || (Wreck && !ShermanHull)) return;
    const auto& Spec=Stats(Kind);
    const double Severity=1.-double(Health)/Spec.hp;
    const bool Engine=Faults&EngineFault;
    if (!Wreck && !Engine && !Hits.Pierced() && Severity<.43) return;
    State.Drift-=Dt;
    if (State.Drift>0.) return;
    const double Density=Engine ? .86 : std::max(.27,Severity);
    State.Drift=Seed.Range(.113,.167)/(Density+.35);
    // A rear strike has torn away part of the engine deck. Vent the
    // large plume through the remaining grille, clear of the open bay.
    const bool SplitRear=ShermanHull && Wreck && StrikeFinish.Torn() && !StrikeFinish.Front();
    const double VentY=SplitRear ? -.64*StrikeFinish.Side() : -.58;
    const Vec P=Metres(Hull.TransformPosition(Cm({-.343*Spec.length,VentY,Spec.bodyHeight+.081})));
    const auto Tint=Art::Mix(0x797972,0x21201d,Clamp(Density*1.21+Seed.Range(-.13,.13)));
    Puff(P,{.31,-.72,Seed.Range(2.1,3.2)+Density*4.8},(.43+Density*.71)*Seed.Range(.76,1.22),
        Seed.Range(1.65,2.41)+Density*1.3,Tint);
    if (Wreck || Severity>.67 || Engine)
        Puff(P+Vec{0,0,.06},{0.,-.25,1.5},Wreck?(SplitRear?.73:.99):Seed.Range(.21,.44),.48,0xff6812,true);
}

void Scene::InsideFire(const Chassis& Hull,double Dt)
{
    const auto Point=[&](Vec P){ return Hull.Point(StrikeFinish.InQuarter(P)); };
    Firelight->SetWorldLocation(Cm(Point({1.481,-.862,1.396})));
    Firelight->SetIntensity(float(188.+std::sin(CrewTime*14.2)*29.+std::sin(CrewTime*32.8)*21.));
    EmberTime-=Dt;
    if (EmberTime>0.) return;
    EmberTime=.095;
    const Vec Ember=Point({1.43+.236*std::sin(9.*CrewTime),-.935,1.22+.055*std::sin(18.*CrewTime)});
    Puff(Ember,{.025,-.01,.298},.146,.395,0xff5714,true);
    Puff(Ember+Hull.Local(StrikeFinish.InQuarter({-.26,0.,.011})),{-.019,-.1,.471},.063,.44,0xff9318,true);
    if (Seed.Unit()<.34) Puff(Ember+Vec{0,0,.16},{-.52,-.17,1.19},.249,1.025,0x35312c);
}

void Scene::Opposition(const Field& Land, const Battle& War, const Sherman& Tank, bool ObserverView, double Dt,
    int Operator,int Gun,const Ambush::State* Raid)
{
    const auto& H=Tank.hull;
    const FTransform Hull=Transform({H.position,H.yaw,H.pitch.value,H.roll.value});
    const FTransform Top=Transform({{RingX,0,TurretBase},Tank.gun.bearing})*Hull;
    BrokenSide=(War.damage&TrackFault) ? War.wear.TrackSide() : 0;
    ShowWreck(!War.health,Art::BlastArmor::From(War.wear,!War.health,Tank.gun.bearing));
    if (BurntOut && !BrokenSide && StrikeFinish.Bent()) BrokenSide=StrikeFinish.Side();
    Armor(Damage[0],Unit::Sherman,War.wear,War.health,War.damage,Hull,Top,Dt);
    if (Afterblast>0. && (Afterblast-=Dt)<=0.)
    {
        const Vec Deck=H.Point({-1.63,0.,1.79});
        Light->SetWorldLocation(Cm(Deck));
        FlashTime=.204;
        Scatter(Deck,H.yaw+Pi,Burst::Armor,true);
        for (int I=0; I<18; ++I)
        {
            const Vec Rise=Direction(Seed.Range(-Pi,Pi),Seed.Range(.76,1.54))*Seed.Range(3.,8.6);
            Puff(Deck,Rise,Seed.Range(1.1,2.76),Seed.Range(.23,.68),I%2?0xff7517:0xffdc4d,true);
            Puff(Deck,Rise*.64,Seed.Range(1.35,2.6),Seed.Range(1.3,3.16),0x272521);
        }
    }
    // The hinged door is mounted on the turret. Look through the glass
    // without drawing the observer's own face or visor in front of the lens.
    const FTransform Ring=Transform({{RingX,0,TurretBase},Tank.gun.bearing});
    // The driver pivots with the hull. Both turret doors follow the ring.
    const double PatrolLift=War.mechanic?Clamp((DoorSeconds-std::abs(War.door))/Ambush::LidSeconds):0.;
    const double Front=Raid?Raid->lids[0].lift:PatrolLift;
    const double Rear=Raid?Raid->lids[1].lift:0.;
    CrewLids[0]->UpdateInstanceTransform(0,Transform({{1.646,-.563-.337,1.797},0.,0.,-Smooth(0.,1.,Front)*2.13}),false,true,true);
    CrewLids[1]->UpdateInstanceTransform(0,Transform({{-.034,-.477-.324,.973},0.,0.,-Smooth(0.,1.,Rear)*2.04})*Ring,false,true,true);
    // The driver's separate lid is lost with the front-left roof plate.
    CrewLids[0]->SetVisibility(!(StrikeFinish.Torn() && StrikeFinish.Front() && StrikeFinish.Side()<0));
    CrewLids[1]->SetVisibility(true);
    const double Lift=Raid?std::max(Raid->lids[2].lift,War.hatch):War.hatch;
    const double Swing=Smooth(0.,1.,Lift)*3.018;
    const FTransform Hinge=Transform({{-.331,.749,CupolaHinge},0.,0.,Swing})*Ring;
    HatchStains->SetWorldTransform(Top);
    Lid->UpdateInstanceTransform(0,Hinge,false,true,true);
    Lid->SetVisibility(!ObserverView || War.Outside());
    CrewTime+=Dt;
    if (StrikeFinish.Torn()) InsideFire(H,Dt);
    const double Amount=War.mg.Raised();
    const double Traverse=Tank.gun.bearing+Amount*Wrap(War.mg.bearing-Tank.gun.bearing);
    const double Pitch=Amount*War.mg.elevation;
    const Vec Centre=Vec{RingX,0.,CupolaHeight}+Direction(Tank.gun.bearing)*CupolaPivot.x+
        Direction(Tank.gun.bearing).Right()*CupolaPivot.y;
    const FTransform Seat=Transform({Centre,Traverse});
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
        Lookout->UpdateInstanceTransform(0,Transform({Eyes-Vec{0,0,.598},Traverse}),false,true,true);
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
        if (Burning && !Abandoned && (D.Embers-=Dt)<0.)
        {
            D.Embers=Seed.Range(.095,.155);
            const auto& Spec=Stats(E.kind);
            const Vec P=E.p-Direction(E.yaw)*(Spec.length*.34)
                +Vec{0.,0.,FieldGun(E.kind) ? .83 : Spec.bodyHeight+.21};
            Puff(P,{.22,.46,Seed.Range(4.8,7.4)},Seed.Range(1.2,1.82),Seed.Range(2.6,4.8),
                Seed.Unit()>.5?0x252522:0x403934);
            Puff(P+Vec{Seed.Range(-.21,.21),Seed.Range(-.21,.21),.092},{.09,.17,Seed.Range(1.4,3.3)},
                Seed.Range(.86,1.46),Seed.Range(.35,.72),Seed.Unit()>.4?0xff6412:0xffb028,true);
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
        if (E.kind!=Unit::Rocket)
        {
            const auto Base=Burning ? Art::Layer::BurntHull : Art::Layer::Hull;
            const auto Head=Burning ? Art::Layer::BurntTurret : Art::Layer::Turret;
            Armor(Damage[Id+1],E.kind,E.wear,E.hp,E.damage,Transform(D.Rig[int(Base)].front()),
                Transform(D.Rig[int(Head)].front()),Dt);
        }
        if (!Changed) continue;
        TArray<FTransform,TInlineAllocator<212>> Poses;
        for (int I=0; I<Art::EnemyParts; ++I)
        {
            auto* Component=D.Pieces[I];
            if (!Component) continue;
            if (!BaseChanged && (I==int(Art::Layer::Disc) || I==int(Art::Layer::Hull) || I==int(Art::Layer::Link))) continue;
            Poses.Reset();
            for (const auto& Item : D.Rig[I]) Poses.Add(Transform(Item));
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
