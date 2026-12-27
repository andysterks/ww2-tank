#include "PatrolRuntime.h"

#if WITH_EDITOR
#include "AudioMixerBlueprintLibrary.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"

// Editor-only visual regression pass. The first two takes use the offline
// drill. The last take changes stations on the same road as the room tests.
static bool RecordAmbush(FPatrolRuntime& R,APlayerController& PC,int I)
{
    using namespace Patrol;
    using namespace Patrol::Ambush;
    const FString Directory=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("AmbushFootage"));
    if (I<0) return true;
    if (I==0)
    {
        IFileManager::Get().MakeDirectory(*Directory,true);
        UAudioMixerBlueprintLibrary::StartRecordingOutput(&PC,23.f);
        R.StartPractice();
        R.Drill->seed=24;
        R.StartPractice(true);
        R.CheckAim.elevation=R.FootInput.pitch;
    }
    if (I<141)
    {
        R.FootInput.aiming=I>=31 && I<111;
        R.FootInput.pitch=R.CheckAim.elevation+.017*Smooth(1.42,2.04,I/30.);
        if (I==82) R.Submit(Action::FireFoot);
        if (I==119) R.Submit(Action::Reload);
    }
    if (I==141) { R.StartPractice(true); R.Submit(Action::UseGun); }
    if (I>=141 && I<282)
    {
        R.FootInput.aiming=I>188;
        if (I==228) R.Submit(Action::FireFoot);
    }
    if (I==282)
    {
        R.Drill.Reset();
        R.Slot=0;
        R.Reset();
        Match Local(R.Land,R.Tank,R.War);
        Local.Init(451328);
        for (int J=1;J<6;++J) Local.Join();
        Local.Restart(true);
        Local.Kill(2);
        R.Raid=Local.state;
        R.Raid.ready=0;
        R.War.outcome=Outcome::Fighting;
        R.Order.driver.throttle=.55;
        R.ChooseCamera();
    }
    if (I>=282) R.Raid.ticks=1160+(I-282)*10/3;
    if (I==308) R.Order.driver={0.,0.,true};
    if (I==325)
    {
        R.Raid.people[0].next=1;
        R.SeatStart=R.NetTime;
        R.SeatOffset=0.;
        R.ChooseCamera();
    }
    if (I>=325 && I<487) R.Raid.people[0].transfer=ClearSeconds-(I-325)/30.;
    if (I==487)
    {
        R.Raid.people[0]={0,1};
        R.Raid.bodies=0;
        R.ChooseCamera();
    }
    if (I==515)
    {
        R.Slot=4;
        R.War.hatchOpen=true;
        R.War.hatch=1.;
        R.War.mg.state=MountState::Manned;
        R.ChooseCamera();
    }
    if (I>=515)
    {
        const double Aim=Smooth(524.,574.,I);
        R.Order.spotter={-.024+.10*Aim,-.028+.017*Aim,I>=534 && I<584};
    }
    if (I<600) FScreenshotRequest::RequestScreenshot(Directory/FString::Printf(TEXT("Frame-%04d.png"),I),false,false);
    if (I==600) UAudioMixerBlueprintLibrary::StopRecordingOutput(&PC,EAudioRecordingExportType::WavFile,TEXT("Ambush"),TEXT(""));
    if (I==641)
    {
        UE_LOG(LogTemp,Display,TEXT("AMBUSH_PREVIEW frames=600 cleared=%d belt=%d"),!R.Raid.Blocked(1),R.War.mg.rounds);
        FPlatformMisc::RequestExitWithStatus(false,0);
    }
    return true;
}

// An editor-only capture run. All movement, recoil, particles, visibility and
// sound come from the live game. Only orders and the camera are scripted.
// Follow a single player's real station requests in the recovery drill.
static bool RecordStations(FPatrolRuntime& R,APlayerController& PC,int I)
{
    using namespace Patrol;
    const FString Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("StationFootage"));
    if (I<0) return true;
    if (!I)
    {
        IFileManager::Get().MakeDirectory(*Folder,true);
        R.StartPractice();
        R.Drill->seed=24;
        R.StartPractice(true,true);
        UAudioMixerBlueprintLibrary::StartRecordingOutput(&PC,13.f);
    }
    if (I==31) R.Submit(Action::Transfer,{1.});
    if (I==112) R.Submit(Action::Transfer,{2.});
    if (I==197) R.Submit(Action::Dismount);
    if (I>=250 && R.OnFoot())
    {
        R.FootInput.yaw=Wrap(R.Tank.hull.yaw+1.56*Smooth(250.,286.,I));
        R.FootInput.pitch=-.29-.72*Smooth(250.,279.,I)+.76*Smooth(304.,329.,I);
        R.FootInput.forward=.99*Smooth(279.,288.,I)*(1.-Smooth(302.,315.,I));
    }
    if (I<330) FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame-%04d.png"),I),false,false);
    if (I==330) UAudioMixerBlueprintLibrary::StopRecordingOutput(&PC,EAudioRecordingExportType::WavFile,TEXT("Stations"),TEXT(""));
    if (I==370)
    {
        UE_LOG(LogTemp,Display,TEXT("STATION_PREVIEW frames=330 outside=%d"),R.OnFoot());
        FPlatformMisc::RequestExitWithStatus(false,0);
        return false;
    }
    return true;
}

bool FPatrolRuntime::RecordPreview(APlayerController& PC)
{
    using namespace Patrol;
    if (PreviewFrame<0 && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return false;
    const int32 I = ++PreviewFrame;
    if (FParse::Param(FCommandLine::Get(),TEXT("StationFilm"))) return RecordStations(*this,PC,I);
    if (FParse::Param(FCommandLine::Get(),TEXT("AmbushFilm"))) return RecordAmbush(*this,PC,I);
    const double T = I/30.;
    const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("PatrolFootage2"));
    if (I==0)
    {
        IFileManager::Get().MakeDirectory(*Directory,true);
        Play(Mission::Patrol);
        UAudioMixerBlueprintLibrary::StartRecordingOutput(&PC,30.f);
    }
    if (I<0) return true;
    const Enemy& Panzer=War.units[0];
    const Enemy& TeamTwo=War.units[1];
    auto ObserveUnit=[&](const Enemy& UnitNow)
    {
        const Vec D=Tank.hull.Inverse(UnitNow.AimAt()-War.CommanderEye(Tank));
        Glance=std::atan2(D.y,D.x);
        GlanceUp=std::atan2(D.z,std::sqrt(D.FlatSq()));
    };
    if (I<65)
    {
        const double K=Smooth(0.,2.16,T);
        Orbit=-.221-.825*K;
        Incline=DefaultIncline-8.4*K;
        BoomDemand=DefaultBoom-14.3*K;
        HideUI=I>=30;
    }
    if (I==65)
    {
        HideUI=false;
        View(EPatrolView::Commander);
    }
    if (I>=65 && I<162) ObserveUnit(Panzer);
    if (I==86) Submit(Action::Hatch);
    if (I==116 && War.Outside()) Zoom=4.;
    if (I==126) Submit(Action::Mark,Panzer.AimAt());
    if (I==138) Submit(Action::Hatch);
    if (I==162)
    {
        View(EPatrolView::Gunner);
        Zoom=2.;
        SelectTarget(War.mark.point);
    }
    if (I>=162 && I<=193) Order.gunner=Tank.Lay(Panzer.AimAt());
    if (I==193) Order.gunner.fire=true;
    if (I==257)
    {
        View(EPatrolView::Overhead);
        Boom=BoomDemand=10.2;
        Orbit=2.52;
        Incline=17.;
        HideUI=true;
    }
    if (I>257 && I<304)
    {
        const double K=Smooth(8.57,10.14,T);
        Orbit=2.52-.66*K;
        BoomDemand=10.2+1.4*K;
    }
    if (I==304) { HideUI=false; View(EPatrolView::Gunner); Zoom=2.; }
    if (I>=304 && I<=350) Order.gunner=Tank.Lay(Panzer.AimAt());
    if (I==350) Order.gunner.fire=true;
    if (I==374)
    {
        View(EPatrolView::Driver);
        Order.shell=Shell::HE;
    }
    if (I>=374 && I<655)
    {
        const double X=Tank.hull.position.x;
        const Vec P=Route(X+5.,2.12*Smooth(6.,18.,X))-Tank.hull.position;
        const double Turn=Clamp((Wrap(std::atan2(P.y,P.x)-Tank.hull.yaw)-.14*Tank.hull.yawRate)*4.7,-1.,1.);
        Order.driver=X<37. ? Driver{.99,Turn} : Driver{0.,0.,true};
        if (I>=456)
        {
            const double K=Smooth(15.2,21.67,T);
            if (I==456) { View(EPatrolView::Overhead); Boom=13.7; }
            Incline=22.+13.*K;
            BoomDemand=13.7+7.15*K;
            Orbit=-.81+.93*K;
            HideUI=true;
            Order.gunner=Tank.Lay(TeamTwo.AimAt());
        }
    }
    if (I==655)
    {
        Order.driver={0.,0.,true};
        HideUI=false;
        View(EPatrolView::Commander);
        Submit(Action::Hatch);
    }
    if (I>=655 && I<709) ObserveUnit(TeamTwo);
    if (I==677 && War.Outside()) Zoom=4.;
    if (I==680) Submit(Action::Mark,TeamTwo.AimAt());
    if (I==688) Submit(Action::Hatch);
    if (I==709)
    {
        View(EPatrolView::Gunner);
        Zoom=2.;
        SelectTarget(War.mark.point);
    }
    if (I>=709 && I<=752) Order.gunner=Tank.Lay(TeamTwo.AimAt());
    if (I==752) Order.gunner.fire=true;
    if (I==820)
    {
        View(EPatrolView::Overhead);
        Order.driver={1.,0.};
        Boom=18.5;
        Orbit=-.116;
        Incline=28.;
    }
    if (I>=820)
    {
        const double S=Smooth(27.33,29.,T);
        Orbit=-.116-.467*S;
        Incline=28.+8.*S;
        BoomDemand=18.5+8.7*S;
    }
    if (I<870)
    {
        const FString File = Directory/FString::Printf(TEXT("Frame-%04d.png"),I);
        FScreenshotRequest::RequestScreenshot(File,false,false);
    }
    if (I==870)
        UAudioMixerBlueprintLibrary::StopRecordingOutput(&PC,EAudioRecordingExportType::WavFile,TEXT("ForestPatrol"),TEXT(""));
    if (I==909)
    {
        UE_LOG(LogTemp,Display,TEXT("PATROL_PREVIEW frames=870 shots=%d hits=%d cleared=%d travel=%.2f"),Tank.gun.shots,Tank.gun.hits,War.count-War.Remaining(),Tank.hull.distance);
        FPlatformMisc::RequestExitWithStatus(false,0);
    }
    return true;
}
#endif
