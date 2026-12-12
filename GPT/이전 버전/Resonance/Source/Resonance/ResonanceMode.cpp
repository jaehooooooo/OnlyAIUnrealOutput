#include "ResonanceMode.h"
#include "Modules/ModuleManager.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "SWebBrowser.h"
#include "Framework/Application/SlateApplication.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, Resonance, "Resonance");

AResonanceMode::AResonanceMode()
{
    DefaultPawnClass = nullptr;
}
void AResonanceMode::StartPlay()
{
    Super::StartPlay();
    UGameViewportClient* View = GetWorld()->GetGameViewport();
    if (!View) return;
    FString File = IFileManager::Get().ConvertToAbsolutePathForExternalAppForRead(
        *(FPaths::ProjectContentDir() / TEXT("Performance/index.html")));
    FPaths::NormalizeFilename(File);
    TSharedRef<SWebBrowser> Stage = SNew(SWebBrowser)
        .ShowControls(false).ShowAddressBar(false)
        .InitialURL(FString(TEXT("file:///")) + File);
    View->AddViewportWidgetContent(Stage, 100);
    if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
    {
        FInputModeUIOnly Input;
        Input.SetWidgetToFocus(Stage);
        PC->SetInputMode(Input);
    }
    FSlateApplication::Get().SetKeyboardFocus(Stage);
}
