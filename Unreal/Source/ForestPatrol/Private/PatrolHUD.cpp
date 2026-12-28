#include "PatrolMode.h"
#include "PatrolOverlay.h"

void PatrolUI::FOverlay::CasualtyNotice() const
{
    const double X=W*.5;
    // Preserve the view as the character lands. Only the lower edge
    // carries the casualty notice and optional spectator controls.
    const float Fade=float(Patrol::Smooth(.18,.83,Sim.LostTime));
    Rect(X-150,H-152,300,42,Color(.025f,.036f,.031f,.56f*Fade));
    Rect(X-29,H-151,58,2,Color(.73f,.24f,.15f,Fade));
    Label(TEXT("KILLED IN ACTION"),X,H-130,16,Color(.97f,.93f,.83f,Fade),true,true);
}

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
    if (Sim.DeathView())
    {
        if (Sim.War.Finished() && Sim.DeathTime>.48) UI.Result();
        else if (Sim.Paused) UI.Briefing();
        else if (!Sim.HideUI && Sim.Chart) UI.Map();
        else if (!Sim.HideUI)
        {
            UI.CasualtyNotice();
            if (Sim.LostTime>.58)
            {
                UI.Rect(UI.W*.5-116,UI.H-96,232,36,PatrolUI::Color(.014f,.026f,.023f,.64f));
                UI.Label(TEXT("V   WATCH TEAMMATE"),UI.W*.5,UI.H-78.,13,PatrolUI::Ivory,true,true);
            }
        }
        return;
    }
    if (Sim.Shifting())
    {
        const double T=Sim.SeatProgress();
        UI.Rect(0.,0.,UI.W,UI.H,PatrolUI::Color(.003f,.004f,.002f,
            float(1.-Patrol::Smooth(0.,.09,T)*(1.-Patrol::Smooth(.894,1.,T)))));
        if (!Sim.HideUI)
        {
            const auto* Station=Sim.Mode==EPatrolView::Commander?TEXT("COMMANDER"):
                Sim.Mode==EPatrolView::Gunner?TEXT("GUNNER"):TEXT("DRIVER");
            const double X=UI.W*.5,Y=UI.H*.841;
            UI.Rect(X-122,Y-20,244,42,PatrolUI::Ink);
            UI.Label(Station,X,Y,14,PatrolUI::Ivory,true,true);
            UI.Rect(X-122,Y+20,T*244.,2.,PatrolUI::Gold);
        }
        if (Sim.Paused) { if (Sim.War.Active()) UI.Briefing(); else UI.Menu(); }
        return;
    }
    if (Sim.Servicing() && !Sim.War.Finished())
    {
        const auto& War=Sim.War;
        if (!Sim.HideUI) UI.HullStatus(28.,UI.H-139.);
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
