#include "PatrolOverlay.h"

namespace PatrolUI
{
using namespace Patrol;

static const TCHAR* DesignationFor(Unit Kind)
{
    switch (Kind)
    {
        case Unit::Panzer: return TEXT("PANZER IV");
        case Unit::Gun88: return TEXT("88 MM   /   PAK 43");
        case Unit::Pak38: return TEXT("50 MM   /   PAK 38");
        case Unit::Luchs: return TEXT("LUCHS");
        case Unit::Panther: return TEXT("PANTHER");
        case Unit::Tiger: return TEXT("TIGER I");
        case Unit::Rocket: return TEXT("PANZERSCHRECK");
        default: return TEXT("SHERMAN");
    }
}

void FOverlay::Binoculars() const
{
    const double X=W*.5,Y=H*.5;
    const double R=H*.422, D=R*.425;
    const Color Glass(.003f,.007f,.005f,.987f);
    Rect(0,0,W,Y-R+1,Glass);
    Rect(0,Y+R-1,W,Y-R+1,Glass);
    const int Strips=FMath::Max(340,FMath::RoundToInt(H*Scale));
    for (int I=0; I<Strips; ++I)
    {
        const double V=(I+.5)*2./Strips-1.;
        const double A=R*std::sqrt(1.-V*V);
        const double B=X-D-A;
        const double V0=Y-R+I*(2.*R/Strips);
        Rect(0,V0,B,2.*R/Strips+1,Glass);
        Rect(W-B,V0,B,2.*R/Strips+1,Glass);
        if (A<D) Rect(X-D+A,V0,2.*(D-A),2.*R/Strips+1,Glass);
        for (double Side : {-1.,1.})
            Rect(X+Side*(D+A)-2.,V0,4.,2.*R/Strips+.1,Dark);
    }
    const Color Cross(.018f,.031f,.021f,.95f);
    for (int I=-10;I<=10;++I)
    {
        if (I==0) continue;
        const double U=X+I*R*.049;
        Line(U,Y,U,Y+(I%5?7:16),Cross,1.8);
    }
    Line(X-R*.571,Y,X-10,Y,Cross,1.8);
    Line(X+10,Y,X+R*.571,Y,Cross,1.8);
    Line(X,Y+9,X,Y+27,Cross,2.);
    Ring(X,Y,4.,Cross,1.8);
    if (!Sim.Ambushing)
        Label(FString::Printf(TEXT("%.0fx    %03d m"),Sim.Zoom,int32(FMath::RoundToInt(Sim.Range))),X,Y+R*.557,13,Gold,true,true);
}

void FOverlay::Targets() const
{
    const auto& War=Sim.War;
    const auto& Tank=Sim.Tank;
    const bool Over=Sim.Mode==EPatrolView::Overhead;
    const bool Driver=Sim.Mode==EPatrolView::Driver;
    const bool Scout=Sim.Mode==EPatrolView::Commander;
    const double X=W*.5,Y=H*.5;
    auto Project=[&](Vec P,FVector2D& Result)
    {
        if (!PC.ProjectWorldLocationToScreen(Patrol::View::Cm(P),Result,true)) return false;
        Result/=Scale;
        return Result.X>28 && Result.X<W-28 && Result.Y>75 && Result.Y<H-110;
    };
    const bool OnlyScout=Sim.Can(Seat::Commander) && !Sim.Can(Seat::Gunner);
    if (Over)
    {
        FVector2D Bore;
        if (Project(Sim.Impact,Bore))
        {
            const Color C=Sim.IsHit?Gold:Ivory;
            Ring(Bore.X,Bore.Y,10.,Shadow,3.);
            Ring(Bore.X,Bore.Y,10.,C,1.48);
            Reticle(Bore.X,Bore.Y,C,14.);
        }
        if (Sim.Pointing)
        {
            const double PX=Sim.Pointer.X*W,PY=Sim.Pointer.Y*H;
            Reticle(PX,PY,OnlyScout?Cyan:Sim.Aimed?Ivory:Gold,17.);
            if (!Sim.Aimed && !OnlyScout) Label(TEXT("TRAVERSING"),Clamp(PX,60.,W-60.),PY<H-65.?PY+33:PY-33,10,Gold,true,true);
        }
    }
    if (War.mark.time>0.)
    {
        FVector2D P;
        if (Project(War.mark.point,P) && (Driver || Over || (P-FVector2D(X,Y)).Size()<H*.388))
        {
            // Keep the optical centre clear for the shell, impact and scar.
            const double R=Over ? 23. : 9.;
            if (!Over) P.Y-=49.;
            for (int I=0;I<4;++I)
            {
                const double A=I*Pi*.5, B=A+Pi*.5;
                Line(P.X+R*std::cos(A),P.Y+R*std::sin(A),P.X+R*std::cos(B),P.Y+R*std::sin(B),Shadow,4.);
                Line(P.X+R*std::cos(A),P.Y+R*std::sin(A),P.X+R*std::cos(B),P.Y+R*std::sin(B),Cyan,2.1);
            }
        }
        Rect(28,114,268,42,Ink);
        Label(FString::Printf(TEXT("MARK   %03d m    %02d s"),int32(FMath::RoundToInt((War.mark.point-Tank.hull.position).Length())),
            int32(FMath::CeilToInt(War.mark.time))),46,135,12,Cyan,false,true);
        if (Sim.Can(Seat::Gunner)) Label(TEXT("G"),269,135,13,Gold,true,true);
    }
    int Threat=-1;
    double Lock=0.;
    for (int I=0;I<War.count;++I)
    {
        const Enemy& E=War.units[I];
        if (!E.Up()) continue;
        if (E.sees && E.lock>Lock) { Threat=I; Lock=E.lock; }
        if (!(Over || Driver) || (E.spotted<=0. && Sim.Observed!=I)) continue;
        const Vec P=E.AimAt();
        if (Sim.Observed!=I && War.Trace(Sim.Land,Tank.hull.Point({0.,0.,3.16}),P).actor!=I) continue;
        FVector2D At;
        const double Extra=E.Tank() ? 1.44 : .94;
        if (!Project(P+Vec{0,0,Extra},At)) continue;
        const double U=Clamp(At.X,121.,W-121.), V=Clamp(At.Y-24.,100.,H-147.);
        if ((U<390. && V<180.) || (U>W-353. && V<120.) ||
            (E.lock>.14 && E.sees && std::abs(U-X)<235. && V<143.)) continue;
        const double HP=double(E.hp)/Stats(E.kind).hp;
        Rect(U-89,V-14,178,29,Ink);
        Label(DesignationFor(E.kind),U,V-1,11,Ivory,true,true);
        Rect(U-89,V+14,178,3,Dark);
        Rect(U-89,V+14,178*HP,3,Red);
    }
    if (Sim.IsHit && !Driver && !Over && Sim.Observed>=0 && (!Scout || Sim.Zoom>1.))
    {
        const Enemy& E=War.units[Sim.Observed];
        // Keep the silhouette and the horizontal stadia clear at high zoom.
        const double V=Y+H*(Scout?.181:.212);
        Rect(X-116,V-21,232,42,Ink);
        Label(DesignationFor(E.kind),X,V-4,13,Ivory,true,true);
        Rect(X-94,V+13,188,3,Dark);
        Rect(X-94,V+13,188.*E.hp/Stats(E.kind).hp,3,Red);
    }
    if (Threat>=0 && Lock>.14)
    {
        const auto& E=War.units[Threat];
        const Vec D=E.p-Tank.hull.position;
        const double Angle=Wrap(std::atan2(D.y,D.x)-Tank.hull.yaw);
        const int32 Hour=FMath::RoundToInt(Angle*6./Pi);
        Rect(X-141,85,282,40,Ink);
        Label(FString::Printf(TEXT("%s   /   %d O'CLOCK"),DesignationFor(E.kind),Hour<=0?Hour+12:Hour),X,104,12,Red,true,true);
        Rect(X-141,124,282.*Lock,3,Red);
    }
    if (Sim.Danger>0.)
    {
        const double A=Wrap(Sim.DamageAngle-Sim.Lens.Rotation.Yaw*Deg)-Pi*.5;
        const double R=H*.276;
        for (int I=-10;I<10;++I)
        {
            const double U=A+.029*I, V=U+.029;
            Line(X+R*std::cos(U),Y+R*std::sin(U),X+R*std::cos(V),Y+R*std::sin(V),
                Color(1.f,.119f,.035f,float(Clamp(Sim.Danger))),6.);
        }
    }
    if (!Over && !Driver && !Scout && !Sim.Aimed)
        Label(TEXT("TRAVERSING"),X,Y-91,11,Gold,true,true);
}

void FOverlay::TraverseDial() const
{
    const auto& Gun=Sim.Tank.gun;
    const double X=W-172.,Y=H-201.;
    const double A=Wrap(Gun.bearing);
    const double U=std::sin(A), V=-std::cos(A);
    // Hull fixed at twelve o'clock. The needle follows the physical
    // turret, including lag or a damaged traverse motor, in any orbit.
    const Color Dial(.013f,.022f,.016f,.92f);
    Rect(X-145,Y-68,289,139,Dial);
    Rect(X-145,Y-68,3,139,Gold);
    const double O=X-72.;
    Ring(O,Y,52.,Pale,1.);
    for (int i=0;i<36;++i)
    {
        const double d=Pi*i/18.,s=std::sin(d),c=std::cos(d),r=i%3?48.:43.;
        Line(O+s*52,Y-c*52,O+s*r,Y-c*r,i%3?Pale:Ivory,i%3?1.:2.);
    }
    Rect(O-11,Y-22,22,45,Color(.258f,.324f,.22f));
    for (int s:{-1,1})
    {
        Rect(O+14*s-2.5,Y-23,5,46,Pale);
        Line(O,Y-32,O+7*s,Y-26,Ivory,2.);
    }
    Ring(O,Y,10.,Dark,6.);
    Ring(O,Y,10.,Gold,2.);
    Line(O-U*7,Y-V*7,O+U*46,Y+V*46,Shadow,7.);
    Line(O-U*7,Y-V*7,O+U*46,Y+V*46,Gold,3.3);
    for (double s:{-1.,1.})
        Line(O+U*49,Y+V*49,O+U*40+V*s*4,Y+V*40-U*s*4,Gold,2.7);
    const int Angle=FMath::RoundToInt(std::abs(A)/Deg);
    const TCHAR* Side=Angle==0?TEXT("AHEAD"):Angle==180?TEXT("REAR"):A>0.?TEXT("RIGHT"):TEXT("LEFT");
    Label(TEXT("TURRET  /  HULL"),X-2,Y-40,11,Pale,false,true);
    Label(FString::Printf(TEXT("%03d\u00b0  %s"),Angle,Side),X-2,Y-7,16,Gold);
    Label(FString::Printf(TEXT("EL  %+.1f\u00b0"),Gun.elevation/Deg),X-2,Y+29,12,Ivory,false,true);
}

void FOverlay::HullStatus(double Left,double Top) const
{
    const auto& War=Sim.War;
    const double Health=Clamp(double(War.health)/MaxHealth);
    const Color Hull=Health<.34?Red:Health<.65?Gold:Ready;
    const int Track=(War.damage&TrackFault)?War.wear.TrackSide():0;
    const bool Engine=(War.damage&EngineFault)!=0;
    const bool Turret=(War.damage&TraverseFault)!=0;
    Rect(Left,Top,316,114,Ink);
    Rect(Left,Top,3,114,Hull);

    // Fixed overhead silhouette, nose up. A broken track is a different
    // failure from reduced engine power or slower turret traverse.
    const double X=Left+46,Y=Top+60;
    Rect(X-17,Y-30,34,61,Color(.18f,.23f,.15f));
    for (int Side:{-1,1})
    {
        const double U=X+Side*23;
        const bool Out=Track==Side;
        Rect(U-4,Y-34,8,69,Out?Red:Pale);
        for (int J=-3;J<=3;++J) Rect(U-4,Y+J*9,8,1.5,Dark);
        if (Out) Rect(U-5,Y-5,10,9,Ink);
        Line(X,Y-36,X+14*Side,Y-30,Hull,2.);
    }
    for (int I=0;I<3;++I) Rect(X-12,Y+15+I*5,24,3,Engine?Gold:Pale);
    Rect(X-2,Y-47,4,29,Turret?Gold:Ivory);
    Ring(X,Y-6,14,Turret?Gold:Ivory,3.);
    Ring(X+4,Y-3,4,Turret?Gold:Pale,2.);
    Rect(Left+82,Top+12,1,90,Dark);
    const double A=Left+96;
    Label(!War.health?TEXT("LOST"):Health<.34?TEXT("CRITICAL"):TEXT("HULL"),A,Top+22,14,Hull);
    Label(FString::Printf(TEXT("%d / %d"),War.health,MaxHealth),A+112,Top+22,11,Ivory,true,true);
    Label(FString::Printf(TEXT("%d%%"),FMath::RoundToInt32(Health*100.)),A+182,Top+22,16,Hull,true);
    Rect(A,Top+40,204,7,Dark);
    if (Health>0.) Rect(A,Top+40,Health*204.,7,Hull);
    for (int J=1;J<10;++J) Rect(A+20.4*J,Top+40,1.25,7,Ink);
    const auto Part=[&](double U,double V,const TCHAR* Name,bool Broken,bool Link) {
        Label(Name,U,V,11,Broken?Ivory:Pale,false,true);
        Label(!Broken?TEXT("OK"):Link?TEXT("OUT"):TEXT("SLOW"),U+78,V,11,
            !Broken?Ready:Link?Red:Gold,true,true);
    };
    Part(A,Top+67,TEXT("L TRACK"),Track<0,true);
    Part(A+107,Top+67,TEXT("R TRACK"),Track>0,true);
    Part(A,Top+93,TEXT("ENGINE"),Engine,false);
    Part(A+107,Top+93,TEXT("TURRET"),Turret,false);
}

void FOverlay::MissionHUD() const
{
    const auto& War=Sim.War;
    const auto& Body=Sim.Tank.hull;
    const auto& Gun=Sim.Tank.gun;
    const bool Driver=Sim.Mode==EPatrolView::Driver;
    const bool Scout=Sim.Mode==EPatrolView::Commander;
    const bool Over=Sim.Mode==EPatrolView::Overhead;
    const double X=W*.5;
    const double B=H-117;
    Targets();
    Compass();
    Rect(28,24,268,77,Ink);
    Rect(28,24,3,77,Gold);
    Label(War.mission==Mission::Contact?TEXT("FIRST CONTACT"):TEXT("FOREST PATROL"),46,47,12,Gold,false,true);
    Label(FString::Printf(TEXT("%d / %d   DESTROYED"),War.count-War.Remaining(),War.count),46,78,18,Ivory);
    Rect(W-272,24,244,77,Ink);
    const TCHAR* Stations[]={TEXT("OVERHEAD"),TEXT("DRIVER"),TEXT("GUNNER"),TEXT("COMMANDER")};
    Label(Stations[int(Sim.Mode)],W-253,47,15,Ivory);
    if (Sim.Online)
    {
        Label(FString::Printf(TEXT("%d / 3   %s"),Sim.Team.Count(),Stations[Sim.Team.seats[Sim.Slot]+1]),W-253,78,11,Gold,false,true);
        Label(Sim.Host?TEXT("HOST"):TEXT("CREW"),W-73,47,10,Gold,true,true);
    }
    else Label(TEXT("V   VIEW     N   MAP"),W-253,78,11,Gold,false,true);
    if (Sim.Muted) Label(TEXT("MUTED"),W-78,118,10,Ivory,true,true);
    if (Sim.Online && !Sim.LocalAuthority() && Sim.NetTime-Sim.LastReceive>1.)
        Label(Sim.Remote ? TEXT("Waiting for server...") : TEXT("Waiting for host..."),X,201,16,Gold,true);

    HullStatus(28,B-22);
    Rect(28,B-62,316,36,Ink);
    Label(TEXT("M4A3"),44,B-44,13,Ivory);
    Label(FString::Printf(TEXT("%02d KM/H"),FMath::RoundToInt32(std::abs(Body.speed)*3.6)),163,B-44,13,Ivory,true,true);
    Label(Body.gear<0 ? TEXT("REVERSE") : Body.gear==0 ? TEXT("NEUTRAL") :
        FString::Printf(TEXT("GEAR  %d"),Body.gear),285,B-44,12,Gold,true,true);
    if (War.damage)
    {
        Rect(28,B-106,316,40,Ink);
        const auto Repair=(War.damage&TrackFault)?FString::Printf(TEXT("Y   Exit     T   Refit %s track"),War.wear.TrackSide()<0?TEXT("left"):TEXT("right")):
            War.repair>0. ? FString::Printf(TEXT("Repairing    %.1f s"),RepairSeconds-War.repair) :
            War.sinceHit<5. ? FString::Printf(TEXT("Wait %.1f s to repair"),5.-War.sinceHit) :
            Sim.Can(Seat::Driver) ? FString(TEXT("Stop and hold T to repair")) : FString(TEXT("Driver can repair while stopped"));
        Label(Repair,46,B-86,13,Ivory);
        Rect(46,B-70,278.*War.repair/RepairSeconds,3,Ready);
    }
    Rect(W-318,B,290,92,Ink);
    const bool Roof=Sim.AtRoof() && War.mg.Busy();
    if (Roof)
    {
        const auto& GunMG=War.mg;
        const bool Mounting=GunMG.state==MountState::Mounting;
        const double Total=Mounting ? MountSeconds : DismountSeconds;
        const bool Belt=GunMG.loading>0.;
        const double Fraction=GunMG.Manned() ? (Belt ? 1.-GunMG.loading/BeltSeconds :
            double(GunMG.rounds)/RoofGun::BeltSize) : 1.-GunMG.remaining/Total;
        Label(TEXT("M2    /    .50 CAL"),W-299,B+21,13,Ivory);
        Label(FString::Printf(TEXT("%d SPARE"),GunMG.spare),W-80,B+21,11,Pale,true,true);
        const auto Status=!GunMG.Manned() ? FString::Printf(TEXT("%s   %.1f s"),Mounting ?
            TEXT("MOUNTING") : TEXT("DISMOUNTING"),GunMG.remaining) :
            Belt ? FString::Printf(TEXT("NEW BELT   %.1f s"),GunMG.loading) :
            GunMG.rounds ? FString::Printf(TEXT("%03d   /   100"),GunMG.rounds) : FString(TEXT("EMPTY"));
        const Color C=!GunMG.Manned() || Belt ? Gold : GunMG.rounds?Ready:Red;
        Label(Status,W-299,B+55,17,C);
        Rect(W-299,B+79,252,4,Dark);
        Rect(W-299,B+79,252.*Clamp(Fraction),4,C);
    }
    else
    {
        const bool AP=Gun.round==Shell::AP, Loaded=Gun.reload<=0.;
        Label(AP?TEXT("AP   /   ARMOR PIERCING"):TEXT("HE   /   HIGH EXPLOSIVE"),W-299,B+21,13,Ivory);
        if (Sim.Can(Seat::Gunner)) Label(TEXT("B"),W-58,B+21,12,Gold,true,true);
        Label(Loaded?TEXT("READY"):FString::Printf(TEXT("LOADING   %.1f s"),Gun.reload),W-299,B+55,19,Loaded?Ready:Gold);
        Label(TEXT("75 MM"),W-77,B+56,11,Pale,true,true);
        Rect(W-299,B+79,252,4,Dark);
        Rect(W-299,B+79,252.*(1.-Gun.reload/LoadSeconds),4,Loaded?Ready:Gold);
    }
    if (Scout || (Sim.AtRoof() && War.Exposed()))
    {
        Rect(X-179,138,358,31,Ink);
        Label(War.mg.closeAfter ? TEXT("EXPOSED   /   RETURNING TO COVER") :
            War.hatchOpen?TEXT("EXPOSED   /   O  TAKE COVER"):TEXT("CLOSING HATCH"),X,154,11,Red,true,true);
    }
    else if (War.DriverLost())
        Label(Sim.Watching()?TEXT("SPECTATING    /    GUNNER"):
            War.commanderAlive?TEXT("DRIVER LOST"):TEXT("DRIVER AND COMMANDER LOST"),X,153,12,Red,true,true);
    else if (!War.commanderAlive)
        Label(Sim.Watching()?TEXT("COMMANDER LOST    /    SPECTATING"):TEXT("COMMANDER LOST"),X,153,12,Red,true,true);
    else if (War.Exposed()) Label(TEXT("COMMANDER EXPOSED"),X,153,11,Gold,true,true);
    const TCHAR* Help=Sim.Watching() ? (War.DriverLost()?TEXT("N  Map     H  Help"):TEXT("V  Watch driver or gunner     N  Map     H  Help")) :
        Roof ? (War.mg.Manned()?TEXT("Mouse  Aim   Shift  Fine   LMB  Fire   E  Leave   J  Mark"):
            TEXT("Exposed until clear of the gun    O  Take cover")) :
        Scout ? TEXT("E  Mount .50   O  Close   RMB  Binoculars   F  Mark") :
        Driver ? TEXT("WASD  Drive   Space  Brake   T  Repair   N  Map   H  Help") :
        !Over ? TEXT("WASD  Aim   LMB  Fire   RMB  .30   Z  Zoom   B  Shell") :
        Sim.AtRoof() && War.Outside() ? TEXT("E  Mount .50   O  Close   J  Mark   RMB  Orbit") :
        Sim.Can(Seat::Driver) && Sim.Can(Seat::Gunner) ? TEXT("WASD  Drive   Arrows  Aim   LMB  Fire   B  Shell   3  Sight") :
        Sim.Can(Seat::Driver) ? TEXT("WASD  Drive   Space  Brake   RMB  Orbit   N  Map   H  Help") :
        Sim.Can(Seat::Gunner) ? TEXT("Arrows  Aim   LMB  Fire   B  Shell   G  Marked aim") :
        TEXT("O  Hatch   E  Mount .50   LMB  Mark   RMB  Orbit");
    Rect(X-279,H-65,558,39,Ink);
    Label(Help,X,H-45,11,Ivory,true,true);
    if (Sim.NoticeTime>0.)
    {
        Rect(X-204,H-150,408,42,Ink);
        Label(Sim.Message,X,H-129,14,Gold,true);
    }
    else if (War.outcome==Outcome::Waiting && !Sim.Paused)
    {
        Rect(X-226,H-150,452,42,Ink);
        Label(TEXT("Move, fire or mark to begin the engagement"),X,H-129,14,Ivory,true);
    }
}

void FOverlay::Map() const
{
    const double X=W*.5,Y=H*.5;
    Rect(0,0,W,H,Color(.001f,.004f,.003f,.45f));
    Rect(X-436,Y-312,872,624,Panel);
    Rect(X-436,Y-312,872,4,Gold);
    Label(TEXT("ARDENNES   /   FIELD MAP"),X-390,Y-268,16,Ivory);
    Label(TEXT("N   CLOSE MAP"),X+240,Y-268,11,Gold,false,true);
    const auto Project=[&](Vec V) { return FVector2D(X+(V.x-44.)*2.46,Y+(V.y-56.)*2.46); };
    Rect(X-393,Y-236,786,472,Dark);
    for (int I=-7;I<=7;++I) Line(X+I*49.2,Y-236,X+I*49.2,Y+236,Color(.19f,.22f,.16f,.41f));
    for (int I=-4;I<=4;++I) Line(X-393,Y+I*49.2,X+393,Y+I*49.2,Color(.19f,.22f,.16f,.41f));
    for (const auto& O:Sim.Land.objects)
    {
        if (!O.Tree() && O.kind!=Kind::Cottage) continue;
        const FVector2D P=Project(O.base);
        if (std::abs(P.X-X)>384 || std::abs(P.Y-Y)>229) continue;
        if (O.kind==Kind::Cottage) Rect(P.X-9,P.Y-7,18,14,Gold);
        else Rect(P.X-1.5,P.Y-1.5,3.,3.,Color(.12f,.173f,.103f,.63f));
    }
    auto Road=[&](Vec A,Vec B)
    {
        const auto P=Project(A),Q=Project(B);
        Line(P.X,P.Y,Q.X,Q.Y,Color(.48f,.411f,.225f,.91f),9.);
    };
    for (int I=0;I<=606; I+=2) Road(Route(I),Route(I+2));
    for (int I=6;I<99;I+=2) Road({Crossing(I),double(I)},{Crossing(I+2),double(I+2)});
    Label(TEXT("N"),X+312,Y-204,13,Gold,true,true);
    Line(X+328,Y-205,X+366,Y-205,Gold,2.);
    Line(X+357,Y-211,X+366,Y-205,Gold,2.);
    Line(X+357,Y-199,X+366,Y-205,Gold,2.);
    for (int I=0;I<Sim.War.count;++I)
    {
        const Enemy& E=Sim.War.units[I];
        const auto P=Project(E.p);
        if (E.Up() && (E.spotted>0. || I==Sim.Observed))
        {
            Ring(P.X,P.Y,10.,Red,3.);
            Label(DesignationFor(E.kind),P.X,P.Y-21,10,Ivory,true,true);
        }
        else if (!E.Up())
        {
            Line(P.X-6,P.Y-6,P.X+6,P.Y+6,Pale,2.);
            Line(P.X-6,P.Y+6,P.X+6,P.Y-6,Pale,2.);
        }
    }
    if (Sim.War.mark.time>0.)
    {
        const auto P=Project(Sim.War.mark.point);
        Ring(P.X,P.Y,15.,Cyan,2.);
    }
    const auto& Body=Sim.Tank.hull;
    const auto P=Project(Body.position);
    const auto A=Project(Body.position+Direction(Body.yaw)*9.);
    const auto B=Project(Body.position+Direction(Body.yaw+Sim.Tank.gun.bearing)*17.);
    Ring(P.X,P.Y,10.,Ready,3.);
    Line(P.X,P.Y,A.X,A.Y,Ready,5.);
    Line(P.X,P.Y,B.X,B.Y,Ivory,1.75);
    Label(TEXT("SHERMAN"),X-385,Y+269,11,Ready,false,true);
    Label(TEXT("CONTACT"),X-235,Y+269,11,Red,false,true);
    Label(TEXT("CREW MARK"),X-91,Y+269,11,Cyan,false,true);
    Label(TEXT("Battle continues with map open"),X+132,Y+269,12,Pale);
}
}
