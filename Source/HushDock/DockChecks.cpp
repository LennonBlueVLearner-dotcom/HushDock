#include "DockMode.h"
#include "DockActors.h"
#include "ShadeWatchComponents.h"
#include "Components/AudioComponent.h"
#include "Components/SpotLightComponent.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

void ADockMode::TestHeard(const FPortEchoClue& Clue)
{
    ++HeardCount;
    LastClue = Clue;
    if (auto* Other = UnregisterOnEvent.Get()) Other->UnregisterComponent();
}

namespace DockCheck
{
    struct FReport
    {
        int32 Passed = 0, Failed = 0;
        FString Csv = TEXT("case,pass,observed,expected\n");
        void Expect(const TCHAR* Case, bool bPass, double Actual = 0, double Expected = 0)
        {
            if (bPass) ++Passed;
            else
            {
                ++Failed;
                UE_LOG(LogTemp, Warning, TEXT("HUSH_FAIL %s observed=%.6f expected=%.6f"), Case, Actual, Expected);
            }
            Csv += FString::Printf(TEXT("%s,%d,%.6f,%.6f\n"), Case, bPass ? 1 : 0, Actual, Expected);
        }
        void Near(const TCHAR* Case, double Actual, double Expected, double Epsilon = .001)
        {
            Expect(Case, FMath::Abs(Actual - Expected) <= Epsilon, Actual, Expected);
        }
    };
}

bool ADockMode::RunChecks()
{
    using namespace Dock;
    using DockCheck::FReport;
    FReport R;
    UWorld* W = GetWorld();
    auto* E = W->GetSubsystem<UPortEchoSubsystem>();
    auto* S = W->GetSubsystem<UShadeWatchSubsystem>();
    if (!E || !S) return false;

    const FVector P(-480,0,125), Q(480,0,125);
    AActor* Layout = Anchor(W);
    Room(Layout, "A", FVector(-450,0,150), FVector(450,600,200));
    Room(Layout, "B", FVector(450,0,150), FVector(450,600,200));
    auto* North = Room(Layout, "C", FVector(0,900,150), FVector(900,300,200));
    auto* Main = Gate(Layout, "Main", "A","B", FVector(0,0,125));
    auto* West = Gate(Layout, "West", "A","C", FVector(-425,600,125),100,90);
    auto* East = Gate(Layout, "East", "B","C", FVector(425,600,125),100,90);
    TArray<FString> Problems;
    R.Expect(TEXT("echo.valid_layout"), E->ValidateLayout(Problems));
    const auto A = E->TraceSound(P,Q);
    R.Expect(TEXT("echo.main_route"), A.Found() && A.Gates.Num()==1 && A.ArrivalGate=="Main" && A.Points.Num()==3);
    R.Near(TEXT("echo.distance_cm"),A.DistanceCm,960);
    R.Near(TEXT("echo.loss_db"),A.LossDb,16.4);
    R.Near(TEXT("echo.gain_linear"),A.Gain,FMath::Pow(10.,-16.4/20.));
    R.Near(TEXT("echo.travel_seconds"),A.TravelSeconds,960./34300.);
    R.Near(TEXT("echo.apparent_door"),A.ApparentOrigin.Size2D(),0);
    const auto Direct = E->TraceSound(P,P+FVector(50,20,60));
    R.Expect(TEXT("echo.same_room"), Direct.Found() && Direct.ArrivalGate.IsNone() && Direct.Points.Num()==2 && Direct.ApparentOrigin.Equals(P));
    const auto Far = E->TraceSound(P,FVector(0,0,10000));
    R.Expect(TEXT("echo.outside_fail_closed"), Far.Status==EPortEchoStatus::NoRoom && Far.Gain==0);
    const auto Mixed = E->TraceSound(FVector(-300,85,30),FVector(360,85,198));
    E->bSampleApertures=false;
    const auto Center = E->TraceSound(FVector(-300,85,30),FVector(360,85,198));
    R.Expect(TEXT("echo.aperture_shortens"), Mixed.DistanceCm+5<Center.DistanceCm,Mixed.DistanceCm,Center.DistanceCm);
    E->bSampleApertures=true;
    Main->OpenFraction=0;
    const auto Long = E->TraceSound(P,Q);
    R.Expect(TEXT("echo.reroute"), Long.Found() && Long.Gates.Num()==2 && Long.Gates[0]=="East" && Long.Gates[1]=="West");
    R.Expect(TEXT("echo.alternate_quieter"), Long.LossDb>A.LossDb && Long.Gain<A.Gain);
    R.Near(TEXT("echo.reciprocal"), E->TraceSound(Q,P).LossDb,Long.LossDb);
    const auto Partial = [&](){ Main->OpenFraction=.5f; return E->TraceSound(P,Q); }();
    R.Near(TEXT("echo.half_open_loss"),Partial.LossDb,31.4);
    R.Near(TEXT("echo.log_cutoff"),Partial.CutoffHz,FMath::Sqrt(650.f*16000.f),.1);
    Main->OpenFraction = 1.f - (Long.LossDb-A.LossDb-.6f)/30.f;
    const auto Sticky = E->TraceSound(P,Q,"East");
    R.Expect(TEXT("echo.hold_close_routes"),E->TraceSound(P,Q).ArrivalGate=="Main" && Sticky.ArrivalGate=="East");
    R.Near(TEXT("echo.hold_no_free_gain"),Sticky.LossDb,Long.LossDb);
    Main->OpenFraction=0;
    North->bIncluded=false;
    const auto Leak = E->TraceSound(P,Q);
    R.Expect(TEXT("echo.no_path_via_unloaded_room"), Leak.Found() && Leak.ArrivalGate=="Main");
    R.Near(TEXT("echo.closed_door_loss"),Leak.LossDb,46.4);
    R.Near(TEXT("echo.closed_lowpass"),Leak.CutoffHz,650,.05);
    Main->bSealWhenClosed=true;
    const auto Sealed = E->TraceSound(P,Q,"Main");
    R.Expect(TEXT("echo.sealed_cannot_stick"),Sealed.Status==EPortEchoStatus::Disconnected && Sealed.Gain==0);
    R.Expect(TEXT("echo.layout_diagnoses_missing"),!E->ValidateLayout(Problems));
    North->bIncluded=true;
    Main->bSealWhenClosed=false;
    Main->OpenFraction=1;
    East->GateId=West->GateId;
    R.Expect(TEXT("echo.duplicate_invalid"), E->TraceSound(P,Q).Status==EPortEchoStatus::InvalidGraph && !E->ValidateLayout(Problems));
    East->GateId="East";
    E->GateBudget=2;
    R.Expect(TEXT("echo.limit"), E->TraceSound(P,Q).Status==EPortEchoStatus::OverBudget);
    E->GateBudget=128;
    auto* Upper = Room(Layout,"Upper",FVector(0,0,600),FVector(900,600,200));
    auto* Hatch = Gate(Layout,"Hatch","A","Upper",FVector(-450,0,375));
    Hatch->SetWorldRotation(FRotator(90,0,0));
    const auto Stairs = E->TraceSound(P,FVector(-450,0,610));
    R.Expect(TEXT("echo.different_floor"),Stairs.ArrivalGate=="Hatch" && Stairs.DistanceCm>=485 && Stairs.ApparentOrigin.Z>330);
    Upper->DestroyComponent();
    Hatch->DestroyComponent();
    const auto BatchEars = TArray<FVector>{P,Q,FVector(0,820,125),FVector(5000,0,0)};
    TArray<FPortEchoPath> Batch;
    E->TraceMany(P,BatchEars,Batch);
    bool bMatches=Batch.Num()==BatchEars.Num();
    for(int32 I=0; bMatches && I<Batch.Num(); ++I)
    {
        const auto Single=E->TraceSound(P,BatchEars[I]);
        bMatches=Batch[I].Status==Single.Status && Batch[I].Gates==Single.Gates && FMath::IsNearlyEqual(Batch[I].Gain,Single.Gain);
    }
    R.Expect(TEXT("echo.mixed_batch"),bMatches);
    AActor* Agent = Anchor(W,Q);
    auto* L = Part<UPortEchoListenerComponent>(Agent);
    L->OnHeard.AddDynamic(this, &ADockMode::TestHeard);
    R.Near(TEXT("echo.emit_delivered"),E->EmitNoise(P,48,"Step"),1);
    R.Expect(TEXT("echo.no_ground_truth"),HeardCount==1 && !LastClue.bSameRoom && LastClue.ArrivalGate=="Main" &&
        LastClue.Investigate.X>0 && LastClue.Investigate.X<100 && LastClue.Kind=="Step");
    R.Near(TEXT("echo.below_threshold"),E->EmitNoise(P,43,"Step"),0);
    R.Near(TEXT("echo.ignore_owner"),E->EmitNoise(P,100,"Step",Agent),0);
    auto* NextL = Part<UPortEchoListenerComponent>(Agent);
    UnregisterOnEvent=NextL;
    R.Near(TEXT("echo.safe_unregister_in_callback"),E->EmitNoise(P,100,"Clank"),1);
    UnregisterOnEvent.Reset();
    auto* Audio = Part<UAudioComponent>(Agent);
    R.Expect(TEXT("echo.audio_path"),E->ApplyPath(Audio,Leak,.5f) && Audio->GetComponentLocation().Equals(Leak.ApparentOrigin));
    R.Expect(TEXT("echo.audio_lpf_before_play"),Audio->bEnableLowPassFilter && FMath::Abs(Audio->LowPassFilterFrequency-650.f)<.1f);
    R.Near(TEXT("echo.audio_gain"),Audio->VolumeMultiplier,Leak.Gain*.5f);
    R.Expect(TEXT("echo.audio_fail_mute"),!E->ApplyPath(Audio,Sealed,1) && Audio->VolumeMultiplier==0);
    R.Expect(TEXT("echo.proxy_keeps_actor"),Agent->GetActorLocation().Equals(Q));
    R.Expect(TEXT("echo.release"),E->ValidateLayout(Problems));
    UE_LOG(LogTemp, Display, TEXT("HUSH_ECHO direct_cm=%.1f open_db=%.3f detour_cm=%.1f detour_db=%.3f closed_db=%.3f closed_hz=%.1f"),
        A.DistanceCm,A.LossDb,Long.DistanceCm,Long.LossDb,Leak.LossDb,Leak.CutoffHz);

    // Independent analytic minimum over all sampled routes of a three-room triangle.
    FRandomStream Random(12345);
    int32 Mismatch=0;
    double MaxError=0;
    for(int32 Trial=0; Trial<400; ++Trial)
    {
        FVector Src(-Random.FRandRange(10,880),Random.FRandRange(-570,570),Random.FRandRange(25,260));
        FVector Ear(Random.FRandRange(10,880),Random.FRandRange(-570,570),Random.FRandRange(25,260));
        const float Open=Random.FRandRange(.01f,1.f);
        Main->OpenFraction=Open;
        const auto Sol=E->TraceSound(Src,Ear);
        double Opt=1.e20;
        auto Samples=[](FVector At, FVector Across)
        {
            return TArray<FVector>{At,At+Across,At-Across,At+FVector(0,0,80.5),At-FVector(0,0,80.5)};
        };
        for(const auto& D : Samples(FVector(0,0,125),FVector(0,80*Open,0)))
            Opt=FMath::Min(Opt,.015*(FVector::Dist(Src,D)+FVector::Dist(D,Ear))+32.-30.*Open);
        for(const auto& U : Samples(FVector(-425,600,125),FVector(80,0,0)))
            for(const auto& V : Samples(FVector(425,600,125),FVector(80,0,0)))
                Opt=FMath::Min(Opt,.015*(FVector::Dist(Src,U)+FVector::Dist(U,V)+FVector::Dist(V,Ear))+4.);
        const double Error=FMath::Abs(Sol.LossDb-Opt);
        MaxError=FMath::Max(MaxError,Error);
        if(!Sol.Found() || Error>.0001) ++Mismatch;
    }
    Main->OpenFraction=1;
    R.Near(TEXT("echo.400_bruteforce_paths"),Mismatch,0);
    UE_LOG(LogTemp,Display,TEXT("HUSH_REFERENCE cases=400 mismatches=%d max_db_error=%.8f"),Mismatch,MaxError);

    AActor* Guard=Anchor(W,FVector(0,0,160));
    AActor* Hero=Anchor(W,FVector(800,0,0));
    AActor* LightActor=Anchor(W,FVector(800,125,330));
    auto* Eye = Part<UShadeObserverComponent>(Guard);
    auto* Target = Part<UShadeTargetComponent>(Hero);
    auto* Lamp = Part<UShadeLightComponent>(LightActor);
    Lamp->Strength=1.8f;
    Lamp->RangeCm=720;
    Target->Ambient=.03f;
    const auto Full=Eye->Scan(Target,true);
    R.Near(TEXT("shade.all_visible"), Full.VisibleFraction,1);
    R.Expect(TEXT("shade.five_rays"), Full.SightRays==5 && Full.LightRays==5);
    R.Expect(TEXT("shade.clear_lit"), Full.Evidence>.75f,Full.Evidence,.75);
    auto* Eye2 = Part<UShadeObserverComponent>(Guard,FVector(0,10,0));
    const auto Shared=Eye2->Scan(Target);
    R.Expect(TEXT("shade.same_frame_reuse"),Shared.LightRays==0 && Shared.ReusedSamples==5);
    AActor* Crate=Anchor(W);
    auto* Cover=Block(Crate,FVector(684,0,65),FVector(40,125,65));
    S->InvalidateAllLighting();
    const auto Peek=Eye->Scan(Target,true);
    const bool bOriginBlocked=W->LineTraceTestByChannel(Guard->GetActorLocation(),FVector(800,0,90),ECC_Visibility);
    R.Expect(TEXT("shade.single_ray_misses"),bOriginBlocked && Peek.Evidence>Eye->MinimumEvidence);
    R.Near(TEXT("shade.head_shoulders_only"),Peek.VisibleFraction,.52);
    // Details use one closest-hit query per sight ray. Verify the first face of the
    // crate and agreement with the cheaper boolean scan before drawing the result.
    int32 SurfaceHits=0;
    for(const auto& Detail:Peek.Details)
    {
        if(Detail.Status==EShadeProbeStatus::Blocked && FMath::IsNearlyEqual(Detail.OcclusionPoint.X,644.,.5))
            ++SurfaceHits;
    }
    R.Expect(TEXT("shade.hidden_not_lit"),Peek.LightRays==3 && Peek.StrongestPoint.Z>130 &&
        Peek.SightRays==5 && SurfaceHits==2 && FMath::IsNearlyEqual(Peek.Evidence,Eye->Scan(Target,false).Evidence));
    Target->HeightScale=.56f;
    const auto Low=Eye->Scan(Target);
    R.Near(TEXT("shade.crouch_hidden"),Low.Evidence,0);
    R.Near(TEXT("shade.crouch_skips_lights"),Low.LightRays,0);
    Target->HeightScale=1;
    Lamp->bEnabled=false;
    Target->InvalidateLighting();
    const auto Dark=Eye->Scan(Target);
    R.Expect(TEXT("shade.light_switch"),Dark.Evidence<Eye->MinimumEvidence && Dark.VisibleFraction==Peek.VisibleFraction);
    Lamp->bEnabled=true;
    auto* Screen=Block(Crate,FVector(800,70,230),FVector(75,10,100));
    Target->InvalidateLighting();
    const auto Shaded=Eye->Scan(Target);
    R.Near(TEXT("shade.shadow_independent_of_sight"),Shaded.VisibleBrightness,Target->Ambient);
    R.Near(TEXT("shade.shadow_preserves_coverage"),Shaded.VisibleFraction,Peek.VisibleFraction);
    Screen->DestroyComponent();
    Cover->SetBoxExtent(FVector(40,125,170));
    R.Near(TEXT("shade.full_cover_hidden"),Eye->Scan(Target).Evidence,0);
    Cover->DestroyComponent();
    Target->InvalidateLighting();
    Eye->SetWorldRotation(FRotator(0,180,0));
    const auto Behind=Eye->Scan(Target);
    R.Expect(TEXT("shade.cone_reject"), Behind.Evidence==0 && Behind.SightRays==0);
    Eye->SetWorldRotation(FRotator::ZeroRotator);
    Eye->RangeCm=300;
    R.Near(TEXT("shade.range_reject"),Eye->Scan(Target).SightRays,0);
    Eye->RangeCm=1750;
    Target->Probes[0].Socket=TEXT("MissingBone");
    const auto Bad=Eye->Scan(Target);
    R.Expect(TEXT("shade.no_phantom_socket"),Bad.InvalidSamples==1 && Bad.VisibleFraction<.75f);
    Target->Probes[0].Socket=NAME_None;
    Target->MaxLightsPerProbe=0;
    R.Near(TEXT("shade.zero_budget"),Eye->Scan(Target).VisibleBrightness,Target->Ambient);
    Target->MaxLightsPerProbe=1;
    auto* Light2 = Part<UShadeLightComponent>(LightActor);
    Light2->Strength=.2f;
    const auto Capped=Eye->Scan(Target);
    R.Expect(TEXT("shade.trace_limit"),Capped.LightRays<=5 && Capped.CappedSamples==5 && Capped.Evidence>.75f);
    Light2->DestroyComponent();
    Target->MaxLightsPerProbe=3;
    Lamp->bSpot=true;
    Lamp->SetWorldRotation(FRotator(90,0,0));
    Target->InvalidateLighting();
    R.Near(TEXT("shade.cone_misses"),Eye->Scan(Target).VisibleBrightness,Target->Ambient);
    Lamp->bEnabled=false;
    auto* Native=Part<USpotLightComponent>(LightActor,FVector::ZeroVector,FRotator(-60,-90,0));
    Native->SetOuterConeAngle(60);
    Native->SetInnerConeAngle(40);
    Native->SetAttenuationRadius(720);
    Native->SetIntensity(1500);
    auto* Child=Part<UShadeLightComponent>(LightActor,FVector::ZeroVector,FRotator::ZeroRotator,Native);
    Child->ReferenceIntensity=1500;
    const auto LitNative=Eye->Scan(Target);
    R.Expect(TEXT("shade.native_spot"),LitNative.VisibleBrightness>.5f,LitNative.VisibleBrightness,.5);
    Native->SetIntensity(375);
    Target->InvalidateLighting();
    const auto Dim=Eye->Scan(Target);
    R.Near(TEXT("shade.dimmer"),(Dim.VisibleBrightness-Target->Ambient)/(LitNative.VisibleBrightness-Target->Ambient),.25,.01);
    Native->SetVisibility(false);
    Target->InvalidateLighting();
    R.Near(TEXT("shade.native_off"),Eye->Scan(Target).VisibleBrightness,Target->Ambient);
    Child->DestroyComponent();
    Native->DestroyComponent();
    Lamp->bSpot=false;
    Lamp->bEnabled=true;
    Target->InvalidateLighting();
    R.Near(TEXT("shade.invalid_target"),Eye->Scan(nullptr).Evidence,0);

    FShadeMemory M;
    int32 Events=0;
    for(int32 I=0;I<120;++I){ Eye->Advance(Full,1.f/60,M); Events+=M.bJustDetected?1:0; }
    R.Expect(TEXT("shade.detect_once"), M.bDetected && Events==1 && M.bHasLastSeenPoint);
    Eye->Advance(Low,.2f,M);
    R.Near(TEXT("shade.grace"),M.Suspicion,1);
    Eye->Advance(Low,.14f,M);
    R.Near(TEXT("shade.partial_grace"),M.Suspicion,.95);
    R.Expect(TEXT("shade.no_tracking_occluded"),!M.bHasEvidence && M.LastSeenPoint.Equals(Full.StrongestPoint));
    Eye->Advance(Low,1.2f,M);
    R.Expect(TEXT("shade.release_once"),!M.bDetected && M.bJustLost);
    Eye->Advance(Low,3,M);
    R.Expect(TEXT("shade.forget"),!M.bHasLastSeenPoint && M.LastSeenPoint.IsZero() && !M.bJustLost);
    for(int32 FPS : {15,30,60,120})
    {
        FShadeMemory Timed;
        for(int32 I=0; I<FPS; ++I) Eye->Advance(Peek,1.f/FPS,Timed);
        const double Want=(Peek.Evidence-Eye->MinimumEvidence)/((1.-Eye->MinimumEvidence)*Eye->FullNoticeSeconds);
        R.Near(*FString::Printf(TEXT("shade.frame_%d"),FPS),Timed.Suspicion,Want,.0001);
    }
    UE_LOG(LogTemp,Display,TEXT("HUSH_VISION origin_blocked=%d full=%.5f peek_fraction=%.3f peek=%.5f dark=%.5f crouch=%.5f shared_rays=%d"),
        bOriginBlocked?1:0,Full.Evidence,Peek.VisibleFraction,Peek.Evidence,Dark.Evidence,Low.Evidence,Shared.LightRays);

    const FString Dir=FPaths::ProjectSavedDir()/TEXT("HushDock");
    IFileManager::Get().MakeDirectory(*Dir,true);
    FString Bench=TEXT("operation,iterations,p50_us,p95_us,p99_us,checksum\n");
    auto Measure=[&](const TCHAR* Name,int32 Iterations,auto Call)
    {
        TArray<double> US;
        double Total=0;
        for(int32 I=-50; I<Iterations; ++I)
        {
            const double Start=FPlatformTime::Seconds();
            Total+=Call(I);
            if(I>=0) US.Add((FPlatformTime::Seconds()-Start)*1.e6);
        }
        US.Sort();
        const double P50=US[Iterations/2], P95=US[Iterations*95/100], P99=US[Iterations*99/100];
        Bench+=FString::Printf(TEXT("%s,%d,%.3f,%.3f,%.3f,%.4f\n"),Name,Iterations,P50,P95,P99,Total);
        UE_LOG(LogTemp,Display,TEXT("HUSH_BENCH %s n=%d median_us=%.3f p95_us=%.3f p99_us=%.3f"),Name,Iterations,P50,P95,P99);
    };
    TArray<FVector> Crowd;
    for(int32 I=0; I<32; ++I) Crowd.Add(Q+FVector(0,I*25-390,0));
    Measure(TEXT("echo_one"),2000,[&](int I){return E->TraceSound(P,Crowd[I&31]).Gain;});
    Measure(TEXT("echo_32_batch"),800,[&](int I){E->TraceMany(P,Crowd,Batch);return Batch[I&31].Gain;});
    Measure(TEXT("echo_32_single"),350,[&](int I){float V=0;for(const FVector& F:Crowd)V+=E->TraceSound(P,F).Gain;return V;});
    Measure(TEXT("shade_1_cold"),2000,[&](int I){Target->InvalidateLighting();return Eye->Scan(Target).Evidence;});
    TArray<UShadeObserverComponent*> Eyes;
    for(int I=0;I<16;++I) Eyes.Add(Part<UShadeObserverComponent>(Guard,FVector(0,I*12-90,0)));
    for(bool bReuse : {false,true})
    {
        Target->bShareLightingThisFrame=bReuse;
        Measure(bReuse?TEXT("shade_16_shared"):TEXT("shade_16_cold"),600,[&](int I)
        {
            Target->InvalidateLighting();
            float V=0;
            for(auto* G:Eyes)V+=G->Scan(Target).Evidence;
            return V;
        });
    }
    // Deactivate the small test graph so the following workload has exactly 64 cells and 112 gates.
    Layout->Destroy();
    Layout=nullptr;
    AActor* Grid = Anchor(W);
    auto Cell=[](int X,int Y) { return FName(*FString::Printf(TEXT("Cell_%02d"),X+8*Y)); };
    auto At=[](int X,int Y) { return FVector(4000.+300.*X,4000.+300.*Y,150.); };
    TArray<UPortEchoGateComponent*> Curtain;
    for(int Y=0;Y<8;++Y) for(int X=0;X<8;++X)
    {
        Room(Grid,Cell(X,Y),At(X,Y),FVector(150,150,180));
        if(X<7)
        {
            const FName Name(*FString::Printf(TEXT("X_%d_%d"),X,Y));
            auto* G=Gate(Grid,Name,Cell(X,Y),Cell(X+1,Y),At(X,Y)+FVector(150,0,0),72);
            if(X==3) Curtain.Add(G);
        }
        if(Y<7)
        {
            const FName Name(*FString::Printf(TEXT("Y_%d_%d"),X,Y));
            Gate(Grid,Name,Cell(X,Y),Cell(X,Y+1),At(X,Y)+FVector(0,150,0),72,90);
        }
    }
    R.Expect(TEXT("echo.grid_valid"),E->ValidateLayout(Problems));
    const auto Diagonal=E->TraceSound(At(0,0),At(7,7));
    R.Expect(TEXT("echo.grid_14_gates"),Diagonal.Found() && Diagonal.Gates.Num()==14 && Diagonal.Points.Num()==16,
        Diagonal.Gates.Num(),14);
    R.Near(TEXT("echo.grid_symmetric"),Diagonal.LossDb,E->TraceSound(At(7,7),At(0,0)).LossDb);
    TArray<FVector> Receivers;
    for(int I=0;I<32;++I) Receivers.Add(At(4+I%4,I/4));
    E->TraceMany(At(0,0),Receivers,Batch);
    bool bGridOK=Batch.Num()==32;
    for(int I=0; bGridOK && I<32; ++I)
    {
        const auto One=E->TraceSound(At(0,0),Receivers[I]);
        bGridOK=One.Found() && One.Gates==Batch[I].Gates && FMath::IsNearlyEqual(One.LossDb,Batch[I].LossDb);
    }
    R.Expect(TEXT("echo.grid_batch_matches_32"),bGridOK);
    Measure(TEXT("echo_112g_32ears"),240,[&](int I)
    {
        E->TraceMany(At(0,I&7),Receivers,Batch);
        return Batch[I&31].LossDb;
    });
    E->bSampleApertures=false;
    const auto DiagonalCenter=E->TraceSound(At(0,0),At(7,7));
    R.Expect(TEXT("echo.grid_center_bound"),DiagonalCenter.Found() && Diagonal.LossDb<DiagonalCenter.LossDb,
        Diagonal.LossDb,DiagonalCenter.LossDb);
    Measure(TEXT("echo_112g_32ears_center"),300,[&](int I)
    {
        E->TraceMany(At(0,I&7),Receivers,Batch);
        return Batch[I&31].LossDb;
    });
    E->bSampleApertures=true;
    for(auto* G:Curtain){ G->OpenFraction=0; G->bSealWhenClosed=true; }
    E->TraceMany(At(0,0),Receivers,Batch);
    R.Expect(TEXT("echo.grid_sealed_32"),Batch.Num()==32 && !Batch.ContainsByPredicate([](const FPortEchoPath& Path)
    {
        return Path.Status!=EPortEchoStatus::Disconnected || Path.Gain!=0;
    }));
    Curtain[6]->OpenFraction=1.f;
    const auto Through=E->TraceSound(At(0,0),At(7,0));
    R.Expect(TEXT("echo.grid_one_gap"),Through.Found() && Through.Gates.Contains(Curtain[6]->GateId));
    Grid->Destroy();

    // 64 light proxies within range. Bound shadow traces independently of candidate count.
    Lamp->Strength=.12f;
    for(int I=0;I<63;++I)
    {
        const FVector Offset(54.*((I%9)-4),56.*((I/9)-3),10.*(I%4));
        auto* Extra=Part<UShadeLightComponent>(LightActor,Offset);
        Extra->Strength=.06f;
        Extra->RangeCm=800;
    }
    Target->InvalidateLighting();
    const auto Dense=Eye->Scan(Target);
    const auto DenseAgain=Eye2->Scan(Target);
    R.Expect(TEXT("shade.dense_15_shadow_rays"),Dense.LightRays==15 && Dense.CappedSamples==5,Dense.LightRays,15);
    R.Expect(TEXT("shade.dense_5_reuses"),DenseAgain.ReusedSamples==5 && DenseAgain.LightRays==0);
    Target->bShareLightingThisFrame=false;
    const auto Ref=Eye2->Scan(Target);
    R.Near(TEXT("shade.shared_value_matches"),DenseAgain.Evidence,Ref.Evidence);
    for(bool bReuse : {false,true})
    {
        Target->bShareLightingThisFrame=bReuse;
        Measure(bReuse?TEXT("shade_64lamps_16_shared"):TEXT("shade_64lamps_16_cold"),300,[&](int I)
        {
            Target->InvalidateLighting();
            float Sum=0;
            for(auto* G:Eyes)Sum+=G->Scan(Target).Evidence;
            return Sum;
        });
    }
    const bool bSaved=FFileHelper::SaveStringToFile(R.Csv,*(Dir/TEXT("checks.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
        && FFileHelper::SaveStringToFile(Bench,*(Dir/TEXT("timings.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("HUSH_CHECKS passed=%d failed=%d files=%d"),R.Passed,R.Failed,bSaved?1:0);
    for(AActor* A0 : {Agent, Crate, Guard, Hero, LightActor}) A0->Destroy();
    return bSaved && R.Failed==0;
}
