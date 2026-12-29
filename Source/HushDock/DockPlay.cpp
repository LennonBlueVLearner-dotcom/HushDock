#include "DockGame.h"
#include "DockMode.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

using namespace Dock;

double FHushGame::Ray(V A,V B,double Pad,double Height) const
{
    double Fraction=1;
    const V D=B-A;
    for(const FSolid& S:Obstacles)
    {
        if(!S.Enabled || S.Center.Z+S.Half.Z<Height) continue;
        const V R=S.Half+V(Pad,Pad,0);
        const V L=A-S.Center;
        double Lo=0,Hi=Fraction;
        for(int Axis=0;Axis<2;++Axis)
        {
            if(FMath::Abs(D[Axis])<.00001)
            {
                if(FMath::Abs(L[Axis])>R[Axis]) { Lo=2; break; }
            }
            else
            {
                const double T0=(-R[Axis]-L[Axis])/D[Axis], T1=(R[Axis]-L[Axis])/D[Axis];
                Lo=FMath::Max(Lo,FMath::Min(T0,T1));
                Hi=FMath::Min(Hi,FMath::Max(T0,T1));
            }
        }
        if(Lo<=Hi) Fraction=FMath::Min(Fraction,Lo);
    }
    if(B.X>HalfFieldX-Pad && D.X>0) Fraction=FMath::Min(Fraction,(HalfFieldX-Pad-A.X)/D.X);
    if(B.X<-HalfFieldX+Pad && D.X<0) Fraction=FMath::Min(Fraction,(-HalfFieldX+Pad-A.X)/D.X);
    if(B.Y>HalfFieldY-Pad && D.Y>0) Fraction=FMath::Min(Fraction,(HalfFieldY-Pad-A.Y)/D.Y);
    if(B.Y<-HalfFieldY+Pad && D.Y<0) Fraction=FMath::Min(Fraction,(-HalfFieldY+Pad-A.Y)/D.Y);
    return FMath::Clamp(Fraction,0.,1.);
}

bool FHushGame::Clear(V P,double Pad) const
{
    if(FMath::Abs(P.X)>HalfFieldX-Pad || FMath::Abs(P.Y)>HalfFieldY-Pad) return false;
    for(const FSolid& S:Obstacles)
        if(S.Enabled && FMath::Abs(P.X-S.Center.X)<=S.Half.X+Pad && FMath::Abs(P.Y-S.Center.Y)<=S.Half.Y+Pad) return false;
    return true;
}

V FHushGame::Slide(V P,V D,double Pad) const
{
    for(int Axis=0;Axis<2;++Axis)
    {
        V Move=V::ZeroVector;
        Move[Axis]=D[Axis];
        if(FMath::Abs(D[Axis])<.0001) continue;
        const double T=Ray(P,P+Move,Pad);
        if(T>=1 && Clear(P+Move,Pad)) P+=Move;
        else if(T>0) P+=Move*FMath::Max(0.,T-.1/FMath::Abs(D[Axis]));
    }
    return P;
}

void FHushGame::PlanGuard(V Goal)
{
    // Visibility graph for this small demo. Production AI can project a clue on its own navmesh.
    constexpr double R=31;
    Goal.Z=0;
    PatrolPath.Reset();
    if(!Clear(Goal,R))
    {
        bool bFound=false;
        for(int Ring=1;Ring<=9 && !bFound;++Ring)
            for(int I=0;I<16;++I)
            {
                const V N=Goal+Dir(22.5*I)*(24*Ring);
                if(Clear(N,R) && Ray(Goal,N,0)>.99) { Goal=N; bFound=true; break; }
            }
        if(!bFound) return;
    }
    if(Ray(Bot,Goal,R)>.99999) { PatrolPath.Add(Goal); return; }
    TArray<V> Nodes{Bot,Goal};
    for(const auto& S:Obstacles)
    {
        if(!S.Enabled) continue;
        for(const int X : {-1,1}) for(const int Y : {-1,1})
        {
            const V Corner(S.Center.X+X*(S.Half.X+R+4),S.Center.Y+Y*(S.Half.Y+R+4),0);
            if(Clear(Corner,R)) Nodes.Add(Corner);
        }
    }
    TArray<double> Dist;
    TArray<int32> Via;
    TArray<bool> Visited;
    Dist.Init(1.e9,Nodes.Num()); Via.Init(-1,Nodes.Num()); Visited.Init(false,Nodes.Num());
    Dist[0]=0;
    for(int Iter=0;Iter<Nodes.Num();++Iter)
    {
        int Near=-1;
        for(int I=0;I<Nodes.Num();++I)
            if(!Visited[I] && Dist[I]<1.e9 && (Near<0 || Dist[I]<Dist[Near])) Near=I;
        if(Near<0 || Near==1) break;
        Visited[Near]=true;
        for(int I=1;I<Nodes.Num();++I)
        {
            if(Visited[I]) continue;
            const double Next=Dist[Near]+V::Dist2D(Nodes[I],Nodes[Near]);
            if(Next<Dist[I] && Ray(Nodes[Near],Nodes[I],R)>.999999)
            {
                Dist[I]=Next;
                Via[I]=Near;
            }
        }
    }
    if(Via[1]!=-1)
        for(int I=1; I>0; I=Via[I]) PatrolPath.Add(Nodes[I]);
}

void FHushGame::Received(const FPortEchoClue& Clue)
{
    ++HeardEvents;
    bHasClue=true;
    Known=Clue;
    ResponseLeft=Clue.Kind=="Decoy"?5.5f:3.3f;
    Destination=Clue.Investigate;
    Destination.Z=0;
    if(!bLab) PlanGuard(Destination);
}

void FHushGame::Pulse(V P,float Db,FName Type)
{
    P.Z=Type=="Step"?15:108;
    NoisePoint=P;
    NoiseDb=Db;
    LastPing=Clock;
    ++Pings;
    Route=Echo->TraceSound(P,Ear->GetComponentLocation());
    if(bBaseline)
    {
        // Matched-range comparison, not an engine AIPerception event.
        Route.Status=EPortEchoStatus::Found;
        Route.Points={Ear->GetComponentLocation(),P};
        Route.Gates.Reset();
        Route.ArrivalGate=NAME_None;
        Route.ApparentOrigin=P;
        Route.DistanceCm=float(V::Dist(P,Ear->GetComponentLocation()));
        Route.LossDb=Route.DistanceCm*.01f*Echo->LossDbPerMeter;
        Route.Gain=FMath::Pow(10.f,-.05f*Route.LossDb);
        Route.CutoffHz=20000;
        Route.TravelSeconds=Route.DistanceCm/34300.f;
        FPortEchoClue C;
        if(Echo->MakeClue(Route,Db,Ear->ThresholdDb,Type,C)) Received(C);
    }
    else Echo->EmitNoise(P,Db,Type,Player);
    const bool bSuccess=Route.Found() && Db-Route.LossDb>=Ear->ThresholdDb;
    Marks.Add({P,0,Type=="Step"?.6f:1.25f,Db,bSuccess});
    if(!bQuiet && !bAudio)
    {
        // Play the same known mono probe in the ear view. No duplicate distance attenuation.
        if(Screen==EScreen::Echo) Echo->PlayPath(Route,Ping.Get(),4.f);
        else if(Type!="Step" || bSuccess)
        {
            auto PlayerPath=Echo->TraceSound(P,Pos+Z(140));
            Echo->PlayPath(PlayerPath,Ping.Get(),Type=="Step"?.055f:.16f);
        }
    }
}

void FHushGame::Observe(float Dt)
{
    Sight=Eye->Scan(Hero,bDebug || bLab || bAuto);
    const V Base=Pos+Z(90*Hero->HeightScale);
    const V ToTarget=Base-Eye->GetComponentLocation();
    bOriginVisible=(bDebug || Screen==EScreen::Shade) && ToTarget.Size()<Eye->RangeCm &&
        Eye->GetForwardVector().Dot(ToTarget.GetSafeNormal())>=FMath::Cos(FMath::DegreesToRadians(Eye->HalfAngle)) &&
        !W->LineTraceTestByChannel(Eye->GetComponentLocation(),Base,ECC_Visibility);
    if(bBaseline)
    {
        FShadeReading Test;
        Test.Evidence=bOriginVisible?1:0;
        Test.StrongestPoint=Base;
        Eye->Advance(Test,Dt,Alert);
    }
    else Eye->Advance(Sight,Dt,Alert);
    if(Alert.bJustDetected) NoticeTime=Clock;
}

void FHushGame::MoveGuard(float Dt)
{
    if(bLab) return;
    const bool bWants=ResponseLeft>0;
    float Wanted=-90+FMath::Sin(Clock*.73f)*31;
    if(!bWants && bLooking)
    {
        bLooking=false;
        PlanGuard(StartingGuard);
    }
    if(bWants)
    {
        bLooking=true;
        const V Focus=Known.ApparentOrigin-Bot;
        Wanted=Focus.Size2D()>15?float(Focus.Rotation().Yaw):BotYaw;
    }
    if(!PatrolPath.IsEmpty())
    {
        const V D=PatrolPath.Last()-Bot;
        if(D.Size2D()<3) PatrolPath.Pop();
        else
        {
            Wanted=float(D.Rotation().Yaw);
            Bot=Slide(Bot,D.GetClampedToMaxSize((bWants?247:168)*Dt),30);
        }
    }
    else if(!bWants && V::Dist2D(Bot,StartingGuard)>15 && FMath::Fmod(Clock,1.f)<Dt)
        PlanGuard(StartingGuard);
    BotYaw=FMath::FixedTurn(BotYaw,Wanted,136.f*Dt);
    SetGuard();
}

void FHushGame::SetMessage(const FString& Text,float Seconds)
{
    Message=Text;
    ChangeMessage=Seconds;
}

FDockInput FHushGame::Input()
{
    FDockInput K;
    auto Down=[&](const FKey& Key){return PC->IsInputKeyDown(Key);};
    auto Press=[&](const FKey& Key){return PC->WasInputKeyJustPressed(Key);};
    if(Press(EKeys::One)) Reset(EScreen::Play);
    if(Press(EKeys::Two)) Reset(EScreen::Echo);
    if(Press(EKeys::Three)) Reset(EScreen::Shade);
    if(Press(EKeys::R)) Reset(Screen);
    if(Press(EKeys::H)) bHideHUD=!bHideHUD;
    if(Press(EKeys::Escape)) UKismetSystemLibrary::QuitGame(W,PC,EQuitPreference::Quit,false);
    K.Direction=V(int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down)),
        int(Down(EKeys::D)||Down(EKeys::Right))-int(Down(EKeys::A)||Down(EKeys::Left)),0).GetSafeNormal();
    K.bRun=Down(EKeys::LeftShift)||Down(EKeys::RightShift);
    K.bCrouch=Press(EKeys::C)||Press(EKeys::LeftControl);
    K.bGate=Press(EKeys::E);
    K.bLight=Press(EKeys::F);
    K.bSignal=Press(EKeys::SpaceBar);
    K.bView=Press(EKeys::Q);
    K.bTest=Press(EKeys::B);
    K.bReveal=Press(EKeys::Tab);
    K.bClear=Press(EKeys::X);
    K.bLeakTest=Press(EKeys::V);
    V Origin,Direction;
    bCanThrow=PC->DeprojectMousePositionToWorld(Origin,Direction) && Direction.Z<-.001;
    if(bCanThrow)
    {
        const V At=Origin-Direction*(Origin.Z/Direction.Z);
        const V D=(At-Pos).GetClampedToMaxSize(980);
        const double Hit=Ray(Pos,Pos+D,6,120);
        AimPoint=Pos+D*(Hit<1?FMath::Max(0.,Hit-12./FMath::Max(12.,D.Size2D())):1.);
        bCanThrow=D.Size2D()>60 && Clear(AimPoint,4);
    }
    K.bThrow=Press(EKeys::LeftMouseButton) && bCanThrow;
    K.Aim=AimPoint;
    return K;
}

void FHushGame::AdvanceGait(const V& Prior,float Dt,bool bRun,bool bSendSteps)
{
    const double Travel=V::Dist2D(Prior,Pos);
    Speed=Dt>0?float(Travel/Dt):0.f;
    if(Travel<=UE_SMALL_NUMBER) return;
    StrideCm=bCrouch?66.:bRun?160.:114.;
    const double StartPhase=Gait;
    const double DeltaPhase=Travel/StrideCm;
    const double EndPhase=StartPhase+DeltaPhase;
    // Preserve the fractional remainder across rate and stance changes. Emit at the
    // point on the movement segment where a foot lands, not at the frame endpoint.
    if(bSendSteps)
    {
        for(double Contact=FMath::FloorToDouble(StartPhase)+1.;Contact<=EndPhase;Contact+=1.)
        {
            const V At=FMath::Lerp(Prior,Pos,(Contact-StartPhase)/DeltaPhase);
            Pulse(At,bCrouch?19.f:bRun?62.f:40.f,"Step");
        }
    }
    Gait=FMath::Fmod(EndPhase,2.);
}

void FHushGame::SimulateMission(const FDockInput& K,float Dt)
{
    const float Rate=bCrouch?143.f:K.bRun?486.f:287.f;
    const V Prior=Pos;
    Pos=Slide(Pos,K.Direction.GetClampedToMaxSize(1)*Rate*Dt,HeroRadius);
    AdvanceGait(Prior,Dt,K.bRun,true);
    if(Speed>.01f) Yaw=FMath::FixedTurn(Yaw,float((Pos-Prior).Rotation().Yaw),730.f*Dt);
    if(K.bThrow && !bThrowing && Cooldown<=0 && Clear(K.Aim,4) && V::Dist2D(K.Aim,Pos)<=981)
    {
        bThrowing=true;
        TossStart=Pos+Z(120);
        TossGoal=K.Aim;
        TossGoal.Z=6;
        AirTime=0;
        Cooldown=2.25f;
    }
    if(bThrowing)
    {
        AirTime+=Dt;
        if(AirTime>=.54f)
        {
            bThrowing=false;
            bThrew=true;
            Pulse(TossGoal,82,"Decoy");
        }
    }
    if(!bIntel && V::Dist2D(Pos,Prize)<115)
    {
        bIntel=true;
        SetMessage(TEXT("已取得数据匣，前往东南升降台"),2.2f);
        if(!bQuiet) UGameplayStatics::PlaySound2D(W,Ping.Get(),.14f,1.28f);
    }
    if(bIntel && V::Dist2D(Pos,Exit)<119) Outcome=EOutcome::Recovered;
}

void FHushGame::Simulate(const FDockInput& Keys,float Dt)
{
    if(Keys.bView)
    {
        Shot=Shot==EShot::Wide?(Screen==EScreen::Shade?EShot::Profile:EShot::Follow):EShot::Wide;
        bCameraCut=true;
    }
    if(Keys.bReveal) bDebug=!bDebug;
    if(Outcome!=EOutcome::Playing) return;
    Clock+=Dt;
    Cooldown=FMath::Max(0.f,Cooldown-Dt);
    ChangeMessage=FMath::Max(0.f,ChangeMessage-Dt);
    ResponseLeft=FMath::Max(0.f,ResponseLeft-Dt);
    if(ResponseLeft<=0) bHasClue=false;
    for(auto& M:Marks) M.Age+=Dt;
    Marks.RemoveAll([](const FMark& M){return M.Age>M.Limit;});
    if(Keys.bTest && bLab)
    {
        bBaseline=!bBaseline;
        Alert={};
        Route={};
        ResponseLeft=0;
        bHasClue=false;
        NextPing=Clock+.08f;
        SetMessage(bBaseline?TEXT("对照 · 直线距离与单点视线"):TEXT("启用门路传播与分部位感知"));
    }
    if(Keys.bCrouch){ bCrouch=!bCrouch; NoticeTime=-1; }
    if(Keys.bLight){ bLights=!bLights; UpdateLight(); NoticeTime=-1; }
    if((Keys.bClear || Keys.bLeakTest) && Screen==EScreen::Echo)
    {
        bCloseBypass=Keys.bClear && !bCloseBypass;
        bLeak=!Keys.bClear && Keys.bLeakTest && !bLeak;
        if((bCloseBypass || bLeak) && bWantDoorOpen) SwitchDoor(false);
        Route={};
        UpdateDoor();
        NextPing=Clock+(DoorAlpha>0 && !bWantDoorOpen?.82f:.05f);
        bHasClue=false;
        ResponseLeft=0;
    }
    if(Keys.bGate && !(Screen==EScreen::Echo && (Keys.bClear || Keys.bLeakTest)))
    {
        // A manual door command leaves the isolated leak/seal experiments.
        if(Screen==EScreen::Echo) bCloseBypass=bLeak=false;
        SwitchDoor(!bWantDoorOpen);
        NextPing=Clock+.82f;
        if(Screen==EScreen::Echo) { Route={}; bHasClue=false; ResponseLeft=0; }
    }
    if(!bWantDoorOpen && ((FMath::Abs(Pos.Y)<90 && FMath::Abs(Pos.X+240)<254) ||
        (FMath::Abs(Bot.Y)<90 && FMath::Abs(Bot.X+240)<254)))
    {
        if(DoorAlpha>.001f) SwitchDoor(true);
    }
    if(DoorAlpha!=(bWantDoorOpen?1.f:0.f))
    {
        DoorAlpha=FMath::FInterpConstantTo(DoorAlpha,bWantDoorOpen?1.f:0.f,Dt,1.5f);
        UpdateDoor();
        if(DoorAlpha==0 || DoorAlpha==1)
        {
            if(!bLab && !PatrolPath.IsEmpty()) PlanGuard(ResponseLeft>0?Destination:StartingGuard);
        }
    }
    Stance=FMath::FInterpConstantTo(Stance,bCrouch?1.f:0.f,Dt,5.2f);
    if(!bLab) SimulateMission(Keys,Dt);
    else if(Screen==EScreen::Shade)
    {
        const V Prior=Pos;
        Pos=Slide(Pos,Keys.Direction.GetClampedToMaxSize(1.)*235*Dt,HeroRadius);
        AdvanceGait(Prior,Dt,false,false);
        Yaw=90;
    }
    SetHero();
    if(Keys.bSignal || (Screen==EScreen::Echo && Clock>=NextPing && !bAudio))
    {
        if(Screen==EScreen::Echo)
        {
            bHasClue=false;
            ResponseLeft=0;
        }
        Pulse(Pos,82,"Beacon");
        NextPing=Clock+2.1f;
    }
    MoveGuard(Dt);
    Observe(Dt);
    if(!bLab && Alert.bDetected && Outcome==EOutcome::Playing) Outcome=EOutcome::Caught;
    if(!bBlind)
    {
        const V Listener=Screen==EScreen::Echo?Ear->GetComponentLocation():Pos+Z(154);
        PC->SetAudioListenerOverride(nullptr,Listener,FRotator::ZeroRotator);
    }
}

void FHushGame::SetCamera(float Dt)
{
    V Focus(-36,0,20);
    float Tilt=-60, Angle=0, Distance=5320, Fov=44;
    if(Shot==EShot::Follow)
    {
        Focus=Pos+V(130,0,85);
        Focus.Y=FMath::Clamp(Focus.Y,-1220.,1220.);
        Tilt=-51; Distance=2430; Fov=48;
    }
    else if(Shot==EShot::Profile)
    {
        Focus=V(-225,728,114);
        Tilt=-19; Angle=-2; Distance=1660; Fov=47;
    }
    else if(Shot==EShot::Beauty)
    {
        Focus=V(-40,90,86);
        Angle=-15; Tilt=-40; Distance=4175; Fov=54;
    }
    const FRotator Look(Tilt,Angle,0);
    int32 SX=0,SY=0;
    PC->GetViewportSize(SX,SY);
    const double Aspect=SX>0 && SY>0?double(SX)/SY:16./9.;
    if(Aspect>1.8) Distance*=float(Aspect/1.78);
    if(bCameraCut || Dt<=0) CameraFocus=Focus;
    else CameraFocus=FMath::VInterpTo(CameraFocus,Focus,Dt,6.f);
    Cam->GetCameraComponent()->SetFieldOfView(Fov);
    Cam->SetActorLocationAndRotation(CameraFocus-Look.Vector()*Distance,Look);
    bCameraCut=false;
}
