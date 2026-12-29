#include "PatrolRuntime.h"
#include "PatrolLayout.h"
#include "PatrolMode.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Engine/Engine.h"
#include "InputCoreTypes.h"

using namespace Patrol;

TArray<FPatrolButton> FPatrolRuntime::Buttons() const
{
    TArray<FPatrolButton> Result;
    const double Scale=Layout::Scale(Width,Height);
    const double X=Width*.5/Scale, Y=Height*.5/Scale;
    auto Add=[&](double U,double V,double W,double H,const TCHAR* Text,FString Detail=FString(),bool Enabled=true) {
        Result.Add(FPatrolButton{U,Y+V,W,H,Text,Detail,Enabled});
    };
    if (Page==EPanel::Game)
    {
        const bool Again=Host || !Online, Watch=Replay.Available();
        const int Count=1+int(Again)+int(Watch);
        const double Span=Count==3?196.:264.;
        const double Edge=X-(Span*Count-14.)*.5;
        if (Again) Add(Edge,111,Span-14.,52,Host ? TEXT("Return to lobby") : TEXT("Play again"));
        Add(Edge+int(Again)*Span,111,Span-14.,52,Online && (!Host || Remote) ? TEXT("Leave crew") :
            Host ? TEXT("End session") : TEXT("Main menu"));
        if (Watch) Add(Edge+(Count-1)*Span,111,Span-14.,52,TEXT("P    Replay"));
    }
    else if (Page==EPanel::Home)
    {
        Add(80,-99,438,86,TEXT("Ambush"),TEXT("Sherman vs infantry   /   Solo or 2-6 players"));
        Add(80,-3,438,86,TEXT("Forest Patrol"),TEXT("Seven enemy positions   /   Solo or co-op"));
        Add(80,93,438,64,TEXT("Join crew"),TEXT("Enter a room code or paste a LAN invite"));
        if (AdminBuild) Add(80,167,438,56,TEXT("Training"),TEXT("Local testing only"));
        Add(80,AdminBuild?233:167,438,50,TEXT("Exit game"));
    }
    else if (Page==EPanel::AmbushMenu)
    {
        Add(80,-103,468,82,TEXT("Ambush vs computer"),TEXT("Pick a side and fight alongside two teammates"));
        Add(80,-11,468,82,TEXT("Create Ambush"),TEXT("Private room   /   1-3 players on each side"));
        Add(80,81,468,54,TEXT("Back"));
    }
    else if (Page==EPanel::PatrolMenu)
    {
        Add(80,-103,468,82,TEXT("Play solo"),TEXT("Command the Sherman and switch between stations"));
        Add(80,-11,468,82,TEXT("Create online crew"),TEXT("Private room   /   Share your tank with up to two friends"));
        Add(80,81,468,82,TEXT("Host LAN game"),TEXT("Play co-op on the same local network"));
        Add(80,173,468,54,TEXT("Back"));
    }
    else if (Page==EPanel::Training && AdminBuild)
    {
        Add(80,-103,468,78,TEXT("First Contact"),TEXT("Single engagement   /   One Panzer IV"));
        Add(80,-15,468,78,TEXT("Practice range"),TEXT("Test the Sherman and its weapons"));
        Add(80,73,468,78,TEXT("Ambush practice"),TEXT("Defend on foot   /   The Sherman holds its fire"));
        Add(80,161,468,78,TEXT("Repair practice"),TEXT("Leave the Sherman and fix a broken track"));
        Add(80,249,468,54,TEXT("Back"));
    }
    else if (Page==EPanel::AmbushRole)
    {
        Add(80,-124,468,55,TEXT("Anti-tank"),TEXT("Panzerschreck   /   3 rockets and a rifle"));
        Add(80,-63,468,55,TEXT("Engineer"),TEXT("3 Tellermines   /   Rifle and mine recovery"));
        Add(80,-2,468,55,TEXT("Scout"),TEXT("MP 40   /   Binoculars and one Stuka strike"));
        Add(80,66,468,55,TEXT("Sherman  /  Driver"),TEXT("Drive to the flags   /   Bow .30"));
        Add(80,127,468,55,TEXT("Sherman  /  Gunner"),TEXT("75 mm cannon   /   Coaxial .30"));
        Add(80,188,468,55,TEXT("Sherman  /  Commander"),TEXT("Spot and call shots   /   Roof .50"));
        Add(80,249,468,54,TEXT("Back"));
    }
    else if (Page==EPanel::Join)
    {
        Add(80,58,212,54,TEXT("Join crew"));
        Add(302,58,228,54,TEXT("Paste invite"));
        Add(80,124,450,50,TEXT("Back"));
    }
    else if (Page==EPanel::Pending) Add(80,74,438,56,TEXT("Cancel"));
    else if (Page==EPanel::Lobby && Ambushing)
    {
        Add(80,234,344,55,Host ? TEXT("Start Ambush") : TEXT("Waiting for host"),{},Host && Raid.Ready());
        const TCHAR* Titles[]={TEXT("Driver"),TEXT("Gunner"),TEXT("Commander"),TEXT("Anti-tank"),TEXT("Engineer"),TEXT("Scout")};
        for (int I=0;I<Ambush::Capacity;++I)
        {
            const int Who=Raid.AtRole(I);
            Add(80+(I/3)*261.,-75+(I%3)*57.,254,50,Titles[I],Who<0?TEXT("Open"):Who==Slot?TEXT("You"):
                Who==Raid.host?TEXT("Host"):FString::Printf(TEXT("P%d"),Who+1),Who<0 || Who==Slot);
        }
        Add(80,112,515,53,TEXT("Copy room code"),Invite);
        Add(435,234,160,55,TEXT("Leave"));
    }
    else if (Page==EPanel::Lobby)
    {
        Add(80,225,344,58,Host ? TEXT("Start mission") : TEXT("Waiting for host"),{},Host);
        Add(80,-185,255,66,TEXT("Forest Patrol"),TEXT("MISSION"),false);
        Add(345,-185,250,66,Team.view==TeamView::Stations ? TEXT("Station views"):TEXT("Overhead"),TEXT("CREW VIEW"),Host);
        const TCHAR* Seats[]={TEXT("Driver"),TEXT("Gunner"),TEXT("Commander")};
        for (int I=0; I<3; ++I)
        {
            const int Who=Team.Owner(Seat(I));
            const FString Info=Who<0 ? TEXT("Available") : Who==Slot ? TEXT("Your seat") :
                Team.requests[Slot]==Who ? TEXT("Swap requested") : Team.requests[Who]==Slot ? TEXT("Accept swap") :
                Who==0 ? TEXT("Host") : FString::Printf(TEXT("Player %d"),Who+1);
            Add(80,-75+I*55.,515,48,Seats[I],Info);
        }
        Add(80,111,515,54,Remote ? TEXT("Copy room code") : Host ? TEXT("Copy invite") : TEXT("Decline swap"),
            Host || Remote ? Invite : TEXT("N   /   Cancel a request"));
        Add(435,225,160,58,LocalAuthority() ? TEXT("Close room") : TEXT("Leave"));
    }
    return Result;
}

void FPatrolRuntime::Activate(APlayerController& PC, int32 Which)
{
    switch (Page)
    {
        case EPanel::Home:
            if (Which==0) Open(EPanel::AmbushMenu);
            if (Which==1) Open(EPanel::PatrolMenu);
            if (Which==2) Open(EPanel::Join);
            if (Which==3 && AdminBuild) Open(EPanel::Training);
            if (Which==(AdminBuild?4:3)) UKismetSystemLibrary::QuitGame(&Owner,&PC,EQuitPreference::Quit,false);
            break;
        case EPanel::AmbushMenu:
            if (Which==0) Open(EPanel::AmbushRole);
            if (Which==1) Dial({},true);
            if (Which==2) Open(EPanel::Home);
            break;
        case EPanel::PatrolMenu:
            if (Which==0) Play(Mission::Patrol);
            if (Which==1) Dial({});
            if (Which==2) HostRoom(PC);
            if (Which==3) { Open(EPanel::Home); Menu=1; }
            break;
        case EPanel::Training:
            if (!AdminBuild) break;
            if (Which==0) Play(Mission::Contact);
            if (Which==1) Play(Mission::Range);
            if (Which==2) StartPractice();
            if (Which==3) StartPractice(false,false,false,0);
            if (Which==4) { Open(EPanel::Home); Menu=3; }
            break;
        case EPanel::AmbushRole:
            if (Which>=0 && Which<6) StartPractice(false,false,true,Which<3?-1-Which:Which-3);
            else Open(EPanel::AmbushMenu);
            break;
        case EPanel::Join:
            if (Which==0) JoinRoom(PC);
            else if (Which==1)
            {
                FString Pasted;
                FPlatformApplicationMisc::ClipboardPaste(Pasted);
                JoinText=Pasted.TrimStartAndEnd().Left(96);
                Menu=0;
            }
            else { Open(EPanel::Home); Menu=2; }
            break;
        case EPanel::Pending: GoHome(PC); break;
        case EPanel::Lobby:
            if (Ambushing)
            {
                if (Which==0 && Host && Raid.Ready()) Submit(Action::Start);
                if (Which>=1 && Which<=6) Submit(Action::Choose,{double(Which-1)});
                if (Which==7)
                {
                    FPlatformApplicationMisc::ClipboardCopy(*Invite);
                    Report(TEXT("Code copied. Friends can use it in Join crew."));
                }
                if (Which==8) GoHome(PC);
                break;
            }
            if (Which==0 && Host) Submit(Action::Start);
            if (Which==2 && Host) Submit(Action::ToggleView);
            if (Which>=3 && Which<6) Submit(Action::Choose,{double(Which-3),0.,0.});
            if (Which==6)
            {
                if (Host || Remote)
                {
                    FPlatformApplicationMisc::ClipboardCopy(*Invite);
                    Report(Remote?TEXT("Code copied. Share it privately with your crew."):TEXT("LAN invite copied."));
                }
                else Submit(Action::Decline);
            }
            if (Which==7) GoHome(PC);
            break;
        case EPanel::Game:
            if (DeathTime<.48) return;
            if (Replay.Available() && Which==(Host || !Online ? 2 : 1)) BeginReplay();
            else if (Which!=0 || (Online && !Host)) GoHome(PC);
            else if (Drill) StartPractice(true);
            else if (Host) Submit(Action::Lobby);
            else Reset();
            break;
    }
}

void FPatrolRuntime::FrontInput(APlayerController& PC)
{
    const auto Tap=[&](FKey K){ return PC.WasInputKeyJustPressed(K); };
    const auto Held=[&](FKey K){ return PC.IsInputKeyDown(K); };
    if (Page==EPanel::Pending)
    {
        auto* GI=Owner.GetGameInstance<UPatrolInstance>();
        // Let the engine finish its pending disconnect first. Calling
        // OpenLevel in the same tick can discard the original failure.
        if (!GI->Failure.IsEmpty() && FPlatformTime::Seconds()-GI->FailureAt>.6)
        {
            if (Online) UGameplayStatics::OpenLevel(&PC,FName(TEXT("/Engine/Maps/Entry")),true);
            else
            {
                if (GEngine) GEngine->CancelPending(PC.GetWorld());
                Open(EPanel::Home);
                Report(GI->Failure);
            }
            return;
        }
        if (PageTime>22.)
        {
            GoHome(PC);
            Report(TEXT("The crew didn't respond. Check your invite."));
            return;
        }
    }
    if (Tap(EKeys::Escape))
    {
        if (Page==EPanel::AmbushRole) Open(EPanel::AmbushMenu);
        else if (Page==EPanel::AmbushMenu) Open(EPanel::Home);
        else if (Page==EPanel::PatrolMenu) { Open(EPanel::Home); Menu=1; }
        else if (Page==EPanel::Join) { Open(EPanel::Home); Menu=2; }
        else if (Page==EPanel::Training) { Open(EPanel::Home); Menu=3; }
        else if (Page==EPanel::Home) Menu=Buttons().Num()-1;
        else if (Page==EPanel::Lobby) Menu=Ambushing?8:7;
        else if (Page==EPanel::Game && Host) Submit(Action::Lobby);
        else GoHome(PC);
        return;
    }
    if (Page==EPanel::Join)
    {
        if (Held(EKeys::LeftControl)||Held(EKeys::RightControl))
        {
            if (Tap(EKeys::V)) Activate(PC,1);
            if (Tap(EKeys::A)) JoinText.Reset();
            return;
        }
        const bool Shift=Held(EKeys::LeftShift)||Held(EKeys::RightShift);
        if (Tap(EKeys::BackSpace) && !JoinText.IsEmpty()) JoinText.LeftChopInline(1);
        if (Tap(EKeys::Delete)) JoinText.Reset();
        if (JoinText.Len()<96)
        {
            const FKey Digits[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
            const FKey Pad[]={EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
            for (int32 I=0;I<10;++I)
                if (Tap(Digits[I])||Tap(Pad[I])) JoinText.AppendChar(I==3 && Shift ? '#' : TCHAR('0'+I));
            for (TCHAR C='A'; C<='Z'; ++C)
                if (Tap(FKey(FName(*FString::Chr(C))))) JoinText.AppendChar(C);
            if (Tap(EKeys::Period)||Tap(EKeys::Decimal)) JoinText.AppendChar('.');
            if (Tap(EKeys::SpaceBar)) JoinText.AppendChar('#');
            if (Tap(EKeys::Semicolon)) JoinText.AppendChar(':');
            if (Tap(EKeys::Hyphen)) JoinText.AppendChar('-');
        }
    }
    else
    {
        if (Tap(EKeys::M))
        {
            Muted=!Muted;
            Sound.Mute(Muted);
            Report(Muted?TEXT("Sound off"):TEXT("Sound on"));
        }
        if (Page==EPanel::AmbushRole)
        {
            const FKey Roles[]={EKeys::One,EKeys::Five,EKeys::Six,EKeys::Two,EKeys::Three,EKeys::Four};
            for (int I=0;I<6;++I) if (Tap(Roles[I])) { Activate(PC,I); return; }
        }
        else if (Page==EPanel::Lobby && Ambushing)
        {
            const FKey Roles[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
            for (int I=0;I<6;++I) if (Tap(Roles[I])) Activate(PC,I+1);
            if (Tap(EKeys::C)) Activate(PC,7);
        }
        else if (Page==EPanel::Lobby)
        {
            if (Tap(EKeys::One)) Submit(Action::Choose,{0.});
            if (Tap(EKeys::Two)) Submit(Action::Choose,{1.});
            if (Tap(EKeys::Three)) Submit(Action::Choose,{2.});
            if (Tap(EKeys::N)) Submit(Action::Decline);
            if (Tap(EKeys::Y))
                for (int I=0;I<3;++I) if (Team.requests[I]==Slot)
                { Submit(Action::Choose,{double(Team.seats[I])}); break; }
            if (Tap(EKeys::C) && (Host || Remote)) Activate(PC,6);
            if (Tap(EKeys::A) && Host && Invites.Num()>1)
            {
                InviteIndex=(InviteIndex+1)%Invites.Num();
                Invite=Invites[InviteIndex];
                Report(FString::Printf(TEXT("Address %d of %d. Press C to copy this invite."),InviteIndex+1,Invites.Num()));
            }
            if (Tap(EKeys::V) && Host) Submit(Action::ToggleView);
        }
    }

    const TArray<FPatrolButton> Items=Buttons();
    if (Items.IsEmpty()) return;
    Menu=FMath::Clamp(Menu,0,Items.Num()-1);
    const bool Click=Tap(EKeys::LeftMouseButton);
    FVector2D Pos;
    int32 Hover=INDEX_NONE;
    if (!CombatChecking && TestRole.IsEmpty() && PC.GetMousePosition(Pos.X,Pos.Y))
    {
        for (int32 I=0; I<Items.Num(); ++I)
            if (Items[I].Enabled && Items[I].Contains(Pos/Layout::Scale(Width,Height))) Hover=I;
        if (Hover!=INDEX_NONE && (Click || (MenuPointer.X>=0. && Pos!=MenuPointer))) Menu=Hover;
        MenuPointer=Pos;
    }
    const int32 Move=int(Tap(EKeys::Down)||Tap(EKeys::Right)||Tap(EKeys::Tab)||(Page!=EPanel::Join && Tap(EKeys::S)))
        -int(Tap(EKeys::Up)||Tap(EKeys::Left)||(Page!=EPanel::Join && Tap(EKeys::W)));
    if (Move)
        do { Menu=(Menu+Items.Num()+Move)%Items.Num(); } while (!Items[Menu].Enabled);
    if (Items[Menu].Enabled && ((Click && Hover!=INDEX_NONE) || Tap(EKeys::Enter)
        || (Page!=EPanel::Join && Tap(EKeys::SpaceBar)))) Activate(PC,Menu);
}
