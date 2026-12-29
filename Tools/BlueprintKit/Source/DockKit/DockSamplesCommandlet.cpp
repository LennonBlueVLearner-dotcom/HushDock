// Editor-only authoring tool. Neither the saved Blueprints nor the runtime plugins depend on DockKit.
#include "DockSamplesCommandlet.h"
#include "PortEchoSubsystem.h"
#include "ShadeWatchComponents.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "K2Node_CallFunction.h"
#include "K2Node_BreakStruct.h"
#include "K2Node_ComponentBoundEvent.h"
#include "K2Node_Event.h"
#include "K2Node_GetSubsystem.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_VariableGet.h"
#include "EdGraphSchema_K2.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, DockKit, "DockKit");

namespace DockKit
{
    // These assets use only native nodes, native component defaults and the engine cube.
    // No calls into this editor module will survive in the generated graphs.
    struct FGraphError { FString Message; };
    static FString Destination;
    using FPin=UEdGraphPin;
    using FSchema=UEdGraphSchema_K2;
    using FCall=UK2Node_CallFunction;

    static void Dump(UEdGraphNode* N)
    {
        for (FPin* P:N->Pins)
        {
            UE_LOG(LogTemp,Display,TEXT("KIT_PIN %s %s %s"),*N->GetName(),*P->PinName.ToString(),*P->PinType.PinCategory.ToString());
        }
    }

    static FPin* Pin(UEdGraphNode* Node, FName Key)
    {
        if (FPin* P=Node->FindPin(Key)) return P;
        Dump(Node);
        throw FGraphError{FString::Printf(TEXT("KIT_MISSING %s.%s"),*Node->GetName(),*Key.ToString())};
    }

    static void Connect(FPin* A,FPin* B)
    {
        if(!GetDefault<FSchema>()->TryCreateConnection(A,B))
        {
            Dump(A->GetOwningNode());
            Dump(B->GetOwningNode());
            throw FGraphError{FString::Printf(TEXT("KIT_LINK %s -> %s"),*A->PinName.ToString(),*B->PinName.ToString())};
        }
    }
    static void Exec(UEdGraphNode* Before, UEdGraphNode* After)
    {
        Connect(Pin(Before,FSchema::PN_Then),Pin(After,FSchema::PN_Execute));
    }
    static void Literal(UEdGraphNode* N,FName Name,const FString& Text)
    {
        GetDefault<FSchema>()->TrySetDefaultValue(*Pin(N,Name),Text);
    }

    struct FSample
    {
        UPackage* Package=nullptr;
        UBlueprint* BP=nullptr;
        UEdGraph* Graph=nullptr;
        USCS_Node* Root=nullptr;
        FString Filename;

        bool Start(const FString& Name)
        {
            const FString PackageName=TEXT("/Game/HushExamples/")+Name;
            Filename=FPaths::Combine(Destination,Name+FPackageName::GetAssetPackageExtension());
            if(FPaths::FileExists(Filename))
            {
                UE_LOG(LogTemp,Error,TEXT("Refusing to replace %s. Use a new, empty kit directory."),*Filename);
                return false;
            }
            Package=CreatePackage(*PackageName);
            BP=FKismetEditorUtilities::CreateBlueprint(AActor::StaticClass(),Package,FName(*Name),BPTYPE_Normal,FName(TEXT("DockKit")));
            if(!BP || !BP->SimpleConstructionScript) return false;
            USimpleConstructionScript* SCS=BP->SimpleConstructionScript;
            Root=SCS->CreateNode(USceneComponent::StaticClass(),TEXT("SampleRoot"));
            SCS->AddNode(Root);
            Graph=FBlueprintEditorUtils::FindEventGraph(BP);
            if(!Graph)
            {
                Graph=FBlueprintEditorUtils::CreateNewGraph(BP,FSchema::GN_EventGraph,UEdGraph::StaticClass(),FSchema::StaticClass());
                FBlueprintEditorUtils::AddUbergraphPage(BP,Graph);
            }
            // The object is brand new. Drop automatically inserted ghost events only.
            const auto Defaults=Graph->Nodes;
            for(auto& N:Defaults) Graph->RemoveNode(N);
            return true;
        }

        template<typename T> T* Part(FName Name,FVector Pos)
        {
            USCS_Node* N=BP->SimpleConstructionScript->CreateNode(T::StaticClass(),Name);
            Root->AddChildNode(N);
            auto* C=CastChecked<T>(N->ComponentTemplate);
            C->SetMobility(EComponentMobility::Movable);
            C->SetRelativeLocation(Pos);
            return C;
        }

        void Marker(FName Name,FVector Pos,FVector Size)
        {
            auto* C=Part<UStaticMeshComponent>(Name,Pos);
            C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
            C->SetCollisionProfileName(TEXT("NoCollision"));
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetGenerateOverlapEvents(false);
            C->SetCanEverAffectNavigation(false);
            C->SetRelativeScale3D(Size/100.);
            C->SetCastShadow(false);
        }

        bool Compile()
        {
            FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
            FCompilerResultsLog Results;
            FKismetEditorUtilities::CompileBlueprint(BP,EBlueprintCompileOptions::None,&Results);
            UE_LOG(LogTemp,Display,TEXT("KIT_COMPILE %s errors=%d warnings=%d nodes=%d"),*BP->GetName(),
                Results.NumErrors,Results.NumWarnings,Graph->Nodes.Num());
            return BP->GeneratedClass && BP->Status!=BS_Error && Results.NumErrors==0 && Results.NumWarnings==0;
        }

        template<class T> T* Node(int X,int Y)
        {
            auto* N=NewObject<T>(Graph);
            N->CreateNewGuid();
            N->NodePosX=X; N->NodePosY=Y;
            Graph->AddNode(N,false,false);
            return N;
        }

        template<class T> T* Ready(T* N)
        {
            N->PostPlacedNewNode();
            N->AllocateDefaultPins();
            return N;
        }

        UK2Node_Event* Event(FName Name,int X,int Y)
        {
            auto* E=Node<UK2Node_Event>(X,Y);
            E->EventReference.SetExternalMember(Name,AActor::StaticClass());
            E->bOverrideFunction=true;
            return Ready(E);
        }

        FCall* Call(UClass* Type,FName Name,int X,int Y,FPin* Target=nullptr)
        {
            auto* C=Node<FCall>(X,Y);
            UFunction* Fn=Type->FindFunctionByName(Name);
            if(!Fn) throw FGraphError{FString::Printf(TEXT("KIT_NO_FUNCTION %s.%s"),*Type->GetName(),*Name.ToString())};
            C->SetFromFunction(Fn);
            Ready(C);
            if(Target) Connect(Target,Pin(C,FSchema::PN_Self));
            return C;
        }

        FPin* Value(FName Name,int X,int Y)
        {
            auto* G=Node<UK2Node_VariableGet>(X,Y);
            G->VariableReference.SetSelfMember(Name);
            Ready(G);
            return Pin(G,Name);
        }

        FPin* Position(FName Name,int X,int Y)
        {
            return Pin(Call(USceneComponent::StaticClass(),TEXT("K2_GetComponentLocation"),X,Y,Value(Name,X-270,Y+35)),FSchema::PN_ReturnValue);
        }

        FPin* TextNumber(const FString& Prefix,FPin* ValuePin,int X,int Y,bool bInteger=false)
        {
            auto* B=Call(UKismetStringLibrary::StaticClass(),bInteger?TEXT("BuildString_Int"):TEXT("BuildString_Double"),X,Y);
            Literal(B,TEXT("Prefix"),Prefix);
            Connect(ValuePin,Pin(B,bInteger?TEXT("InInt"):TEXT("InDouble")));
            return Pin(B,FSchema::PN_ReturnValue);
        }

        FCall* Print(int X,int Y,FPin* Text,FName Key)
        {
            auto* P=Call(UKismetSystemLibrary::StaticClass(),TEXT("PrintString"),X,Y);
            Connect(Text,Pin(P,TEXT("InString")));
            Literal(P,TEXT("Duration"),TEXT("10.0"));
            Literal(P,TEXT("Key"),Key.ToString());
            return P;
        }

        bool Save(bool bUpdate=false)
        {
            if(!Compile())return false;
            if(bUpdate)
            {
                auto* CDO=BP->GeneratedClass->GetDefaultObject<AActor>();
                CDO->PrimaryActorTick.TickInterval=.1f;
                CDO->PrimaryActorTick.bStartWithTickEnabled=true;
            }
            BP->SetFlags(RF_Public | RF_Standalone);
            FAssetRegistryModule::AssetCreated(BP);
            Package->MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags=RF_Public|RF_Standalone;
            Args.SaveFlags=SAVE_NoError;
            return UPackage::SavePackage(Package,BP,*Filename,Args);
        }
    };

    static bool MakeDoor()
    {
        FSample S;
        if(!S.Start(TEXT("BP_PortEchoDoor"))) return false;
        for(int Sign:{-1,1})
        {
            const bool bL=Sign<0;
            auto* R=S.Part<UPortEchoRoomComponent>(bL?TEXT("Store"):TEXT("Hall"),FVector(Sign*500,0,150));
            R->RoomId=bL?TEXT("DemoStore"):TEXT("DemoHall");
            R->SetBoxExtent(FVector(500,400,200));
            S.Marker(bL?TEXT("FrameLeft"):TEXT("FrameRight"),FVector(0,Sign*114,120),FVector(24,28,240));
        }
        S.Marker(TEXT("FrameTop"),FVector(0,0,252),FVector(24,256,24));
        S.Marker(TEXT("SourceStand"),FVector(-400,0,55),FVector(24,24,110));
        S.Marker(TEXT("EarStand"),FVector(400,0,55),FVector(38,38,110));
        auto* Door=S.Part<UPortEchoGateComponent>(TEXT("Door"),FVector(0,0,120));
        Door->RoomA=TEXT("DemoStore");
        Door->RoomB=TEXT("DemoHall");
        Door->GateId=TEXT("DemoDoor01");
        Door->SetBoxExtent(FVector(8,100,120));
        S.Part<USceneComponent>(TEXT("Emitter"),FVector(-400,0,120));
        S.Part<UPortEchoListenerComponent>(TEXT("Listener"),FVector(400,0,120));
        if(!S.Compile()) return false;

        auto* Start=S.Event(TEXT("ReceiveBeginPlay"),-980,0);
        auto* Get=S.Node<UK2Node_GetSubsystem>(-540,155);
        Get->Initialize(UPortEchoSubsystem::StaticClass());
        S.Ready(Get);
        auto* Emit=S.Call(UPortEchoSubsystem::StaticClass(),TEXT("EmitNoise"),-180,0,Get->GetResultPin());
        Exec(Start,Emit);
        Connect(S.Position(TEXT("Emitter"),-615,310),Pin(Emit,TEXT("Source")));
        Literal(Emit,TEXT("SourceDb"),TEXT("48.0"));
        Literal(Emit,TEXT("Kind"),TEXT("Footstep"));
        auto* Count=S.TextNumber(TEXT("PortEcho listeners = "),Pin(Emit,FSchema::PN_ReturnValue),270,160,true);
        auto* Results=S.Print(695,0,Count,TEXT("PE_Count"));
        Exec(Emit,Results);
        // Only the diagnostic branch gets the real endpoints. The guard event below sees a clue.
        auto* Query=S.Call(UPortEchoSubsystem::StaticClass(),TEXT("TraceSound"),1670,0,Get->GetResultPin());
        Connect(S.Position(TEXT("Emitter"),1220,240),Pin(Query,TEXT("Source")));
        Connect(S.Position(TEXT("Listener"),1220,440),Pin(Query,TEXT("Ear")));
        Exec(Results,Query);
        auto* Path=S.Call(UPortEchoSubsystem::StaticClass(),TEXT("DrawSoundPath"),2250,0,Get->GetResultPin());
        Exec(Query,Path);
        Connect(Pin(Query,FSchema::PN_ReturnValue),Pin(Path,TEXT("Path")));
        Literal(Path,TEXT("Duration"),TEXT("10.0"));

        auto* Bound=S.Node<UK2Node_ComponentBoundEvent>(-980,755);
        auto* Component=FindFProperty<FObjectProperty>(S.BP->SkeletonGeneratedClass,TEXT("Listener"));
        auto* Delegate=FindFProperty<FMulticastDelegateProperty>(UPortEchoListenerComponent::StaticClass(),TEXT("OnHeard"));
        if(!Component || !Delegate) return false;
        Bound->InitializeComponentBoundEventParams(Component,Delegate);
        S.Ready(Bound);
        GetDefault<FSchema>()->SplitPin(Pin(Bound,TEXT("Clue")),false);
        auto* Draw=S.Call(UKismetSystemLibrary::StaticClass(),TEXT("DrawDebugSphere"),-200,755);
        Exec(Bound,Draw);
        Connect(Pin(Bound,TEXT("Clue_Investigate")),Pin(Draw,TEXT("Center")));
        Literal(Draw,TEXT("Radius"),TEXT("28.0"));
        Literal(Draw,TEXT("Thickness"),TEXT("2.0"));
        Literal(Draw,TEXT("Duration"),TEXT("10.0"));
        Literal(Draw,TEXT("LineColor"),TEXT("(R=0.04,G=0.9,B=0.7,A=1.0)"));
        auto* Level=S.TextNumber(TEXT("PortEcho received dB = "),Pin(Bound,TEXT("Clue_ReceivedDb")),250,1120);
        auto* Explain=S.Call(UKismetStringLibrary::StaticClass(),TEXT("BuildString_Vector"),725,1120);
        Connect(Level,Pin(Explain,TEXT("AppendTo")));
        Literal(Explain,TEXT("Prefix"),TEXT("   investigate = "));
        Connect(Pin(Bound,TEXT("Clue_Investigate")),Pin(Explain,TEXT("InVector")));
        Exec(Draw,S.Print(1240,755,Pin(Explain,FSchema::PN_ReturnValue),TEXT("PE_Received")));
        return S.Save();
    }

    static bool MakeSight()
    {
        FSample S;
        if(!S.Start(TEXT("BP_ShadeWatchPost"))) return false;
        S.Part<UShadeObserverComponent>(TEXT("Eye"),FVector(0,0,154));
        auto* Body=S.Part<UShadeTargetComponent>(TEXT("PracticeTarget"),FVector(800,0,0));
        Body->Ambient=.03f;
        auto* Light=S.Part<UShadeLightComponent>(TEXT("PracticeLamp"),FVector(800,125,330));
        Light->RangeCm=720;
        Light->Strength=1.8f;
        S.Marker(TEXT("EyeStand"),FVector(0,0,77),FVector(30,30,154));
        S.Marker(TEXT("Torso"),FVector(800,0,86),FVector(30,44,122));
        S.Marker(TEXT("Helmet"),FVector(800,0,165),FVector(28,28,28));
        S.Marker(TEXT("LampMarker"),FVector(800,125,330),FVector(50,50,12));
        FEdGraphPinType Type;
        Type.PinCategory=FSchema::PC_Struct;
        Type.PinSubCategoryObject=FShadeMemory::StaticStruct();
        if(!FBlueprintEditorUtils::AddMemberVariable(S.BP,TEXT("WatchMemory"),Type) || !S.Compile()) return false;

        // A one-shot diagnostic lets an author check the absolute threshold before tuning time.
        auto* Begin=S.Event(TEXT("ReceiveBeginPlay"),-1180,0);
        auto* Initial=S.Call(UShadeObserverComponent::StaticClass(),TEXT("Scan"),-550,0,S.Value(TEXT("Eye"),-890,130));
        Connect(S.Value(TEXT("PracticeTarget"),-890,215),Pin(Initial,TEXT("Target")));
        Exec(Begin,Initial);
        Literal(Initial,TEXT("bDetails"),TEXT("true"));
        auto* InitialDraw=S.Call(UShadeObserverComponent::StaticClass(),TEXT("DrawSight"),-40,0,S.Value(TEXT("Eye"),-250,-140));
        Exec(Initial,InitialDraw);
        Connect(Pin(Initial,FSchema::PN_ReturnValue),Pin(InitialDraw,TEXT("Reading")));
        Literal(InitialDraw,TEXT("Duration"),TEXT("0.12"));
        auto* BreakReading=S.Node<UK2Node_BreakStruct>(-40,370);
        BreakReading->StructType=FShadeReading::StaticStruct();
        S.Ready(BreakReading);
        Connect(Pin(Initial,FSchema::PN_ReturnValue),Pin(BreakReading,FShadeReading::StaticStruct()->GetFName()));
        auto* Fraction=S.TextNumber(TEXT("ShadeWatch visible = "),Pin(BreakReading,TEXT("VisibleFraction")),400,295);
        auto* Evidence=S.TextNumber(TEXT("   evidence = "),Pin(BreakReading,TEXT("Evidence")),850,400);
        Connect(Fraction,Pin(Evidence->GetOwningNode(),TEXT("AppendTo")));
        Exec(InitialDraw,S.Print(1330,0,Evidence,TEXT("SW_Initial")));

        // The second graph is an actual scan + time integrator. WatchMemory is a persistent BP member.
        auto* Tick=S.Event(TEXT("ReceiveTick"),-1180,870);
        auto* Scan=S.Call(UShadeObserverComponent::StaticClass(),TEXT("Scan"),-550,870,S.Value(TEXT("Eye"),-890,1000));
        Connect(S.Value(TEXT("PracticeTarget"),-890,1080),Pin(Scan,TEXT("Target")));
        Literal(Scan,TEXT("bDetails"),TEXT("true"));
        Exec(Tick,Scan);
        auto* Advance=S.Call(UShadeObserverComponent::StaticClass(),TEXT("Advance"),165,870,S.Value(TEXT("Eye"),-145,740));
        Connect(Pin(Scan,FSchema::PN_ReturnValue),Pin(Advance,TEXT("Reading")));
        Connect(Pin(Tick,TEXT("DeltaSeconds")),Pin(Advance,TEXT("DeltaSeconds")));
        Connect(S.Value(TEXT("WatchMemory"),-180,1220),Pin(Advance,TEXT("Memory")));
        Exec(Scan,Advance);
        // Split a separate read. Never write state into a temporary 'Make Struct' pin.
        auto* After=S.Value(TEXT("WatchMemory"),365,1290);
        GetDefault<FSchema>()->SplitPin(After,false);
        auto* Rays=S.Call(UShadeObserverComponent::StaticClass(),TEXT("DrawSight"),610,870,S.Value(TEXT("Eye"),400,705));
        Exec(Advance,Rays);
        Connect(Pin(Scan,FSchema::PN_ReturnValue),Pin(Rays,TEXT("Reading")));
        Literal(Rays,TEXT("Duration"),TEXT("0.12"));
        auto* Branch=S.Ready(S.Node<UK2Node_IfThenElse>(1170,870));
        Exec(Rays,Branch);
        Connect(Pin(After->GetOwningNode(),TEXT("WatchMemory_bJustDetected")),Pin(Branch,TEXT("Condition")));
        auto* Report=S.Call(UKismetSystemLibrary::StaticClass(),TEXT("PrintString"),1625,870);
        Literal(Report,TEXT("InString"),TEXT("ShadeWatch detected"));
        Literal(Report,TEXT("Duration"),TEXT("5.0"));
        Literal(Report,TEXT("Key"),TEXT("SW_Change"));
        Exec(Branch,Report);
        // Optional test map only. Turn the observer around after the first true detection
        // to prove that real time passes before the Just Lost transition.
        auto* Tagged=S.Call(AActor::StaticClass(),TEXT("ActorHasTag"),2030,1090);
        Literal(Tagged,TEXT("Tag"),TEXT("DemoTurn"));
        auto* ShouldTurn=S.Ready(S.Node<UK2Node_IfThenElse>(2370,870));
        Connect(Pin(Tagged,FSchema::PN_ReturnValue),Pin(ShouldTurn,TEXT("Condition")));
        Exec(Report,ShouldTurn);
        auto* Turn=S.Call(USceneComponent::StaticClass(),TEXT("K2_SetRelativeRotation"),2780,870,S.Value(TEXT("Eye"),2490,1210));
        Literal(Turn,TEXT("NewRotation"),TEXT("0,180,0"));
        Exec(ShouldTurn,Turn);
        auto* Lost=S.Ready(S.Node<UK2Node_IfThenElse>(1170,1380));
        Connect(Pin(Branch,FSchema::PN_Else),Pin(Lost,FSchema::PN_Execute));
        Connect(Pin(After->GetOwningNode(),TEXT("WatchMemory_bJustLost")),Pin(Lost,TEXT("Condition")));
        auto* Gone=S.Call(UKismetSystemLibrary::StaticClass(),TEXT("PrintString"),1625,1380);
        Literal(Gone,TEXT("InString"),TEXT("ShadeWatch lost"));
        Literal(Gone,TEXT("Duration"),TEXT("5.0"));
        Literal(Gone,TEXT("Key"),TEXT("SW_Change"));
        Exec(Lost,Gone);
        return S.Save(true);
    }
}

UDockSamplesCommandlet::UDockSamplesCommandlet()
{
    IsClient=false;
    IsServer=false;
    IsEditor=true;
    LogToConsole=true;
    ShowErrorCount=true;
}

int32 UDockSamplesCommandlet::Main(const FString& Params)
{
    if(!FParse::Value(*Params,TEXT("DockFolder="),DockKit::Destination) ||
       FPaths::IsRelative(DockKit::Destination) || !FPaths::DirectoryExists(DockKit::Destination))
    {
        UE_LOG(LogTemp,Error,TEXT("Use -DockFolder=<absolute path to a new HushExamples directory>"));
        return 1;
    }
    try
    {
        if(!DockKit::MakeDoor() || !DockKit::MakeSight())return 1;
    }
    catch(const DockKit::FGraphError& Error)
    {
        UE_LOG(LogTemp,Error,TEXT("%s"),*Error.Message);
        return 1;
    }
    UE_LOG(LogTemp,Display,TEXT("KIT_ASSETS_OK"));
    return 0;
}
