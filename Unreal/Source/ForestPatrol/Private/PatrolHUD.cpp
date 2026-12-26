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
