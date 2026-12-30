#include "PatrolRuntime.h"
#include "PatrolMode.h"
#include "PatrolLayout.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "IPAddress.h"
#include "SocketSubsystem.h"
#include "Engine/NetDriver.h"
#include "Materials/MaterialInstanceDynamic.h"

using namespace Patrol;

void FPatrolRuntime::Start()
{
    Land.Generate();
    Ambush::AddBarricades(Land);
    Tank.Place();
    Scenery.Start(Land,Tank);
    if (auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Patrol/M_Suppression.M_Suppression")))
    {
        StressLens=UMaterialInstanceDynamic::Create(Material,&Owner);
        Owner.Resources.Add(StressLens);
    }
    Sound.Start(Owner);
    auto* GI=Owner.GetGameInstance<UPatrolInstance>();
    Muted=GI->Silent;
    const bool Automated=FParse::Param(FCommandLine::Get(),TEXT("unattended")) &&
        FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"));
    Checking=(AdminBuild || Automated) && FParse::Param(FCommandLine::Get(),TEXT("PatrolCheck"));
    CombatChecking=(AdminBuild || Automated) && FParse::Param(FCommandLine::Get(),TEXT("PatrolBattleCheck"));
    if (Automated) FParse::Value(FCommandLine::Get(),TEXT("PatrolCrewCheck="),TestRole);
    if (Automated && FString(FCommandLine::Get()).Contains(TEXT("-MULTIHOME=127.0.0.1")))
    {
        int32 Requested=0;
        if (FParse::Value(FCommandLine::Get(),TEXT("PatrolLocalPort="),Requested) && Requested>=1024 && Requested<=65535)
            LocalPort=Requested;
        HostedChecking=FParse::Value(FCommandLine::Get(),TEXT("PatrolHostedCheck="),TestRole);
        AmbushChecking=FParse::Value(FCommandLine::Get(),TEXT("PatrolAmbushCheck="),TestRole);
    }
    TestStart=FPlatformTime::Seconds();
#if WITH_EDITOR
    Recording = FParse::Param(FCommandLine::Get(),TEXT("PatrolPreview"));
    if (Recording) { Play(Mission::Patrol); return; }
#endif
    if (Checking) { Play(Mission::Range); return; }
    Online=Owner.GetNetMode()==NM_Client || Owner.GetNetMode()==NM_ListenServer;
    Host=Owner.GetNetMode()==NM_ListenServer;
    GI->Dialing=false;
    if (Host)
    {
        if (GI->Code.IsEmpty()) GI->Code=FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(10).ToUpper();
        TArray<FString> LocalIPs;
        int32 Port=Owner.GetWorld()->URL.Port;
        if (auto* Driver=Owner.GetWorld()->GetNetDriver())
        {
            const TSharedPtr<const FInternetAddr> Local=Driver->GetLocalAddr();
            if (Local.IsValid() && Local->GetPort()>0) Port=Local->GetPort();
        }
        if (auto* Sockets=ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
        {
            TArray<TSharedPtr<FInternetAddr>> Addresses;
            Sockets->GetLocalAdapterAddresses(Addresses);
            for (const auto& IP : Addresses)
            {
                if (!IP.IsValid()) continue;
                const FString A=IP->ToString(false);
                if (A.Contains(TEXT(":")) || A.StartsWith(TEXT("127.")) || A.StartsWith(TEXT("169.254."))) continue;
                LocalIPs.AddUnique(A);
            }
        }
        if (LocalIPs.IsEmpty() || !TestRole.IsEmpty()) LocalIPs={FString(TEXT("127.0.0.1"))};
        for (const auto& Address : LocalIPs)
            Invites.Add(FString::Printf(TEXT("%s:%d#%s"),*Address,Port,*GI->Code));
        Invite=Invites[0];
        ApplyTeam(Owner.GetWorld()->GetAuthGameMode<APatrolMode>()->Team);
    }
    else
    {
        Open(Online ? EPanel::Pending : EPanel::Home);
        JoinText=GI->LastInvite;
        Reset();
        // A failed pending connection can trigger more than one map load.
        // Keep the reason across those loads until a new attempt or timeout.
        if (!GI->Failure.IsEmpty() && FPlatformTime::Seconds()-GI->FailureAt<12.) Report(GI->Failure);
    }
}

void FPatrolRuntime::Reset()
{
    Replay.Reset();
    Playback.Reset();
    Roam={};
    Landing={};
    Pressure=PreviousStress=Flinch=0.;
    FollowMan=FollowSlot=LossIndex=Scenery.EyeLoss=-1;
    LossActive=FastForward=false;
    War.Start(Land,Tank,Mission);
    Scenery.Reset(Land);
    Order = {};
    FootInput={};
    StanceEye=AimBlend=Stride=GaitPhase=StepsAt=KickTime=LostTime=TurnLag=LiftLag=0.;
    Footfalls=0;
    for (double& Distance:OtherSteps) Distance=0.;
    Exerted=Gripping=false;
    ServiceYaw=ServicePitch=ToolBeat=0.;
    Order.shell=Tank.gun.round;
    if (!War.Active())
    {
        Order.gunner = Tank.Lay(Land.objects[Land.targets.front()].base + Vec{0,0,1.895});
        Tank.gun.bearing = Order.gunner.bearing;
        Tank.gun.elevation = Order.gunner.elevation;
    }
    Inputs.Reset(Tank);
    Danger=DeathTime=Linger=0.;
    Observed=-1;
    Chart=false;
    Boom = BoomDemand = DefaultBoom;
    Orbit = -.221;
    Incline = DefaultIncline;
    Heading = Clock = Accumulator = Shake = Flash = 0.;
    View(EPatrolView::Overhead);
    Paused = Won = HideUI = false;
    Menu = 0;
    NoticeTime = 0.;
    Sound.Reset();
    Sound.Mute(Muted);
    Camera(0.);
    TraceSight();
    Scenery.Update(Land,Tank,Patrol::View::Metres(Lens.Location),true,.17);
}

void FPatrolRuntime::Stop()
{
    HangUp();
    Sound.Stop();
}

void FPatrolRuntime::Notice(const FString& Text, float Duration)
{
    Message = Text;
    NoticeTime = Duration;
}

void FPatrolRuntime::View(EPatrolView NewMode)
{
    if (!Ambushing && NewMode==EPatrolView::Driver && War.DriverLost()) NewMode=EPatrolView::Gunner;
    if (NewMode==EPatrolView::Commander && !War.commanderAlive)
        NewMode=Can(Seat::Driver) && !Can(Seat::Gunner) ? EPatrolView::Driver : EPatrolView::Gunner;
    if (!Ambushing && AtRoof() && NewMode!=Mode && Page==EPanel::Game &&
        (War.hatchOpen || (Online && !LocalAuthority() && HasFrame))) Submit(Action::Hatch,{-1.});
    Mode = NewMode;
    ShiftLeft=0.;
    TraverseKeys=ElevationKeys={};
    MountYaw=MountPitch={};
    BowTarget={};
    BowGuide=0.;
    Order.spotter.fire=Order.bow=Order.coax=false;
    Glance = GlanceUp = 0.;
    Zoom = 1.;
    Pointing = false;
    Pointer = {.5,.31};
    Heading = Tank.hull.yaw;
    Order.gunner.bearing = Tank.gun.bearing;
    Order.gunner.elevation = Tank.gun.elevation;
    if (Mode==EPatrolView::Commander)
    {
        Glance=Tank.gun.bearing;
        GlanceUp=Tank.gun.elevation-.012;
        Zoom=1.;
    }
}

void FPatrolRuntime::Input(APlayerController& PC,double Dt)
{
    const auto Tap = [&](FKey Key) { return PC.WasInputKeyJustPressed(Key); };
    const auto Held = [&](FKey Key) { return PC.IsInputKeyDown(Key); };
    const auto Axis = [&](FKey Positive,FKey Negative) { return double(Held(Positive))-double(Held(Negative)); };
    Order.spotter.fire=Order.bow=Order.coax=Order.aid=false;
    if (Tap(EKeys::M))
    {
        Muted = !Muted;
        Sound.Mute(Muted||Paused||SilentCasualty());
        Notice(Muted?TEXT("Sound off"):TEXT("Sound on"));
    }
    if (Tap(EKeys::Escape) || Tap(EKeys::H) || Tap(EKeys::P))
    {
        Paused = !Paused;
        TraverseKeys=ElevationKeys={};
        MountYaw=MountPitch={};
        Menu = 0;
        Sound.Mute(Muted||Paused||SilentCasualty());
        Order.gunner.fire = Order.repair = false;
        Order.driver={0.,0.,true};
        FootInput={0.,0.,FootInput.yaw,FootInput.pitch};
        MenuPointer={-1.,-1.};
        return;
    }
    if (Paused)
    {
        const bool Clicking = Tap(EKeys::LeftMouseButton);
        FVector2D Cursor=FVector2D::ZeroVector;
        const bool Inside = !Checking && PC.GetMousePosition(Cursor.X,Cursor.Y);
        const int32 Hover = Inside ? Layout::ButtonAt(Cursor,Width,Height) : INDEX_NONE;
        if (Hover!=INDEX_NONE && (Clicking || Cursor!=MenuPointer)) Menu = Hover;
        if (Inside) MenuPointer = Cursor;
        if (Tap(EKeys::Up)||Tap(EKeys::Left)||Tap(EKeys::W)||Tap(EKeys::A)) Menu = (Menu+2)%3;
        if (Tap(EKeys::Down)||Tap(EKeys::Right)||Tap(EKeys::S)||Tap(EKeys::D)) Menu = (Menu+1)%3;
        if (Tap(EKeys::Enter)||Tap(EKeys::SpaceBar)||(Clicking && Hover!=INDEX_NONE))
        {
            if (Menu == 2) GoHome(PC);
            else if (Menu == 1)
            {
                if (Drill) StartPractice(true);
                else if (Ambushing) { Paused=false; Sound.Mute(Muted||SilentCasualty()); if (!Out()) Chart=!Chart; }
                else if (Host) Submit(Action::Lobby);
                else if (Online) { Paused=false; Sound.Mute(Muted); Chart=!Chart; }
                else Reset();
            }
            else { Paused=false; Sound.Mute(Muted||SilentCasualty()); }
        }
        return;
    }

    if (Ambushing && AmbushInput(PC,Dt)) return;
    if (Shifting())
    {
        ShiftLeft=std::max(0.,ShiftLeft-Dt);
        return;
    }
    if (!Ambushing && Can(Seat::Driver) && (War.mechanic || (War.damage&TrackFault)))
    {
        const bool Exit=Tap(EKeys::Y);
        if (Exit || (Servicing() && Tap(EKeys::Two)))
        {
            if (!Servicing() && std::abs(Tank.hull.speed)>.12) Notice(TEXT("Stop the Sherman before climbing out"));
            else
            {
                ServiceYaw=ServicePitch=0.;
                Submit(Action::Dismount);
                Order.driver={0.,0.,true};
                Order.gunner.fire=Order.repair=false;
            }
            return;
        }
        if (Servicing())
        {
            double X=0.,Y=0.;
            PC.GetInputMouseDelta(X,Y);
            ServiceYaw=Wrap(ServiceYaw+X*.00218);
            ServicePitch=Clamp(ServicePitch+Y*.00218,-.84,1.48);
            Order.driver={0.,0.,true};
            Order.gunner={Tank.gun.bearing,Tank.gun.elevation};
            Order.repair=Held(EKeys::T) && War.WorkingOutside();
            if (Order.repair)
            {
                const double Align=std::exp(-Dt*8.5);
                ServiceYaw*=Align;
                ServicePitch*=Align;
            }
            return;
        }
    }
    if (Tap(EKeys::Tab)) HideUI = !HideUI;
    const bool FreeView=!Ambushing && (!Online || Team.Count()==1);
    const bool Stations=!Ambushing && Online && Team.view==TeamView::Stations;
    const bool Drive=Can(Seat::Driver), Aim=Can(Seat::Gunner), Spot=Can(Seat::Commander);
    if (Watching())
    {
        if (Tap(EKeys::V)) View(Mode==EPatrolView::Driver || War.DriverLost() ? EPatrolView::Gunner : EPatrolView::Driver);
        if (!War.DriverLost() && Tap(EKeys::Two)) View(EPatrolView::Driver);
        if (Tap(EKeys::Three)) View(EPatrolView::Gunner);
        if (Tap(EKeys::N)) Chart=!Chart;
        Order.driver={};
        Order.repair=Order.gunner.fire=false;
        Order.gunner={Tank.gun.bearing,Tank.gun.elevation};
        return;
    }
    const auto PreviousView=Mode;
    if (!Ambushing && Tap(EKeys::V))
    {
        if (FreeView) View(EPatrolView((int(Mode)+1)%(War.Active() && War.commanderAlive?4:3)));
        else if (Stations)
        {
            for (int32 I=1; I<=3; ++I)
            {
                const int32 Next=(int(Mode)-1+I)%3;
                if (Can(Seat(Next))) { View(EPatrolView(Next+1)); break; }
            }
        }
        else Notice(TEXT("Overhead view selected by the crew"));
    }
    if (Tap(EKeys::One) && FreeView) View(EPatrolView::Overhead);
    if (Tap(EKeys::Two) && Drive && (FreeView||Stations)) View(EPatrolView::Driver);
    if (Tap(EKeys::Three) && Aim && (FreeView||Stations)) View(EPatrolView::Gunner);
    if (Tap(EKeys::Four) && War.Active() && (FreeView||Stations))
    {
        if (Spot) View(EPatrolView::Commander);
        else if (!War.commanderAlive) Notice(TEXT("Commander lost until mission restart"));
    }
    if (!Ambushing && Mode!=PreviousView && Mode!=EPatrolView::Overhead && PreviousView!=EPatrolView::Overhead)
    {
        ShiftFrom=int(PreviousView)-1;
        ShiftLeft=Ambush::ChangeSeconds;
        Exerted=Chart=false;
        Order.driver={0.,0.,true};
        Order.repair=Order.gunner.fire=Order.spotter.fire=Order.bow=Order.coax=false;
        return;
    }
    if (AtRoof() && Tap(EKeys::O)) Submit(Action::Hatch);
    if (AtRoof() && Tap(EKeys::E))
    {
        if (War.Outside())
        {
            Zoom=1.;
            Submit(Action::Mount);
        }
        else if (War.hatchOpen) Notice(TEXT("Hatch opening. Press E when fully open."));
        else Notice(TEXT("Open the hatch with O to reach the .50 cal"));
    }
    const bool Roof=AtRoof() && War.mg.Busy();
    if (War.Active() && Tap(EKeys::N)) Chart=!Chart;
    Order.repair=War.Active() && Drive && Held(EKeys::T);
    if (War.Active() && Aim && !Roof && Tap(EKeys::B))
    {
        if (Online || Drill) Submit(Action::Change);
        else Order.shell=Tank.gun.round==Shell::AP ? Shell::HE : Shell::AP;
    }
    if (War.Active() && Spot && Tap(EKeys::X)) Submit(Action::Clear);
    if (War.Active() && Aim && !Roof && Tap(EKeys::G))
    {
        if (War.mark.time>0.)
        {
            if (Mode==EPatrolView::Commander) View(EPatrolView::Gunner);
            SelectTarget(War.mark.point);
        }
        else Notice(TEXT("No active mark"));
    }

    if (Tap(EKeys::C))
    {
        Pointing = false;
        Orbit = Glance = GlanceUp = 0.;
        Incline = DefaultIncline;
        if (Mode==EPatrolView::Driver) { BowTarget={}; BowGuide=1.25; }
        else if (Mode!=EPatrolView::Commander && Aim && !Roof) Order.gunner = {};
        Linger=0.;
    }
    const bool Fine = Held(EKeys::LeftShift)||Held(EKeys::RightShift);
    Order.driver = {Axis(EKeys::W,EKeys::S)*(Fine?.38:1.),Axis(EKeys::D,EKeys::A)*(Fine?.49:1.),Held(EKeys::SpaceBar)};
    const bool AtSight=Mode==EPatrolView::Gunner;
    if (!Drive || AtSight) Order.driver={0.,0.,Drive && Held(EKeys::SpaceBar)};
    const double Wheel = int(Tap(EKeys::MouseScrollUp))-int(Tap(EKeys::MouseScrollDown));
    double DX=0., DY=0.;
    PC.GetInputMouseDelta(DX,DY);
    const bool RightClick = Held(EKeys::RightMouseButton);
    const double Twist = Axis(EKeys::Right,EKeys::Left);
    const double Lift = Axis(EKeys::Up,EKeys::Down);
    const double Adjust = Fine ? .265 : 1.;

    const bool KeyAim=Aim && !Roof && (AtSight || Mode==EPatrolView::Overhead);
    const bool Letters=AtSight || (!Drive && KeyAim);
    const auto Pressed=[&](FKey K) { return double(Held(K) || Tap(K)); };
    const bool Over=Mode==EPatrolView::Overhead;
    Order.bow=Drive && !Chart && ((Mode==EPatrolView::Driver && RightClick) || (Over && Held(EKeys::LeftControl)));
    Order.coax=Aim && ((AtSight && RightClick) || (Over && Held(EKeys::MiddleMouseButton)));
    const bool LayMG=Roof && (!Over || !RightClick);
    const double MX=MountYaw.Move(DX,LayMG ? Pressed(EKeys::Right)-Pressed(EKeys::Left) : 0.,Dt,Fine,false,Over);
    const double MY=MountPitch.Move(DY,LayMG ? Pressed(EKeys::Up)-Pressed(EKeys::Down) : 0.,Dt,Fine,true,Over);
    const auto Lever=[&](FKey ArrowA,FKey ArrowB,FKey LetterA,FKey LetterB) {
        if (!KeyAim) return 0.;
        return Clamp(Pressed(ArrowA)-Pressed(ArrowB)+(Letters ? Pressed(LetterA)-Pressed(LetterB) : 0.),-1.,1.);
    };
    const double Turn=Lever(EKeys::Right,EKeys::Left,EKeys::D,EKeys::A);
    const double Pitch=Lever(EKeys::Up,EKeys::Down,EKeys::W,EKeys::S);
    const double Az=TraverseKeys.Turn(Turn,Dt,Zoom,Fine,false,(War.damage&TraverseFault)!=0);
    const double El=ElevationKeys.Turn(Pitch,Dt,Zoom,Fine,true);
    if (Turn || Pitch)
    {
        if (Linger>0.) Order.gunner={Tank.gun.bearing,Tank.gun.elevation};
        Linger=0.;
        Order.gunner.bearing=Wrap(Order.gunner.bearing+Az);
        Order.gunner.elevation=Clamp(Order.gunner.elevation+El,-10.*Deg,25.*Deg);
    }
    const bool OnlySpot=Spot && !Aim;
    if (Mode == EPatrolView::Overhead)
    {
        BoomDemand = Clamp(BoomDemand-Wheel*2.25,8.5,37.);
        if (RightClick)
        {
            Orbit = Wrap(Orbit + DX*.0042);
            Incline = Clamp(Incline+DY*.195,14.,72.);
            Pointing = false;
        }
        else if (OnlySpot || Roof)
        {
            if (Roof ? (MX||MY) : (FMath::Abs(DX)+FMath::Abs(DY) > .001 || Twist || Lift))
            {
                // Pick up the current line of fire when the mouse first moves.
                // An offscreen impact falls back to the forward aim position.
                FVector2D Bore;
                if (!Pointing && PC.ProjectWorldLocationToScreen(Patrol::View::Cm(Roof ? War.SightMG(Land,Tank).point : Impact),Bore,true)
                    && Bore.X>Width*.05 && Bore.X<Width*.95 && Bore.Y>Height*.09 && Bore.Y<Height*.91)
                    Pointer = {Bore.X/Width,Bore.Y/Height};
                Pointing = true;
                const double Scale=Height/1080.;
                Pointer.X = Clamp(Pointer.X+(Roof ? MX*Scale/Width : DX*1.24/Width+Twist*Dt*.4),.01,.99);
                Pointer.Y = Clamp(Pointer.Y-(Roof ? MY*Scale/Height : DY*1.24/Height+Lift*Dt*.55),.01,.99);
            }
            FVector Start, Forward;
            if (Pointing && PC.DeprojectScreenPositionToWorld(float(Pointer.X*Width),float(Pointer.Y*Height),Start,Forward))
            {
                Vec P = Patrol::View::Metres(Start);
                const Vec D = {Forward.X,Forward.Y,Forward.Z};
                for (int I=0; I<24; ++I)
                {
                    // The cursor can pick through the cutaway. The separate bore trace
                    // below must always see the full set of solid objects.
                    const auto Hit = War.Active() ? War.Trace(Land,P,P+D*7.5,Scenery.HiddenByCamera())
                        : Land.Trace(P,P+D*7.5,Scenery.HiddenByCamera());
                    P = Hit.point;
                    if (Hit.hit) break;
                }
                AimPoint = P;
                if (Roof && (P-Tank.hull.position).FlatSq()>3.2) Order.spotter=War.mg.Lay(Tank,P);
            }
            if (!Pointing) Order.spotter={Tank.gun.bearing,Tank.gun.elevation};
        }
    }
    else if (Mode == EPatrolView::Driver)
    {
        // The driver's aperture is fixed to the hull. Traversing the
        // turret or moving the mouse cannot swing the whole vision block.
        Glance=GlanceUp=0.;
        Zoom=1.;
        BowGuide=std::max(0.,BowGuide-Dt);
        if (Drive)
        {
            if (!Chart && !Tap(EKeys::C))
            {
                BowTarget.Move(DX,DY,Fine);
                if (DX || DY || RightClick) BowGuide=1.65;
            }
            Order.driver.sight=BowTarget;
        }
    }
    else if (Mode==EPatrolView::Commander)
    {
        const bool Raise=Tap(EKeys::RightMouseButton) || Tap(EKeys::Z);
        if (War.Outside() && !Roof)
        {
            if (Wheel) Zoom=Clamp(Zoom+(Wheel>0 ? 1. : -1.),1.,6.);
            if (Raise) Zoom=Zoom==1. ? 4. : 1.;
        }
        else
        {
            Zoom=1.;
            if (Raise && Roof) Notice(TEXT("Dismount with E to use binoculars"));
            else if (Raise && War.hatchOpen) Notice(TEXT("Hatch opening. Wait for a clear view."));
            else if ((Raise || Wheel) && !War.hatchOpen) Notice(TEXT("Open the hatch with O for binoculars"));
        }
        const double Rate=Adjust/std::sqrt(Zoom);
        if (Roof)
        {
            Glance=Wrap(Glance+MX);
            GlanceUp=Clamp(GlanceUp+MY,MGDepression,MGElevation);
            // Limit queued travel after a large flick, including online.
            // Only clamp on input so the gun can finish lining up at mount.
            if (War.mg.Manned() && MX)
                Glance=Wrap(War.mg.bearing+Clamp(Wrap(Glance-War.mg.bearing),-11.*Deg,11.*Deg));
            if (War.mg.Manned() && MY)
                GlanceUp=Clamp(GlanceUp,War.mg.elevation-6.*Deg,War.mg.elevation+6.*Deg);
        }
        else
        {
            Glance=Wrap(Glance+(DX*.0026+Twist*Dt*1.55)*Rate);
            GlanceUp=Clamp(GlanceUp+(DY*.0019+Lift*Dt*.78)*Rate,BehindGlass()?-.26:-.82,BehindGlass()?.26:.64);
        }
        Order.spotter={Glance,GlanceUp};
    }
    else
    {
        if (Wheel) Zoom = Clamp(Zoom*(Wheel>0?2.:.5),1.,4.);
        if (Tap(EKeys::Z)) Zoom = Zoom>=4. ? 1. : Zoom*2.;
    }

    if (Linger>0. && War.mark.time>0. && Aim && !Roof)
    {
        Order.gunner=Tank.Lay(War.mark.point);
        Linger=std::max(0.,Linger-Dt);
    }
    const bool Trigger=Tap(EKeys::LeftMouseButton)||Tap(EKeys::F);
    if (Roof)
    {
        Order.spotter.fire=War.mg.Manned() && (Held(EKeys::LeftMouseButton)||Held(EKeys::F));
        if (War.mg.Manned() && Tap(EKeys::J)) Submit(Action::Mark,Observation);
        return;
    }
    if (War.Active() && Spot && (Tap(EKeys::J) || (Trigger && (Mode==EPatrolView::Commander || OnlySpot))))
    {
        if (OnPillar()) { Notice(TEXT("Look through a clear vision block")); return; }
        const Vec Requested=Mode==EPatrolView::Commander ? Observation :
            Pointing && Mode==EPatrolView::Overhead ? AimPoint : Impact;
        Submit(Action::Mark,Requested);
    }
    else if (Aim && Mode!=EPatrolView::Driver && Mode!=EPatrolView::Commander && Trigger)
    {
        if (Tank.gun.reload>0.) Notice(TEXT("Loading"),.7f);
        else if (Online || Drill) Submit(Action::Shoot);
        else Order.gunner.fire=true;
    }
}

void FPatrolRuntime::SelectTarget(Vec Point)
{
    Pointing=false;
    Order.gunner=Tank.Lay(Point);
    Linger=4.;
    Notice(TEXT("Laying gun on the crew mark"),1.4f);
}

void FPatrolRuntime::ProcessEvent(const Event& Event)
{
    if (Replay.Playing()) return;
    if (Page==EPanel::Game && (Mission==Mission::Ambush || Mission==Mission::Patrol) &&
        (!Ambushing || (Raid.active && !Raid.ready))) Replay.Record(Event);
    if (Event.type!=EventType::Destroyed || Event.index<0 || Event.index>=War.count ||
        War.units[Event.index].kind!=Unit::Rocket) Scenery.OnEvent(Land,Tank,War,Event);
    if (SilentCasualty()) return;
    const bool Heavy=Event.type==EventType::MachineGun || Event.type==EventType::Blast;
    const bool Cabin=!ViewingFoot() && !Servicing() && Mode!=EPatrolView::Overhead &&
        !(Mode==EPatrolView::Commander && War.Exposed());
    const Vec Muzzle=Event.type==EventType::MachineGun ? War.GunMuzzle(Tank,FiredFrom(Event.amount)) : Event.point;
    const bool Routed=Heavy && Sound.Heavy(Event,Mode==EPatrolView::Overhead?Tank.hull.position:Patrol::View::Metres(Lens.Location),
        Muzzle,Cabin,std::abs(Event.point.z-Land.Elevation(Event.point))<.16);
    if (SpectatingSquad() && FollowMan<0)
    {
        if (!Routed) Sound.OnEvent(Tank,Event,true);
        return;
    }
    if (ViewingFoot() || Servicing())
    {
        const bool Fired=Event.type==EventType::SmallArms || Event.type==EventType::EnemyShot;
        const int Weapon=ViewingFoot()?(EyeBody().gun>=0 ? Ambush::FirstGun+EyeBody().gun : EyeMan()):-1;
        const bool Own=ViewingFoot() && Fired && Event.index==Weapon;
        const Vec Source=Fired && Event.index>=0 && Event.index<War.count ? War.units[Event.index].Breech() : Muzzle;
        const bool SMG=Ambushing && Event.index>=0 && Event.index<Ambush::DefenderCount &&
            Raid.feet[Event.index].kit==Ambush::Kit::MP40;
        if (!Routed) Sound.OnFootEvent(Tank,Event,Patrol::View::Metres(Lens.Location),Source,Own,SMG);
        if (Event.type==EventType::Repaired) Notice(TEXT("Track fitted. The Sherman can move again."),2.4f);
        if (Servicing() && Event.type==EventType::Wounded && !Event.amount) Notice(TEXT("Under fire   /   taking cover"),2.4f);
        if (Own)
        {
            Flash=Ambush::Firearm(EyeBody().kit) && EyeBody().gun<0 ? .036 : .089;
            KickTime=.001;
        }
        return;
    }
    if (!Routed) Sound.OnEvent(Tank,Event,Cabin);
    if (Ambushing && (Event.type==EventType::Hit || Event.type==EventType::Destroyed)) return;
    switch (Event.type)
    {
        case EventType::Shot: Shake = 1.; Flash = .076; break;
        case EventType::Crack:
            if (Event.index >= 0 && Land.objects[Event.index].kind==Kind::Target)
            {
                Won = true;
                for (const int Id : Land.targets) Won &= Land.objects[Id].broken;
                Notice(Won?TEXT("Range clear   /   Esc opens the range menu"):TEXT("Target down"),Won?10.f:1.85f);
            }
            break;
        case EventType::Blast:
            Shake = std::max(Shake,.36*Clamp(1.-(Event.point-Tank.hull.position).Length()/75.));
            break;
        case EventType::Hit: Notice(FString::Printf(TEXT("Direct hit   /   %d damage"),Event.amount),1.65f); break;
        case EventType::Destroyed: Notice(TEXT("Target destroyed"),2.f); break;
        case EventType::TrackHit: Notice(TEXT("Track broken   /   Tank immobilised")); break;
        case EventType::Hatch:
            if (Mode==EPatrolView::Commander)
                Notice(Event.amount ? TEXT("Opening hatch") : TEXT("Closing hatch"),.57f);
            break;
        case EventType::MachineGun:
            if (AtRoof() && FiredFrom(Event.amount)==Mount::Roof) Shake=std::max(.17,Shake);
            if ((Event.amount&3)==3 && !Ambushing) Notice(TEXT("Infantry hit"),.95f);
            break;
        case EventType::SmallArms:
            if (Mode==EPatrolView::Commander)
            {
                Notice(TEXT("Incoming fire   /   O to take cover"),1.28f);
                Shake=std::max(.24,Shake);
            }
            break;
        case EventType::CommanderLost:
            Linger=0.;
            Notice(!Ambushing ? TEXT("Commander killed   /   Spotting lost") :
                Event.amount==RocketStrike ? TEXT("Commander lost   /   4 to take station") :
                TEXT("Commander lost   /   4 to clear station"),4.f);
            break;
        case EventType::Glance: Notice(TEXT("Ricochet   /   Try the turret or flank")); break;
        case EventType::GlancingHE: Notice(TEXT("Armor held   /   B to load AP")); break;
        case EventType::Mark: Notice(Can(Seat::Gunner) ? TEXT("Position marked   /   G to aim") :
            Can(Seat::Commander) ? (Bots && Raid.AtStation(1)>=0?TEXT("Gunner   /   Shot requested"):TEXT("Mark sent to the crew")) :
            TEXT("Crew marked a position"),1.6f); break;
        case EventType::Repaired: Notice(TEXT("Component repaired")); break;
        case EventType::Swap: Notice(TEXT("Changing ammunition"),1.2f); break;
        case EventType::CrewLost:
        case EventType::Wounded:
            Danger=1.5;
            DamageAngle=Event.direction;
            Shake=1.16;
            Notice(FString::Printf(TEXT("Armor pierced   /   %d damage"),Event.amount));
            break;
        case EventType::Deflect:
            Shake=std::max(.78,Shake);
            Danger=.93;
            DamageAngle=Event.direction;
            Notice(Event.amount==TrackFault ? TEXT("Track broken   /   Hull held") : TEXT("Incoming round deflected"));
            break;
        case EventType::Limit: Notice(TEXT("Edge of the range   /   Reverse to return")); break;
        case EventType::Strike: Notice(TEXT("Path blocked   /   Back up and turn")); break;
        default: break;
    }
}

void FPatrolRuntime::Advance(double Seconds)
{
    Clock += Seconds;
    Accumulator += Seconds;
    while (Accumulator+1.e-9 >= Step)
    {
        Orders Cmd=Host ? Inputs.Consume(Team,Tank,NetTime) : Order;
        if (!War.Finished())
        {
            Tank.Tick(Land,Cmd,War.Active()?&War:nullptr);
            // Keep the range's inert targets and main-gun scoring independent
            // of the combat simulation. Both secondary guns still work here.
            if (!War.Active())
            {
                War.OperateSecondary(Land,Tank,Mount::Bow,Cmd.bow);
                War.OperateSecondary(Land,Tank,Mount::Coax,Cmd.coax);
            }
            for (const Event& What : Tank.events) { ProcessEvent(What); ShareEvent(What); }
        }
        Order.gunner.fire = false;
        Accumulator -= Step;
    }
}

void FPatrolRuntime::Camera(double Dt)
{
    const auto& H = Tank.hull;
    const double K = 1.-std::exp(-Dt*6.5);
    Heading = Wrap(Heading+Wrap(H.yaw-Heading)*K);
    Boom += (BoomDemand-Boom)*K;
    const double Rattle = .006*Clamp((H.rpm-500.)/1300.)*std::sin(Clock*65.);
    const double Kick = Shake*std::sin(Clock*76.);
    double Stress=0.;
    if (Page==EPanel::Game && !Out() && !Roam.Active && (!Ambushing || !Raid.Finished()))
    {
        if (ViewingFoot()) Stress=EyeBody().shock;
        else if ((Mode==EPatrolView::Commander && War.Exposed()) || Servicing()) Stress=War.exposedShock;
    }
    // React to the arrival of a round, then let the player regain control
    // independently of the slower recovery of peripheral vision.
    if (Stress>PreviousStress+.105)
    {
        Flinch=std::min(1.,Flinch+1.52*(Stress-PreviousStress));
        Sound.NearMiss(Stress);
    }
    PreviousStress=Stress;
    Pressure+=(Stress-Pressure)*(1.-std::exp(-Dt*(Stress>Pressure?27.:13.)));
    Flinch*=std::exp(-Dt*10.);
    if (Page!=EPanel::Game || Roam.Active || Out()) Pressure=Flinch=0.;
    Vec Eye, Facing;
    double FovY = 45., Tilt = 0.;
    if (Page!=EPanel::Game)
    {
        const double Bearing=2.275+.055*std::sin(NetTime*.135);
        const Vec Across=Direction(Bearing).Right();
        const Vec Focus=H.position+Vec{0.,0.,1.31}-Across*(Page==EPanel::Lobby?3.1:2.66);
        Facing=Direction(Bearing,-.313-.035*std::sin(NetTime*.175));
        Eye=Focus-Facing*11.48;
        FovY=37.;
    }
    else if (Servicing())
    {
        const double Out=1.-Smooth(0.,DoorSeconds,std::abs(War.door));
        const double Lift=std::sin(Pi*Out);
        const Vec Head=H.Point({1.67,-.56,2.08});
        const Vec Kneel=War.servicePoint+Vec{0.,0.,1.04};
        Eye=Head+(Kneel-Head)*Out+Vec{0.,0.,Lift*.94};
        Facing=Direction(H.yaw-War.mechanic*Pi*.5+ServiceYaw,Clamp(-.54+ServicePitch,-1.41,1.19));
        FovY=62.;
        Tilt=-War.mechanic*Lift*5.;
    }
    else if (Mode==EPatrolView::Foot || Mode==EPatrolView::Interior || Shifting())
        AmbushCamera(Eye,Facing,FovY,Tilt,Dt);
    else if (Mode == EPatrolView::Overhead)
    {
        const double Bearing = Heading+Orbit;
        const double Elevation = (Incline+.73*Kick)*Deg;
        Facing = Direction(Bearing,-Elevation);
        const Vec Focus = H.position + Direction(Bearing)*std::min(Boom*.155,4.) + Vec{0,0,1.17+Kick*.117};
        Eye = Focus-Facing*(Boom+Shake*.22);
        Eye.z = std::max(Eye.z,Patrol::Height(Eye.x,Eye.y)+1.15);
        Facing = Art::Unit(Focus-Eye);
    }
    else if (Mode == EPatrolView::Driver)
    {
        Eye = H.Point({1.879,-.553,1.979+Rattle});
        Facing = H.Local(Direction(0.,-.075+Kick*.006));
        Tilt = H.roll.value/Deg;
        const double Factor=std::min(Width/2048.,Height/1152.);
        FovY = 2.*std::atan(std::tan(32.*Deg)*Height/(2.*702.*Factor))/Deg;
    }
    else if (Mode==EPatrolView::Commander)
    {
        Eye=War.CommanderEye(Tank)+H.Up()*Rattle;
        const double Raised=War.mg.Raised();
        const double Az=Wrap(Glance+Wrap(War.mg.bearing-Glance)*Raised);
        const double El=GlanceUp+(War.mg.elevation-GlanceUp)*Raised;
        Facing=H.Local(Direction(Az,El+Kick*.009));
        Tilt=-std::asin(Clamp(H.Local(Direction(Az).Right()).z,-1.,1.))/Deg*Raised;
        // Place the closed optical exit just outside the ring. The wider
        // open view rises from this exit as the observer stands up.
        Eye=Eye+H.Local(Direction(Glance))*(.498*(1.-Smooth(.48,.86,War.hatch)));
        const double Factor=std::min(Width/2048.,Height/1152.);
        const double Field=2.*std::atan(std::tan(41.*Deg)*Height/(2.*862.*Factor))/Deg;
        const double Open=2.*std::atan(std::tan((29.-6.*Raised)*Deg)/Zoom)/Deg;
        FovY=Field+(Open-Field)*Smooth(.73,1.,War.hatch);
    }
    else
    {
        const Vec Side = H.Local(Direction(Tank.gun.bearing).Right());
        Eye = Tank.Pivot()+Tank.Axis()*.466-Side*.238+H.Up()*.051;
        Facing = Tank.Axis()+Side*.0046+H.Up()*(Kick*.003-.001);
        Tilt = -std::asin(Clamp(Side.z,-1.,1.))/Deg;
        FovY = 2.*std::atan(std::tan(18.*Deg)/Zoom)/Deg;
    }
    Tilt+=Flinch*1.54*std::sin(Clock*35.);
    Lens.Location = Patrol::View::Cm(Eye);
    Lens.Rotation = Patrol::View::Axis(Facing).Rotation();
    Lens.Rotation.Roll = Tilt;
    Lens.AspectRatioAxisConstraint = EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV;
    Lens.FOV = Lens.DesiredFOV = float(2.*std::atan(std::tan(.5*FovY*Deg)*Width/Height)/Deg);
    Lens.bConstrainAspectRatio = false;
    Lens.PostProcessBlendWeight = 1.f;
    auto& PP = Lens.PostProcessSettings;
    PP.bOverride_AutoExposureMethod = true;
    PP.AutoExposureMethod = AEM_Manual;
    PP.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    PP.AutoExposureApplyPhysicalCameraExposure = false;
    PP.bOverride_AutoExposureBias = true;
    PP.AutoExposureBias = -.22f;
    PP.bOverride_VignetteIntensity = true;
    PP.VignetteIntensity = Mode==EPatrolView::Overhead?.34f:.53f+.43f*float(Pressure);
    PP.bOverride_BloomIntensity = true;
    PP.BloomIntensity = .24f;
    PP.bOverride_ColorSaturation = true;
    PP.ColorSaturation = FVector4(1.,1.,.99,1.09-.78*Pressure);
    PP.WeightedBlendables.Array.Reset();
    if (StressLens && Pressure>.012)
    {
        StressLens->SetScalarParameterValue(TEXT("Pressure"),float(Pressure));
        PP.WeightedBlendables.Array.Emplace(1.f,StressLens);
    }
}

void FPatrolRuntime::TraceSight()
{
    const auto& G = Tank.gun;
    Aimed = std::abs(Wrap(Order.gunner.bearing-G.bearing))<.011 && std::abs(Order.gunner.elevation-G.elevation)<.006;
    if (War.Active())
    {
        const Contact C=AtRoof() && War.mg.Manned() ? War.SightMG(Land,Tank) : Mode==EPatrolView::Commander ?
            War.Observe(Land,Patrol::View::Metres(Lens.Location),Patrol::View::Metres(Lens.Rotation.Vector())*100.)
            : War.Predict(Land,Tank);
        Observed=OnPillar() ? -1 : C.actor;
        IsHit=Observed>=0 && War.units[Observed].Up();
        Impact=Observation=C.point;
        Range=(Impact-Tank.Pivot()).Length();
        return;
    }
    Vec From = Tank.Pivot();
    Impact = Tank.Muzzle();
    IsHit = false;
    Vec Speed = Tank.Axis()*590.;
    for (int I=-1; I<34; ++I)
    {
        if (I>=0)
        {
            Impact = From+Speed*Step-Vec{0,0,4.905*Square(Step)};
            Speed.z -= 9.81*Step;
        }
        const Contact C = Land.Trace(From,Impact);
        if (C.hit)
        {
            Impact = C.point;
            IsHit = C.index>=0 && Land.objects[C.index].kind==Kind::Target;
            break;
        }
        From = Impact;
    }
    Range = (Impact-Tank.Pivot()).Length();
}

void FPatrolRuntime::Frame(APlayerController& PC, float Seconds)
{
    int32 W=0,H=0;
    PC.GetViewportSize(W,H);
    if (W>0 && H>0) { Width=W; Height=H; }
    double Dt = Clamp(Seconds,0.,.1);
    if (AmbushChecking && (Studying() || TestRole==TEXT("Practice") || TestRole==TEXT("Squad") || TestRole==TEXT("Roles"))) Dt=1./60.;
#if WITH_EDITOR
    // The deterministic mixer renders a 30 Hz offline timeline.
    if (AmbushChecking && (TestRole==TEXT("Replay") || FParse::Param(FCommandLine::Get(),TEXT("BlastSequence"))) &&
        FParse::Param(FCommandLine::Get(),TEXT("DeterministicAudio"))) Dt=1./30.;
#endif
    if (Checking)
    {
        if (!CheckDrive(PC)) return;
        Dt = 1./60.;
    }
    NetTime+=Dt;
    PageTime+=Dt;
    if (Remote && (!RemoteError.IsEmpty() || (HasFrame && NetTime-LastReceive>12.)))
    {
        const FString Failure=RemoteError.IsEmpty()?TEXT("Connection lost. Rejoin with the room code."):RemoteError;
        GoHome(PC);
        Report(Failure);
    }
    NoticeTime=FMath::Max(0.f,NoticeTime-float(Dt));
    Danger=std::max(0.,Danger-Dt);
    AlertTime=std::max(0.,AlertTime-Dt);
    Flash=std::max(0.,Flash-Dt);
    Shake*=std::exp(-Dt*5.8);
    if (CombatChecking)
    {
        Dt=1./60.;
        if (!CheckCombat(PC)) return;
    }
    if (AmbushChecking) { if (!AmbushCheck(PC)) return; }
    else if (HostedChecking) { if (!HostedCheck(PC)) return; }
    else if (!TestRole.IsEmpty() && !CrewCheck(PC)) return;
#if WITH_EDITOR
    if (Recording)
    {
        Dt = 1./30.;
        if (!RecordPreview(PC)) return;
    }
    else
#endif
    if (AdminBuild && Drill && !Bots && PC.WasInputKeyJustPressed(EKeys::F7)) StartPractice(true,true);
    else if (Drill && (PC.WasInputKeyJustPressed(EKeys::F5) || PC.WasInputKeyJustPressed(EKeys::F6) ||
                  (!Bots && Out() && !Paused && PC.WasInputKeyJustPressed(EKeys::Enter))))
        StartPractice(!PC.WasInputKeyJustPressed(EKeys::F6));
    else if (Bots && Raid.Briefing() && !Paused && PC.WasInputKeyJustPressed(EKeys::Enter))
        Bots->SkipBriefing();
    else if (ReplayInput(PC)) {}
    else if (WatchingFinish())
    {
        // The round has already stopped on the server. Give each surviving
        // player their own time with the last view before showing the score.
        if (PC.WasInputKeyJustPressed(EKeys::M) || PC.WasInputKeyJustPressed(EKeys::Enter) ||
            PC.WasInputKeyJustPressed(EKeys::Escape)) DeathTime=DebriefDelay;
        else if (Out())
        {
            if (PC.WasInputKeyJustPressed(EKeys::V)) FollowSquad(true);
        }
        else if (!Soldier().down) AftermathInput(PC,Dt);
    }
    else if (Page!=EPanel::Game || War.Finished()) FrontInput(PC);
    else Input(PC,Dt);

    if ((!ModeSet || CursorVisible!=WantsMouse()) && !Checking)
    {
        CursorVisible=WantsMouse();
        PC.SetShowMouseCursor(CursorVisible);
        if (CursorVisible)
        {
            MenuPointer={-1.,-1.};
            PC.SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)
                .SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
        }
        else PC.SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
        ModeSet=true;
    }
    if (Paused && !Online) return;
    if (Studying()) Clock+=Dt;
    else if (Drill) PracticeFrame(Dt);
    else if (Online) CrewFrame(Dt);
    else if (Page==EPanel::Game) Advance(Dt);
    if (!Drill) RecordFrame();
    if (ShowReplay(Dt)) return;
    if (!Ambushing && Mode==EPatrolView::Driver && War.DriverLost() && !DeathView()) View(EPatrolView::Gunner);
    if (Mode==EPatrolView::Commander)
    {
        if (!Ambushing && !War.commanderAlive && !DeathView()) View(EPatrolView::Gunner);
        else if (!War.Outside() || War.mg.Busy()) Zoom=1.;
    }
    if (War.Finished()) DeathTime+=Dt;
    if (Out() || DeathView())
    {
        if (!LossActive) StartLoss();
        LostTime+=Dt;
        if (SpectatingSquad()) FollowSquad();
    }
    if (!DeathView()) Scenery.EyeLoss=-1;
    if (!DeathView() && (!AmbushChecking || TestRole!=TEXT("Figures"))) Camera(Dt);
    if (Page==EPanel::Game && !Roam.Active && !OnFoot() && !Servicing() && !MovingSeat() && !Shifting() && !Out() && !DeathView()) TraceSight();
    const bool Infantry=ViewingFoot() && Page==EPanel::Game;
    // The short roof exit starts at the .50 sights. Keep the commander's
    // external head and headset out of his own camera until he clears the rim.
    const bool CupolaView=Mode==EPatrolView::Commander || (FromCupola && MovingSeat() && ToSeat()==Ambush::ExitSeat);
    const auto& ShownTank=Landing.Present(Tank,Land.crater,Ambushing && Raid.Finished() && DeathTime<1.5,Dt);
    Scenery.Opposition(Land,War,ShownTank,CupolaView && !Servicing(),Dt,Infantry?EyeMan():Servicing()?-2:-1,
        Infantry && !Roam.Active && EyeBody().gun>=0 && AimBlend>.18 ? Ambush::FirstGun+EyeBody().gun : -1,
        Ambushing?&Raid:nullptr);
    if (WatchingFinish() && !War.health && !Out()) AftermathImpact();
    if (Page==EPanel::Game && DeathView()) FallCamera(Dt);
    const double SmokeTime=Raid.Finished()?DeathTime:Remote?Patrol::Clamp(NetTime-LastReceive,0.,.08):0.;
    Scenery.Update(Land,ShownTank,Patrol::View::Metres(Lens.Location),Mode==EPatrolView::Overhead && !Servicing(),
        Dt,Ambushing?&Raid:nullptr,SmokeTime);
    AmbushVisuals(Dt);
    Sound.Listen(Roam.Active || Infantry || Servicing(),Patrol::View::Metres(Lens.Location));
    Sound.Update(Tank,!Roam.Active && !Infantry && !Servicing() && Mode!=EPatrolView::Overhead,Dt,
        !War.health || (Ambushing && Raid.Briefing()),Scenery.Cookoffs());
}
