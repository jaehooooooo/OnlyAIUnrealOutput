#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "HarmonyGameMode.generated.h"

/** Game mode for the projection show: no pawn, the HUD is the whole stage. */
UCLASS()
class AHarmonyGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHarmonyGameMode();
};
