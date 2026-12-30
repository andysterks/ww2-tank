#pragma once

#include "PatrolAudio.h"
#include "Art/FinalReplay.h"
#include "PatrolAim.h"
#include "PatrolScene.h"
#include "Simulation/Practice.h"
#include "Squad/Squad.h"
#include "Camera/CameraTypes.h"

class APlayerController;
class IWebSocket;

enum class EPatrolView : uint8 { Overhead, Driver, Gunner, Commander, Foot, Interior };
enum class EPanel : uint8 { Home, AmbushMenu, PatrolMenu, Training, AmbushRole, Join, Pending, Lobby, Game };
struct FPatrolButton
{
    double X, Y, W, H;
    FString Label, Detail;
    bool Enabled=true;
    bool Contains(FVector2D P) const { return P.X>=X && P.X<X+W && P.Y>=Y && P.Y<Y+H; }
};

struct FPatrolRuntime
{
    // Training is local to editor and development builds. There is no shipping unlock.
    static constexpr bool AdminBuild = !UE_BUILD_SHIPPING;
    explicit FPatrolRuntime(APatrolTank& InOwner) : Owner(InOwner), Scenery(InOwner) {}
    void Start();
    void Reset();
    void Frame(APlayerController& PC, float Seconds);
    void Stop();
    void View(EPatrolView Mode);
    void Input(APlayerController& PC, double Dt);
    void Advance(double Seconds);
    void Camera(double Dt);
    void TraceSight();
    void Notice(const FString& Text, float Duration = 2.f);
    void ProcessEvent(const Patrol::Event& Event);
    void RecordFrame();
    void BeginReplay();
    void EndReplay();
    bool ReplayInput(APlayerController& PC);
    bool ShowReplay(double Dt);
    void Open(EPanel Page);
    void Play(Patrol::Mission Choice);
    void GoHome(APlayerController& PC);
    void HostRoom(APlayerController& PC);
    void JoinRoom(APlayerController& PC);
    void Dial(const FString& Code, bool CreateAmbush=false);
    void HangUp();
    void RemoteMessage(const void* Data, SIZE_T Length, SIZE_T Remaining);
    void RemoteSample();
    void RemoteAction(Patrol::Action What, Patrol::Vec Data);
    bool ReceiveAmbush(const TArray<uint8>& Packet,const TArray<uint16>* Broken);
    bool AmbushInput(APlayerController& PC,double Dt);
    void AmbushCamera(Patrol::Vec& Eye,Patrol::Vec& Facing,double& Field,double& Roll,double Dt);
    void AmbushVisuals(double Dt);
    bool AmbushCheck(APlayerController& PC);
    bool AmbushStudy();
#if WITH_EDITOR
    bool ReplayCheck(APlayerController& PC);
    void CheckTurretHistory(Patrol::Unit Type,Patrol::Wear& Hits);
#endif
    bool FigureCheck();
    void StartPractice(bool Repeat=false,bool NextRole=false,bool WithSquad=false,int Station=-1);
    void PracticeEvents();
    void PracticeFrame(double Dt);
    void FollowSquad(bool Cycle=false);
    int NextAlly() const;
    void StartLoss();
    void FallCamera(double Dt);
    void AftermathInput(APlayerController& PC,double Dt);
    void AftermathImpact();
    bool PracticeCheck(APlayerController& PC);
    bool SquadCheck(APlayerController& PC);
    bool Studying() const
    {
#if WITH_EDITOR
        if (AmbushChecking && TestRole==TEXT("Replay")) return true;
#endif
        return AmbushChecking && (TestRole==TEXT("Study") || TestRole==TEXT("Figures"));
    }
    const Patrol::Ambush::Player& Player() const { return Raid.people[Slot]; }
    const Patrol::Ambush::Foot& Soldier() const { return Raid.feet[Player().Man()]; }
    bool OnFoot() const { return Ambushing && Player().OnFoot(); }
    bool Servicing() const { return !Ambushing && War.mechanic && Can(Patrol::Seat::Driver); }
    bool Out() const { return Ambushing && (Player().dead || Roam.Crushed.IsValid()); }
    // A fallen player's identity and commands never move to the teammate.
    bool SpectatingSquad() const { return Out() && FollowSlot>=0; }
    bool DeathView() const;
    bool ViewingFoot() const { return SpectatingSquad()?FollowMan>=0:OnFoot(); }
    bool SilentCasualty() const { return Out() && FastForward; }
    int EyeMan() const { return SpectatingSquad() && FollowMan>=0?FollowMan:Player().Man(); }
    const Patrol::Ambush::Foot& EyeBody() const { return Raid.feet[EyeMan()]; }
    bool MovingSeat() const { return Ambushing && Player().next>=0; }
    bool Shifting() const { return Page==EPanel::Game && !Ambushing && ShiftLeft>0. && !War.Finished(); }
    int FromSeat() const { return Ambushing?Player().station:ShiftFrom; }
    int ToSeat() const { return Ambushing?Player().next:int(Mode)-1; }
    bool Clearing() const { return MovingSeat() && Raid.Blocked(Player().next); }
    double SeatProgress() const;
    bool HostedCheck(APlayerController& PC);
    void FrontInput(APlayerController& PC);
    void ApplyTeam(const Patrol::Crew& Roster);
    void ChooseCamera();
    bool Can(Patrol::Seat Job) const
    {
        if (Ambushing) return Raid.Can(Slot,int(Job));
        if (Job==Patrol::Seat::Commander && !War.commanderAlive) return false;
        if (Job==Patrol::Seat::Driver && War.DriverLost()) return false;
        return !Online || Team.Can(Slot,Job);
    }
    bool LostDriver() const
    {
        return !Ambushing && Online && War.DriverLost() && Team.Can(Slot,Patrol::Seat::Driver);
    }
    bool Watching() const { return !Can(Patrol::Seat::Driver) && !Can(Patrol::Seat::Gunner) && !Can(Patrol::Seat::Commander); }
    bool BehindGlass() const { return Mode==EPatrolView::Commander && War.hatch<.76; }
    bool AtRoof() const
    {
        return Can(Patrol::Seat::Commander) && (Mode==EPatrolView::Commander ||
            (Mode==EPatrolView::Overhead && Online && Team.view==Patrol::TeamView::Overhead));
    }
    double CupolaAngle() const { return Patrol::Wrap(Glance-Tank.gun.bearing); }
    bool OnPillar() const { return BehindGlass() && std::abs(std::remainder(CupolaAngle(),Patrol::Pi/3.))>28.25*Patrol::Deg; }
    void Submit(Patrol::Action What, Patrol::Vec Data={});
    void HostAction(int32 Who, uint16 Revision, Patrol::Action What, Patrol::Vec Data);
    void SendState(bool Baseline);
    void ReceiveState(const TArray<uint8>& Packet, const TArray<uint16>* Broken);
    void ShareEvent(const Patrol::Event& Event);
    void CrewFrame(double Dt);
    TArray<FPatrolButton> Buttons() const;
    void Activate(APlayerController& PC,int32 Which);
    void Report(const FString& Text);
    void SelectTarget(Patrol::Vec Point);
    static constexpr double DebriefDelay=30.;
    bool WatchingFinish() const
    {
        return Page==EPanel::Game && Ambushing && Raid.Finished() &&
            !MovingSeat() && DeathTime<DebriefDelay;
    }
    bool WantsMouse() const
    {
        return Paused || Page!=EPanel::Game ||
            (War.Finished() && !WatchingFinish() && !Replay.Playing() && !Replay.Pending());
    }
    bool CrewCheck(APlayerController& PC);

    EPanel Page=EPanel::Home;
    // Host is the lobby leader. Only a direct LAN host simulates locally.
    TSharedPtr<IWebSocket> Remote;
    TArray<uint8> Partial;
    FString RemoteError;
    int32 LocalPort=0;
    bool LocalAuthority() const { return Host && !Remote; }
    bool Online=false, Host=false, HasFrame=false, CursorVisible=false, ModeSet=false;
    bool Ambushing=false, AmbushChecking=false, Exerted=false, Gripping=false;
    Patrol::Ambush::State Raid;
    Patrol::Ambush::Input FootInput;
    double StanceEye=0., AimBlend=0., Stride=0., GaitPhase=0., StepsAt=0., KickTime=0., LostTime=0., TurnLag=0., LiftLag=0.;
    double SeatStart=0., SeatOffset=0.;
    FTransform ExitLook=FTransform::Identity;
    bool FromCupola=false;
    int ShiftFrom=-1;
    double ShiftLeft=0.;
    int Footfalls=0;
    double OtherSteps[Patrol::Ambush::Capacity]{};
    double ToolBeat=0., ServiceYaw=0., ServicePitch=0.;
    int NearbySteps=0;
    bool Chart=false;
    int32 Slot=0;
    Patrol::Crew Team;
    Patrol::Controls Inputs;
    Patrol::Snapshot Latest;
    Patrol::Battle War;
    Patrol::Mission Mission=Patrol::Mission::Range;
    double NetTime=0., LastState=-1., LastSend=-2., LastReceive=0., PageTime=0.;
    double Danger=0., DamageAngle=0., DeathTime=0., Linger=0.;
    int32 Observed=-1;
    Patrol::Vec Observation;
    uint32 Serial=0;
    FString Invite, JoinText, Alert;
    TArray<FString> Invites;
    int32 InviteIndex=0;
    double AlertTime=0.;
    FString TestRole;
    bool HostedChecking=false;
    int32 TestStep=0, TestTicks=0;
    double TestStart=0., TestStamp=0.;
    bool CheckCombat(APlayerController& PC);
    void TestReport(bool Good, const FString& Summary);
    bool CombatChecking=false;
    int32 TestFlags=0;
    FString TestLog;
    void Capture(const TCHAR* Name) const;
    void TestKey(APlayerController& PC, FKey Key, bool Down) const;
    void Expect(bool Value, const FString& Name);

    APatrolTank& Owner;
    Patrol::Field Land;
    Patrol::Sherman Tank;
    Patrol::Art::CraterLanding Landing;
    Patrol::Art::FinalReplay Replay;
    struct FPlayback
    {
        Patrol::Field Stage;
        Patrol::Art::FinalReplay::Picture Frame;
        Patrol::Sherman Vehicle;
        Patrol::Art::CraterLanding Landing;
        FMinimalViewInfo Before;
    };
    TUniquePtr<FPlayback> Playback;
    TUniquePtr<Patrol::Ambush::Practice> Drill;
    TUniquePtr<Patrol::Ambush::Squad> Bots;
    int FollowMan=-1, FollowSlot=-1, LossIndex=-1;
    bool LossActive=false;
    FTransform LossStart=FTransform::Identity, LossLocal=FTransform::Identity;
    float LossFOV=90.f;
    bool FastForward=false;
    // The match and any incoming snapshots retain their final positions.
    // Only this player's camera and footsteps move during the debrief.
    struct FAftermath
    {
        Patrol::Enemy Walker;
        Patrol::Ambush::Foot Body;
        TUniquePtr<Patrol::Art::Fallen> Crushed;
        double Accumulated=0.;
        bool Active=false;
    } Roam;
    Patrol::Orders Order;
    Patrol::Handwheel TraverseKeys, ElevationKeys;
    Patrol::PintleAim MountYaw, MountPitch;
    Patrol::BowAim BowTarget;
    double BowGuide=0.;
    Patrol::Gunner CheckAim;
    Patrol::View::Scene Scenery;
    Patrol::View::Soundscape Sound;
    EPatrolView Mode = EPatrolView::Overhead;
    FMinimalViewInfo Lens;
    class UMaterialInstanceDynamic* StressLens=nullptr;
    double Pressure=0., PreviousStress=0., Flinch=0.;
    Patrol::Vec Impact;
    Patrol::Vec AimPoint;
    FVector2D Pointer{.5,.31};
    int32 Width = 1600, Height = 900;
    static constexpr double DefaultBoom = 25.25, DefaultIncline = 27.2;
    double Boom = DefaultBoom, BoomDemand = DefaultBoom, Orbit = -.221, Incline = DefaultIncline;
    double Heading = 0., Glance = 0., GlanceUp = 0., Zoom = 1.;
    double Accumulator = 0., Clock = 0., Shake = 0., Flash = 0., Range = 0.;
    bool Pointing = false, IsHit = false, Aimed = false;
    bool Paused = false, Muted = false, HideUI = false;
    bool Won = false;
    int32 Menu = 0;
    FVector2D MenuPointer{-1.,-1.};
    float NoticeTime = 0.;
    FString Message;
    int32 CheckFrame = 0;
    bool Checking = false, CheckPassed = true;
    double BrakeStart = 0., PreviousSample = 0.;
    TArray<float> DriveFrameMs;
    bool CheckDrive(APlayerController& PC);
#if WITH_EDITOR
    bool Recording = false;
    int32 PreviewFrame = -31;
    bool RecordPreview(APlayerController& PC);
    bool CasualtyCheck();
    bool BlastCheck(APlayerController& PC);
    bool RocketCheck(APlayerController& PC);
    bool InterceptCheck();
#endif
};
