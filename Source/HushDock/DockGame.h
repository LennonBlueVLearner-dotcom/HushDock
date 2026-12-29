#pragma once
#include "CoreMinimal.h"
#include "DockActors.h"
#include "DockMesh.h"
#include "ShadeWatchComponents.h"
#include "UObject/StrongObjectPtr.h"

class ADockMode;
class ACameraActor;
class APlayerController;
class UMaterialInstanceDynamic;
class USoundBase;
class UCanvas;

namespace Dock
{
    enum class EScreen : uint8 { Play, Echo, Shade };
    enum class EOutcome : uint8 { Playing, Recovered, Caught };
    enum class EShot : uint8 { Wide, Follow, Profile, Beauty };
    struct FSolid
    {
        V Center, Half;
        UBoxComponent* Box = nullptr;
        bool bPanel = false;
        bool Enabled = true;
    };
    struct FDockInput
    {
        V Direction = V::ZeroVector;
        bool bRun = false;
        bool bCrouch = false;
        bool bLight = false;
        bool bGate = false;
        bool bSignal = false;
        bool bTest = false;
        bool bView = false;
        bool bReveal = false;
        bool bThrow = false;
        bool bClear = false;
        bool bLeakTest = false;
        V Aim = V::ZeroVector;
    };
    struct FMark
    {
        V P;
        float Age = 0;
        float Limit = 1;
        float Power = 0;
        bool bHeard = false;
    };
    inline const V Spawn(-606,-1410,0);
    inline const V Prize(194,1430,0);
    inline const V Exit(-735,1430,0);
    inline const V Cover(-240,524,0);
    inline const V LampAt(-260,310,525);
    inline const V LampLeft(120,-1140,510);
    inline const V GateAt(-240,0,130);
    inline const V GateTopL(570,-550,130);
    inline const V GateTopR(570,550,130);
    inline const V EarDefault(-240,1210,0);
    inline const V SoundTest(-240,-1115,0);
    inline const V PeekTest(-240,308,0);
    inline constexpr double HalfFieldX = 985;
    inline constexpr double HalfFieldY = 1740;
    inline constexpr double HeroRadius = 34;
    inline constexpr double Cutoff = 154;
}

// Glue for the demonstration only. The plugins never depend on this class or its world layout.
struct FHushGame
{
    ADockMode* Mode = nullptr;
    UWorld* W = nullptr;
    APlayerController* PC = nullptr;
    ACameraActor* Cam = nullptr;
    AActor* WorldRoot = nullptr;
    AActor* Player = nullptr;
    AActor* Sentinel = nullptr;
    AActor* Walls = nullptr;
    UPortEchoSubsystem* Echo = nullptr;
    UPortEchoGateComponent* Door = nullptr;
    UPortEchoGateComponent* BypassL = nullptr;
    UPortEchoGateComponent* BypassR = nullptr;
    UPortEchoListenerComponent* Ear = nullptr;
    UShadeObserverComponent* Eye = nullptr;
    UShadeTargetComponent* Hero = nullptr;
    UShadeLightComponent* Beacon = nullptr;
    UShadeLightComponent* PortLamp = nullptr;
    UProceduralMeshComponent* Building = nullptr;
    UProceduralMeshComponent* GateMesh = nullptr;
    UProceduralMeshComponent* Person = nullptr;
    UProceduralMeshComponent* Robot = nullptr;
    UProceduralMeshComponent* Loot = nullptr;
    UProceduralMeshComponent* Effects = nullptr;
    UProceduralMeshComponent* Field = nullptr;
    UProceduralMeshComponent* Signs = nullptr;
    UMaterialInstanceDynamic* Alloy = nullptr;
    UMaterialInterface* Signal = nullptr;
    UMaterialInterface* Glass = nullptr;
    TStrongObjectPtr<USoundBase> Ping;
    TStrongObjectPtr<USoundBase> Noise;
    TArray<Dock::FSolid> Obstacles;
    TArray<Dock::FMark> Marks;
    TArray<FVector> PatrolPath;
    int32 PanelIndex = INDEX_NONE;
    int32 PanelIndex2 = INDEX_NONE;
    Dock::EScreen Screen = Dock::EScreen::Play;
    Dock::EOutcome Outcome = Dock::EOutcome::Playing;
    Dock::EShot Shot = Dock::EShot::Wide;
    FPortEchoPath Route;
    FPortEchoClue Known;
    FShadeReading Sight;
    FShadeMemory Alert;
    FVector Pos=Dock::Spawn, Bot=Dock::EarDefault, NoisePoint=Dock::SoundTest;
    FVector Destination=Dock::EarDefault, StartingGuard=Dock::EarDefault;
    FVector AimPoint=FVector::ZeroVector, TossStart=FVector::ZeroVector, TossGoal=FVector::ZeroVector;
    FVector CameraFocus=FVector::ZeroVector;
    float Clock=0, LastPing=-10;
    // Distance in alternating half cycles, wrapped at two to preserve left/right parity.
    double Gait=0, StrideCm=114;
    float ResponseLeft=0, Speed=0, Yaw=90, BotYaw=-90, DoorAlpha=1;
    float Stance=0, AirTime=0, Cooldown=0, NoiseDb=0;
    float ChangeMessage=0, NoticeTime=-1, NextPing=0;
    bool bWantDoorOpen=true, bLights=true, bCrouch=false, bIntel=false;
    bool bLab=false, bBaseline=false, bOriginVisible=false, bHasClue=false, bDebug=true;
    bool bThrowing=false, bLooking=false, bCameraCut=true, bQuiet=false, bAuto=false;
    bool bAudio=false, bScreens=false, bMovie=false, bBlind=false, bHideHUD=false;
    bool bCloseBypass=false, bLeak=false, bCanThrow=false, bThrew=false, bAssetError=false, bAutoValid=true;
    int32 Pings=0, HeardEvents=0, Frame=0;
    FString Message;
    FString OutputPath;

    bool Init(ADockMode* InMode,bool bSkipVisuals=false);
    void Reset(Dock::EScreen NewScreen);
    void Tick(float Dt);
    void Simulate(const Dock::FDockInput& Keys,float Dt);
    Dock::FDockInput Input();
    void Received(const FPortEchoClue& Clue);
    void Pulse(FVector P,float Db,FName Type);
    void AdvanceGait(const FVector& Prior,float Dt,bool bRun,bool bSendSteps);
    void SwitchDoor(bool bOpen,bool bInstant=false);
    void UpdateDoor();
    void UpdateLight();
    void Observe(float Dt);
    void SetHero();
    void SetGuard();
    void MoveGuard(float Dt);
    void PlanGuard(FVector Goal);
    void SimulateMission(const Dock::FDockInput& Keys,float Dt);
    void BuildScene();
    void BuildMap();
    void Render();
    void RenderRunner();
    void RenderDrone();
    void RenderSignals();
    void RenderField();
    void SetCamera(float Dt);
    void Draw(UCanvas* Canvas);
    void Capture(float Dt);
    void ProbeAudio(float Dt);
    bool PlayTests();
    void CheckInput(int Step);
    void Complete(bool bOK);
    double Ray(Dock::V A,Dock::V B,double Pad=0,double Height=0) const;
    bool Clear(Dock::V P,double Pad) const;
    Dock::V Slide(Dock::V P,Dock::V D,double Pad) const;
    void SetMessage(const FString& Text,float Seconds=1.5f);
};
