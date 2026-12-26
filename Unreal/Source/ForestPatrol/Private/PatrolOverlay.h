#pragma once

#include "PatrolMode.h"
#include "PatrolRuntime.h"
#include "PatrolLayout.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/PlayerController.h"

namespace PatrolUI
{
using Patrol::Clamp;
using Patrol::Deg;
using Patrol::Pi;
using Patrol::Wrap;
using Color = FLinearColor;

inline const Color Ink(.007f,.014f,.012f,.84f);
inline const Color Shadow(.002f,.005f,.004f,.74f);
inline const Color Gold(1.f,.633f,.167f);
inline const Color Ivory(.929f,.918f,.767f);
inline const Color Pale(.58f,.658f,.553f);
inline const Color Ready(.629f,.876f,.379f);
inline const Color Dark(.038f,.055f,.044f,.97f);

inline const Color Red(1.f,.265f,.11f);
inline const Color Cyan(.34f,.812f,.924f);
inline const Color Panel(.009f,.019f,.016f,.975f);

struct FOverlay
{
    APatrolHUD& Hud;
    UCanvas& Screen;
    APlayerController& PC;
    const FPatrolRuntime& Sim;
    UFont* Display;
    UFont* Data;
    float Scale, W, H;

    void Rect(double X, double Y, double Width, double Height, Color C) const
    {
        Hud.DrawRect(C,float(X*Scale),float(Y*Scale),float(Width*Scale),float(Height*Scale));
    }
    void Line(double X, double Y, double X2, double Y2, Color C, double Weight=1.) const
    {
        Hud.DrawLine(float(X*Scale),float(Y*Scale),float(X2*Scale),float(Y2*Scale),C,float(Weight*Scale));
    }
    void Label(const FString& Text, double X, double Y, double Size, Color C, bool Center=false, bool Numeric=false) const
    {
        const FSlateFontInfo Face(Numeric?Data:Display, float(Size*Scale), Numeric?NAME_None:FName(TEXT("BoldCondensed")));
        FCanvasTextItem Item(FVector2D(FMath::RoundToInt(X*Scale),FMath::RoundToInt(Y*Scale)),FText::FromString(Text),Face,C);
        Item.bCentreX = Center;
        Item.bCentreY = true;
        Item.EnableShadow(Color(0,0,0,.64f),FVector2D(Scale,Scale));
        Screen.DrawItem(Item);
    }
    void Ring(double X, double Y, double R, Color C, double Weight=1.8) const
    {
        const int N = R>30. ? 84 : 28;
        for (int I=0; I<N; ++I)
        {
            const double A = I*2.*Pi/N, B = (I+1)*2.*Pi/N;
            Line(X+R*std::cos(A),Y+R*std::sin(A),X+R*std::cos(B),Y+R*std::sin(B),C,Weight);
        }
    }
    void Reticle(double X, double Y, Color C, double R) const
    {
        for (double A : {-1.,1.})
        {
            Line(X+A*R*.56,Y,X+A*R*1.26,Y,Shadow,4.);
            Line(X,Y+A*R*.56,X,Y+A*R*1.26,Shadow,4.);
            Line(X+A*R*.56,Y,X+A*R*1.26,Y,C,1.95);
            Line(X,Y+A*R*.56,X,Y+A*R*1.26,C,1.95);
        }
        Rect(X-1.35,Y-1.35,2.7,2.7,C);
    }
    void Front() const;
    void Buttons() const;
    void Result() const;
    void MissionHUD() const;
    void TraverseDial() const;
    void Briefing() const;
    void Binoculars() const;
    void Vision() const;
    void Station() const;
    void Map() const;
    void Targets() const;
    void Scope() const
    {
        const double X = W*.5, Y=H*.5, R=H*.453;
        if (Sim.Mode==EPatrolView::Commander)
        {
            if (Sim.War.mg.Busy())
            {
                if (Sim.War.mg.Manned())
                {
                    FVector2D At;
                    if (PC.ProjectWorldLocationToScreen(Patrol::View::Cm(Sim.Impact),At,true))
                    {
                        At/=Scale;
                        Ring(At.X,At.Y,8.,Shadow,3.);
                        Ring(At.X,At.Y,8.,Ivory,1.);
                        Rect(At.X-1.,At.Y-1.,2.,2.,Gold);
                    }
                }
            }
            else if (Sim.Zoom>1.) Binoculars();
            else { Ring(X,Y,3.,Shadow,2.); Rect(X-1.,Y-1.,2.,2.,Ivory); }
            return;
        }
        if (Sim.Mode==EPatrolView::Overhead) return;
        const Color Glass(.002f,.004f,.003f,.98f);
        const Color Cross(.017f,.015f,.009f,.89f);
        Rect(0,0,W,Y-R+.5,Glass);
        Rect(0,Y+R-.5,W,Y-R+.5,Glass);
        for (int J=0; J<172; ++J)
        {
            const double V = 2.*(J+.5)/172.-1.;
            const double B = X-R*std::sqrt(1.-V*V);
            const double Y0 = Y-R+J*(2.*R/172.);
            Rect(0,Y0,B,2.*R/172.+.84,Glass);
            Rect(W-B,Y0,B,2.*R/172.+.84,Glass);
        }
        Ring(X,Y,R,Dark,17.);
        Ring(X,Y,R-10.,Color(.266f,.285f,.193f,.84f),2.);
        Ring(X,Y,R-15.,Shadow,4.);
        for (double Sign : {-1.,1.})
        {
            Line(X+Sign*17.,Y,X+Sign*R*.89,Y,Cross,1.6);
            Line(X+Sign*R*.54,Y,X+Sign*R*.89,Y,Cross,5.);
            for (int J=1; J<11; ++J)
            {
                const double U = X+Sign*J*R*.046;
                const double Half = (J%2 ? 5. : 10.);
                Line(U,Y-Half,U,Y+Half,Cross,1.55);
            }
        }
        Line(X,Y+19,X,Y+R*.81,Cross,1.5);
        Line(X,Y+R*.46,X,Y+R*.81,Cross,5.);
        for (int I=1; I<=7; ++I)
        {
            const double Len = I%2 ? 8. : 16.;
            Line(X-Len,Y+I*R*.052,X+Len,Y+I*R*.052,Cross,1.6);
        }
        Line(X-7,Y+6,X,Y-2,Cross,3.4);
        Line(X,Y-2,X+7,Y+6,Cross,3.4);
        Rect(X-1.5,Y-1.5,3,3,Sim.IsHit?Gold:Ivory);
        Label(FString::Printf(TEXT("%.0fx    %03d m"),Sim.Zoom,int32(FMath::RoundToInt(Sim.Range))),X,Y+R*.661,13,Gold,true,true);
    }
    void Compass() const
    {
        const double X = W*.5;
        const double Yaw = Sim.Lens.Rotation.Yaw;
        const int Center = FMath::RoundToInt(Yaw/5.);
        const TCHAR* Cardinals[] = {TEXT("N"),TEXT("NE"),TEXT("E"),TEXT("SE"),TEXT("S"),TEXT("SW"),TEXT("W"),TEXT("NW")};
        for (int I=-12; I<=12; ++I)
        {
            const int Angle = ((Center+I)*5+1080)%360;
            const double Offset = ((Center+I)*5-Yaw)*3.75;
            const double U = X+Offset;
            Color C = Angle==0 ? Gold : Ivory;
            C.A = float(Clamp((235.-std::abs(Offset))/55.));
            const bool Cardinal = Angle%45 == 0;
            if (Cardinal || Angle%15 == 0)
            {
                const FString Text = Cardinal ? FString(Cardinals[Angle/45]) : FString::FromInt(Angle);
                Label(Text,U,30,Cardinal?14:10,C,true,!Cardinal);
            }
            Line(U,44,U,Cardinal?53.:48.,Shadow,3.);
            Line(U,44,U,Cardinal?53.:48.,C,1.32);
        }
        Line(X-6,59,X,52,Gold,3.2);
        Line(X,52,X+6,59,Gold,3.2);
        // A brass diamond on the heading tape points to the nearest board.
        double Best = 1.e9, Bearing = 0.;
        for (const int I : Sim.Land.targets)
        {
            const auto& Obj = Sim.Land.objects[I];
            const auto D = Obj.base-Sim.Tank.hull.position;
            if (Obj.broken || D.FlatSq()>=Best) continue;
            Best = D.FlatSq();
            Bearing = Wrap(std::atan2(D.y,D.x)-Yaw*Deg);
        }
        if (Sim.War.Active())
        {
            const auto& War=Sim.War;
            const int I=War.Closest(Sim.Tank.hull.position);
            if (I>=0)
            {
                const auto D=(War.mark.time>0. ? War.mark.point : War.units[I].p)-Sim.Tank.hull.position;
                Best=D.FlatSq();
                Bearing=Wrap(std::atan2(D.y,D.x)-Yaw*Deg);
            }
        }
        if (Best >= 1.e9) return;
        const double U = X+Clamp(Bearing/Deg*3.75,-227.,227.);
        if (std::abs(Bearing)>60.*Deg)
        {
            const double S = Bearing<0 ? -1. : 1.;
            Line(U-8*S,55,U,60,Gold,2.5);
            Line(U-8*S,65,U,60,Gold,2.5);
        }
        else
        {
            Line(U-5,66,U,61,Gold,2.3);
            Line(U+5,66,U,61,Gold,2.3);
            Line(U-5,66,U,71,Gold,2.3);
            Line(U+5,66,U,71,Gold,2.3);
        }
    }
    void DisplayRange() const
    {
        const auto& Gun = Sim.Tank.gun;
        const auto& Body = Sim.Tank.hull;
        const double X = W*.5;
        const bool Driving = Sim.Mode==EPatrolView::Driver;
        const bool Over = Sim.Mode==EPatrolView::Overhead;
        int Cleared = 0;
        for (const int I : Sim.Land.targets) Cleared += Sim.Land.objects[I].broken;
        Rect(28,24,263,72,Ink);
        Rect(28,24,3,72,Gold);
        Ring(65,60,18,Gold,2.);
        Ring(65,60,11,Gold,1.5);
        Rect(62,57,6,6,Gold);
        Label(TEXT("ARDENNES  /  RANGE"),100,45,12,Gold,false,true);
        Label(FString::Printf(TEXT("%d / %d   TARGETS"),Cleared,int(Sim.Land.targets.size())),100,72,18,Ivory);
        Rect(W-257,24,229,45,Ink);
        const TCHAR* Title = Over?TEXT("OVERHEAD"):Driving?TEXT("DRIVER"):TEXT("GUNNER");
        Label(Title,W-238,46,15,Ivory);
        Line(W-111,34,W-111,59,Pale,.7);
        Label(TEXT("V  VIEW"),W-72,46,11,Gold,true,true);
        if (Sim.Muted) Label(TEXT("MUTED"),W-72,85,11,Gold,true,true);
        Compass();

        const double B = H-115.;
        Rect(28,B,300,90,Ink);
        Rect(28,B,3,90,Gold);
        Label(TEXT("M4A3  SHERMAN"),47,B+21,14,Ivory);
        Label(FString::Printf(TEXT("%4d RPM"),int32(FMath::RoundToInt(Body.rpm))),264,B+21,11,Pale,true,true);
        const int Speed = FMath::RoundToInt(std::abs(Body.speed)*3.6);
        Label(FString::Printf(TEXT("%02d"),Speed),47,B+54,29,Ivory);
        Label(TEXT("KM/H"),101,B+61,11,Pale,false,true);
        const FString Gear = Body.gear<0 ? TEXT("REVERSE") : Body.gear==0 ? TEXT("NEUTRAL") : FString::Printf(TEXT("GEAR  %d"),Body.gear);
        Label(Gear,260,B+55,12,Gold,true,true);
        for (int I=0; I<23; ++I)
            Rect(47+I*11.5,B+78,9.,3.5,I<Body.rpm/111.?Gold:Dark);

        Rect(W-302,B,274,90,Ink);
        Label(TEXT("75 MM   /   M3"),W-282,B+22,13,Ivory);
        Label(TEXT("HE"),W-59,B+22,12,Gold,true,true);
        const bool Loaded = Gun.reload<=0.;
        Label(Loaded ? TEXT("READY") : FString::Printf(TEXT("LOADING   %.1f s"),Gun.reload),W-282,B+55,18,Loaded?Ready:Gold);
        if (!Driving) Label(TEXT("LMB"),W-65,B+55,11,Pale,true,true);
        Rect(W-282,B+78,234,3.5,Dark);
        Rect(W-282,B+78,234*(1.-Gun.reload/Patrol::LoadSeconds),3.5,Loaded?Ready:Gold);

        const TCHAR* Tip = Over ? TEXT("WASD  Drive   Arrows  Aim   RMB  Orbit   H  Help") :
            Driving ? TEXT("WASD  Drive   Mouse  Look   3  Gunner   H  Help") :
            TEXT("WASD  Aim   Shift  Fine   LMB  Fire   RMB  Zoom");
        if (Over && !Cleared && !Gun.shots && Body.distance<.7 && Sim.Clock<10.)
            Tip = TEXT("WASD  Drive   Arrows  Aim   3  Sight   LMB  Fire");
        Rect(X-260,H-64,520,39,Ink);
        Label(Tip,X,H-45,12,Ivory,true,true);
        if (Sim.NoticeTime>0.)
        {
            Rect(X-198,H-146,396,44,Ink);
            Label(Sim.Message,X,H-124,15,Gold,true);
        }
        if (!Over) return;

        FVector2D Projected;
        if (PC.ProjectWorldLocationToScreen(Patrol::View::Cm(Sim.Impact),Projected,true))
        {
            const double U = Projected.X/Scale, V = Projected.Y/Scale;
            if (V>82. && V<H-72. && U>8. && U<W-8.)
            {
                Ring(U,V,10.,Shadow,3.);
                Ring(U,V,10.,Sim.IsHit?Gold:Ivory,1.45);
                Reticle(U,V,Sim.IsHit?Gold:Ivory,13.);
            }
        }
        if (Sim.Pointing)
        {
            const double PX=Sim.Pointer.X*W,PY=Sim.Pointer.Y*H;
            Reticle(PX,PY,Sim.Aimed?Ivory:Gold,17.);
            if (!Sim.Aimed) Label(TEXT("TRAVERSING"),Clamp(PX,60.,W-60.),PY<H-65.?PY+33:PY-33,10,Gold,true,true);
        }
    }
    void Menu() const
    {
        Rect(0,0,W,H,Color(.004f,.009f,.008f,.69f));
        const double X=W*.5,Y=H*.5;
        Rect(X-343,Y-269,686,538,Color(.012f,.024f,.019f,.98f));
        Rect(X-343,Y-269,686,4,Gold);
        Label(TEXT("ARDENNES    /    FOREST PATROL"),X,Y-222,12,Gold,true,true);
        Label(TEXT("RANGE PAUSED"),X,Y-174,30,Ivory,true);
        const TCHAR* Key[] = {TEXT("WASD   /   SPACE"),TEXT("1   /   2   /   3"),TEXT("WASD   /   ARROWS"),TEXT("RMB   /   WHEEL"),
             TEXT("LMB   /   F"),TEXT("SHIFT   /   C"),TEXT("TAB   /   M"),TEXT("R   /   ESC")};
        const TCHAR* Action[] = {TEXT("Drive and steer   /   brake"),TEXT("Overhead   /   driver   /   gunner"),
            TEXT("Aim in sight   /   aim overhead"),TEXT("Orbit or change magnification   /   zoom"),
            TEXT("Fire in overhead or gunner view"),TEXT("Fine control   /   centre view and gun"),
            TEXT("Toggle instruments   /   mute sound"),TEXT("Reset the range   /   resume")};
        for (int I=0; I<8; ++I)
        {
            const double V=Y-109+I*32.;
            Label(Key[I],X-280,V,12,Gold,false,true);
            Label(Action[I],X-32,V,13,Ivory);
        }
        Label(TEXT("Follow the gold compass diamond to the next practice target."),X,Y+155,12,Pale,true);
        using namespace Patrol::Layout;
        const TCHAR* Options[] = {TEXT("RESUME"),TEXT("RESTART"),TEXT("MAIN MENU")};
        for (int I=0; I<3; ++I)
        {
            const double U=X+ButtonX(I);
            Rect(U-HalfWidth,Y+ButtonY-HalfHeight,HalfWidth*2.,HalfHeight*2.,Sim.Menu==I?Gold:Dark);
            Label(Options[I],U,Y+ButtonY,15,Sim.Menu==I?Dark:Ivory,true);
        }
        Label(TEXT("W / S   SELECT       ENTER OR CLICK   CONFIRM"),X,Y+249,10,Pale,true,true);
    }
};
}
