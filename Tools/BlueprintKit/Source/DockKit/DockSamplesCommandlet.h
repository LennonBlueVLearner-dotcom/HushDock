#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "DockSamplesCommandlet.generated.h"

UCLASS()
class UDockSamplesCommandlet final : public UCommandlet
{
    GENERATED_BODY()
public:
    UDockSamplesCommandlet();
    virtual int32 Main(const FString& Params) override;
};
