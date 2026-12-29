#include "DockMode.h"
#include "DockGame.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Sound/SoundBase.h"

ADockMode::ADockMode()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;
    DefaultPawnClass = nullptr;
    HUDClass = ADockHUD::StaticClass();
}

void ADockMode::BeginPlay()
{
    Super::BeginPlay();
    bRunChecks = FParse::Param(FCommandLine::Get(), TEXT("HushCheck"));
    if(!bRunChecks)
    {
        Game=MakeShared<FHushGame>();
        if(!Game->Init(this))
        {
            UE_LOG(LogTemp,Error,TEXT("HUSH_INIT failed. Verify the materials and launch in a local game world."));
            Game.Reset();
            if(FApp::IsUnattended()) FPlatformMisc::RequestExitWithStatus(false,1);
        }
    }
}

void ADockMode::EndPlay(const EEndPlayReason::Type Reason)
{
    Game.Reset();
    Super::EndPlay(Reason);
}

void ADockMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    ++Frame;
    if (bRunChecks)
    {
        if(Frame==4)
        {
            bool bOK=RunChecks();
            Game=MakeShared<FHushGame>();
            if(!Game->Init(this,true)) { Game->Complete(false); return; }
            Game->bAutoValid=Game->PlayTests() && bOK;
            Game->Reset(Dock::EScreen::Play);
        }
        else if(Frame>4 && Game) Game->CheckInput(Frame-4);
        return;
    }
    if(Game) Game->Tick(DeltaSeconds);
}

void ADockMode::Heard(const FPortEchoClue& Clue)
{
    if(Game) Game->Received(Clue);
}

void ADockHUD::DrawHUD()
{
    Super::DrawHUD();
    ADockMode* Mode=GetWorld()->GetAuthGameMode<ADockMode>();
    if(Mode && Mode->Game && !Mode->Game->bBlind && !Mode->Game->bHideHUD) Mode->Game->Draw(Canvas);
}

void FHushGame::Complete(bool bOK)
{
    UE_LOG(LogTemp, Display, TEXT("HUSH_DONE ok=%d"), bOK?1:0);
    FPlatformMisc::RequestExitWithStatus(false,bOK?0:1);
}

void FHushGame::Tick(float Dt)
{
    ++Frame;
    Dt=FMath::Clamp(Dt,.000001f,.1f);
    if(bAuto)
    {
        if(bAudio) ProbeAudio(Dt);
        else Capture(Dt);
    }
    else
    {
        Simulate(Input(),Dt);
    }
    SetCamera(Dt);
    Render();
}
