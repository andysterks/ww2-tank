#include "PatrolOverlay.h"
#include "Engine/Texture2D.h"

namespace PatrolUI
{
using namespace Patrol;
static const Color Brass(.67f,.52f,.286f), Marking(.635f,.634f,.473f);

// The eyepiece is physical masking. Hiding the HUD removes the instruments,
// never the restricted view. Preserve a fixed opening at all aspect ratios.
void FOverlay::Vision() const
{
    const bool Driver=Sim.Mode==EPatrolView::Driver;
    const double X=W*.5,Y=H*.5,K=std::min(W/2048.,H/1152.);
    const double L=X-1024*K,T=Y-576*K;
    const Color Outside(0,0,0);
    if (L>0.) { Rect(0,0,L+1,H,Outside); Rect(W-L-1,0,L+1,H,Outside); }
    if (T>0.) { Rect(0,0,W,T+1,Outside); Rect(0,H-T-1,W,T+1,Outside); }
    if (!Driver)
    {
        // The six glass blocks stay with the turret. As the commander turns
        // their head, the uprights cross the view at 60 degree intervals.
        const double Focal=862.*K/std::tan(41.*Deg);
        for (int I=0; I<6; ++I)
        {
            const double A=Wrap((I+.5)*Pi/3.-Sim.CupolaAngle());
            if (std::abs(A)>44.*Deg) continue;
            const double U=X+Focal*std::tan(A);
            const double B=Focal*1.75*Deg/Square(std::cos(A));
            for (double Sign : {-1.,1.})
            {
                for (int J=0;J<16;++J)
                {
                    const double Z=Sign*(B+J*K);
                    Rect(U+Z-K*.5,Y-257*K,1.4*K,514*K,Color(.002f,.005f,.004f,.58f-.035f*J));
                }
            }
            Rect(U-B,Y-261*K,B*2,522*K,Color(.004f,.006f,.005f));
            Rect(U-.66*B,Y-261*K,B*1.31,K*522,Color(.026f,.033f,.023f));
            Rect(U-.66*B,Y-261*K,2*K,K*522,Color(.091f,.099f,.064f));
            Rect(U+.53*B,Y-261*K,4*K,K*522,Color(.013f,.017f,.012f));
            for (double Sign : {-1.,1.}) Ring(U,Y+Sign*209*K,8*K,Shadow,6*K);
        }
    }
    Hud.DrawTexture(Driver?Hud.Periscope.Get():Hud.Cupola.Get(),L*Scale,T*Scale,2048*K*Scale,1152*K*Scale,
        0,0,1,1,FLinearColor::White,BLEND_Translucent);
    if (!Driver)
    {
        const double Blind=Smooth(.18,.58,Sim.War.hatch);
        if (Blind>0.) Rect(0,0,W,H,Color(0,0,0,float(Blind)));
    }
}

static void Dial(const FOverlay& UI,double X,double Y,double Value,const TCHAR* Units)
{
    const Color Rim(.104f,.119f,.091f), ScaleInk(.691f,.663f,.476f);
    UI.Ring(X,Y,31.,Color(.009f,.009f,.007f),61.);
    UI.Ring(X,Y,61.,Shadow,8.);
    UI.Ring(X,Y,61.,Rim,3.);
    UI.Ring(X,Y,55.,Color(.05f,.052f,.037f),3.);
    auto angle=[](double t){return (131.+t*278.)*Deg;};
    for (int I=0; I<=30; ++I)
    {
        const double A=angle(I/30.),C=std::cos(A),S=std::sin(A);
        const double R=I%5?45.:40.;
        UI.Line(X+C*50,Y+S*50,X+C*R,Y+S*R,ScaleInk,I%5?1.:2.3);
        if (!(I%5)) UI.Label(FString::FromInt(I),X+C*31.,Y+S*31.,9.,ScaleInk,true,true);
    }
    UI.Label(Units,X,Y+42,8.,Brass,true,true);
    const double D=angle(Clamp(Value/30.)), C=std::cos(D), S=std::sin(D);
    UI.Line(X-10*C,Y-10*S,X+44*C,Y+44*S,Shadow,6.);
    UI.Line(X-10*C,Y-10*S,X+44*C,Y+44*S,Color(.96f,.403f,.139f),2.6);
    UI.Ring(X,Y,3.,Rim,5.);
}

void FOverlay::Station() const
{
    const bool Driver=Sim.Mode==EPatrolView::Driver;
    const auto& War=Sim.War;
    const auto& Hull=Sim.Tank.hull;
    const double X=W*.5,Y=H*.5,K=std::min(W/2048.,H/1152.);
    const double B=Y+K*(Driver?460.:493.);
    const Color Warn(.991f,.362f,.139f);
    Label(Driver?TEXT("DRIVER    /    M6"):TEXT("COMMANDER    /    CUPOLA"),80.,Y-507*K,12,Brass,false,true);
    if (Sim.Muted) Label(TEXT("MUTED"),Sim.Ambushing?W-266.:W-131.,Y-507*K,11,Brass,true,true);
    Compass();
    if (Sim.Ambushing || War.Active()) HullStatus(W-344.,H-139.);
    if (Driver)
    {
        if (!Sim.Chart && Sim.Can(Seat::Driver))
        {
            // The driver and ball mount are on opposite sides of the hull.
            // Trace the moving bore to the first surface, even on a slope.
            const auto& Aim=Sim.BowTarget;
            const auto Bore=War.SightBow(Sim.Land,Sim.Tank,Aim);
            const bool Side=std::abs(Aim.yaw)>=BowAim::Arc-1.e-6;
            const bool End=Aim.pitch<=BowAim::Low+1.e-6 || Aim.pitch>=BowAim::High-1.e-6;
            const bool Moving=Sim.BowGuide>0.;
            FVector2D Projected;
            if (PC.ProjectWorldLocationToScreen(Patrol::View::Cm(Bore.point),Projected,true))
            {
                const double U=Clamp(Projected.X/Scale,X-665*K,X+665*K);
                const double V=Clamp(Projected.Y/Scale,Y-163*K,Y+163*K);
                const Color Stroke=Side || End ? Gold : Moving ? Ivory : Brass;
                for (const double Sign : {-1.,1.})
                {
                    const double A=U+8.*Sign;
                    Line(A,V-6.,A,V+6.,Shadow,4.5);
                    Line(A,V,U+18.*Sign,V,Shadow,4.5);
                    Line(A,V-6.,A,V+6.,Stroke,1.9);
                    Line(A,V,U+18.*Sign,V,Stroke,1.9);
                }
            }
            if (Moving)
            {
                const TCHAR* Stop=Side?(Aim.yaw<0.?TEXT("LEFT LIMIT"):TEXT("RIGHT LIMIT")):
                    End?(Aim.pitch<0.?TEXT("LOW LIMIT"):TEXT("HIGH LIMIT")):TEXT("C  CENTER");
                Label(FString::Printf(TEXT("BOW    %+.1f°    %+.1f°     /     %s"),Aim.yaw/Deg,Aim.pitch/Deg,Stop),
                    X,Y+310*K,11,Side || End?Gold:Marking,true,true);
            }
        }
        Dial(*this,X-445.,B,std::abs(Hull.speed)*2.23694,TEXT("MPH"));
        Dial(*this,X-304.,B,Hull.rpm*.01,TEXT("RPM x100"));
        const FString Gear=Hull.gear<0?TEXT("R"):!Hull.gear?TEXT("N"):FString::FromInt(Hull.gear);
        Label(FString::Printf(TEXT("%02d KM/H"),FMath::RoundToInt32(std::abs(Hull.speed)*3.6)),
            X+278.,B-12,15,Marking,true,true);
        Label(FString::Printf(TEXT("GEAR %s"),*Gear),X+278.,B+17,12,Brass,true,true);
        Label(Sim.Watching()?FString(TEXT("Commander lost   /   V  Change spectator view")):
            War.bow.loading>0.?FString::Printf(TEXT("BOW .30    /    NEW BELT   %.1f s"),War.bow.loading):
            FString::Printf(TEXT("WASD  DRIVE    MOUSE  AIM    RMB  BOW .30   %03d"),War.bow.rounds),X,B+29.,11,Marking,true,true);
        if (War.damage)
        {
            const TCHAR* Part=(War.damage&TrackFault)?TEXT("Track"):(War.damage&EngineFault)?TEXT("Engine"):TEXT("Turret");
            const FString Prompt=(War.damage&TrackFault)?FString::Printf(TEXT("Y   Exit     Hold T at %s track"),War.wear.TrackSide()<0?TEXT("left"):TEXT("right")):
                War.repair>0.?FString::Printf(TEXT("Repair   %.1f s"),RepairSeconds-War.repair):
                War.sinceHit<5.?FString::Printf(TEXT("Wait   %.1f s"),5.-War.sinceHit):TEXT("Stop and hold T");
            Label(FString::Printf(TEXT("%s damaged   /   %s"),Part,*Prompt),X,Y+K*374.,12,Warn,true);
        }
    }
    else
    {
        const int Sector=int(std::round(Sim.CupolaAngle()/(Pi/3.))+6.)%6;
        Label(FString::Printf(TEXT("BLOCK   %02d   /   06"),Sector+1),X-428.,B,12,Brass,true,true);
        Label(Sim.Bots?TEXT("O  Open hatch    F  Call shot    X  Clear    H  Controls"):
            TEXT("O  Open hatch     F  Mark     X  Clear     H  Controls"),X,B+15.,12,Marking,true,true);
        Label(War.hatchOpen?TEXT("OPENING"):War.hatch>0.?TEXT("CLOSING"):TEXT("HATCH SECURED"),X+273.,B,12,Brass,true,true);
        if (!Sim.OnPillar())
        {
            Ring(X,Y,3.,Shadow,3.);
            Rect(X-1,Y-1,2,2,Ivory);
        }
    }
    if (!Sim.Ambushing && War.mark.time>0.)
    {
        const Vec D=War.mark.point-Hull.position;
        const int Heading=(FMath::RoundToInt(std::atan2(D.y,D.x)/Deg)+360)%360;
        Label(FString::Printf(TEXT("MARK  %03d DEG   %03d M"),Heading,FMath::RoundToInt32(D.Length())),
            X+460,Y-504*K,11,Cyan,true,true);
    }
    if (Sim.Danger>0.) Rect(X-K*252,Y-456*K,504*K,3,Color(1.f,.13f,.051f,float(Clamp(Sim.Danger))));
    if (Sim.Online && !Sim.LocalAuthority() && Sim.NetTime-Sim.LastReceive>1.)
        Label(Sim.Remote ? TEXT("Waiting for server...") : TEXT("Waiting for host..."),X,B-14.,13,Warn,true);
    else if (Sim.NoticeTime>0.) Label(Sim.Message,X,B-14.,13,Brass,true);
    else if (Driver && War.Exposed()) Label(TEXT("Commander exposed"),X,B-14.,12,Warn,true);
    else if (Driver && !War.commanderAlive) Label(TEXT("Commander lost"),X,B-14.,12,Warn,true);
    else if (!Driver) Label(TEXT("Opening exposes you to enemy fire"),X,B-14.,12,Brass,true);
}
}
