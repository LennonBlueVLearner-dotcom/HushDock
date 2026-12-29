#include "DockGame.h"
#include "Sound/SoundBase.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#include "GameFramework/PlayerController.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Components/AudioComponent.h"

using namespace Dock;

bool FHushGame::PlayTests()
{
    FString Report=TEXT("scenario,pass,value\n");
    int32 Good=0,Bad=0;
    auto Check=[&](const TCHAR* Label,bool bValue,double Val=0)
    {
        Report+=FString::Printf(TEXT("%s,%d,%.6f\n"),Label,bValue?1:0,Val);
        if(bValue) ++Good;
        else { ++Bad; UE_LOG(LogTemp,Warning,TEXT("HUSH_FAIL %s %.6f"),Label,Val); }
    };
    const float DT=1.f/60;
    Reset(EScreen::Echo);
    Pulse(Pos,82,"Beacon");
    Check(TEXT("level.open_main"),bHasClue && Known.ArrivalGate=="D07",Known.ReceivedDb);
    SwitchDoor(false,true);
    Pulse(Pos,82,"Beacon");
    Check(TEXT("level.detour_east"),bHasClue && Route.ArrivalGate=="East" && Route.Gates.Num()==2,Known.ReceivedDb);
    bCloseBypass=true;
    UpdateDoor();
    const int32 Before=HeardEvents;
    Pulse(Pos,82,"Beacon");
    Check(TEXT("level.sealed"),!Route.Found() && Before==HeardEvents);
    bBaseline=true;
    Pulse(Pos,82,"Beacon");
    Check(TEXT("level.control_ignores_door"),HeardEvents>Before && Known.bSameRoom);
    Reset(EScreen::Echo);
    FDockInput Leak;
    Leak.bLeakTest=true;
    Simulate(Leak,DT);
    for(int I=0;I<72;++I) Simulate({},DT);
    Check(TEXT("level.leak_lowpass"),bHasClue && Route.ArrivalGate=="D07" &&
        FMath::Abs(Route.CutoffHz-530.f)<.1f && DoorAlpha==0,Route.CutoffHz);
    FDockInput Seal;
    Seal.bClear=true;
    Simulate(Seal,DT);
    for(int I=0;I<15;++I) Simulate({},DT);
    Check(TEXT("level.seal_from_leak"),!bHasClue && !Route.Found() && !bLeak && bCloseBypass);
    FDockInput Manual;
    Manual.bGate=true;
    Simulate(Manual,DT);
    for(int I=0;I<72;++I) Simulate({},DT);
    Check(TEXT("level.reopen_restores_bypass"),bHasClue && Route.ArrivalGate=="D07" && DoorAlpha==1 &&
        BypassL->bIncluded && BypassR->bIncluded && !bLeak && !bCloseBypass);
    Simulate(Manual,DT);
    for(int I=0;I<72;++I) Simulate({},DT);
    Check(TEXT("level.reclose_detour"),bHasClue && Route.ArrivalGate=="East" && DoorAlpha==0);
    FDockInput Both;
    Both.bClear=Both.bLeakTest=Both.bGate=true;
    Simulate(Both,DT);
    for(int I=0;I<72;++I) Simulate({},DT);
    Check(TEXT("level.seal_has_priority"),bCloseBypass && !bLeak && !bWantDoorOpen && !bHasClue && !Route.Found());
    Reset(EScreen::Shade);
    Check(TEXT("level.cover"),!bOriginVisible && Sight.VisibleFraction>.4 && Sight.VisibleFraction<.6,Sight.VisibleFraction);
    for(int I=0;I<300;++I) Simulate({},DT);
    Check(TEXT("level.can_detect_peek"),Alert.bDetected,NoticeTime);
    FDockInput Low;
    Low.bCrouch=true;
    Simulate(Low,DT);
    for(int I=0;I<180;++I) Simulate({},DT);
    Check(TEXT("level.crouch_clears"),!Alert.bDetected && Sight.Evidence==0,Sight.Evidence);
    Reset(EScreen::Shade);
    FDockInput Off;
    Off.bLight=true;
    Simulate(Off,DT);
    Check(TEXT("level.no_light"),!Alert.bHasEvidence && Sight.VisibleFraction>.4,Sight.Evidence);

    Reset(EScreen::Play);
    Pos=V(-240,-135,0);
    SetHero();
    SwitchDoor(false,true);
    FDockInput Forward;
    Forward.Direction=V::RightVector;
    for(int I=0;I<45;++I) Simulate(Forward,DT);
    Check(TEXT("level.closed_blocks_player"),Pos.Y<-50 && Pos.Y>-90,Pos.Y);
    Reset(EScreen::Play);
    Pos=V(-240,0,0);
    SwitchDoor(false,true);
    Check(TEXT("level.door_obstructed"),DoorAlpha==1 && bWantDoorOpen);
    Reset(EScreen::Play);
    Pos=V(-240,780,0);
    for(int I=0;I<310;++I) Simulate({},DT);
    Check(TEXT("level.caught"),Outcome==EOutcome::Caught,NoticeTime);
    Reset(EScreen::Play);
    FDockInput Throw;
    Throw.bThrow=true;
    Throw.Aim=V(-540,-961,0);
    Simulate(Throw,DT);
    for(int I=0;I<120;++I) Simulate({},DT);
    Check(TEXT("level.decoy_event"),bThrew && HeardEvents==1 && Known.ArrivalGate=="D07",HeardEvents);
    Check(TEXT("level.moves_to_door"),V::Dist2D(Bot,StartingGuard)>150 && Known.Investigate.Y>0 && Clear(Bot,29),V::Dist2D(Bot,StartingGuard));
    Reset(EScreen::Play);
    for(int I=0;I<250;++I) Simulate({},DT);
    Check(TEXT("level.no_phantom"),HeardEvents==0 && !Alert.bDetected && !bIntel);

    // Each trial covers two continuous seconds along the open west aisle. A frame-end
    // pulse or dropped distance will fail even if the final count happens to match.
    for(int FPS : {30,60,120})
    {
        for(int GaitKind : {0,1,2})
        {
            Reset(EScreen::Play);
            FDockInput Move;
            Move.Direction=V::ForwardVector;
            Move.bRun=GaitKind==1;
            Move.bCrouch=GaitKind==2;
            for(int I=0;I<2*FPS;++I)
            {
                Simulate(Move,1.f/FPS);
                Move.bCrouch=false;
            }
            const int Expected=GaitKind==0?5:GaitKind==1?6:4;
            const double LastCm=GaitKind==0?570.:GaitKind==1?960.:264.;
            const double Actual=V::Dist2D(NoisePoint,Spawn);
            const double End=V::Dist2D(Pos,Spawn);
            const TCHAR* Type=GaitKind==0?TEXT("walk"):GaitKind==1?TEXT("run"):TEXT("crouch");
            const bool bOK=Expected==Pings && FMath::Abs(Actual-LastCm)<.01 &&
                FMath::Abs(End-(GaitKind==0?574.:GaitKind==1?972.:286.))<.01;
            UE_LOG(LogTemp,Display,TEXT("HUSH_STRIDE mode=%s fps=%d steps=%d last_cm=%.4f travel_cm=%.4f ok=%d"),
                Type,FPS,Pings,Actual,End,bOK?1:0);
            Check(*FString::Printf(TEXT("level.stride_%s_%d"),Type,FPS),bOK,Actual);
        }
    }

    // End-to-end input tests: no teleports, no state edits and no bypass of sight or sound.
    for(int FPS : {30,60,120})
    {
        Reset(EScreen::Play);
        const float Step=1.f/FPS;
        Simulate(Low,Step);
        bool bValid=true;
        float MaxSuspicion=0;
        for(const V Goal:{V(407,-1410,0),V(407,-550,0),V(772,-550,0),V(772,550,0),V(408,550,0),V(408,1430,0),Prize,Exit})
        {
            for(int I=0; I<15*FPS && V::Dist2D(Pos,Goal)>4 && Outcome==EOutcome::Playing; ++I)
            {
                FDockInput K;
                K.Direction=(Goal-Pos).GetSafeNormal2D();
                Simulate(K,Step);
                MaxSuspicion=FMath::Max(MaxSuspicion,Alert.Suspicion);
                bValid&=Clear(Pos,HeroRadius-.1);
            }
            if(V::Dist2D(Pos,Goal)>6 && Outcome==EOutcome::Playing) bValid=false;
            if(!bValid || Outcome!=EOutcome::Playing) break;
        }
        UE_LOG(LogTemp,Display,TEXT("HUSH_MISSION fps=%d clear=%d success=%d intel=%d max_alert=%.4f events=%d time=%.2f end=%s"),
            FPS,bValid?1:0,Outcome==EOutcome::Recovered?1:0,bIntel?1:0,MaxSuspicion,HeardEvents,Clock,*Pos.ToString());
        Check(*FString::Printf(TEXT("level.extraction_%d"),FPS),bValid && bIntel && Outcome==EOutcome::Recovered && HeardEvents==0,Clock);
    }
    const bool bSaved=FFileHelper::SaveStringToFile(Report,*(FPaths::ProjectSavedDir()/TEXT("HushDock/mission.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("HUSH_LEVEL passed=%d failed=%d"),Good,Bad);
    return Bad==0 && bSaved;
}

void FHushGame::ProbeAudio(float Dt)
{
    // UE renders the actual master submix through -DeterministicAudio (no hardware output).
    const V Mic(-240,360,150);
    PC->SetAudioListenerOverride(nullptr,Mic,FRotator::ZeroRotator);
    if(Frame==30) UAudioMixerBlueprintLibrary::StartRecordingOutput(W,8.f);
    if(Frame>=60 && Frame<=360 && (Frame-60)%75==0)
    {
        const int Cue=(Frame-60)/75;
        Door->ClosedLossDb=15;
        BypassL->bIncluded=BypassR->bIncluded=false;
        Door->OpenFraction=Cue==1?0.f:1.f;
        Door->bSealWhenClosed=false;
        const V Origin=Cue==2?V(-240,726,150):V(-240,-220,150);
        if(Cue==3) { Door->OpenFraction=0; Door->bSealWhenClosed=true; }
        if(Cue==4) { Door->OpenFraction=0; Door->bSealWhenClosed=true; BypassL->bIncluded=BypassR->bIncluded=true; }
        const auto Path=Echo->TraceSound(Origin,Mic);
        auto* Proxy=Echo->PlayPath(Path,Noise.Get(),.55f);
        UE_LOG(LogTemp,Display,TEXT("HUSH_AUDIO cue=%d found=%d proxy=%d gain=%.6f cutoff=%.2f gate=%s"),
            Cue,Path.Found()?1:0,Proxy?1:0,Path.Gain,Path.CutoffHz,*Path.ArrivalGate.ToString());
        bAutoValid&=Cue==3?!Proxy && !Path.Found():Proxy!=nullptr;
        if(Cue==4) bAutoValid&=Path.ArrivalGate=="East";
    }
    if(Frame==435)
    {
        UAudioMixerBlueprintLibrary::StopRecordingOutputToAnyPath(W,EAudioRecordingExportType::WavFile,
            TEXT("PortEchoMixer"),OutputPath);
    }
    if(Frame==545)
    {
        const int64 Bytes=IFileManager::Get().FileSize(*(OutputPath/TEXT("PortEchoMixer.wav")));
        UE_LOG(LogTemp,Display,TEXT("HUSH_AUDIO wav_bytes=%lld"),Bytes);
        Complete(bAutoValid && !bAssetError && Bytes>4000);
    }
}

void FHushGame::Capture(float Dt)
{
    // Inputs run on the same simulation as Play. The render harness only picks shots and frame numbers.
    const int Start=160;
    const int F=Frame-Start;
    auto Save=[&](const FString& Name)
    {
        const FString Dir=OutputPath/(bMovie?TEXT("Movie"):TEXT("Frames"));
        IFileManager::Get().MakeDirectory(*Dir,true);
        FScreenshotRequest::RequestScreenshot(Dir/(Name+TEXT(".png")),false,false);
        if(!bMovie) UE_LOG(LogTemp,Display,TEXT("HUSH_SHOT %s gate=%s loss=%.3f visible=%.3f light=%.3f evidence=%.3f heard=%d"),
            *Name,*Route.ArrivalGate.ToString(),Route.LossDb,Sight.VisibleFraction,Sight.VisibleBrightness,Sight.Evidence,bHasClue?1:0);
    };
    if(F<0)
    {
        if(Frame==2) SwitchDoor(false,true);
        if(Frame==54) SwitchDoor(true,true);
        if(Frame==65)
        {
            // Flush pending material/shader jobs before the first measured frame.
            FScreenshotRequest::RequestScreenshot(OutputPath/TEXT("Warm.png"),false,false);
        }
        Simulate({},Dt);
        return;
    }
    if(bMovie)
    {
        FDockInput K;
        if(F==0) Reset(EScreen::Play);
        if(F<210)
        {
            if(F==0) Shot=EShot::Follow;
            if(F<60) K.Direction=V::RightVector;
            if(F>=60 && F<144) K.Direction=V::ForwardVector;
            if(F==122) { K.bThrow=true; K.Aim=V(80,-612,0); }
            if(F==207)
            {
                bAutoValid&=bThrew && bHasClue && Known.ArrivalGate=="D07";
                UE_LOG(LogTemp,Display,TEXT("HUSH_INTRO decoy=%d heard=%d entrance=%s"),bThrew?1:0,bHasClue?1:0,*Known.ArrivalGate.ToString());
            }
        }
        if(F==210) Reset(EScreen::Echo);
        if(F==341) K.bGate=true;
        if(F==493) K.bClear=true;
        if(F==584) K.bTest=true;
        if(F==690) Reset(EScreen::Shade);
        if(F==839 || F==966) K.bCrouch=true;
        if(F==966) K.bLight=true;
        if(F==1080) { Reset(EScreen::Play); Shot=EShot::Beauty; bHideHUD=true; }
        Simulate(K,Dt);
        if(F<1200 && F%2==0) Save(FString::Printf(TEXT("dock_%05d"),F/2));
        if(F==1210) Complete(!bAssetError && bAutoValid);
        return;
    }
    static const TCHAR* Titles[]={TEXT("mission"),TEXT("door_open"),TEXT("door_detour"),TEXT("door_sealed"),TEXT("door_baseline"),
        TEXT("cover_lit"),TEXT("cover_low"),TEXT("cover_dark"),TEXT("cover_baseline"),TEXT("close"),TEXT("harbor"),TEXT("cover_clear"),TEXT("door_leak")};
    const int Id=F/68,Local=F%68;
    if(Id>=UE_ARRAY_COUNT(Titles)) { if(Local==5) Complete(!bAssetError); return; }
    if(Local==0)
    {
        bHideHUD=false;
        Reset(((Id>=1 && Id<=4) || Id==12)?EScreen::Echo:((Id>=5 && Id<=8)||Id==11?EScreen::Shade:EScreen::Play));
        if(Id>=2 && Id<=4) { bCloseBypass=Id>=3; SwitchDoor(false,true); bBaseline=Id==4; }
        if(Id==6) bCrouch=true;
        if(Id==7) { bLights=false; UpdateLight(); }
        if(Id==8) bBaseline=true;
        if(Id==9) { Shot=EShot::Follow; Pos=V(-160,-1080,0); }
        if(Id==10) { Shot=EShot::Beauty; bHideHUD=true; }
        if(Id==11) { Pos=V(-505,427,0); }
        if(Id==12) { bLeak=true; SwitchDoor(false,true); }
    }
    Simulate({},Dt);
    if(Local==54) Save(Titles[Id]);
}
