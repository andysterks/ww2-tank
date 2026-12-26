#include "PatrolMode.h"
#include "PatrolOverlay.h"

void APatrolHUD::DrawHUD()
{
    Super::DrawHUD();
    APlayerController* PC = GetOwningPlayerController();
    const APatrolTank* Pawn = PC ? Cast<APatrolTank>(PC->GetPawn()) : nullptr;
    if (!Canvas || !Pawn || !Pawn->PatrolState || !DisplayFont || !DataFont) return;
    const FPatrolRuntime& Sim = *Pawn->PatrolState;
    const float S = Patrol::Layout::Scale(Canvas->SizeX,Canvas->SizeY);
    const PatrolUI::FOverlay UI{*this,*Canvas,*PC,Sim,DisplayFont,DataFont,S,Canvas->SizeX/S,Canvas->SizeY/S};
    if (Sim.Page!=EPanel::Game) { UI.Front(); return; }
    if (Sim.Ambushing) { UI.AmbushHUD(); return; }
    if (Sim.Servicing() && !Sim.War.Finished())
    {
        const auto& War=Sim.War;
        const double X=UI.W*.5,Y=UI.H-104.;
        UI.Rect(X-246,Y-34,492,76,PatrolUI::Ink);
        const auto Text=War.door>0.?TEXT("CLIMBING OUT"):War.door<0.?TEXT("RETURNING TO THE DRIVER'S SEAT"):
            !(War.damage&Patrol::TrackFault)?TEXT("TRACK FITTED"):War.mechanic<0?TEXT("LEFT TRACK"):TEXT("RIGHT TRACK");
        UI.Label(Text,X,Y-10,14,PatrolUI::Gold,true,true);
        const FString Hint=War.door!=0.?TEXT("Exposed while outside the hull"):
            !(War.damage&Patrol::TrackFault)?TEXT("2   Return to the Sherman"):
            War.sinceHit<5.?FString::Printf(TEXT("Under fire    /    Wait %.1f s"),5.-War.sinceHit):
            FString::Printf(TEXT("Hold T   Refit track   %.1f s      /      2   Board"),Patrol::TrackSeconds-War.repair);
        UI.Label(Hint,X,Y+17,14,PatrolUI::Ivory,true);
        UI.Rect(X-246,Y+40,492.*War.repair/Patrol::TrackSeconds,3,PatrolUI::Ready);
        if (Sim.Paused) UI.Briefing();
        return;
    }
    const bool Glass=Sim.Mode==EPatrolView::Driver || Sim.BehindGlass();
    if (Glass) UI.Vision();
    if (!Sim.HideUI)
    {
        if (Glass) UI.Station();
        else if (Sim.War.Active()) { UI.Scope(); UI.MissionHUD(); }
        else if (Sim.Mode==EPatrolView::Gunner) { UI.Scope(); UI.DisplayRange(); }
        else UI.DisplayRange();
        if (Sim.Mode==EPatrolView::Gunner || (Sim.Mode==EPatrolView::Overhead &&
            Sim.Can(Patrol::Seat::Gunner) && !(Sim.AtRoof() && Sim.War.mg.Busy()))) UI.TraverseDial();
    }
    if (Sim.Flash>0.) UI.Rect(0,0,UI.W,UI.H,PatrolUI::Color(1.,.685f,.298f,float(Sim.Flash*(Glass?.42:.95))));
    if (Sim.War.Finished() && Sim.DeathTime>.48) UI.Result();
    else if (Sim.Paused)
    {
        if (Sim.War.Active()) UI.Briefing();
        else UI.Menu();
    }
    else if (Sim.Chart && !Sim.HideUI) UI.Map();
}
