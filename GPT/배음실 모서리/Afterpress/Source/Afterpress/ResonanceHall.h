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
private:
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Camera;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> Target;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Finishes;
    UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Batches;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Reeds;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Shutters;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Gates;
    float LightScale=.0105f;
    void AssembleArchitecture();
    void MakeReeds();
    void Box(int Finish,FVector Centre,FVector Dimensions, FQuat Rotation=FQuat::Identity);
    void Beam(int Finish,FVector Start,FVector End,float Width,float Depth,bool Round=false);
    void Ball(int Finish,FVector Centre,FVector Diameters);
};
