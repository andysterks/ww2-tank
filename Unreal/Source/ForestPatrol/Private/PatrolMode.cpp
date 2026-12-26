#include "PatrolMode.h"
#include "Camera/CameraTypes.h"
#include "GameFramework/PlayerController.h"
#include "PatrolRuntime.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/SceneComponent.h"

APatrolMode::APatrolMode()
{
    PlayerControllerClass = APatrolController::StaticClass();
    DefaultPawnClass = APatrolTank::StaticClass();
    HUDClass = APatrolHUD::StaticClass();
}

APatrolTank::APatrolTank()
{
    PrimaryActorTick.bCanEverTick = true;
    SetReplicates(true);
    SetReplicateMovement(false);
    bOnlyRelevantToOwner = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Chassis"));
    SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
}

void APatrolTank::BeginPlay()
{
    Super::BeginPlay();

}

void APatrolTank::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    auto* PC = Cast<APatrolController>(GetController());
    if (!PC || !PC->IsLocalController()) return;
    // Replicated client pawns can receive their controller after BeginPlay.
    // Only a local player builds a forest, renderer and audio graph.
    if (!PatrolState)
    {
        PatrolState = MakeShared<FPatrolRuntime>(*this);
        PatrolState->Start();
    }
    PatrolState->Frame(*PC,DeltaTime);
}

void APatrolTank::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
    if (PatrolState) OutResult = PatrolState->Lens;
    else Super::CalcCamera(DeltaTime,OutResult);
}

void APatrolTank::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (PatrolState) PatrolState->Stop();
    PatrolState.Reset();
    Super::EndPlay(EndPlayReason);
}

APatrolHUD::APatrolHUD()
{
    static ConstructorHelpers::FObjectFinder<UFont> Roboto(TEXT("/Engine/EngineFonts/Roboto.Roboto"));
    static ConstructorHelpers::FObjectFinder<UFont> Mono(TEXT("/Engine/EngineFonts/DroidSansMono.DroidSansMono"));
    DisplayFont = Roboto.Object;
    DataFont = Mono.Object;
    static ConstructorHelpers::FObjectFinder<UTexture2D> DriverFrame(TEXT("/Game/Patrol/T_Periscopic.T_Periscopic"));
    static ConstructorHelpers::FObjectFinder<UTexture2D> CommanderFrame(TEXT("/Game/Patrol/T_Cupola.T_Cupola"));
    Periscope=DriverFrame.Object;
    Cupola=CommanderFrame.Object;
}
