#pragma once
#include "GameFramework/Actor.h"
#include "ResonanceHall.generated.h"

class USceneCaptureComponent2D;
class UInstancedStaticMeshComponent;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UTextureRenderTarget2D;
class UPointLightComponent;
class UStaticMeshComponent;

UCLASS()
class AResonanceHall : public AActor
{
    GENERATED_BODY()
public:
    AResonanceHall();
    void Build();
    void Perform(float Time,float Hold,float ReleaseTime,float Force,float Memory);
    UTextureRenderTarget2D* Image() const {return Target;}
    UTextureRenderTarget2D* ForegroundImage() const {return ReliefTarget;}
    UTextureRenderTarget2D* ExhibitImage() const {return ExhibitTarget;}
private:
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Camera;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> Target;
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> ReliefCamera;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> ReliefTarget;
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> ExhibitCamera;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> ExhibitTarget;
    bool ExhibitCaptured=false;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Collars;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> FlyingLeaves;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Soundboards;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Pistons;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Finishes;
    UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Batches;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Reeds;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Shutters;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Gates;
    float LightScale=.0028f;
    void AssembleArchitecture();
    void MakeReeds();
    void MakeRelief();
    void MakeSoundboards();
    void MakeVault();
    void MakeExhibit();
    void Box(int Finish,FVector Centre,FVector Dimensions, FQuat Rotation=FQuat::Identity);
    void Beam(int Finish,FVector Start,FVector End,float Width,float Depth,bool Round=false);
    void Ball(int Finish,FVector Centre,FVector Diameters);
};
