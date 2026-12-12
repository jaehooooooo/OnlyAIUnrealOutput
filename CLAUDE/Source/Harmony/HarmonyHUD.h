#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "HarmonyHUD.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class USoundBase;
class UAudioComponent;
class APlayerController;
class UTexture2D;
class FHarmonySim;

/**
 * The whole stage of the "Harmony" projection show.
 *
 * One full-screen UI material paints the projector frame. This actor owns the
 * show clock, the four-corner calibration that pins the picture onto the real
 * painting, the audio, and the keyboard / mouse handling.
 */
UCLASS()
class AHarmonyHUD : public AHUD
{
	GENERATED_BODY()

public:
	AHarmonyHUD();
	virtual ~AHarmonyHUD() override;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void DrawHUD() override;

private:
	// ---- show control -------------------------------------------------
	void StartShow();
	void StopShow();
	void ChoosePluck();
	void Pluck(float Strength);
	void ApplyDemoPlucks(float T);

	// ---- the four versions of the show --------------------------------
	void SetVersion(int32 NewVersion);
	FHarmonySim* ActiveSim() const;
	void TickSim(float RealDelta);
	void AdvanceSimForShot(float T);
	void UploadSim();

	// ---- input --------------------------------------------------------
	void HandleInput(APlayerController* PC, float DeltaSeconds);
	void HandleCalibrationInput(APlayerController* PC, float DeltaSeconds);
	bool KeyRepeat(APlayerController* PC, const FKey& Key, float DeltaSeconds, float& HeldTime);
	void NudgeSelection(const FVector2D& DeltaPixels);
	void ScaleQuad(float Factor);

	// ---- calibration --------------------------------------------------
	void ResetCorners();
	void GetPhotoCorners(float ViewW, float ViewH, FVector2D Out[4]) const;
	void GetActiveCorners(float ViewW, float ViewH, FVector2D Out[4]) const;
	void LoadSettings();
	void SaveSettings() const;
	FString SettingsPath() const;

	// ---- rendering ----------------------------------------------------
	void UpdateMaterial(float ViewW, float ViewH);
	void DrawCalibrationOverlay(float ViewW, float ViewH);
	void DrawHelp(float ViewW, float ViewH);
	void DrawTextLine(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale = 1.f);

	// ---- window -------------------------------------------------------
	void MoveToMonitor(int32 MonitorIndex);
	int32 FindCurrentMonitor() const;

	// ---- automated capture (-HarmonyShots=t0,t1,...) -------------------
	void SetupShotMode();
	void TickShotMode();

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> StageMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> StageMID;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> ShowSound;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> PluckSounds;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ShowAudio;

	// Float textures the simulations are written into (index = version)
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> SimTextures[4];

	// 0 = Resonance (waves in the shape of things), 1 = Print (the serigraph pulled again),
	// 2 = Still life (things fall and land on the frame), 3 = Tide (a real wave tank)
	int32 Version = 0;
	FHarmonySim* Sims[4] = { nullptr, nullptr, nullptr, nullptr };
	TArray<FLinearColor> SimPixels;
	float SimAccum = 0.f;
	float SimShotT = -1.f;
	float VersionHintSeconds = 0.f;

	// Show clock
	bool bShowActive = false;
	double ShowStartSeconds = 0.0;
	float ShowTime = -1.f;
	float ShowDuration = 76.f;
	float IdleBlend = 1.f;
	double ClockStartSeconds = 0.0;
	float Clock = 0.f;

	// Interactive plucks: (spot index, note index, clock time, random seed)
	FVector4f PluckEvents[4];
	int32 PluckCursor = 0;
	int32 LastPluckNote = 3;
	int32 LastPluckSpot = -1;

	// Holding Space charges a note; every note played stays on the wall as a star until the show ends
	FVector4f Marks[8];          // x,y = resting place in painting coordinates, z = show time, w = strength
	int32 MarkCursor = 0;
	double HoldStartSeconds = -1.0;
	int32 HoldSpot = 0;
	int32 HoldNote = 3;
	float HoldCharge = 0.f;
	bool bMuted = false;
	bool bBlackout = false;      // B: the projector goes dark so the painting can be seen as it is
	bool bDemoPlucks = false;
	int32 AppliedFpsCap = -1;

	// Calibration: painting image corners TL, TR, BR, BL in normalised viewport coordinates
	FVector2D Corners[4];
	int32 SelectedCorner = 0; // 0..3 = one corner, 4 = whole quad
	bool bCalibrating = false;
	bool bDraggingCorner = false;
	bool bSimulate = false;
	bool bShowHelp = false;
	float Gain = 1.f;
	int32 SavedMonitor = -1;
	int32 PendingMonitor = -1;
	int32 FrameCounter = 0;
	float HintSeconds = 9.f;
	float HeldLeft = 0.f, HeldRight = 0.f, HeldUp = 0.f, HeldDown = 0.f, HeldPlus = 0.f, HeldMinus = 0.f;
	FVector2D LastViewSize = FVector2D(1920.0, 1080.0);

	// Automated capture
	bool bShotMode = false;
	TArray<float> ShotTimes;
	FString ShotDir;
	int32 ShotIndex = 0;
	int32 ShotFrame = 0;
	int32 ShotWarmup = 0;
	int32 ShotExitCountdown = 0;
	bool bShotPluck = false;
	bool bShotSequence = false; // -HarmonyShotRange=start,end,fps : a continuous run of frames for a video

	// Unattended run (-HarmonyAutoStart, -HarmonyQuitAfter=seconds): used to test the live path
	bool bAutoStart = false;
	bool bAutoStarted = false;
	int32 AutoPluckCount = 0;
	float QuitAfter = 0.f;
	bool bLiveShotDone = false;
	float SeekSeconds = 0.f;
	int32 AutoStartFrame = 0;
	double AutoStartTime = 0.0;
};
