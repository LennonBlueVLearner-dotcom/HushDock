#pragma once
#include "CoreMinimal.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Components/BoxComponent.h"
#include "PortEchoSubsystem.h"

namespace Dock
{
    inline AActor* Anchor(UWorld* W, const FVector& P = FVector::ZeroVector)
    {
        AActor* A = W->SpawnActor<AActor>();
        auto* Root = NewObject<USceneComponent>(A);
        A->SetRootComponent(Root);
        Root->SetMobility(EComponentMobility::Movable);
        Root->RegisterComponent();
        A->SetActorLocation(P);
        return A;
    }

    template<class T> T* Part(AActor* A, const FVector& Offset = FVector::ZeroVector,
        const FRotator& Rotation = FRotator::ZeroRotator, USceneComponent* Parent = nullptr)
    {
        T* C = NewObject<T>(A);
        C->SetMobility(EComponentMobility::Movable);
        C->SetupAttachment(Parent ? Parent : A->GetRootComponent());
        C->SetRelativeLocationAndRotation(Offset, Rotation);
        C->RegisterComponent();
        return C;
    }

    inline UPortEchoRoomComponent* Room(AActor* A, FName Id, FVector Center, FVector HalfSize)
    {
        auto* C = Part<UPortEchoRoomComponent>(A, Center);
        C->RoomId = Id;
        C->SetBoxExtent(HalfSize);
        return C;
    }

    inline UPortEchoGateComponent* Gate(AActor* A, FName Id, FName From, FName To, FVector Center,
        float HalfWidth = 100.f, float Yaw = 0.f, float HalfHeight = 115.f)
    {
        auto* C = Part<UPortEchoGateComponent>(A, Center, FRotator(0,Yaw,0));
        C->GateId = Id;
        C->RoomA = From;
        C->RoomB = To;
        C->SetBoxExtent(FVector(8, HalfWidth, HalfHeight));
        return C;
    }

    inline UBoxComponent* Block(AActor* A, FVector Center, FVector HalfSize, float Yaw = 0.f)
    {
        auto* C = Part<UBoxComponent>(A, Center, FRotator(0, Yaw, 0));
        C->SetBoxExtent(HalfSize);
        C->SetGenerateOverlapEvents(false);
        C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        C->SetCollisionObjectType(ECC_WorldDynamic);
        C->SetCollisionResponseToAllChannels(ECR_Ignore);
        C->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
        C->SetHiddenInGame(true);
        return C;
    }
}
