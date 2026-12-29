#include "DockGame.h"
#include "DockMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

using namespace Dock;

void FHushGame::BuildMap()
{
    // The three acoustic cells model the high bulkheads. Low cargo is visual cover.
    WorldRoot = Anchor(W);
    Walls = Anchor(W);
    Player = Anchor(W,Spawn);
    Sentinel = Anchor(W,EarDefault);
    Room(WorldRoot, "Freight", V(-207.5,-870,245), V(777.5,870,300));
    Room(WorldRoot, "Vault", V(-207.5,870,245), V(777.5,870,300));
    Room(WorldRoot, "Bridge", V(777.5,0,245), V(207.5,1740,300));
    Door=Gate(WorldRoot,"D07","Freight","Vault",GateAt,210,90,130);
    BypassL=Gate(WorldRoot,"West","Freight","Bridge",GateTopL,210);
    BypassR=Gate(WorldRoot,"East","Vault","Bridge",GateTopR,210);
    Door->ClosedLossDb=37;
    Door->OpenLossDb=1.8f;
    Door->ClosedCutoffHz=530;
    Door->OpenCutoffHz=15500;
    Ear=Part<UPortEchoListenerComponent>(Sentinel,Z(Cutoff));
    Ear->ThresholdDb=27;
    Ear->OnHeard.AddDynamic(Mode,&ADockMode::Heard);
    Eye=Part<UShadeObserverComponent>(Sentinel,Z(Cutoff));
    Eye->RangeCm=1800;
    Eye->HalfAngle=42;
    Eye->FullNoticeSeconds=.94f;
    Eye->MinimumEvidence=.115f;
    Eye->CloseRevealCm=255;
    Hero=Part<UShadeTargetComponent>(Player);
    Hero->Ambient=.032f;
    Beacon=Part<UShadeLightComponent>(Anchor(W,LampAt));
    Beacon->RangeCm=900;
    Beacon->Strength=1.86f;
    PortLamp=Part<UShadeLightComponent>(Anchor(W,LampLeft));
    PortLamp->RangeCm=790;
    PortLamp->Strength=1.44f;
    auto Solid=[this](V P, V Half, bool Panel=false)
    {
        return Obstacles.Add(FSolid{P,Half,Block(Walls,P,Half),Panel,true});
    };
    // 0..4 steel walls, 5..9 freight, 10..11 pillars, then two retractable halves.
    Solid(V(-717.5,0,147),V(267.5,41,147));
    Solid(V(270,0,147),V(300,41,147));
    Solid(V(570,-1250,125),V(36,490,125));
    Solid(V(570,0,125),V(36,340,125));
    Solid(V(570,1250,125),V(36,490,125));
    Solid(Cover+Z(65),V(167,67,65));
    Solid(V(-280,-679,85),V(165,82,85));
    Solid(V(180,-1170,64),V(103,201,64));
    Solid(V(227,873,78),V(106,136,78));
    Solid(V(-748,-434,64),V(107,123,64));
    Solid(V(-710,910,104),V(80,91,104));
    Solid(V(102,146,104),V(85,84,104));
    PanelIndex=Solid(V(-345,0,130),V(105,25,130),true);
    PanelIndex2=Solid(V(-135,0,130),V(105,25,130),true);
}

bool FHushGame::Init(ADockMode* InMode,bool bSkipVisuals)
{
    Mode=InMode;
    W=Mode->GetWorld();
    Echo=W->GetSubsystem<UPortEchoSubsystem>();
    PC=W->GetFirstPlayerController();
    if(!Echo || !W->GetSubsystem<UShadeWatchSubsystem>() || !PC) return false;
    bBlind=bSkipVisuals;
    bScreens=FParse::Param(FCommandLine::Get(),TEXT("HushShots"));
    bMovie=FParse::Param(FCommandLine::Get(),TEXT("HushMovie"));
    bAudio=FParse::Param(FCommandLine::Get(),TEXT("HushAudio"));
    bAuto=bScreens || bMovie || bAudio;
    bQuiet=bSkipVisuals || bScreens || bMovie;
    OutputPath=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("HushDock"));
    if(bScreens && FParse::Param(FCommandLine::Get(),TEXT("FeatureLevelES31"))) OutputPath/=TEXT("ES31");
    if(bAuto) IFileManager::Get().MakeDirectory(*OutputPath,true);
    BuildMap();
    TArray<FString> Errors;
    if(!Echo->ValidateLayout(Errors))
    {
        for(const FString& E:Errors) UE_LOG(LogTemp,Warning,TEXT("HUSH_LAYOUT %s"),*E);
        return false;
    }
    if(!bSkipVisuals)
    {
        PC->bAutoManageActiveCameraTarget=false;
        Cam=W->SpawnActor<ACameraActor>();
        Cam->GetCameraComponent()->bConstrainAspectRatio=false;
        Cam->GetCameraComponent()->SetFieldOfView(44.f);
        PC->SetViewTarget(Cam);
        if(!bAuto)
        {
            FInputModeGameAndUI InputMode;
            InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            InputMode.SetHideCursorDuringCapture(false);
            PC->SetInputMode(InputMode);
            PC->bShowMouseCursor=true;
        }
        Ping.Reset(LoadObject<USoundBase>(nullptr,TEXT("/Engine/EngineSounds/1kSineTonePing.1kSineTonePing")));
        Noise.Reset(LoadObject<USoundBase>(nullptr,TEXT("/Engine/EngineSounds/WhiteNoise.WhiteNoise")));
        if(!Ping.IsValid() || !Noise.IsValid())
        {
            UE_LOG(LogTemp,Warning,TEXT("HUSH_ASSET Missing engine calibration signals"));
            bAssetError=true;
        }
        UMaterialInterface* Master=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/HushDock/M_HD_Alloy.M_HD_Alloy"));
        Signal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/HushDock/M_HD_Signal.M_HD_Signal"));
        Glass=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/HushDock/M_HD_Glass.M_HD_Glass"));
        if(!Master || !Signal || !Glass) return false;
        Alloy=UMaterialInstanceDynamic::Create(Master,WorldRoot);
        auto Surface=[](AActor* A)
        {
            auto* C=Part<UProceduralMeshComponent>(A);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetCastShadow(false);
            C->SetGenerateOverlapEvents(false);
            C->SetCanEverAffectNavigation(false);
            return C;
        };
        Building=Surface(WorldRoot);
        GateMesh=Surface(WorldRoot);
        Person=Surface(Player);
        Robot=Surface(Sentinel);
        Loot=Surface(WorldRoot);
        Effects=Surface(WorldRoot);
        Field=Surface(WorldRoot);
        Signs=Surface(WorldRoot);
        Field->SetTranslucentSortPriority(1);
        Effects->SetTranslucentSortPriority(2);
        BuildScene();
    }
    Reset(bAudio?EScreen::Echo:EScreen::Play);
    return true;
}

void FHushGame::SwitchDoor(bool bOpen,bool bInstant)
{
    if(!bOpen && (FMath::Abs(Pos.Y)<92 && FMath::Abs(Pos.X-GateAt.X)<255))
    {
        SetMessage(TEXT("门区有人，请先离开门轨"));
        return;
    }
    bWantDoorOpen=bOpen;
    if(bInstant) DoorAlpha=bOpen?1:0;
    UpdateDoor();
}

void FHushGame::UpdateDoor()
{
    Door->OpenFraction=DoorAlpha;
    Door->bSealWhenClosed=bCloseBypass;
    Door->ClosedLossDb=bLeak?15.f:37.f;
    BypassL->bIncluded=BypassR->bIncluded=!(bCloseBypass || bLeak);
    for(int Sign : {-1,1})
    {
        auto& Slab=Obstacles[Sign==-1?PanelIndex:PanelIndex2];
        Slab.Half.X=FMath::Max(.01,105.*(1.-DoorAlpha));
        Slab.Center.X=-240.+Sign*(210.-Slab.Half.X);
        Slab.Enabled=DoorAlpha<.999f;
        Slab.Box->SetCollisionEnabled(Slab.Enabled?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);
        Slab.Box->SetWorldLocation(Slab.Center);
        Slab.Box->SetBoxExtent(Slab.Half,false);
    }
    W->GetSubsystem<UShadeWatchSubsystem>()->InvalidateAllLighting();
}

void FHushGame::UpdateLight()
{
    Beacon->bEnabled=bLights;
    PortLamp->bEnabled=true;
    W->GetSubsystem<UShadeWatchSubsystem>()->InvalidateAllLighting();
}

void FHushGame::SetHero()
{
    Player->SetActorLocationAndRotation(Pos,FRotator(0,Yaw,0));
    Hero->HeightScale=FMath::Lerp(1.f,.575f,Stance);
}

void FHushGame::SetGuard()
{
    Sentinel->SetActorLocationAndRotation(Bot,FRotator(0,BotYaw,0));
}

void FHushGame::Reset(EScreen NewScreen)
{
    Screen=NewScreen;
    bLab=Screen!=EScreen::Play;
    Shot=Screen==EScreen::Shade?EShot::Profile:EShot::Wide;
    Pos=Screen==EScreen::Shade?PeekTest:(Screen==EScreen::Echo?SoundTest:Spawn);
    Bot=EarDefault;
    StartingGuard=Bot;
    Destination=Bot;
    Yaw=90;
    BotYaw=-90;
    Clock=ResponseLeft=ChangeMessage=Speed=Cooldown=0;
    AirTime=Stance=0;
    Gait=0;
    StrideCm=114;
    LastPing=-10;
    NextPing=.15f;
    NoticeTime=-1;
    bLights=true;
    bCrouch=bIntel=bHasClue=bBaseline=bThrowing=bLooking=bCloseBypass=bLeak=bThrew=false;
    bDebug=bLab;
    bCameraCut=true;
    Alert={};
    Sight={};
    Route={};
    Known={};
    Message.Reset();
    Pings=HeardEvents=0;
    Outcome=EOutcome::Playing;
    Marks.Reset();
    PatrolPath.Reset();
    SwitchDoor(true,true);
    UpdateLight();
    SetHero();
    SetGuard();
    Observe(0);
    if(!bBlind) SetCamera(0);
}
