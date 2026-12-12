#include "HarmonyHUD.h"
#include "HarmonySim.h"

#include "Components/AudioComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericApplication.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ShaderCompiler.h"
#include "Sound/SoundBase.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

DEFINE_LOG_CATEGORY_STATIC(LogHarmony, Log, All);

namespace
{
	// The reference photograph of the wall (Tools/source/wall_photo.webp) and where the
	// printed image sits inside it. Used for the on-monitor simulation and as the
	// starting point of a fresh calibration.
	const double PhotoW = 2000.0;
	const double PhotoH = 1500.0;
	const FVector2D PhotoCorners[4] = {
		FVector2D(633.00, 456.37),   // top-left
		FVector2D(1372.29, 459.30),  // top-right
		FVector2D(1375.81, 1049.41), // bottom-right
		FVector2D(631.55, 1048.75)   // bottom-left
	};

	const int32 NumPluckSpots = 8;
	const int32 NumPluckNotes = 8;
	const float AudioLatency = 0.03f;

	const TCHAR* VersionNames[4] = { TEXT("1  RESONANCE"), TEXT("2  PRINT"), TEXT("3  STILL LIFE"), TEXT("4  TIDE") };
	const TCHAR* VersionLines[4] = {
		TEXT("every sound leaves the thing that makes it as a wave in that thing's shape"),
		TEXT("the serigraph is pulled again, one screen of ink at a time"),
		TEXT("petals, seeds and fruit fall out of the picture and land on the frame"),
		TEXT("a real wave tank: the painted things bend the waves, chords in tune stand still") };

	// A scripted audience for recorded previews. Tools/make_video.py mixes the same notes into the sound.
	struct FDemoPluck { float Time; float Hold; int32 Spot; float X; float Y; float Seed; };
	const FDemoPluck DemoPlucks[] = {
		{ 36.4f, 0.25f, 2,  1.33f,  1.17f, 0.31f },
		{ 39.6f, 0.70f, 5, -0.20f,  1.24f, 0.77f },
		{ 43.0f, 1.25f, 0,  0.30f, -0.30f, 0.12f },
		{ 50.6f, 0.45f, 6,  1.22f, -0.27f, 0.55f },
		{ 54.2f, 0.90f, 3, -0.31f, -0.22f, 0.93f },
		{ 58.0f, 1.30f, 7,  0.62f,  1.30f, 0.44f },
	};

	const TCHAR* CornerNames[5] = { TEXT("1 TOP-LEFT"), TEXT("2 TOP-RIGHT"), TEXT("3 BOTTOM-RIGHT"), TEXT("4 BOTTOM-LEFT"), TEXT("5 WHOLE PICTURE") };

	/**
	 * Projective map of the unit square onto the quad P (TL, TR, BR, BL), inverted.
	 * Out is row-major and takes a pixel (x, y, 1) to homogeneous painting UV.
	 */
	bool InverseHomography(const FVector2D P[4], double Out[9])
	{
		const double x0 = P[0].X, y0 = P[0].Y;
		const double x1 = P[1].X, y1 = P[1].Y;
		const double x2 = P[2].X, y2 = P[2].Y;
		const double x3 = P[3].X, y3 = P[3].Y;

		const double dx1 = x1 - x2, dx2 = x3 - x2, sx = x0 - x1 + x2 - x3;
		const double dy1 = y1 - y2, dy2 = y3 - y2, sy = y0 - y1 + y2 - y3;

		double a, b, c, d, e, f, g, h;
		const double Det = dx1 * dy2 - dx2 * dy1;
		if (FMath::Abs(Det) < 1e-9)
		{
			return false;
		}
		g = (sx * dy2 - dx2 * sy) / Det;
		h = (dx1 * sy - sx * dy1) / Det;
		a = x1 - x0 + g * x1;
		b = x3 - x0 + h * x3;
		c = x0;
		d = y1 - y0 + g * y1;
		e = y3 - y0 + h * y3;
		f = y0;

		// Adjugate of [[a b c][d e f][g h 1]]
		double M[9] = {
			e - f * h, c * h - b, b * f - c * e,
			f * g - d, a - c * g, c * d - a * f,
			d * h - e * g, b * g - a * h, a * e - b * d
		};
		double MaxAbs = 0.0;
		for (double V : M)
		{
			MaxAbs = FMath::Max(MaxAbs, FMath::Abs(V));
		}
		if (MaxAbs < 1e-12)
		{
			return false;
		}
		// Keep the homogeneous w positive inside the quad so the shader can test the sign.
		const double Cx = (x0 + x1 + x2 + x3) * 0.25, Cy = (y0 + y1 + y2 + y3) * 0.25;
		const double Wc = M[6] * Cx + M[7] * Cy + M[8];
		const double Scale = (Wc < 0.0 ? -1.0 : 1.0) / MaxAbs;
		for (int32 i = 0; i < 9; ++i)
		{
			Out[i] = M[i] * Scale;
		}
		return true;
	}

	/** How the 4:3 wall photo is fitted (cover) into a viewport: photoUV = screenUV * Scale + Offset. */
	void PhotoFit(float ViewW, float ViewH, FVector2D& Scale, FVector2D& Offset)
	{
		const double Av = ViewW / FMath::Max(1.f, ViewH);
		const double Ap = PhotoW / PhotoH;
		if (Av >= Ap)
		{
			Scale = FVector2D(1.0, Ap / Av);
		}
		else
		{
			Scale = FVector2D(Av / Ap, 1.0);
		}
		Offset = (FVector2D(1.0, 1.0) - Scale) * 0.5;
	}
}

AHarmonyHUD::AHarmonyHUD()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	for (FVector4f& E : PluckEvents)
	{
		E = FVector4f(0.f, 0.f, -1000.f, 0.f);
	}
	for (FVector4f& M : Marks)
	{
		M = FVector4f(0.f, 0.f, 0.f, 0.f);
	}
	for (FVector2D& C : Corners)
	{
		C = FVector2D(-1.0, -1.0);
	}
}

AHarmonyHUD::~AHarmonyHUD()
{
	for (FHarmonySim*& Sim : Sims)
	{
		delete Sim;
		Sim = nullptr;
	}
}

void AHarmonyHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);
	for (FHarmonySim*& Sim : Sims)
	{
		delete Sim;
		Sim = nullptr;
	}
}

void AHarmonyHUD::BeginPlay()
{
	Super::BeginPlay();

	ClockStartSeconds = FPlatformTime::Seconds();

	StageMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Harmony/M_HarmonyStage.M_HarmonyStage"));
	if (StageMaterial)
	{
		StageMID = UMaterialInstanceDynamic::Create(StageMaterial, this);
	}
	else
	{
		UE_LOG(LogHarmony, Error, TEXT("Stage material /Game/Harmony/M_HarmonyStage is missing. Run Tools/BuildAssets.bat."));
	}

	ShowSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Harmony/Audio/Harmony_Show.Harmony_Show"));
	if (ShowSound)
	{
		ShowDuration = FMath::Max(10.f, ShowSound->GetDuration());
	}
	for (int32 i = 0; i < NumPluckNotes; ++i)
	{
		const FString Path = FString::Printf(TEXT("/Game/Harmony/Audio/Pluck_%02d.Pluck_%02d"), i, i);
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, *Path))
		{
			PluckSounds.Add(S);
		}
	}
	UE_LOG(LogHarmony, Log, TEXT("Harmony stage ready: material=%d show sound=%d (%.1fs) plucks=%d"),
		StageMaterial != nullptr, ShowSound != nullptr, ShowDuration, PluckSounds.Num());

	LoadSettings();

	if (GEngine && GEngine->GameViewport)
	{
		// Nothing lives in the world; the HUD material is the whole picture.
		GEngine->GameViewport->bDisableWorldRendering = true;
	}

	bSimulate = FParse::Param(FCommandLine::Get(), TEXT("HarmonySim"));
	bShowHelp = FParse::Param(FCommandLine::Get(), TEXT("HarmonyHelp"));
	if (FParse::Param(FCommandLine::Get(), TEXT("HarmonyCalib")))
	{
		bCalibrating = true;
	}
	bAutoStart = FParse::Param(FCommandLine::Get(), TEXT("HarmonyAutoStart"));
	FParse::Value(FCommandLine::Get(), TEXT("HarmonyQuitAfter="), QuitAfter);
	FParse::Value(FCommandLine::Get(), TEXT("HarmonySeek="), SeekSeconds);
	bShotPluck = FParse::Param(FCommandLine::Get(), TEXT("HarmonyShotPluck"));
	bDemoPlucks = FParse::Param(FCommandLine::Get(), TEXT("HarmonyDemoPlucks"));

	SetupShotMode();

	Sims[2] = CreateHarmonyStillSim();
	Sims[3] = CreateHarmonyTideSim();
	int32 VersionArg = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("HarmonyVersion="), VersionArg))
	{
		Version = FMath::Clamp(VersionArg - 1, 0, 3);
	}
	const int32 Wanted = Version;
	Version = -1;
	SetVersion(Wanted);
	VersionHintSeconds = 0.f;

	// Fill a whole display without a border: the one asked for on the command line, else the
	// one used last time, else the one the window opened on. (-HarmonyWindowed keeps a plain window.)
	int32 MonitorArg = -1;
	if (bShotMode || FParse::Param(FCommandLine::Get(), TEXT("HarmonyWindowed")))
	{
		PendingMonitor = -1;
	}
	else if (FParse::Value(FCommandLine::Get(), TEXT("HarmonyMonitor="), MonitorArg))
	{
		PendingMonitor = MonitorArg;
	}
	else if (SavedMonitor >= 0)
	{
		PendingMonitor = SavedMonitor;
	}
	else
	{
		PendingMonitor = -2; // wherever the window is now
	}
}

// ---------------------------------------------------------------------------
// Show control
// ---------------------------------------------------------------------------

void AHarmonyHUD::StartShow()
{
	if (ShowAudio)
	{
		ShowAudio->Stop();
		ShowAudio = nullptr;
	}
	if (ShowSound)
	{
		ShowAudio = UGameplayStatics::SpawnSound2D(this, ShowSound, 1.f, 1.f, 0.f, nullptr, false, false);
		if (ShowAudio && bMuted)
		{
			ShowAudio->SetVolumeMultiplier(0.f);
		}
	}
	for (FVector4f& M : Marks)
	{
		M = FVector4f(0.f, 0.f, 0.f, 0.f);
	}
	MarkCursor = 0;
	HoldStartSeconds = -1.0;
	HoldCharge = 0.f;
	bShowActive = true;
	bBlackout = false;
	ShowStartSeconds = FPlatformTime::Seconds() + AudioLatency;
	ShowTime = 0.f;
	HintSeconds = 0.f;
	UE_LOG(LogHarmony, Log, TEXT("Show started"));
}

void AHarmonyHUD::StopShow()
{
	if (ShowAudio)
	{
		ShowAudio->FadeOut(1.2f, 0.f);
		ShowAudio = nullptr;
	}
	bShowActive = false;
	ShowTime = -1.f;
}

void AHarmonyHUD::ChoosePluck()
{
	// A gentle random walk over a pentatonic set: whatever the audience plays stays in harmony.
	int32 Step = FMath::RandRange(1, 2) * (FMath::RandBool() ? 1 : -1);
	int32 Note = LastPluckNote + Step;
	if (Note < 0 || Note >= NumPluckNotes)
	{
		Note = LastPluckNote - Step;
	}
	Note = FMath::Clamp(Note, 0, NumPluckNotes - 1);
	LastPluckNote = Note;
	HoldNote = Note;

	int32 Spot = FMath::RandRange(0, NumPluckSpots - 1);
	if (Spot == LastPluckSpot)
	{
		Spot = (Spot + 1 + FMath::RandRange(0, NumPluckSpots - 2)) % NumPluckSpots;
	}
	LastPluckSpot = Spot;
	HoldSpot = Spot;
}

void AHarmonyHUD::Pluck(float Strength)
{
	Strength = FMath::Clamp(Strength, 0.2f, 1.f);
	PluckEvents[PluckCursor] = FVector4f(float(HoldSpot), Strength, Clock, FMath::FRand());
	PluckCursor = (PluckCursor + 1) % 4;

	// The note leaves a star on the wall around the picture.
	const float Angle = FMath::FRandRange(0.f, 2.f * PI);
	const float Rx = FMath::FRandRange(0.82f, 1.05f);
	const float Ry = FMath::FRandRange(0.70f, 0.86f);
	Marks[MarkCursor] = FVector4f(0.5f + Rx * FMath::Cos(Angle), 0.5f + Ry * FMath::Sin(Angle), ShowTime, Strength);
	MarkCursor = (MarkCursor + 1) % 8;

	if (!bMuted && PluckSounds.IsValidIndex(HoldNote) && PluckSounds[HoldNote])
	{
		UGameplayStatics::PlaySound2D(this, PluckSounds[HoldNote], 0.45f + 0.55f * Strength);
	}
	if (FHarmonySim* Sim = ActiveSim())
	{
		Sim->Audience(HoldSpot, Strength);
	}
}

// ---------------------------------------------------------------------------
// The four versions
// ---------------------------------------------------------------------------

FHarmonySim* AHarmonyHUD::ActiveSim() const
{
	return (Version >= 0 && Version < 4) ? Sims[Version] : nullptr;
}

void AHarmonyHUD::SetVersion(int32 NewVersion)
{
	NewVersion = FMath::Clamp(NewVersion, 0, 3);
	if (NewVersion == Version)
	{
		return;
	}
	if (bShowActive)
	{
		StopShow();
	}
	Version = NewVersion;
	IdleBlend = 1.f;
	SimAccum = 0.f;
	SimShotT = -1.f;
	VersionHintSeconds = 5.f;
	for (FVector4f& E : PluckEvents)
	{
		E = FVector4f(0.f, 0.f, -1000.f, 0.f);
	}
	if (FHarmonySim* Sim = ActiveSim())
	{
		Sim->Reset();
		if (!SimTextures[Version])
		{
			// 32-bit floats: positions and wave heights go to the shader as they are
			UTexture2D* Tex = UTexture2D::CreateTransient(Sim->TexWidth(), Sim->TexHeight(), PF_A32B32G32R32F);
			if (Tex)
			{
				Tex->SRGB = false;
				Tex->Filter = TF_Bilinear;
				Tex->AddressX = TA_Clamp;
				Tex->AddressY = TA_Clamp;
				Tex->NeverStream = true;
				Tex->UpdateResource();
				SimTextures[Version] = Tex;
			}
		}
		if (StageMID && SimTextures[Version])
		{
			StageMID->SetTextureParameterValue(TEXT("SimTex"), SimTextures[Version]);
		}
	}
	SaveSettings();
	UE_LOG(LogHarmony, Log, TEXT("Version %s"), VersionNames[Version]);
}

void AHarmonyHUD::UploadSim()
{
	FHarmonySim* Sim = ActiveSim();
	UTexture2D* Tex = (Version >= 0 && Version < 4) ? SimTextures[Version].Get() : nullptr;
	if (!Sim || !Tex || !Tex->GetResource())
	{
		return;
	}
	Sim->Fill(SimPixels);
	const int32 W = Sim->TexWidth(), H = Sim->TexHeight();
	const int32 Bytes = W * H * int32(sizeof(FLinearColor));
	uint8* Copy = static_cast<uint8*>(FMemory::Malloc(Bytes));
	FMemory::Memcpy(Copy, SimPixels.GetData(), Bytes);
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, W, H);
	Tex->UpdateTextureRegions(0, 1, Region, uint32(W * sizeof(FLinearColor)), uint32(sizeof(FLinearColor)), Copy,
		[](uint8* Src, const FUpdateTextureRegion2D* Regions)
		{
			FMemory::Free(Src);
			delete Regions;
		});
}

void AHarmonyHUD::TickSim(float RealDelta)
{
	FHarmonySim* Sim = ActiveSim();
	if (!Sim)
	{
		return;
	}
	const float StepSeconds = Sim->StepSeconds();
	SimAccum = FMath::Min(SimAccum + RealDelta, 0.1f);
	while (SimAccum >= StepSeconds)
	{
		SimAccum -= StepSeconds;
		Sim->Step(bShowActive ? FMath::Max(ShowTime - SimAccum, 0.f) : -1.f, HoldSpot, HoldCharge);
	}
	float Volume = 0.f;
	const int32 Note = Sim->PopSound(Volume);
	if (Note >= 0 && !bMuted && PluckSounds.IsValidIndex(Note) && PluckSounds[Note])
	{
		UGameplayStatics::PlaySound2D(this, PluckSounds[Note], Volume);
	}
	UploadSim();
}

// A frozen moment for a still: the simulation is run from the start of the show up to it,
// in the same fixed steps as live, with the scripted audience if one was asked for.
void AHarmonyHUD::AdvanceSimForShot(float T)
{
	FHarmonySim* Sim = ActiveSim();
	if (!Sim)
	{
		return;
	}
	const float StepSeconds = Sim->StepSeconds();
	if (T < 0.f)
	{
		if (SimShotT > -1.5f)
		{
			Sim->Reset();
			for (float Idle = 0.f; Idle < 14.f; Idle += StepSeconds)
			{
				Sim->Step(-1.f, 0, 0.f);
			}
			SimShotT = -2.f;
			UploadSim();
		}
		return;
	}
	if (SimShotT < 0.f || T < SimShotT)
	{
		Sim->Reset();
		SimShotT = 0.f;
	}
	bool bStepped = false;
	while (SimShotT + StepSeconds <= T + 1e-4f)
	{
		const float Prev = SimShotT;
		SimShotT += StepSeconds;
		int32 Spot = 0;
		float Charge = 0.f;
		if (bDemoPlucks)
		{
			for (const FDemoPluck& D : DemoPlucks)
			{
				if (Prev < D.Time && D.Time <= SimShotT)
				{
					Sim->Audience(D.Spot, 0.35f + 0.65f * FMath::Clamp(D.Hold / 1.2f, 0.f, 1.f));
				}
				else if (SimShotT < D.Time && SimShotT >= D.Time - D.Hold)
				{
					Spot = D.Spot;
					Charge = FMath::Clamp((SimShotT - (D.Time - D.Hold)) / 1.2f, 0.03f, 1.f);
				}
			}
		}
		Sim->Step(SimShotT, Spot, Charge);
		bStepped = true;
	}
	if (bStepped)
	{
		const FVector4f A0 = Sim->Aux(0), A1 = Sim->Aux(1);
		UE_LOG(LogHarmony, Log, TEXT("Sim at %.2f s: aux0 (%.3f, %.3f, %.3f, %.2f)  aux1 (%.3f, %.3f, %.3f, %.2f)"),
			T, A0.X, A0.Y, A0.Z, A0.W, A1.X, A1.Y, A1.Z, A1.W);
	}
	if (bStepped || ShotFrame < 2)
	{
		UploadSim();
	}
}

// ---------------------------------------------------------------------------
// Tick / input
// ---------------------------------------------------------------------------

void AHarmonyHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	++FrameCounter;

	const float RealDelta = FMath::Clamp(DeltaSeconds, 0.f, 0.25f);
	Clock = float(FPlatformTime::Seconds() - ClockStartSeconds);

	if (PendingMonitor != -1 && FrameCounter > 5)
	{
		MoveToMonitor(PendingMonitor >= 0 ? PendingMonitor : FindCurrentMonitor());
		PendingMonitor = -1;
	}

	if (bShotMode)
	{
		TickShotMode();
		return;
	}

	if (bShowActive)
	{
		ShowTime = float(FPlatformTime::Seconds() - ShowStartSeconds);
		if (ShowTime >= ShowDuration)
		{
			bShowActive = false;
			ShowTime = -1.f;
			ShowAudio = nullptr;
		}
	}

	// Resting on the wall for hours should not keep the fans busy: the idle moonlight moves slowly.
	if (GEngine)
	{
		const int32 Cap = (bShowActive || bCalibrating || IdleBlend < 0.995f) ? 0 : 30;
		if (Cap != AppliedFpsCap)
		{
			GEngine->SetMaxFPS(float(Cap));
			AppliedFpsCap = Cap;
		}
	}

	const float IdleTarget = bShowActive ? 0.f : 1.f;
	const float Rate = bShowActive ? (1.f / 1.6f) : (1.f / 3.5f);
	IdleBlend = FMath::FInterpConstantTo(IdleBlend, IdleTarget, RealDelta, Rate);

	if (HintSeconds > 0.f)
	{
		HintSeconds -= RealDelta;
	}

	if (VersionHintSeconds > 0.f)
	{
		VersionHintSeconds -= RealDelta;
	}

	if (APlayerController* PC = GetOwningPlayerController())
	{
		HandleInput(PC, RealDelta);
	}

	TickSim(RealDelta);

	// Unattended run: start by itself, play two notes, keep a picture, leave.
	if (bAutoStart && !bAutoStarted && FrameCounter > 30)
	{
		bAutoStarted = true;
		StartShow();
		ShowStartSeconds -= SeekSeconds;
		AutoStartFrame = FrameCounter;
		AutoStartTime = FPlatformTime::Seconds();
	}
	if (bAutoStarted && QuitAfter > 0.f)
	{
		const float Elapsed = float(FPlatformTime::Seconds() - AutoStartTime);
		if ((AutoPluckCount == 0 && Elapsed > QuitAfter - 2.4f && QuitAfter > 4.f) || (AutoPluckCount == 1 && Elapsed > QuitAfter - 1.8f))
		{
			++AutoPluckCount;
			ChoosePluck();
			Pluck(AutoPluckCount == 1 ? 0.45f : 1.0f);
		}
		if (!bLiveShotDone && Elapsed > QuitAfter - 0.5f)
		{
			bLiveShotDone = true;
			FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Shots"), TEXT("live.png")), false, false);
			UE_LOG(LogHarmony, Log, TEXT("Live check: show time %.2f, idle %.2f, audio playing %d, average %.1f fps, view %.0fx%.0f"),
				ShowTime, IdleBlend, (ShowAudio && ShowAudio->IsPlaying()) ? 1 : 0,
				float(FrameCounter - AutoStartFrame) / FMath::Max(Elapsed, 0.1f), LastViewSize.X, LastViewSize.Y);
		}
		if (Elapsed > QuitAfter)
		{
			FPlatformMisc::RequestExit(false);
		}
	}
}

bool AHarmonyHUD::KeyRepeat(APlayerController* PC, const FKey& Key, float DeltaSeconds, float& HeldTime)
{
	if (PC->WasInputKeyJustPressed(Key))
	{
		HeldTime = 0.f;
		return true;
	}
	if (PC->IsInputKeyDown(Key))
	{
		const float Delay = 0.35f, RateHz = 40.f;
		const float Prev = HeldTime;
		HeldTime += DeltaSeconds;
		if (HeldTime > Delay)
		{
			const int32 A = FMath::FloorToInt(FMath::Max(0.f, Prev - Delay) * RateHz);
			const int32 B = FMath::FloorToInt((HeldTime - Delay) * RateHz);
			return B != A || Prev <= Delay;
		}
		return false;
	}
	HeldTime = 0.f;
	return false;
}

void AHarmonyHUD::HandleInput(APlayerController* PC, float DeltaSeconds)
{
	if (PC->WasInputKeyJustPressed(EKeys::Escape))
	{
		SaveSettings();
		UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
		return;
	}

	if (PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::Enter))
	{
		if (bCalibrating)
		{
			bCalibrating = false;
			bDraggingCorner = false;
			PC->bShowMouseCursor = false;
			SaveSettings();
		}
		if (!bShowActive)
		{
			StartShow();
		}
		else if (PC->WasInputKeyJustPressed(EKeys::SpaceBar))
		{
			// Space: the note sounds on release; the longer it is held, the stronger it is.
			ChoosePluck();
			HoldStartSeconds = FPlatformTime::Seconds();
		}
		else
		{
			ChoosePluck();
			Pluck(0.6f);
		}
	}

	HoldCharge = 0.f;
	if (HoldStartSeconds >= 0.0)
	{
		const float Held = float(FPlatformTime::Seconds() - HoldStartSeconds);
		const float Charge = FMath::Clamp(Held / 1.2f, 0.f, 1.f);
		if (!bShowActive)
		{
			HoldStartSeconds = -1.0;
		}
		else if (!PC->IsInputKeyDown(EKeys::SpaceBar) || Held > 4.f)
		{
			Pluck(0.35f + 0.65f * Charge);
			HoldStartSeconds = -1.0;
		}
		else
		{
			HoldCharge = FMath::Max(Charge, 0.03f);
		}
	}

	if (PC->WasInputKeyJustPressed(EKeys::B))
	{
		bBlackout = !bBlackout;
	}
	if (PC->WasInputKeyJustPressed(EKeys::S))
	{
		bMuted = !bMuted;
		if (ShowAudio)
		{
			ShowAudio->SetVolumeMultiplier(bMuted ? 0.f : 1.f);
		}
	}

	if (PC->WasInputKeyJustPressed(EKeys::R))
	{
		StopShow();
	}

	if (PC->WasInputKeyJustPressed(EKeys::P))
	{
		bSimulate = !bSimulate;
		if (bSimulate && bCalibrating)
		{
			bCalibrating = false;
			PC->bShowMouseCursor = false;
			SaveSettings();
		}
	}

	if (PC->WasInputKeyJustPressed(EKeys::H) || PC->WasInputKeyJustPressed(EKeys::F1))
	{
		bShowHelp = !bShowHelp;
	}

	if (PC->WasInputKeyJustPressed(EKeys::C) && !bSimulate)
	{
		bCalibrating = !bCalibrating;
		bDraggingCorner = false;
		PC->bShowMouseCursor = bCalibrating;
		if (bCalibrating)
		{
			StopShow();
		}
		else
		{
			SaveSettings();
		}
	}

	if (PC->WasInputKeyJustPressed(EKeys::M))
	{
		const int32 Next = FindCurrentMonitor() + 1;
		MoveToMonitor(Next);
	}

	if (PC->WasInputKeyJustPressed(EKeys::LeftBracket))
	{
		Gain = FMath::Clamp(Gain - 0.1f, 0.2f, 2.5f);
		SaveSettings();
	}
	if (PC->WasInputKeyJustPressed(EKeys::RightBracket))
	{
		Gain = FMath::Clamp(Gain + 0.1f, 0.2f, 2.5f);
		SaveSettings();
	}

	if (bCalibrating)
	{
		HandleCalibrationInput(PC, DeltaSeconds);
	}
	else
	{
		// 1..4 pick a version of the show, Tab goes to the next one
		if (PC->WasInputKeyJustPressed(EKeys::One)) { SetVersion(0); }
		if (PC->WasInputKeyJustPressed(EKeys::Two)) { SetVersion(1); }
		if (PC->WasInputKeyJustPressed(EKeys::Three)) { SetVersion(2); }
		if (PC->WasInputKeyJustPressed(EKeys::Four)) { SetVersion(3); }
		if (PC->WasInputKeyJustPressed(EKeys::Tab)) { SetVersion((Version + 1) % 4); }
	}
}

void AHarmonyHUD::HandleCalibrationInput(APlayerController* PC, float DeltaSeconds)
{
	if (PC->WasInputKeyJustPressed(EKeys::One)) { SelectedCorner = 0; }
	if (PC->WasInputKeyJustPressed(EKeys::Two)) { SelectedCorner = 1; }
	if (PC->WasInputKeyJustPressed(EKeys::Three)) { SelectedCorner = 2; }
	if (PC->WasInputKeyJustPressed(EKeys::Four)) { SelectedCorner = 3; }
	if (PC->WasInputKeyJustPressed(EKeys::Five)) { SelectedCorner = 4; }
	if (PC->WasInputKeyJustPressed(EKeys::Tab)) { SelectedCorner = (SelectedCorner + 1) % 5; }
	if (PC->WasInputKeyJustPressed(EKeys::BackSpace)) { ResetCorners(); }

	const bool bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
	const bool bCtrl = PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl);
	const float Step = bShift ? 10.f : (bCtrl ? 0.25f : 1.f);

	FVector2D Delta(0.0, 0.0);
	if (KeyRepeat(PC, EKeys::Left, DeltaSeconds, HeldLeft)) { Delta.X -= Step; }
	if (KeyRepeat(PC, EKeys::Right, DeltaSeconds, HeldRight)) { Delta.X += Step; }
	if (KeyRepeat(PC, EKeys::Up, DeltaSeconds, HeldUp)) { Delta.Y -= Step; }
	if (KeyRepeat(PC, EKeys::Down, DeltaSeconds, HeldDown)) { Delta.Y += Step; }
	if (!Delta.IsZero())
	{
		NudgeSelection(Delta);
	}

	const float ScaleStep = bShift ? 0.01f : 0.002f;
	if (KeyRepeat(PC, EKeys::PageUp, DeltaSeconds, HeldPlus) || PC->WasInputKeyJustPressed(EKeys::Equals) || PC->WasInputKeyJustPressed(EKeys::Add))
	{
		ScaleQuad(1.f + ScaleStep);
	}
	if (KeyRepeat(PC, EKeys::PageDown, DeltaSeconds, HeldMinus) || PC->WasInputKeyJustPressed(EKeys::Hyphen) || PC->WasInputKeyJustPressed(EKeys::Subtract))
	{
		ScaleQuad(1.f - ScaleStep);
	}

	// Mouse: grab the nearest corner and drag it.
	float MouseX = 0.f, MouseY = 0.f;
	const bool bHaveMouse = PC->GetMousePosition(MouseX, MouseY);
	if (bHaveMouse && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		int32 Best = -1;
		double BestDist = 90.0 * 90.0;
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector2D Px = Corners[i] * LastViewSize;
			const double D = FVector2D::DistSquared(Px, FVector2D(MouseX, MouseY));
			if (D < BestDist)
			{
				BestDist = D;
				Best = i;
			}
		}
		if (Best >= 0)
		{
			SelectedCorner = Best;
			bDraggingCorner = true;
		}
	}
	if (bDraggingCorner)
	{
		if (bHaveMouse && PC->IsInputKeyDown(EKeys::LeftMouseButton) && SelectedCorner < 4)
		{
			Corners[SelectedCorner] = FVector2D(MouseX, MouseY) / LastViewSize;
		}
		else
		{
			bDraggingCorner = false;
		}
	}
}

void AHarmonyHUD::NudgeSelection(const FVector2D& DeltaPixels)
{
	const FVector2D D = DeltaPixels / LastViewSize;
	if (SelectedCorner >= 0 && SelectedCorner < 4)
	{
		Corners[SelectedCorner] += D;
	}
	else
	{
		for (FVector2D& C : Corners)
		{
			C += D;
		}
	}
}

void AHarmonyHUD::ScaleQuad(float Factor)
{
	// Scale in pixel space so the picture keeps its shape on a non-square viewport.
	FVector2D Centre(0.0, 0.0);
	for (const FVector2D& C : Corners)
	{
		Centre += C * LastViewSize;
	}
	Centre *= 0.25;
	for (FVector2D& C : Corners)
	{
		const FVector2D Px = Centre + (C * LastViewSize - Centre) * Factor;
		C = Px / LastViewSize;
	}
}

// ---------------------------------------------------------------------------
// Calibration data
// ---------------------------------------------------------------------------

void AHarmonyHUD::GetPhotoCorners(float ViewW, float ViewH, FVector2D Out[4]) const
{
	FVector2D Scale, Offset;
	PhotoFit(ViewW, ViewH, Scale, Offset);
	for (int32 i = 0; i < 4; ++i)
	{
		const FVector2D PhotoUV(PhotoCorners[i].X / PhotoW, PhotoCorners[i].Y / PhotoH);
		Out[i] = (PhotoUV - Offset) / Scale;
	}
}

void AHarmonyHUD::ResetCorners()
{
	GetPhotoCorners(float(LastViewSize.X), float(LastViewSize.Y), Corners);
}

void AHarmonyHUD::GetActiveCorners(float ViewW, float ViewH, FVector2D Out[4]) const
{
	if (bSimulate)
	{
		GetPhotoCorners(ViewW, ViewH, Out);
		return;
	}
	for (int32 i = 0; i < 4; ++i)
	{
		Out[i] = Corners[i];
	}
}

FString AHarmonyHUD::SettingsPath() const
{
	// The launchers point the packaged player and the editor executable at the same file.
	FString Override;
	if (FParse::Value(FCommandLine::Get(), TEXT("HarmonySettings="), Override) && !Override.IsEmpty())
	{
		return Override;
	}
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("HarmonyCalibration.txt"));
}

void AHarmonyHUD::LoadSettings()
{
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *SettingsPath()))
	{
		return;
	}
	for (const FString& Line : Lines)
	{
		FString Key, Value;
		if (!Line.Split(TEXT("="), &Key, &Value))
		{
			continue;
		}
		Key.TrimStartAndEndInline();
		Value.TrimStartAndEndInline();
		if (Key.StartsWith(TEXT("Corner")))
		{
			const int32 Index = FCString::Atoi(*Key.RightChop(6));
			FString Xs, Ys;
			if (Index >= 0 && Index < 4 && Value.Split(TEXT(","), &Xs, &Ys))
			{
				Corners[Index] = FVector2D(FCString::Atod(*Xs), FCString::Atod(*Ys));
			}
		}
		else if (Key == TEXT("Gain"))
		{
			Gain = FMath::Clamp(FCString::Atof(*Value), 0.2f, 2.5f);
		}
		else if (Key == TEXT("Monitor"))
		{
			SavedMonitor = FCString::Atoi(*Value);
		}
		else if (Key == TEXT("Version"))
		{
			Version = FMath::Clamp(FCString::Atoi(*Value) - 1, 0, 3);
		}
	}
}

void AHarmonyHUD::SaveSettings() const
{
	if (bShotMode)
	{
		return;
	}
	FString Out;
	Out += TEXT("# Harmony projection calibration. Corners are TL, TR, BR, BL of the printed image,\n");
	Out += TEXT("# in normalised projector-frame coordinates. Delete this file to start over.\n");
	for (int32 i = 0; i < 4; ++i)
	{
		Out += FString::Printf(TEXT("Corner%d=%.6f,%.6f\n"), i, Corners[i].X, Corners[i].Y);
	}
	Out += FString::Printf(TEXT("Gain=%.2f\n"), Gain);
	Out += FString::Printf(TEXT("Monitor=%d\n"), SavedMonitor);
	Out += FString::Printf(TEXT("Version=%d\n"), Version + 1);
	FFileHelper::SaveStringToFile(Out, *SettingsPath());
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------

void AHarmonyHUD::UpdateMaterial(float ViewW, float ViewH)
{
	if (!StageMID)
	{
		return;
	}

	FVector2D Active[4];
	GetActiveCorners(ViewW, ViewH, Active);
	FVector2D Px[4];
	for (int32 i = 0; i < 4; ++i)
	{
		Px[i] = FVector2D(Active[i].X * ViewW, Active[i].Y * ViewH);
	}
	double Hinv[9];
	if (!InverseHomography(Px, Hinv))
	{
		FVector2D Fallback[4];
		GetPhotoCorners(ViewW, ViewH, Fallback);
		for (int32 i = 0; i < 4; ++i)
		{
			Px[i] = FVector2D(Fallback[i].X * ViewW, Fallback[i].Y * ViewH);
		}
		InverseHomography(Px, Hinv);
	}

	StageMID->SetVectorParameterValue(TEXT("HinvA"), FLinearColor(float(Hinv[0]), float(Hinv[1]), float(Hinv[2]), 0.f));
	StageMID->SetVectorParameterValue(TEXT("HinvB"), FLinearColor(float(Hinv[3]), float(Hinv[4]), float(Hinv[5]), 0.f));
	StageMID->SetVectorParameterValue(TEXT("HinvC"), FLinearColor(float(Hinv[6]), float(Hinv[7]), float(Hinv[8]), 0.f));
	StageMID->SetVectorParameterValue(TEXT("ViewSize"), FLinearColor(ViewW, ViewH, 1.f / ViewW, 1.f / ViewH));
	StageMID->SetVectorParameterValue(TEXT("TimeA"), FLinearColor(ShowTime, Clock, IdleBlend, bShowActive || (bShotMode && ShowTime >= 0.f) ? 1.f : 0.f));
	StageMID->SetVectorParameterValue(TEXT("Ctrl"), FLinearColor(bSimulate ? 1.f : 0.f, bCalibrating ? 1.f : 0.f, (bBlackout && !bCalibrating) ? 0.f : Gain, float(SelectedCorner)));

	FVector2D FitScale, FitOffset;
	PhotoFit(ViewW, ViewH, FitScale, FitOffset);
	StageMID->SetVectorParameterValue(TEXT("SimRect"), FLinearColor(float(FitScale.X), float(FitScale.Y), float(FitOffset.X), float(FitOffset.Y)));

	static const FName PluckNames[4] = { TEXT("Pluck0"), TEXT("Pluck1"), TEXT("Pluck2"), TEXT("Pluck3") };
	for (int32 i = 0; i < 4; ++i)
	{
		const FVector4f& E = PluckEvents[i];
		StageMID->SetVectorParameterValue(PluckNames[i], FLinearColor(E.X, E.Y, E.Z, E.W));
	}
	StageMID->SetVectorParameterValue(TEXT("Hold"), FLinearColor(float(HoldSpot), HoldCharge, 0.f, 0.f));

	const FHarmonySim* Sim = ActiveSim();
	StageMID->SetVectorParameterValue(TEXT("Mode"), FLinearColor(float(Version), Sim ? float(Sim->TexWidth()) : 1.f, Sim ? float(Sim->TexHeight()) : 1.f, 0.f));
	static const FName AuxNames[3] = { TEXT("Aux0"), TEXT("Aux1"), TEXT("Aux2") };
	for (int32 i = 0; i < 3; ++i)
	{
		const FVector4f A = Sim ? Sim->Aux(i) : FVector4f(0.f, 0.f, 0.f, 0.f);
		StageMID->SetVectorParameterValue(AuxNames[i], FLinearColor(A.X, A.Y, A.Z, A.W));
	}
	static const FName MarkNames[8] = { TEXT("Mark0"), TEXT("Mark1"), TEXT("Mark2"), TEXT("Mark3"), TEXT("Mark4"), TEXT("Mark5"), TEXT("Mark6"), TEXT("Mark7") };
	for (int32 i = 0; i < 8; ++i)
	{
		const FVector4f& M = Marks[i];
		StageMID->SetVectorParameterValue(MarkNames[i], FLinearColor(M.X, M.Y, M.Z, M.W));
	}
}

void AHarmonyHUD::DrawTextLine(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale)
{
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.85f), X + 1.5f, Y + 1.5f, Font, Scale);
	DrawText(Text, Color, X, Y, Font, Scale);
}

void AHarmonyHUD::DrawCalibrationOverlay(float ViewW, float ViewH)
{
	const FLinearColor LineColor(0.1f, 0.9f, 1.f, 0.9f);
	const FLinearColor HotColor(1.f, 0.75f, 0.1f, 1.f);

	FVector2D Px[4];
	for (int32 i = 0; i < 4; ++i)
	{
		Px[i] = FVector2D(Corners[i].X * ViewW, Corners[i].Y * ViewH);
	}
	for (int32 i = 0; i < 4; ++i)
	{
		const FVector2D& A = Px[i];
		const FVector2D& B = Px[(i + 1) % 4];
		DrawLine(float(A.X), float(A.Y), float(B.X), float(B.Y), LineColor, 1.f);
	}
	for (int32 i = 0; i < 4; ++i)
	{
		const bool bHot = (SelectedCorner == i) || (SelectedCorner == 4);
		const FLinearColor Col = bHot ? HotColor : LineColor;
		const float R = bHot ? 26.f : 16.f;
		const float X = float(Px[i].X), Y = float(Px[i].Y);
		DrawLine(X - R, Y, X - 4.f, Y, Col, 2.f);
		DrawLine(X + 4.f, Y, X + R, Y, Col, 2.f);
		DrawLine(X, Y - R, X, Y - 4.f, Col, 2.f);
		DrawLine(X, Y + 4.f, X, Y + R, Col, 2.f);
		DrawTextLine(FString::FromInt(i + 1), X + 10.f, Y + 8.f, Col, 1.2f);
	}

	const float S = FMath::Clamp(ViewH / 1080.f, 0.8f, 2.f);
	float Y = ViewH - 250.f * S;
	const float X = 40.f * S;
	const float LineH = 24.f * S;
	DrawTextLine(TEXT("CALIBRATION  -  match the cyan frame to the printed image of the painting"), X, Y, HotColor, 1.3f * S); Y += LineH * 1.4f;
	DrawTextLine(FString::Printf(TEXT("Selected: %s"), CornerNames[FMath::Clamp(SelectedCorner, 0, 4)]), X, Y, FLinearColor::White, 1.1f * S); Y += LineH;
	DrawTextLine(TEXT("1 2 3 4 : pick a corner     5 : whole picture     Tab : next"), X, Y, FLinearColor::White, S); Y += LineH;
	DrawTextLine(TEXT("Arrow keys : move 1 px   (+Shift 10 px, +Ctrl 0.25 px)     Mouse drag : move a corner"), X, Y, FLinearColor::White, S); Y += LineH;
	DrawTextLine(TEXT("PageUp / PageDown : grow / shrink     Backspace : reset"), X, Y, FLinearColor::White, S); Y += LineH;
	DrawTextLine(TEXT("C : save and leave     Space : save and start the show"), X, Y, FLinearColor::White, S);
}

void AHarmonyHUD::DrawHelp(float ViewW, float ViewH)
{
	const float S = FMath::Clamp(ViewH / 1080.f, 0.8f, 2.f);
	const float X = 40.f * S;
	float Y = 40.f * S;
	const float LineH = 24.f * S;
	const FLinearColor Head(1.f, 0.8f, 0.35f, 1.f);
	DrawTextLine(TEXT("HARMONY  -  projection show for the painting"), X, Y, Head, 1.3f * S); Y += LineH * 1.5f;
	DrawTextLine(TEXT("Space : start the show   (during the show: tap or hold, then release - a longer hold plays a stronger note)"), X, Y, FLinearColor::White, S); Y += LineH;
	DrawTextLine(TEXT("R : stop and return to the idle state"), X, Y, FLinearColor::White, S); Y += LineH;
	DrawTextLine(TEXT("1 2 3 4 : version of the show   (Tab : next)"), X, Y, FLinearColor::White, S); Y += LineH;
	for (int32 i = 0; i < 4; ++i)
	{
		DrawTextLine(FString::Printf(TEXT("    %s  -  %s"), VersionNames[i], VersionLines[i]), X, Y,
			i == Version ? Head : FLinearColor(0.7f, 0.75f, 0.8f, 1.f), S * 0.92f);
		Y += LineH * 0.92f;
	}
	DrawTextLine(TEXT("C : calibrate the picture onto the painting"), X, Y, FLinearColor::White, S); Y += LineH;
	DrawTextLine(TEXT("P : preview on a monitor (simulated wall)"), X, Y, FLinearColor::White, S); Y += LineH;
	DrawTextLine(TEXT("[ / ] : brightness     S : sound on / off     B : blackout (see the painting itself)     M : next display"), X, Y, FLinearColor::White, S); Y += LineH;
	DrawTextLine(TEXT("H : hide this help     Esc : quit"), X, Y, FLinearColor::White, S); Y += LineH;
	DrawTextLine(FString::Printf(TEXT("brightness %.1f   %s"), Gain, bSimulate ? TEXT("PREVIEW MODE") : TEXT("PROJECTOR MODE")), X, Y, Head, S);
}

void AHarmonyHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}

	const float ViewW = FMath::Max(16.f, float(Canvas->SizeX));
	const float ViewH = FMath::Max(16.f, float(Canvas->SizeY));
	LastViewSize = FVector2D(ViewW, ViewH);
	if (Corners[0].X < 0.0)
	{
		GetPhotoCorners(ViewW, ViewH, Corners);
	}

	if (StageMID)
	{
		UpdateMaterial(ViewW, ViewH);
		DrawMaterialSimple(StageMID, 0.f, 0.f, ViewW, ViewH);
	}
	else
	{
		DrawRect(FLinearColor::Black, 0.f, 0.f, ViewW, ViewH);
		DrawTextLine(TEXT("Stage material missing - run Tools\\BuildAssets.bat"), 40.f, 40.f, FLinearColor::Red, 1.5f);
	}

	if (bCalibrating && !bSimulate)
	{
		DrawCalibrationOverlay(ViewW, ViewH);
	}
	if (bShowHelp)
	{
		DrawHelp(ViewW, ViewH);
	}
	else if (VersionHintSeconds > 0.f && !bCalibrating && !bShotMode)
	{
		const float S = FMath::Clamp(ViewH / 1080.f, 0.8f, 2.f);
		const float Alpha = FMath::Clamp(VersionHintSeconds / 1.5f, 0.f, 1.f);
		DrawTextLine(VersionNames[Version], 40.f * S, ViewH - 86.f * S, FLinearColor(1.f, 0.8f, 0.35f, Alpha), 1.5f * S);
		DrawTextLine(FString::Printf(TEXT("%s     Space : start"), VersionLines[Version]),
			40.f * S, ViewH - 50.f * S, FLinearColor(0.75f, 0.85f, 1.f, 0.9f * Alpha), 1.0f * S);
	}
	else if (HintSeconds > 0.f && !bCalibrating && !bShotMode)
	{
		const float S = FMath::Clamp(ViewH / 1080.f, 0.8f, 2.f);
		const float Alpha = FMath::Clamp(HintSeconds / 2.f, 0.f, 1.f);
		DrawTextLine(FString::Printf(TEXT("%s     Space : start     1-4 : version     C : calibrate     P : preview     H : help"), VersionNames[Version]),
			40.f * S, ViewH - 56.f * S, FLinearColor(0.75f, 0.85f, 1.f, 0.9f * Alpha), 1.1f * S);
	}
}

// ---------------------------------------------------------------------------
// Window placement
// ---------------------------------------------------------------------------

int32 AHarmonyHUD::FindCurrentMonitor() const
{
	if (!GEngine || !GEngine->GameViewport)
	{
		return 0;
	}
	TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
	if (!Window.IsValid())
	{
		return 0;
	}
	FDisplayMetrics Metrics;
	FDisplayMetrics::RebuildDisplayMetrics(Metrics);
	const FVector2D Centre = Window->GetPositionInScreen() + Window->GetSizeInScreen() * 0.5;
	for (int32 i = 0; i < Metrics.MonitorInfo.Num(); ++i)
	{
		const FPlatformRect& R = Metrics.MonitorInfo[i].DisplayRect;
		if (Centre.X >= R.Left && Centre.X < R.Right && Centre.Y >= R.Top && Centre.Y < R.Bottom)
		{
			return i;
		}
	}
	return 0;
}

void AHarmonyHUD::MoveToMonitor(int32 MonitorIndex)
{
	if (!GEngine || !GEngine->GameViewport)
	{
		return;
	}
	TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
	if (!Window.IsValid())
	{
		return;
	}
	FDisplayMetrics Metrics;
	FDisplayMetrics::RebuildDisplayMetrics(Metrics);
	const int32 Num = Metrics.MonitorInfo.Num();
	if (Num <= 0)
	{
		return;
	}
	MonitorIndex = ((MonitorIndex % Num) + Num) % Num;
	const FPlatformRect& R = Metrics.MonitorInfo[MonitorIndex].DisplayRect;
	const int32 W = R.Right - R.Left;
	const int32 H = R.Bottom - R.Top;

	Window->SetWindowMode(EWindowMode::Windowed);
	Window->ReshapeWindow(FVector2D(R.Left, R.Top), FVector2D(W, H));
	FSystemResolution::RequestResolutionChange(W, H, EWindowMode::WindowedFullscreen);

	SavedMonitor = MonitorIndex;
	SaveSettings();
	UE_LOG(LogHarmony, Log, TEXT("Moved to display %d (%dx%d at %d,%d)"), MonitorIndex, W, H, R.Left, R.Top);
}

// ---------------------------------------------------------------------------
// Automated capture
// ---------------------------------------------------------------------------

void AHarmonyHUD::ApplyDemoPlucks(float T)
{
	const FDemoPluck* Demo = DemoPlucks;
	for (FVector4f& E : PluckEvents)
	{
		E = FVector4f(0.f, 0.f, -1000.f, 0.f);
	}
	HoldCharge = 0.f;
	for (int32 i = 0; i < UE_ARRAY_COUNT(DemoPlucks); ++i)
	{
		const FDemoPluck& D = Demo[i];
		const float Strength = 0.35f + 0.65f * FMath::Clamp(D.Hold / 1.2f, 0.f, 1.f);
		if (T >= D.Time)
		{
			PluckEvents[i % 4] = FVector4f(float(D.Spot), Strength, 100.f + D.Time, D.Seed);
			Marks[i] = FVector4f(D.X, D.Y, D.Time, Strength);
		}
		else
		{
			Marks[i] = FVector4f(0.f, 0.f, 0.f, 0.f);
			if (T >= D.Time - D.Hold)
			{
				HoldSpot = D.Spot;
				HoldCharge = FMath::Clamp((T - (D.Time - D.Hold)) / 1.2f, 0.03f, 1.f);
			}
		}
	}
}

void AHarmonyHUD::SetupShotMode()
{
	FString List;
	if (FParse::Value(FCommandLine::Get(), TEXT("HarmonyShotRange="), List, false))
	{
		// start,end,fps : every frame of a stretch of the show (negative times = idle before the start)
		TArray<FString> Parts;
		List.ParseIntoArray(Parts, TEXT(","), true);
		if (Parts.Num() == 3)
		{
			const double Start = FCString::Atod(*Parts[0]);
			const double End = FCString::Atod(*Parts[1]);
			const double Fps = FMath::Max(1.0, FCString::Atod(*Parts[2]));
			const int32 Count = FMath::Clamp(FMath::RoundToInt32((End - Start) * Fps), 0, 20000);
			for (int32 i = 0; i < Count; ++i)
			{
				ShotTimes.Add(float(Start + double(i) / Fps));
			}
			bShotSequence = true;
		}
	}
	else if (FParse::Value(FCommandLine::Get(), TEXT("HarmonyShots="), List, false))
	{
		TArray<FString> Parts;
		List.ParseIntoArray(Parts, TEXT(","), true);
		for (const FString& P : Parts)
		{
			ShotTimes.Add(FCString::Atof(*P));
		}
	}
	if (ShotTimes.Num() == 0)
	{
		return;
	}
	if (!FParse::Value(FCommandLine::Get(), TEXT("HarmonyShotDir="), ShotDir))
	{
		ShotDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Shots"));
	}
	IFileManager::Get().MakeDirectory(*ShotDir, true);
	bShotMode = true;
	if (GShaderCompilingManager)
	{
		GShaderCompilingManager->FinishAllCompilation();
	}
	UE_LOG(LogHarmony, Log, TEXT("Shot mode: %d frames -> %s"), ShotTimes.Num(), *ShotDir);
}

void AHarmonyHUD::TickShotMode()
{
	if (ShotWarmup < 40)
	{
		++ShotWarmup;
		if (ShotWarmup == 20 && GShaderCompilingManager)
		{
			GShaderCompilingManager->FinishAllCompilation();
		}
		ShowTime = -1.f;
		IdleBlend = 1.f;
		Clock = 100.f;
		return;
	}

	if (ShotIndex >= ShotTimes.Num())
	{
		if (!FScreenshotRequest::IsScreenshotRequested() && ++ShotExitCountdown > 20)
		{
			FPlatformMisc::RequestExit(false);
		}
		return;
	}

	// Negative time = the idle state; otherwise a frozen moment of the show.
	const float T = ShotTimes[ShotIndex];
	if (bShotSequence && (T < 0.f || T >= ShowDuration))
	{
		// idle before and after the show, with the clock running on continuously
		ShowTime = -1.f;
		IdleBlend = 1.f;
		Clock = 100.f + T;
	}
	else if (T < 0.f)
	{
		ShowTime = -1.f;
		IdleBlend = 1.f;
		Clock = 100.f - T;
	}
	else
	{
		ShowTime = T;
		IdleBlend = FMath::Clamp(1.f - T / 1.6f, 0.f, 1.f);
		Clock = 100.f + T;
	}

	if (bShotPluck)
	{
		PluckEvents[0] = FVector4f(2.f, 0.9f, Clock - 0.45f, 0.31f);
		PluckEvents[1] = FVector4f(7.f, 0.5f, Clock - 1.30f, 0.77f);
	}
	if (bDemoPlucks)
	{
		ApplyDemoPlucks(T);
	}
	AdvanceSimForShot(T);

	const int32 RequestFrame = bShotSequence ? 2 : 4;
	++ShotFrame;
	if (ShotFrame == RequestFrame)
	{
		const FString Name = bShotSequence
			? FString::Printf(TEXT("frame_%05d.png"), ShotIndex)
			: FString::Printf(TEXT("shot_%02d_t%06.2f.png"), ShotIndex, T);
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(ShotDir, Name), false, false);
	}
	else if (ShotFrame >= RequestFrame * 2 && !FScreenshotRequest::IsScreenshotRequested())
	{
		++ShotIndex;
		ShotFrame = 0;
	}
}
