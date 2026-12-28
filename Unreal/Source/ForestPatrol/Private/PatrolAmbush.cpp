#include "PatrolRuntime.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

using namespace Patrol;
using namespace Patrol::Ambush;

bool FPatrolRuntime::ReceiveAmbush(const TArray<uint8>& Packet,const TArray<uint16>* Broken)
{
    Ambush::Frame Next;
    int Who=-1;
    if (!Next.Decode({Packet.GetData(),size_t(Packet.Num())},Who) ||
        (!Broken && (!HasFrame || Next.state.round!=Raid.round || Who!=Slot))) return false;
    if (HasFrame && int32(Next.scene.serial-Latest.serial)<=0) return true;
    const bool StartRound=!HasFrame || Raid.round!=Next.state.round;
    const bool Unlock=!StartRound && Raid.ready && !Next.state.ready;
    const bool Deploy=!StartRound && Raid.Briefing() && Next.state.Deploying();
    const bool Leader=HasFrame && !Host && Next.state.host==Who;
    const int OldGun=OnFoot()?Soldier().gun:-1;
    const auto Before=Player();
    Slot=Who;
    Raid=Next.state;
    const auto& P=Player();
    Host=Slot==Raid.host;
    HasFrame=true;
    LastReceive=NetTime;
    Latest=Next.scene;
    Team.round=Raid.round;
    Team.revision=Raid.revision;
    Team.view=TeamView::Stations;
    Team.mission=Mission::Ambush;
    Team.underway=Raid.active;
    if (Deploy || Unlock) Chart=false;
    if (StartRound)
    {
        Open(Raid.active ? EPanel::Game : EPanel::Lobby);
        Mission=Mission::Ambush;
        Reset();
        if (!Raid.active) Menu=Host?0:P.role+1;
    }
    Land.crater=Raid.air.Basin(Raid.ticks);
    if (Broken)
    {
        bool Changed=false;
        for (const uint16 I:*Broken)
        {
            if (I>=Land.objects.size()) return false;
            Changed|=!Land.objects[I].broken;
            Land.objects[I].broken=true;
        }
        if (Changed) Scenery.Reset(Land);
    }
    if (Leader)
    {
        if (!Raid.active) { Menu=0; Report(TEXT("You now lead this room.")); }
        else Notice(TEXT("You now lead this room."),2.2f);
    }
    if (!Raid.active)
    {
        if (StartRound) Latest.Present(Tank,War,0.,true);
        return true;
    }
    const bool Changed=StartRound || Before.next!=P.next || Before.station!=P.station || Before.dead!=P.dead;
    if (Changed || Unlock || (Raid.Finished() && !War.Finished()))
    {
        Order={};
        Latest.Present(Tank,War,0.,true);
        Order.shell=Tank.gun.round;
        Exerted=false;
        SeatStart=NetTime;
        SeatOffset=Raid.Progress(P);
        Linger=0.;
        LastSend=-2.;
        ChooseCamera();
        if (P.dead || Raid.Finished())
        {
            Chart=Paused=false;
            Menu=0;
            Sound.Mute(Muted || SilentCasualty());
        }
        if (P.dead && (!Before.dead || StartRound)) StartLoss();
    }
    if (OnFoot() && (Changed || OldGun!=Soldier().gun))
    {
        const auto& Body=Soldier();
        FootInput={0.,0.,Body.yaw,Body.pitch};
        if (Body.gun>=0)
        {
            const Enemy& Gun=Latest.battle.units[FirstGun+Body.gun];
            FootInput.yaw=Gun.aim;
            FootInput.pitch=Gun.elevation;
        }
        TurnLag=LiftLag=0.;
        StanceEye=Body.EyeHeight();
        StepsAt=Stride=Body.travel;
    }
    return true;
}

double FPatrolRuntime::SeatProgress() const
{
    if (Shifting()) return Clamp(1.-ShiftLeft/ChangeSeconds);
    // Interpolate between snapshots, never unlock control until the server
    // has actually put this survivor in the new seat.
    if (!MovingSeat()) return 0.;
    const double Duration=Raid.Duration(Player());
    const double Local=SeatOffset+(NetTime-SeatStart)/Duration;
    // Clamped frame times (a stall or a backgrounded window) must not
    // leave the survivor halfway through the lift when the seat unlocks.
    const double Confirmed=Raid.Progress(Player());
    return Clamp(Clamp(Local,Confirmed,Confirmed+.1/Duration));
}

bool FPatrolRuntime::AmbushInput(APlayerController& PC,double Dt)
{
    const auto Tap=[&](FKey K) { return PC.WasInputKeyJustPressed(K); };
    const auto Held=[&](FKey K) { return PC.IsInputKeyDown(K); };
    const auto Axis=[&](FKey A,FKey B) { return double(Held(A))-double(Held(B)); };
    if (Out())
    {
        if (Tap(EKeys::V)) FollowSquad(true);
        if (Bots && Tap(EKeys::SpaceBar))
        {
            FastForward=!FastForward;
            Sound.Mute(Muted || FastForward);
        }
        return true;
    }
    if (!Raid.Mobile(Player()))
    {
        if (Soldier().down) FootInput={0.,0.,Soldier().yaw,Soldier().pitch};
        return true;
    }
    if (Held(EKeys::Five) && !MovingSeat() && Soldier().bandage)
    {
        if (!OnFoot())
        {
            Order.aid=true;
            Order.driver={0.,0.,true};
            Order.gunner={Tank.gun.bearing,Tank.gun.elevation};
            Order.repair=false;
            return true;
        }
        if (!Held(EKeys::W) && !Held(EKeys::S) && !Held(EKeys::A) && !Held(EKeys::D))
        {
            FootInput={0.,0.,FootInput.yaw,FootInput.pitch};
            FootInput.aid=true;
            return true;
        }
    }
    FootInput.aid=false;
    if (!Player().Defender() && Player().station!=2 && Tap(EKeys::O))
    {
        const int Lid=OnFoot()?Raid.NearbyLid(Tank,War.units[Player().Man()].p):Player().station;
        if (Lid>=0) Submit(Action::Hatch);
        else Notice(TEXT("Move within reach of an empty hatch"),1.3f);
        return true;
    }
    if (!OnFoot())
    {
        if (Bots && Player().station!=0 && Tap(EKeys::F1))
        {
            if (Bots->OrderDriver())
                Notice(Bots->hold?TEXT("Driver   /   Holding here"):TEXT("Driver   /   Moving out"),1.6f);
            else Notice(TEXT("Driver unavailable"),1.6f);
        }
        if (Tap(EKeys::Y))
        {
            if (std::abs(Tank.hull.speed)>GrabSpeed) Notice(TEXT("Slow to a crawl to leave the Sherman"),1.6f);
            else Submit(Action::Dismount);
            return true;
        }
        const int Target=Tap(EKeys::Two)?0:Tap(EKeys::Three)?1:Tap(EKeys::Four)?2:-1;
        if (Target>=0 && Target!=Player().station)
        {
            if (Raid.Busy(Target)) Notice(TEXT("Station occupied"),1.25f);
            else
            {
                if (AtRoof() && (War.mg.Busy() || War.hatchOpen || War.hatch>.01))
                    Notice(TEXT("Closing up. Select your station again when below."),2.1f);
                Submit(Action::Transfer,{double(Target)});
            }
            // Local matches surrender the old seat immediately. Consume the
            // key here so spectator input cannot replace the cabin camera.
            return true;
        }
        return false;
    }
    if (Tap(EKeys::Tab)) HideUI=!HideUI;
    if (Tap(EKeys::N)) Chart=!Chart;
    if (Bots && Player().Defender() && (Tap(EKeys::F1) || Tap(EKeys::F2) || Tap(EKeys::F3)))
    {
        const auto Command=Tap(EKeys::F1)?Directive::Cover:Tap(EKeys::F2)?Directive::FallBack:Directive::Automatic;
        const Vec From=FootEye(War.units[Player().Man()],Soldier());
        const Vec Aim=Direction(FootInput.yaw,FootInput.pitch);
        const auto Hit=Land.Trace(From,From+Aim*65.);
        const Vec Here=Hit.point-Aim*.85;
        const int Who=Bots->Order(Command,Surface(Here.x,Here.y));
        Notice(!Who ? TEXT("No teammates left") : Command==Directive::FallBack ? TEXT("Squad falling back to the next bend") :
            Command==Directive::Automatic ? TEXT("Squad returning to its plan") :
            Who==1?TEXT("Otto will cover that position"):TEXT("Emil will cover that position"),2.3f);
    }
    if (Drill && !Bots && Player().Defender() && Tap(EKeys::V))
    {
        Drill->hold=!Drill->hold;
        Notice(Drill->hold ? TEXT("Sherman braking   /   V   Resume") : TEXT("Sherman moving"),1.4f);
    }
    const auto& Body=Soldier();
    const auto& Actor=War.units[Player().Man()];
    const bool Crew=!Player().Defender();
    const bool Gun=Body.gun>=0;
    const bool Shift=Held(EKeys::LeftShift)||Held(EKeys::RightShift);
    auto& Cmd=FootInput;
    Cmd.forward=Axis(EKeys::W,EKeys::S);
    Cmd.side=Axis(EKeys::D,EKeys::A);
    Cmd.lean=Axis(EKeys::E,EKeys::Q);
    Cmd.aiming=Held(EKeys::RightMouseButton);
    Cmd.steady=Shift && Cmd.aiming;
    Cmd.sprint=Shift && !Cmd.aiming;
    Cmd.use=Held(EKeys::LeftMouseButton);
    Cmd.tool=Crew ? Held(EKeys::T) : Body.kit==Kit::Glasses && Held(EKeys::G);
    double DX=0.,DY=0.;
    PC.GetInputMouseDelta(DX,DY);
    const double Speed=(Gun?.00168:.00218)*(1.-(Gun?.71:Body.kit==Kit::Glasses?.79:.46)*AimBlend)*(Cmd.steady?.61:1.);
    const double Yaw=DX*Speed+Axis(EKeys::Right,EKeys::Left)*Dt*(Shift?.19:1.36);
    const double Pitch=DY*Speed+Axis(EKeys::Up,EKeys::Down)*Dt*(Shift?.12:.78);
    Cmd.yaw=Wrap(Cmd.yaw+Yaw);
    Cmd.pitch=Clamp(Cmd.pitch+Pitch,Gun?-.14:-1.31,Gun?.32:1.31);
    if (Body.task==Task::Repair && Cmd.tool)
    {
        // Settle the sight line onto the track as the crewman kneels.
        // Letting go immediately gives the mouse back to the player.
        const double Turn=1.-std::exp(-Dt*8.5);
        const double Side=War.wear.TrackSide();
        Cmd.yaw=Wrap(Cmd.yaw+Wrap(Tank.hull.yaw-Side*Pi*.5-Cmd.yaw)*Turn);
        Cmd.pitch+=(-.51-Cmd.pitch)*Turn;
    }
    TurnLag=Clamp(TurnLag*std::exp(-Dt*13.)+Yaw,-.15,.15);
    LiftLag=Clamp(LiftLag*std::exp(-Dt*13.)+Pitch,-.16,.16);
    if (Gun)
    {
        const double Center=War.units[FirstGun+Body.gun].yaw;
        Cmd.yaw=Wrap(Center+Clamp(Wrap(Cmd.yaw-Center),-.89,.89));
    }
    if (Tap(EKeys::SpaceBar) && !Gun)
    {
        if (FacingHull(Tank,Actor,Body) && !Body.Riding() && std::abs(Tank.hull.speed)>GrabSpeed)
            Notice(TEXT("Sherman moving too fast to grab"),1.2f);
        else
        {
            RemoteSample();
            LastSend=NetTime;
            Submit(Action::Jump);
        }
    }
    if (Crew && War.health)
    {
        const int Station=Tap(EKeys::Two)?0:Tap(EKeys::Three)?1:Tap(EKeys::Four)?2:-1;
        if (Station>=0)
        {
            if (Raid.Busy(Station)) Notice(TEXT("Station occupied"),1.25f);
            else if (!AtHull(Tank,Actor.p)) Notice(TEXT("Move alongside the Sherman to board"),1.3f);
            else if (std::abs(Tank.hull.speed)>GrabSpeed) Notice(TEXT("Wait for the Sherman to slow"),1.3f);
            else Submit(Action::Transfer,{double(Station)});
        }
    }
    if (!Crew && Tap(EKeys::F))
    {
        if (!Gun && Raid.NearGun(War,Player().Man())<0) Notice(TEXT("Move closer to an unmanned gun"),1.25f);
        else Submit(Action::UseGun);
    }
    if (!Gun)
    {
        if (Tap(EKeys::C)) Submit(Action::Posture,{Body.stance==Stance::Crouch?0.:1.});
        if (Tap(EKeys::Z)) Submit(Action::Posture,{Body.stance==Stance::Prone?0.:2.});
        if (!Crew)
        {
            if (Tap(EKeys::One)) Submit(Action::Equip,{double(Body.Allows(Kit::Launcher)?Kit::Launcher:Body.Personal())});
            if (Tap(EKeys::Two)) Submit(Action::Equip,{double(Body.Personal())});
            if (Tap(EKeys::Three) && Body.Allows(Kit::Mine,Raid.range)) Submit(Action::Equip,{double(Kit::Mine)});
            if (Tap(EKeys::B) && Body.specialty==Specialty::Scout)
                Submit(Action::Equip,{double(Body.kit==Kit::Glasses?Body.Personal():Kit::Glasses)});
            if (Tap(EKeys::X)) Submit(Action::Salvage);
        }
        if (Tap(EKeys::R)) Submit(Action::Reload);
    }
    if (Tap(EKeys::LeftMouseButton) && !Body.Busy() && (Gun || Body.kit!=Kit::Mine))
    {
        if (!Raid.Fighting()) Notice(TEXT("Weapons unlock when the race starts"),1.2f);
        else if (!Gun && Body.kit==Kit::Launcher && Body.stance==Stance::Prone)
            Notice(TEXT("Kneel or stand to shoulder the launcher"),1.35f);
        else if (!Gun && Body.kit==Kit::Launcher && Body.ads<.90)
            Notice(TEXT("Hold RMB to shoulder the launcher"),1.25f);
        else
        {
            // Send the look sample before the trigger instead of letting
            // the last mouse movement wait for the next motion packet.
            RemoteSample();
            LastSend=NetTime;
            Submit(Action::FireFoot);
        }
    }
    return true;
}

void FPatrolRuntime::AmbushCamera(Vec& Eye,Vec& Facing,double& Field,double& Roll,double Dt)
{
    if (Mode==EPatrolView::Interior || Shifting())
    {
        const double T=SeatProgress();
        if ((MovingSeat() || Shifting()) && !Clearing())
        {
            if (FromCupola && ToSeat()==ExitSeat)
            {
                // Already above the rim. Keep the current sight line while
                // letting go of the grips and stepping out onto the roof.
                const auto& H=Tank.hull;
                const auto Start=ExitLook*Patrol::View::Transform({H.position,H.yaw,H.pitch.value,H.roll.value});
                const double S=Smooth(SeatOffset,1.,T);
                const Vec A=Patrol::View::Metres(Start.GetLocation());
                const Vec B=H.Point(StationHatch(Tank,2).landing)+Vec{0.,0.,EyeCrouch};
                Eye=A+(B-A)*S+Vec{0.,0.,.093*std::sin(Pi*S)};
                const auto End=Patrol::View::Axis(Direction(H.yaw+Tank.gun.bearing,-.29)).Rotation().Quaternion();
                const FVector Ahead=FQuat::Slerp(Start.GetRotation(),End,S).GetForwardVector();
                Facing={Ahead.X,Ahead.Y,Ahead.Z};
                Roll=0.;
                Field=62.;
                return;
            }
            const auto Pose=Art::StationLook(FromSeat(),ToSeat(),T);
            const auto Mount=Patrol::View::Cabin(Tank,FromSeat(),ToSeat());
            Eye=Patrol::View::Metres(Mount.TransformPosition(Patrol::View::Cm(Pose.p)));
            const FVector Axis=Mount.TransformVectorNoScale(Patrol::View::Axis(Direction(Pose.yaw,Pose.pitch)));
            Facing={Axis.X,Axis.Y,Axis.Z};
            Roll=Pose.roll/Deg;
            Field=68.;
            if (ToSeat()==ExitSeat)
            {
                const auto Hatch=StationHatch(Tank,FromSeat());
                const double Blend=Smooth(.78,.989,T);
                Eye=Eye+(Tank.hull.Point(Hatch.landing)+Vec{0.,0.,EyeCrouch}-Eye)*Blend;
                Facing=Art::Unit(Facing+(Direction(Tank.hull.yaw+Hatch.bearing,-.29)-Facing)*Blend);
                Field-=6.*Blend;
            }
            return;
        }
        const double Pull=Clearing()?Smooth(.19,.76,T):0.;
        const double Dip=std::sin(Pi*T);
        const double Bob=std::sin(Pi*4.*T)*Dip;
        Eye={-2.65-.14*Pull+.12*Bob,.052*Bob-.15*Pull,-54.88-.071*Dip-.032*Bob};
        Facing=Direction(-.05-.081*Pull+.049*Bob,-.285-.25*Pull-.056*Bob);
        Roll=4.4*Bob-2.8*Dip;
        Field=64.;
        return;
    }
    const auto& Body=Roam.Active?Roam.Body:EyeBody();
    const Enemy& Man=Roam.Active?Roam.Walker:War.units[EyeMan()];
    const double K=1.-std::exp(-Dt*18.);
    StanceEye+=(Body.EyeHeight()-StanceEye)*K;
    const double Aim=WatchingFinish() && Body.gun<0 ? 1.-Smooth(.65,1.37,DeathTime) : 1.;
    AimBlend+=(Smooth(0.,1.,Body.ads)*Aim-AimBlend)*(1.-std::exp(-Dt*32.));
    // Integrate actual distance. Multiplying the entire trip by a new stride
    // on every stance change used to snap both the camera and the weapon.
    const double Advance=(Body.travel-Stride)*K;
    Stride+=Advance;
    if (Advance>0. && Advance<.5) GaitPhase=Wrap(GaitPhase+Advance*Pi/Body.StepLength());
    const double Speed=(Raid.Finished() && !Roam.Active) || Body.support==Support::Air?0.:Clamp(Body.velocity.Length()/3.1);
    const double Sway=1.-.94*AimBlend;
    const double StepMotion=GaitPhase;
    const double Kick=KickTime>0.?std::exp(-KickTime*10.)*std::sin(KickTime*32.):0.;
    const double Jolt=Raid.Finished()?0.:.017*Flinch*std::sin(Clock*38.);
    if (Body.gun>=0)
    {
        const Enemy& Gun=War.units[FirstGun+Body.gun];
        Eye=GunEye(Gun)+(Direction(Gun.aim).Right()*.483-Direction(Gun.aim)*.68+Vec{0.,0.,.611})*(1.-AimBlend);
        Facing=Direction(Gun.aim,Gun.elevation+.059*Kick+Jolt-.088*(1.-AimBlend));
        Field=51.-33.*AimBlend;
        Roll=Kick*1.1;
        return;
    }
    const double Steady=Body.kit==Kit::Glasses?0.:FootInput.steady && !Body.winded && Body.ads>.95?.32+.68*Body.shock:1.;
    if (Body.down)
    {
        Eye=Man.p+Vec{0,0,std::max(.18,StanceEye-.2)};
        Facing=Direction(Body.yaw,.047);
        Roll=67.*(1.-Smooth(.21,1.36,StanceEye));
        Field=61.;
        return;
    }
    const double Yaw=SpectatingSquad()?Body.yaw:FootInput.yaw;
    const double Pitch=SpectatingSquad()?Body.pitch:FootInput.pitch;
    const Vec Side=Direction(Yaw).Right();
    Eye=Man.p+Side*(Body.lean+.018*Speed*std::sin(StepMotion)*Sway)+
        Vec{0,0,StanceEye-.14*std::abs(Body.lean)+Speed*Sway*.024*std::sin(2.*StepMotion)};
    const double Pull=Body.task==Task::Climb ? std::sin(Pi*Clamp(1.-Body.remaining/ClimbSeconds)) : 0.;
    const double Vertical=Pitch+WeaponSway(Body,War.elapsed,false)*AimBlend*Steady+
        (Automatic(Body.kit)?.022:.048)*Kick+Jolt-.19*Pull;
    Facing=Direction(Yaw+WeaponSway(Body,War.elapsed,true)*AimBlend*Steady,Vertical);
    Roll=Body.lean*24.+Speed*Sway*.63*std::sin(StepMotion)+Jolt*57.+Kick+Pull*3.9;
    Field=62.-AimBlend*(Body.kit==Kit::Glasses?50.:Body.kit==Kit::Rifle?26.:Body.kit==Kit::Pistol?13.:20.)+4.*Speed*Sway;
}
