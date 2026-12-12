#pragma once

#include "CoreMinimal.h"

/**
 * A simulation that runs on the CPU and is handed to the stage shader as a small float
 * texture every frame. Two versions of the show are built on one: the falling still life
 * and the wave tank.
 *
 * Space is the shader's isotropic painting space: x = 0..1.25 and y = 0..1 is the printed
 * image, one unit is the painting's height, y grows downwards.
 */
class FHarmonySim
{
public:
	virtual ~FHarmonySim() = default;

	virtual void Reset() = 0;
	/** Length of one step in seconds. Steps are fixed so that a recorded frame is reproducible. */
	virtual float StepSeconds() const = 0;
	/** One step. ShowT is the show clock at the end of the step, negative while the piece is asleep. */
	virtual void Step(float ShowT, int32 HoldSpot, float HoldCharge) = 0;
	/** The audience pressed Space: Spot is one of the eight fruit, Strength 0.2..1. */
	virtual void Audience(int32 Spot, float Strength) = 0;

	virtual int32 TexWidth() const = 0;
	virtual int32 TexHeight() const = 0;
	/** TexWidth * TexHeight RGBA floats. */
	virtual void Fill(TArray<FLinearColor>& Out) const = 0;
	virtual FVector4f Aux(int32 Index) const = 0;

	/** A sound the simulation wants played (a seed dropping into a bowl...). Returns a note 0..7 or -1. */
	virtual int32 PopSound(float& OutVolume) { return -1; }
};

/** Petals, seeds and fruit that fall out of the picture and land on the real edges of the frame. */
FHarmonySim* CreateHarmonyStillSim();

/** A ripple tank the shape of the wall: the things in the picture are slow glass, the frame is a ridge. */
FHarmonySim* CreateHarmonyTideSim();
