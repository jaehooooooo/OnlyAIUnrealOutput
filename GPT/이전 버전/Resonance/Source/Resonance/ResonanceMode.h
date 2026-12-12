#pragma once
#include "GameFramework/GameModeBase.h"
#include "ResonanceMode.generated.h"

UCLASS()
class AResonanceMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AResonanceMode();
    virtual void StartPlay() override;
};
