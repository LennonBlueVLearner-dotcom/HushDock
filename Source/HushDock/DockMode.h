#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "PortEchoSubsystem.h"
#include "DockMode.generated.h"

struct FHushGame;

UCLASS()
class ADockMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ADockMode();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

    UFUNCTION() void Heard(const FPortEchoClue& Clue);
    UFUNCTION() void TestHeard(const FPortEchoClue& Clue);

    TSharedPtr<FHushGame> Game;
    int32 HeardCount = 0;
    FPortEchoClue LastClue;
    TWeakObjectPtr<UPortEchoListenerComponent> UnregisterOnEvent;

private:
    bool bRunChecks = false;
    int32 Frame = 0;
    bool RunChecks();
};

UCLASS()
class ADockHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};
