#include "PatrolRuntime.h"
#include "PatrolLayout.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "InputKeyEventArgs.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

// Only enabled by -PatrolCheck. Route input through the local controller, so
// the editor run and the cooked executable have to process the same events.
bool FPatrolRuntime::CheckDrive(APlayerController& PC)
{
#if WITH_EDITOR
    // Wait for the first level's shaders. Never skip a test frame once input
    // starts, including when a new particle material begins compiling.
    if (!CheckFrame && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return false;
#endif
    if (Shifting()) return true;
    ++CheckFrame;
    // Time only the drive, after shader warmup and away from screenshot IO.
    // Gameplay runs at the same fixed step on fast and slow GPUs.
    if (CheckFrame>=212 && CheckFrame<=422)
    {
        const double Now = FPlatformTime::Seconds();
        if (PreviousSample>0.) DriveFrameMs.Add(float(1000.*(Now-PreviousSample)));
        PreviousSample = Now;
    }
    const auto Capture = [](const TCHAR* Name)
    {
        const FString File = FPaths::ConvertRelativePathToFull(FPaths::ScreenShotDir() / FString(Name));
        FScreenshotRequest::RequestScreenshot(File,false,false);
    };
    const auto Key = [&](FKey K, bool Pressed)
    {
        PC.InputKey(FInputKeyEventArgs::CreateSimulated(K,Pressed?IE_Pressed:IE_Released,Pressed?1.f:0.f));
    };
    const auto Verify = [&](bool Good, const TCHAR* Name)
    {
        if (!Good)
        {
            CheckPassed = false;
            UE_LOG(LogTemp,Error,TEXT("FOREST_PATROL_TEST failed at frame %d: %s"),CheckFrame,Name);
        }
    };
    switch (CheckFrame)
    {
        case 35:
        {
            FVector2D Pixel;
            Verify(PC.ProjectWorldLocationToScreen(Patrol::View::Cm(Impact),Pixel,true)
                && Pixel.Y>Height*.092 && Pixel.Y<Height*.4 && Pixel.X>0 && Pixel.X<Width,TEXT("starting target in view"));
            Capture(TEXT("01-Overhead.png"));
            break;
        }
        case 40: Key(EKeys::Two,true); break;
        case 41: Key(EKeys::Two,false); break;
        case 44:
            Key(EKeys::Right,true); Key(EKeys::Up,true); Key(EKeys::MouseScrollUp,true);
            Glance=.75; GlanceUp=.19;
            break;
        case 45: Key(EKeys::MouseScrollUp,false); break;
        case 58:
            Verify(Mode==EPatrolView::Driver,TEXT("driver view"));
            Verify(Glance==0. && GlanceUp==0. && Zoom==1. &&
                Tank.hull.Forward().Dot(Patrol::View::Metres(Lens.Rotation.Vector())*100.)>.996,
                TEXT("driver slit stays fixed ahead despite look and zoom inputs"));
            Key(EKeys::Right,false); Key(EKeys::Up,false);
            Capture(TEXT("02-Driver.png")); break;
        case 60: Key(EKeys::Three,true); break;
        case 61: Key(EKeys::Three,false); break;
        case 65: Key(EKeys::RightMouseButton,true); break;
        case 66: Key(EKeys::RightMouseButton,false); break;
        case 78:
            Verify(Mode==EPatrolView::Gunner && Zoom==2. && IsHit,TEXT("gun sight and zoom"));
            Capture(TEXT("03-Gunner.png")); break;
        case 80: Key(EKeys::V,true); break;
        case 81: Key(EKeys::V,false); break;
        case 84: Key(EKeys::MouseScrollUp,true); break;
        case 85: Key(EKeys::MouseScrollUp,false); break;
        case 88:
            Verify(Mode==EPatrolView::Overhead && BoomDemand<DefaultBoom,TEXT("cycle view and scroll"));
            BoomDemand = 11.; Orbit = -.93; Incline = 21.; break;
        case 135: Capture(TEXT("04-Close.png")); break;
        case 142: Key(EKeys::LeftMouseButton,true); break;
        case 143: Key(EKeys::LeftMouseButton,false); break;
        case 145:
            Verify(Flash>0. && Tank.gun.shots==1,TEXT("fire and flash"));
            Capture(TEXT("05-Fire.png")); break;
        case 151: Key(EKeys::R,true); break;
        case 152: Key(EKeys::R,false); break;
        case 173:
            Verify(Tank.gun.hits==1 && Tank.gun.reload>4.,TEXT("hit and reload"));
            Capture(TEXT("06-Smoke.png")); break;
        case 185: Key(EKeys::F,true); break;
        case 186: Key(EKeys::F,false); break;
        case 189: BoomDemand = 20.; Orbit = .22; Incline = 37.; Key(EKeys::W,true); break;
        case 347: Key(EKeys::D,true); break;
        case 366: Key(EKeys::D,false); break;
        case 427: Capture(TEXT("07-Travel.png")); break;
        case 466: Key(EKeys::W,false); Key(EKeys::SpaceBar,true); break;
        case 467:
            Verify(Tank.hull.speed>4.2 && Tank.hull.speed<=6.,TEXT("drive at road speed"));
            BrakeStart = Tank.hull.distance;
            break;
        case 565:
            Verify(Tank.hull.distance-BrakeStart<4.6 && std::abs(Tank.hull.speed)<.01,TEXT("braking distance"));
            Key(EKeys::SpaceBar,false);
            Capture(TEXT("08-Stopped.png")); break;
        case 570: Key(EKeys::H,true); break;
        case 571: Key(EKeys::H,false); break;
        case 572: Key(EKeys::R,true); break;
        case 573: Key(EKeys::R,false); break;
        case 575:
            Verify(Paused && Tank.hull.distance>=BrakeStart && Tank.gun.shots>0,TEXT("R leaves paused range intact"));
            for (int32 I=0; I<3; ++I)
            {
                const FVector2D Position = FVector2D(Width*.5,Height*.5)
                    + FVector2D(Patrol::Layout::ButtonX(I),Patrol::Layout::ButtonY)*Patrol::Layout::Scale(Width,Height);
                Verify(Patrol::Layout::ButtonAt(Position,Width,Height)==I,TEXT("menu button bounds"));
            }
            Verify(Patrol::Layout::ButtonAt({Width*.5,Height*.5},Width,Height)==INDEX_NONE,TEXT("menu blank area"));
            Capture(TEXT("09-Menu.png")); break;
        case 579: Key(EKeys::Down,true); break;
        case 580: Key(EKeys::Down,false); break;
        case 586:
            Verify(Paused && Menu==1,TEXT("menu navigation"));
            Key(EKeys::Escape,true); break;
        case 587: Key(EKeys::Escape,false); break;
        case 591:
            Verify(!Paused,TEXT("resume"));
            TestStamp=Order.gunner.bearing;
            PC.InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseX,IE_Axis,42.f,1)); break;
        case 596:
            Verify(!Pointing && std::abs(TestStamp-Order.gunner.bearing)<.0001,TEXT("mouse cannot slew the turret overhead"));
            Key(EKeys::Right,true); break;
        case 608: Key(EKeys::Right,false); break;
        case 615:
            Verify(Patrol::Wrap(Tank.gun.bearing-TestStamp)>.003 && Patrol::Wrap(Tank.gun.bearing-TestStamp)<.006,
                TEXT("short arrow press gives a fine correction overhead"));
            Key(EKeys::Three,true); break;
        case 616: Key(EKeys::Three,false); break;
        case 619:
            TestStamp=Order.gunner.bearing;
            PC.InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseX,IE_Axis,-67.f,1)); break;
        case 624:
            Verify(std::abs(TestStamp-Order.gunner.bearing)<.0001,TEXT("mouse cannot slew in gunner view"));
            CheckAim=Order.gunner;
            Key(EKeys::D,true); Key(EKeys::W,true);
            TestStamp=Tank.hull.distance;
            break;
        case 695: Key(EKeys::D,false); Key(EKeys::W,false); break;
        case 715:
            Verify(Patrol::Wrap(Tank.gun.bearing-CheckAim.bearing)>.11 && Patrol::Wrap(Tank.gun.bearing-CheckAim.bearing)<.17 &&
                Tank.gun.elevation-CheckAim.elevation>.04 && Tank.gun.elevation-CheckAim.elevation<.07,
                TEXT("held D and W accelerate smoothly"));
            Verify(std::abs(Tank.hull.distance-TestStamp)<.002,TEXT("aiming does not drive the hull"));
            Capture(TEXT("10-Traverse.png"));
            CheckAim=Order.gunner;
            Key(EKeys::A,true); Key(EKeys::S,true); break;
        case 744: Key(EKeys::A,false); Key(EKeys::S,false); break;
        case 758:
            Verify(Tank.gun.bearing<CheckAim.bearing-.012 && Tank.gun.elevation<CheckAim.elevation-.005,
                TEXT("A and S reverse the traverse and elevation"));
            CheckAim=Order.gunner;
            Zoom=4.;
            Key(EKeys::LeftShift,true); Key(EKeys::D,true); break;
        case 770: Key(EKeys::LeftShift,false); Key(EKeys::D,false); break;
        case 784:
        {
            Verify(Tank.gun.bearing>CheckAim.bearing+.0002 && Tank.gun.bearing<CheckAim.bearing+.0005,
                TEXT("fine zoom settles within a fraction of a degree"));
            Verify(Tank.gun.shots==1 && Tank.gun.hits==1 && Tank.gun.reload<=0.
                && Tank.hull.distance>11. && std::abs(Tank.hull.speed)<.01 && Tank.hull.yaw>.055,TEXT("range result"));
            DriveFrameMs.Sort();
            double TotalMs = 0.;
            for (float Ms : DriveFrameMs) TotalMs += Ms;
            const int32 Count = DriveFrameMs.Num();
            const FString Result = FString::Printf(
                TEXT("FOREST_PATROL_TEST %s shots=%d hits=%d travel=%.2fm stop=%.2fm speed=%.2f yaw=%.2f %dx%d frames=%d avg=%.1ffps median=%.2fms p95=%.2fms"),
                CheckPassed?TEXT("PASS"):TEXT("FAIL"),Tank.gun.shots,Tank.gun.hits,Tank.hull.distance,
                Tank.hull.distance-BrakeStart,Tank.hull.speed,Tank.hull.yaw,Width,Height,Count,
                Count*1000./FMath::Max(TotalMs,.01),DriveFrameMs[Count/2],DriveFrameMs[Count*95/100]);
            UE_LOG(LogTemp,Display,TEXT("%s"),*Result);
            FFileHelper::SaveStringToFile(Result,*(FPaths::ProjectSavedDir()/TEXT("PatrolCheck.txt")));
            FPlatformMisc::RequestExitWithStatus(false,CheckPassed?0:2);
            return false;
        }
        default: break;
    }
    return true;
}
