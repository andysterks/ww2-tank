#include "PatrolRuntime.h"
#if WITH_EDITOR
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ShaderCompiler.h"
#endif

using namespace Patrol;
using namespace Patrol::Ambush;

// Offline only. This path uses the actual Ambush scenery, actor slots, gear,
// camera exposure and renderer. Captures are from the shipping game.
bool FPatrolRuntime::FigureCheck()
{
#if WITH_EDITOR
    if (TestTicks<50 && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return true;
#endif
    const int T=TestTicks++;
    if (T==0)
    {
        Expect(Scenery.HasUniforms(),TEXT("both cooked meshes and all required joints are available"));
        if (!Scenery.HasUniforms())
        {
            TestReport(false,TEXT("missing character assets"));
            return false;
        }
        Ambushing=Host=true;
        Mission=Mission::Ambush;
        Reset();
        Match Local(Land,Tank,War);
        Local.Init(451328);
        for (int I=0;I<6;++I) Local.Join();
        Raid=Local.state;
        Open(EPanel::Game);
        Slot=0;
        Raid.active=true;
        Raid.ready=0;
        War.outcome=Outcome::Fighting;
        War.count=2;
        War.units[0].hp=War.units[0].members=0;
        Tank.Place(Route(74.),RouteHeading(74.));
        Tank.gun.bearing=0.;
        War.hatch=1.;
        War.hatchOpen=War.commanderAlive=true;
        HideUI=true;
        Mode=EPatrolView::Overhead;
    }
    auto& Man=War.units[1];
    auto& Foot=Raid.feet[1];
    const Vec P=Lane(346.5);
    const double Yaw=RouteHeading(346.5);
    const Vec F=Direction(Yaw),R=F.Right(),Z{0.,0.,1.};
    const auto At=[&](double X,double Y,double Elevation) { return P+F*X+R*Y+Z*Elevation; };
    Man.kind=Unit::Rocket;
    Man.hp=13;
    Man.members=1;
    Man.player=true;
    Man.p=P;
    Man.yaw=Man.aim=Yaw;
    Man.elevation=.014;
    Foot.ads=1.;
    Foot.kit=Kit::Launcher;
    Foot.gun=-1;
    Man.intent=T<74 ? Maneuver::Hold : Maneuver::Crouched;
    Man.prone=T>=150 && T<222;
    Foot.stance=Man.prone?Stance::Prone:Man.Low()?Stance::Crouch:Stance::Stand;
    Man.working=Man.tanker=T>=378 && T<423;
    Man.drive=0.;
    if (T>=222 && T<276) Foot.kit=Kit::Rifle;
    if (T>=276 && T<311) Foot.kit=Kit::MP40;
    if (T>=311 && T<339) Foot.kit=Kit::Glasses;
    if (T>=339 && T<378)
    {
        Foot.kit=Kit::Mine;
        Foot.task=Task::Plant;
        Foot.remaining=(1.-Clamp((T-339)/36.))*Foot.Duration();
    }
    else Foot.task=Task::None;
    if (T>=423 && T<543)
    {
        Man.intent=Maneuver::Hold;
        Foot.kit=Kit::Rifle;
        Foot.running=true;
        Foot.stance=Stance::Stand;
        Foot.ads=0.;
        const Vec A=At((T-480)*GroundTravel.sprint/60.,0.,0.);
        Man.p=Surface(A.x,A.y);
        Man.drive=GroundTravel.sprint;
    }
    if (T>=543) Man.hp=Man.members=0;
    Man.rifle=Foot.kit!=Kit::Launcher;
    if (T==593) War.ToggleMount(Tank);
    if (T==896) War.ToggleMount(Tank);
    if (T>=593 && T<1000)
    {
        const double Sweep=Smooth(747.,832.,T);
        const double Tilt=Smooth(785.,842.,T)-Smooth(850.,892.,T);
        const bool Burst=(T>=761 && T<792) || (T>=852 && T<877);
        Tank.events.clear();
        for (int N=T%3==0?1:2;N>0;--N)
            War.OperateMG(Land,Tank,{.68*Sweep,.32*Tilt-.036,Burst});
        for (const auto& Event:Tank.events) ProcessEvent(Event);
    }
    if (T==1010)
    {
        Tank.events.clear();
        const Vec Eye=War.CommanderEye(Tank);
        const Vec Shot=Tank.hull.Local(Direction(.583,-.055));
        War.RifleShot(Land,Tank,0,Eye-Shot*4.2,Shot);
        for (const auto& Event:Tank.events) ProcessEvent(Event);
    }
    if (T==1110) { War.hatch=0.; War.hatchOpen=false; }
    if (T==1115)
    {
        Expect(!Scenery.ShowsLookout() && !Scenery.ShowsSoldier(1),TEXT("pooled views hidden when vacant"));
        TestReport(true,TEXT("on foot and cupola"));
        return false;
    }
    if (T==65) Expect(Scenery.ShowsSoldier(1),TEXT("Otto carries launcher"));
    if (T==134) Expect(Scenery.ShowsSoldier(1),TEXT("Otto kneels"));
    if (T==211) Expect(Scenery.ShowsSoldier(1),TEXT("Otto goes prone"));
    if (T==413) Expect(Scenery.ShowsSoldier(1),TEXT("slot changes uniform for outside repairs"));
    if (T==552) Expect(!Scenery.ShowsSoldier(1) && Scenery.ShowsLookout(),TEXT("spotter exposed at the hatch"));
    if (T==780) Expect(War.mg.Manned() && War.mg.rounds<RoofGun::BeltSize && Scenery.ShowsLookout(),
        TEXT("commander mounted and firing"));
    if (T==1006) Expect(!War.mg.Busy() && Scenery.ShowsLookout(),TEXT("commander back at binoculars"));
    if (T==1090) Expect(!War.commanderAlive && Scenery.ShowsLookout(),TEXT("fallen commander stays at the hatch"));

    Camera(1./60.);
    Vec Eye,Target;
    double FOV=44.;
    if (T<543)
    {
        const double Down=Smooth(74.,103.,T);
        const double Crawl=Smooth(148.,183.,T)-Smooth(222.,258.,T);
        const double Move=Smooth(423.,451.,T);
        const double CentreHeight=.921-.274*Down-.363*Crawl+.298*Move;
        const double Angle=T<74 ? -1.04 : T<120 ? -.866 : T<150 ? 1.287 :
            T<222 ? 1.32 : T<276 ? -.83 : T<339 ? .824 : T<423 ? -1.315 : 1.27;
        const double Radius=T<74 || T>422 ? 4.71 : T<150 ? 3.51 : T<222 ? 3.62 : 3.34;
        Target=Man.p+Z*CentreHeight+F*(.08-.369*Crawl+.162*Move);
        Eye=Target+Direction(Yaw+Angle)*Radius+Z*(.423+.113*Crawl);
    }
    else
    {
        const Vec Pivot=Vec{RingX,0.,0.}+CupolaPivot;
        const double Angle=T<653?-.703:T<810?-1.19:T<900?1.862:-.873;
        const double Radius=T<653?2.03:2.42;
        const double Lift=Smooth(1010.,1060.,T);
        Target=Tank.hull.Point(Pivot+Vec{.162,0.,.373-.184*Lift});
        Eye=Target+Tank.hull.Local(Direction(Angle)*Radius+Z*(.255+.363*Lift));
        FOV=T<653?37.:39.;
    }
    Lens.Location=Patrol::View::Cm(Eye);
    Lens.Rotation=Patrol::View::Axis(Target-Eye).Rotation();
    Lens.FOV=Lens.DesiredFOV=float(FOV);
#if WITH_EDITOR
    // Record a real-time 30 fps movement review using the same 60 Hz run.
    if (FParse::Param(FCommandLine::Get(),TEXT("FigureSequence")))
    {
        if (T>=26 && T<1010 && T%2==0)
            Capture(*FString::Printf(TEXT("Figures/Frame-%04d.png"),(T-26)/2));
        return true;
    }
#endif
    struct Shot { int Frame; const TCHAR* File; };
    const Shot Shots[]={
        {61,TEXT("Otto-Standing")},{111,TEXT("Otto-Kneeling")},{136,TEXT("Otto-Profile")},
        {206,TEXT("Otto-Prone")},{266,TEXT("Otto-Rifle")},{299,TEXT("Otto-MP40")},
        {331,TEXT("Otto-Scout")},{372,TEXT("Otto-Engineer")},{405,TEXT("Crew-Repair")},
        {472,TEXT("Otto-Run")},{581,TEXT("Commander-Watch")},{645,TEXT("Commander-Shift")},
        {681,TEXT("Commander-Reach")},{741,TEXT("Commander-Mounted")},{772,TEXT("Commander-Burst")},
        {842,TEXT("Commander-Raised")},{940,TEXT("Commander-Release")},{1093,TEXT("Commander-Fallen")}
    };
    for (const Shot& S:Shots) if (T==S.Frame) Capture(*FString::Printf(TEXT("Characters-%s.png"),S.File));
    return true;
}
