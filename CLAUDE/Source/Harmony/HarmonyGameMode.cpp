#include "HarmonyGameMode.h"
#include "HarmonyHUD.h"
#include "GameFramework/PlayerController.h"

AHarmonyGameMode::AHarmonyGameMode()
{
	HUDClass = AHarmonyHUD::StaticClass();
	DefaultPawnClass = nullptr;
	PlayerControllerClass = APlayerController::StaticClass();
}
