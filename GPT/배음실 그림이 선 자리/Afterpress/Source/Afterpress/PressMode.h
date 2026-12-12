#pragma once
#include "GameFramework/GameModeBase.h"
#include "PressMode.generated.h"

class SPressSurface;
class UAudioComponent;
class UMaterialInstanceDynamic;
class USoundWave;
class AResonanceHall;

UCLASS()
class APressMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    APressMode();
    virtual void StartPlay() override;
    virtual void Tick(float Delta) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void Press();
    void Release();
    void PlayVoice(int32 Id);
    void Blackout();
    void ToggleMute();
    void SetFrameBudget(float Rate);
    void SetCorners(const TArray<FVector2D>& Corners);
    void SetWalls(const TArray<FVector2D>& Walls);
    bool Playing() const { return Started >= 0.; }
    bool IsMuted() const { return Muted; }
    float Brightness = .88f;
private:
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Ink;
    UPROPERTY() TObjectPtr<UAudioComponent> Score;
    UPROPERTY() TObjectPtr<USoundWave> Note;
    UPROPERTY() TArray<TObjectPtr<USoundWave>> Voices;
    FLinearColor Personal[7];
    void Hit(int32 Id,float Time,float Force,bool Audible);
    UPROPERTY() TObjectPtr<AResonanceHall> Hall;
    UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Echoes;
    TSharedPtr<SPressSurface> Surface;
    double Started=-1, Held=-1, LastRelease=-10;
    int32 StrikeCount=0;
    bool Muted=false;
    float Strength=0, Trace=0, StrikeTime=-10;
    FVector2D StrikeSite=FVector2D(.166,.58);
    FLinearColor Imprints[3];
    FLinearColor Contacts[4];
    void RememberContact(int Chapter, float Time, float Force, float Register);
    bool FirstPress=false;
    FString ProofDir;
    int32 ProofFrame=0, CaptureDelay=0;
    bool FullReel=false;
    float PreviousFrameLimit=-1;
    bool PreviousWorldRendering=false;
    void ApplyTime(float Time,float RehearsalHold=-1.f);
    void CaptureProof();
};
