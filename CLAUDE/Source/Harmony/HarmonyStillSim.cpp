// The "Still life" version: things in the picture have weight.
//
// Petals drop from the painted blossoms, seeds from the lotus pod, fruit roll out of their
// places. Inside the picture they meet the painted things (a seed bounces off the pale
// figure's shoulder and drops into a bowl); at the picture's lower edge they cross into
// the room, and there they land on what is really there: the lower edge of the mounting
// board, the four screws. In the last act everything rises and circles the frame as a
// wreath, and at the end it all goes back where it came from.

#include "HarmonySim.h"
#include "HarmonyFieldData.h"
#include "HarmonyScoreData.h"

namespace HarmonyStillImpl
{
	const float Aspect = 1.25f;
	// the mounting board (painting coordinates, see HM_BOARD in the shader), isotropic
	const float BoardX0 = -0.214f * Aspect, BoardX1 = 1.203f * Aspect;
	const float BoardY0 = -0.254f, BoardY1 = 1.286f;
	const float SillY = 1.0f;
	const float ScrewR = 0.012f;
	const FVector2f Screws[4] = {
		FVector2f(BoardX0 + 0.030f, BoardY0 + 0.036f), FVector2f(BoardX1 - 0.030f, BoardY0 + 0.036f),
		FVector2f(BoardX1 - 0.030f, BoardY1 - 0.036f), FVector2f(BoardX0 + 0.030f, BoardY1 - 0.036f)
	};
	const FVector2f Centre(0.5f * Aspect, 0.5f);

	const int32 PileBins = 200;
	const float PileX0 = -0.35f, PileDx = 0.01f;

	enum EKind : uint8 { Petal = 0, Seed = 1, Fruit = 2 };
	enum EState : uint8 { Dead = 0, Falling, Resting, Rolling, Orbit, Returning };
	enum ERest : uint8 { OnNothing = 0, OnThing, OnSill, OnBoard };

	struct FParticle
	{
		FVector2f Pos = FVector2f::ZeroVector;
		FVector2f Vel = FVector2f::ZeroVector;
		FVector2f Home = FVector2f::ZeroVector;
		float Angle = 0.f, Spin = 0.f, Size = 0.f, Phase = 0.f, Rate = 1.f;
		float Bright = 1.f, Fade = 0.f, Age = 0.f, Timer = 0.f, ReturnAt = 0.f, Life = 0.f;
		float Theta = 0.f, Lane = 0.f, LaneSpeed = 0.4f, OrbitAt = 0.f, Seed = 0.f;
		float PileAdd = 0.f;
		int32 PileBin = -1;
		uint8 Kind = Petal, State = Dead, Rest = OnNothing;
		bool bPassSill = true, bSillDone = false, bBoardDone = false, bGhost = false, bLeaving = false;
	};

	struct FPending
	{
		float Time;
		uint8 Kind;
		int32 Index;
	};

	struct FImpact
	{
		float X = 0.f, Y = 0.f, Time = -100.f, Code = 0.f;
	};

	class FStillSim final : public FHarmonySim
	{
	public:
		static constexpr int32 MaxParticles = 256;
		static constexpr int32 MaxImpacts = 32;

		FStillSim() { Reset(); }

		virtual void Reset() override
		{
			for (FParticle& P : Particles) { P = FParticle(); }
			for (FImpact& I : Impacts) { I = FImpact(); }
			for (float& V : SillPile) { V = 0.f; }
			for (float& V : BoardPile) { V = 0.f; }
			Pending.Reset();
			Rand.Initialize(7411);
			Clock = 0.f;
			LastShowT = -1.f;
			Wind = 0.f;
			GustWind = 0.f;
			Fill3[0] = Fill3[1] = Fill3[2] = 0.f;
			Wreath = 0.f;
			Pulse = 0.f;
			ImpactCursor = 0;
			NextIdlePetal = 2.5f;
			SoundNote = -1;
			LastSoundClock = -10.f;
			GustSign = 1.f;
			FruitCount = 0;
		}

		virtual float StepSeconds() const override { return 1.f / 120.f; }
		virtual int32 TexWidth() const override { return MaxParticles; }
		virtual int32 TexHeight() const override { return 4; }

		virtual void Audience(int32 Spot, float Strength) override
		{
			// A breath across the wall: alternately from the left and from the right.
			// Mostly from the flowers' side, so what is shaken loose crosses the picture.
			GustWind += (GustSign > 0.f ? -1.f : 0.5f) * (0.32f + 0.60f * Strength);
			GustSign = -GustSign;
			const int32 Count = 2 + FMath::RoundToInt32(3.f * Strength);
			for (int32 i = 0; i < Count; ++i)
			{
				Pending.Add({ Clock + 0.08f * float(i), uint8(Petal), 1 + Rand.RandRange(0, HmScore::BLOSSOM_COUNT - 2) });
			}
		}

		virtual int32 PopSound(float& OutVolume) override
		{
			const int32 N = SoundNote;
			OutVolume = SoundVolume;
			SoundNote = -1;
			return N;
		}

		virtual FVector4f Aux(int32 Index) const override
		{
			if (Index == 0) { return FVector4f(Wind + GustWind, Pulse, Wreath, Clock); }
			if (Index == 1) { return FVector4f(Fill3[0], Fill3[1], Fill3[2], LastShowT); }
			return FVector4f(0.f, 0.f, 0.f, 0.f);
		}

		virtual void Fill(TArray<FLinearColor>& Out) const override
		{
			Out.SetNumUninitialized(MaxParticles * 4);
			for (int32 i = 0; i < MaxParticles; ++i)
			{
				const FParticle& P = Particles[i];
				const bool bLive = P.State != Dead && P.Fade > 0.003f;
				Out[i] = FLinearColor(P.Pos.X, P.Pos.Y, P.Angle, bLive ? P.Size : 0.f);
				Out[MaxParticles + i] = FLinearColor(float(P.Kind), P.Bright * P.Fade, FMath::Cos(P.Phase), P.Seed);
				Out[MaxParticles * 2 + i] = FLinearColor(0.f, 0.f, -100.f, 0.f);
				Out[MaxParticles * 3 + i] = FLinearColor(0.f, 0.f, 0.f, 0.f);
			}
			for (int32 i = 0; i < MaxImpacts; ++i)
			{
				const FImpact& I = Impacts[i];
				Out[MaxParticles * 2 + i] = FLinearColor(I.X, I.Y, I.Time, I.Code);
			}
		}

		virtual void Step(float ShowT, int32 HoldSpot, float HoldCharge) override
		{
			const float Dt = StepSeconds();
			Clock += Dt;
			const bool bShow = ShowT >= 0.f;
			if (bShow)
			{
				float PrevT = LastShowT;
				if (PrevT < 0.f || ShowT < PrevT)
				{
					BeginShow();
					PrevT = -0.001f;
				}
				EmitScore(PrevT, ShowT);
			}
			else
			{
				if (LastShowT >= 0.f)
				{
					// the show was stopped: what is in the air settles and fades
					for (FParticle& P : Particles) { P.bLeaving = true; P.Life = 1.5f; }
					NextIdlePetal = Clock + 5.f;
				}
				if (Clock >= NextIdlePetal)
				{
					NextIdlePetal = Clock + Rand.FRandRange(6.f, 10.f);
					if (FParticle* P = Spawn(Petal, 1 + Rand.RandRange(0, HmScore::BLOSSOM_COUNT - 2)))
					{
						P->bLeaving = true;
						P->Life = 24.f;
					}
				}
			}
			LastShowT = ShowT;
			const float T = bShow ? ShowT : -100.f;

			// ---- the air ----------------------------------------------------------
			// The bow moves the air: while the cello sings, a wind blows from it across the picture.
			float WindTarget = 0.f;
			if (T < HmScore::ACT_HARMONY)
			{
				for (int32 i = 0; i < HmScore::BOW_COUNT; ++i)
				{
					const float* B = HmScore::BOW[i];
					const float D = T - B[0];
					if (HmScore::BOW_INFO[i][0] > 0.5f && D > 0.f && D < B[1] + 1.f)
					{
						const float Gate = FMath::SmoothStep(0.f, 0.5f, D) * (1.f - FMath::SmoothStep(B[1] - 0.3f, B[1] + 0.9f, D));
						// It draws the air towards itself: petals leave the flowers and cross the picture to the left.
						WindTarget -= 0.15f * B[3] * Gate;
					}
				}
			}
			WindTarget += 0.20f * HoldCharge * GustSign;
			Wind += (WindTarget - Wind) * FMath::Min(1.f, Dt / 0.35f);
			GustWind *= FMath::Exp(-Dt / 0.9f);
			const float Air = Wind + GustWind;

			const float WreathTarget = (T >= HmScore::ACT_HARMONY && T < HmScore::ACT_AFTERGLOW + 0.6f) ? 1.f : 0.f;
			Wreath += (WreathTarget - Wreath) * FMath::Min(1.f, Dt / 0.8f);
			Pulse = 0.f;
			for (int32 i = 0; i < 4; ++i)
			{
				const float D = T - (HmScore::ACT_HARMONY + 4.f * float(i));
				if (D > 0.f) { Pulse += FMath::Exp(-D / 1.1f) * FMath::SmoothStep(0.f, 0.12f, D); }
			}
			const float Drain = (T < 0.f || T > HmScore::ACT_AFTERGLOW + 2.f) ? 0.22f : 0.f;
			for (float& F : Fill3) { F = FMath::Max(0.f, F - Drain * Dt); }

			// ---- things waiting to be let go --------------------------------------
			for (int32 i = Pending.Num() - 1; i >= 0; --i)
			{
				if (Clock >= Pending[i].Time)
				{
					Spawn(EKind(Pending[i].Kind), Pending[i].Index);
					Pending.RemoveAtSwap(i, EAllowShrinking::No);
				}
			}

			// ---- every particle ---------------------------------------------------
			for (FParticle& P : Particles)
			{
				if (P.State == Dead)
				{
					continue;
				}
				P.Age += Dt;
				P.Life -= Dt;
				if (P.bLeaving && P.Life <= 0.f)
				{
					P.Fade -= Dt / 2.5f;
					if (P.Fade <= 0.f) { Kill(P); continue; }
				}
				else
				{
					P.Fade = FMath::Min(1.f, P.Fade + Dt / 0.35f);
				}

				if (bShow && !P.bLeaving)
				{
					if (T >= P.ReturnAt && P.State != Returning)
					{
						Release(P);
						P.State = Returning;
					}
					else if (T >= P.OrbitAt && T < HmScore::ACT_AFTERGLOW + 0.6f && P.State != Orbit && P.State != Returning && P.Age > 0.7f)
					{
						Release(P);
						P.State = Orbit;
						P.Theta = FMath::Atan2((P.Pos.Y - Centre.Y) / 0.69f, (P.Pos.X - Centre.X) / 0.795f);
					}
				}

				switch (P.State)
				{
				case Falling: StepFalling(P, Dt, Air); break;
				case Rolling: StepRolling(P, Dt); break;
				case Resting: StepResting(P, Dt, Air); break;
				case Orbit: StepOrbit(P, Dt); break;
				case Returning: StepReturning(P, Dt); break;
				default: break;
				}
			}
		}

	private:
		// ---- score ---------------------------------------------------------------
		void BeginShow()
		{
			for (FParticle& P : Particles) { if (P.State != Dead) { P.bLeaving = true; P.Life = 0.f; } }
			for (float& V : SillPile) { V = 0.f; }
			for (float& V : BoardPile) { V = 0.f; }
			Pending.Reset();
			Fill3[0] = Fill3[1] = Fill3[2] = 0.f;
			FruitCount = 0;
			Rand.Initialize(90210);
		}

		static bool Crossed(float Prev, float Now, float At) { return Prev < At && At <= Now; }

		void EmitScore(float Prev, float Now)
		{
			using namespace HmScore;
			const float Lead = Clock - Now; // clock time at show time 0
			for (int32 i = 0; i < BOW_COUNT; ++i)
			{
				const float* B = BOW[i];
				if (!Crossed(Prev, Now, B[0]) || B[0] >= ACT_AFTERGLOW)
				{
					continue;
				}
				const int32 Kind = int32(BOW_INFO[i][0] + 0.5f);
				if (Kind == 0)
				{
					// tuning: one petal for every string that is tried
					Pending.Add({ Lead + B[0] + 0.5f, uint8(Petal), 1 + (i * 5) % (BLOSSOM_COUNT - 1) });
				}
				else if (Kind == 1)
				{
					const int32 Count = (B[0] < ACT_HARMONY) ? 2 + FMath::RoundToInt32(3.f * B[3]) : 2;
					for (int32 k = 0; k < Count; ++k)
					{
						Pending.Add({ float(Lead + B[0] + 0.25f + (B[1] * 0.8f) * float(k) / float(Count) + Rand.FRandRange(0.f, 0.2f)),
							uint8(Petal), 1 + Rand.RandRange(0, BLOSSOM_COUNT - 2) });
					}
				}
			}
			for (int32 i = 0; i < BELL_COUNT; ++i)
			{
				if (Crossed(Prev, Now, BELL[i][0]) && BELL[i][0] < ACT_AFTERGLOW)
				{
					const int32 Bl = int32(BELL[i][1] + 0.5f);
					Pending.Add({ Clock, uint8(Bl == 0 ? Seed : Petal), Bl });
				}
			}
			for (int32 i = 0; i < CHIME_COUNT; ++i)
			{
				if (Crossed(Prev, Now, CHIME[i][0]) && CHIME[i][0] < ACT_AFTERGLOW)
				{
					// the lotus pod lets go of its seeds when a bowl rings
					const int32 Count = CHIME[i][0] < ACT_HARMONY ? 3 : 2;
					for (int32 k = 0; k < Count; ++k)
					{
						Pending.Add({ Clock + 0.16f * float(k), uint8(Seed), 0 });
					}
				}
			}
			for (int32 i = 0; i < FRUIT_NOTE_COUNT; ++i)
			{
				if (Crossed(Prev, Now, FRUIT_NOTE[i][0]) && FRUIT_NOTE[i][0] < ACT_HARMONY - 1.5f)
				{
					// every third note a fruit leaves its place and rolls
					if (i % 3 == 0 && FruitCount < 9)
					{
						++FruitCount;
						Pending.Add({ Clock, uint8(Fruit), int32(FRUIT_NOTE[i][1] + 0.5f) });
					}
				}
			}
		}

		// ---- particles -----------------------------------------------------------
		FParticle* Spawn(EKind Kind, int32 Index)
		{
			FParticle* Slot = nullptr;
			for (FParticle& P : Particles)
			{
				if (P.State == Dead) { Slot = &P; break; }
			}
			if (!Slot)
			{
				return nullptr;
			}
			FParticle& P = *Slot;
			P = FParticle();
			P.Kind = Kind;
			P.State = Falling;
			P.Seed = Rand.FRand();
			P.Phase = Rand.FRandRange(0.f, 6.283f);
			P.Fade = 0.f;
			P.OrbitAt = HmScore::ACT_HARMONY + Rand.FRandRange(0.f, 1.3f);
			P.ReturnAt = HmScore::ACT_AFTERGLOW + 0.8f + Rand.FRandRange(0.f, 6.2f);
			P.Lane = Rand.FRandRange(-0.075f, 0.075f);
			P.LaneSpeed = Rand.FRandRange(0.30f, 0.52f);
			if (Kind == Petal)
			{
				Index = FMath::Clamp(Index, 1, HmScore::BLOSSOM_COUNT - 1);
				P.Home = FVector2f(HmScore::BLOSSOM[Index][0] * Aspect, HmScore::BLOSSOM[Index][1]);
				P.Pos = P.Home + FVector2f(Rand.FRandRange(-0.012f, 0.012f), Rand.FRandRange(-0.008f, 0.008f));
				P.Vel = FVector2f(Rand.FRandRange(-0.05f, 0.05f), Rand.FRandRange(-0.03f, 0.02f));
				P.Size = Rand.FRandRange(0.0150f, 0.0215f);
				P.Rate = Rand.FRandRange(2.6f, 4.4f);
				P.bPassSill = Rand.FRand() < 0.62f;
				P.Bright = Rand.FRandRange(0.8f, 1.f);
			}
			else if (Kind == Seed)
			{
				P.Home = FVector2f(HmScore::BLOSSOM[0][0] * Aspect, HmScore::BLOSSOM[0][1]);
				P.Pos = P.Home + FVector2f(Rand.FRandRange(-0.022f, 0.022f), Rand.FRandRange(-0.008f, 0.014f));
				P.Vel = FVector2f(Rand.FRandRange(-0.16f, 0.10f), Rand.FRandRange(-0.10f, 0.05f));
				P.Size = Rand.FRandRange(0.0052f, 0.0068f);
				P.bPassSill = Rand.FRand() < 0.7f;
				P.Bright = 1.f;
			}
			else
			{
				Index = FMath::Clamp(Index, 0, HmScore::FRUIT_COUNT - 1);
				P.Home = FVector2f(HmScore::FRUIT[Index][0] * Aspect, HmScore::FRUIT[Index][1]);
				P.Pos = P.Home;
				P.Vel = FVector2f(Rand.FRandRange(-0.22f, 0.22f), Rand.FRandRange(-0.46f, -0.30f));
				P.Size = FMath::Clamp(HmScore::FRUIT[Index][2] * 0.62f, 0.011f, 0.024f);
				P.bGhost = true;
				P.Bright = 1.f;
				AddImpact(P.Pos, 1, 0.6f);
			}
			return &P;
		}

		void Kill(FParticle& P)
		{
			Release(P);
			P.State = Dead;
			P.Fade = 0.f;
		}

		/** Takes a resting particle off whatever pile it lay on. */
		void Release(FParticle& P)
		{
			if (P.PileBin >= 0)
			{
				float* Pile = (P.Rest == OnSill) ? SillPile : BoardPile;
				Pile[P.PileBin] = FMath::Max(0.f, Pile[P.PileBin] - P.PileAdd);
				if (P.PileBin > 0) { Pile[P.PileBin - 1] = FMath::Max(0.f, Pile[P.PileBin - 1] - P.PileAdd * 0.5f); }
				if (P.PileBin < PileBins - 1) { Pile[P.PileBin + 1] = FMath::Max(0.f, Pile[P.PileBin + 1] - P.PileAdd * 0.5f); }
			}
			P.PileBin = -1;
			P.PileAdd = 0.f;
			P.Rest = OnNothing;
		}

		void AddImpact(const FVector2f& At, int32 Kind, float Strength)
		{
			FImpact& I = Impacts[ImpactCursor];
			ImpactCursor = (ImpactCursor + 1) % MaxImpacts;
			I.X = At.X;
			I.Y = At.Y;
			I.Time = Clock;
			I.Code = float(Kind) + 0.9f * FMath::Clamp(Strength, 0.02f, 1.f);
		}

		void WantSound(int32 Note, float Volume)
		{
			if (Clock - LastSoundClock > 0.16f)
			{
				LastSoundClock = Clock;
				SoundNote = Note;
				SoundVolume = Volume;
			}
		}

		static int32 BinOf(float X)
		{
			return FMath::Clamp(FMath::FloorToInt32((X - PileX0) / PileDx), 0, PileBins - 1);
		}

		/** The painted things as something solid. D is the distance to the nearest (negative inside). */
		static bool SampleSolid(const FVector2f& Q, float& D, FVector2f& N, int32& Id)
		{
			const float Gx = Q.X / Aspect * float(GHarmonyGridW) - 0.5f;
			const float Gy = Q.Y * float(GHarmonyGridH) - 0.5f;
			if (Gx < 1.f || Gy < 1.f || Gx > float(GHarmonyGridW - 2) || Gy > float(GHarmonyGridH - 2))
			{
				return false;
			}
			const int32 X0 = FMath::FloorToInt32(Gx), Y0 = FMath::FloorToInt32(Gy);
			const float Fx = Gx - float(X0), Fy = Gy - float(Y0);
			auto At = [](int32 X, int32 Y) { return float(GHarmonySolidDistance[Y * GHarmonyGridW + X]) * 0.002f; };
			const float D00 = At(X0, Y0), D10 = At(X0 + 1, Y0), D01 = At(X0, Y0 + 1), D11 = At(X0 + 1, Y0 + 1);
			D = FMath::Lerp(FMath::Lerp(D00, D10, Fx), FMath::Lerp(D01, D11, Fx), Fy);
			FVector2f G(FMath::Lerp(D10 - D00, D11 - D01, Fy), FMath::Lerp(D01 - D00, D11 - D10, Fx));
			if (G.SizeSquared() < 1e-10f)
			{
				G = FVector2f(0.f, -1.f);
			}
			N = G.GetSafeNormal();
			Id = GHarmonySolidNearest[(Y0 + (Fy > 0.5f ? 1 : 0)) * GHarmonyGridW + X0 + (Fx > 0.5f ? 1 : 0)];
			return true;
		}

		void StepFalling(FParticle& P, float Dt, float Air)
		{
			const float PrevY = P.Pos.Y;
			if (P.Kind == Petal)
			{
				// a falling petal: it rocks from side to side and falls faster edge-on
				P.Phase += P.Rate * Dt;
				const float Sway = FMath::Sin(P.Phase);
				const float Turb = 0.05f * FMath::Sin(P.Pos.Y * 9.f + Clock * 1.3f + P.Seed * 20.f);
				const FVector2f Target(Air + Turb + 0.11f * Sway, 0.105f + 0.085f * FMath::Abs(FMath::Cos(P.Phase)) - 0.22f * FMath::Min(FMath::Abs(Air), 0.8f) * FMath::Max(0.f, FMath::Sin(Clock * 2.1f + P.Seed * 40.f)));
				P.Vel += (Target - P.Vel) * FMath::Min(1.f, 3.2f * Dt);
				P.Angle = 0.75f * Sway + 0.9f * FMath::Clamp(P.Vel.X * 2.5f, -1.f, 1.f);
			}
			else
			{
				P.Vel.Y += (P.Kind == Seed ? 1.55f : 1.35f) * Dt;
				P.Vel.X += (Air * 0.25f - P.Vel.X * 0.15f) * Dt;
				P.Angle += P.Spin * Dt;
			}
			P.Pos += P.Vel * Dt;
			const float R = (P.Kind == Petal) ? P.Size * 0.45f : P.Size;

			// ---- the painted things -----------------------------------------------
			float D;
			FVector2f N;
			int32 Id;
			if (SampleSolid(P.Pos, D, N, Id))
			{
				if (P.bGhost)
				{
					// a fruit is born inside the plate it lies on; it is solid once it has left it
					if (D > R + 0.004f) { P.bGhost = false; }
				}
				else if (D < R)
				{
					P.Pos += N * (R - D);
					const float Vn = FVector2f::DotProduct(P.Vel, N);
					if (Vn < 0.f)
					{
						if (P.Kind == Petal)
						{
							P.Vel -= N * Vn;
							P.Vel *= 0.55f;
							if (N.Y < -0.55f && P.Age > 0.4f)
							{
								P.State = Resting;
								P.Rest = OnThing;
								P.Timer = Rand.FRandRange(1.2f, 3.6f);
								P.Vel = FVector2f(-N.Y, N.X) * (N.X >= 0.f ? 1.f : -1.f); // downhill along the outline
								P.Angle = FMath::Atan2(N.X, -N.Y) * 0.9f;
								AddImpact(P.Pos, 0, 0.45f);
								return;
							}
						}
						else if (P.Kind == Seed && Id >= 1 && Id <= 3 && N.Y < -0.6f)
						{
							// into the bowl
							Fill3[Id - 1] = FMath::Min(1.f, Fill3[Id - 1] + 0.14f);
							AddImpact(P.Pos, 2, FMath::Clamp(-Vn * 1.4f, 0.3f, 1.f));
							WantSound(2 + Id + int32(P.Seed * 2.99f), 0.30f);
							Kill(P);
							return;
						}
						else
						{
							const float E = (P.Kind == Seed) ? 0.46f : 0.34f;
							P.Vel -= N * ((1.f + E) * Vn);
							P.Vel *= 0.93f;
							P.Spin = FVector2f::DotProduct(P.Vel, FVector2f(-N.Y, N.X)) / FMath::Max(P.Size, 0.004f);
							if (Vn < -0.14f)
							{
								AddImpact(P.Pos - N * R, 1, FMath::Clamp(-Vn * 1.1f, 0.15f, 1.f));
							}
						}
					}
				}
			}

			// ---- the four screws --------------------------------------------------
			for (const FVector2f& S : Screws)
			{
				const FVector2f V = P.Pos - S;
				const float Dist = V.Size();
				if (Dist < ScrewR + R && Dist > 1e-5f)
				{
					const FVector2f Ns = V / Dist;
					P.Pos = S + Ns * (ScrewR + R);
					const float Vn = FVector2f::DotProduct(P.Vel, Ns);
					if (Vn < 0.f)
					{
						P.Vel -= Ns * ((P.Kind == Petal ? 1.f : 1.4f) * Vn);
						if (P.Kind != Petal) { AddImpact(S, 1, 0.5f); }
					}
				}
			}

			// ---- the lower edge of the picture: the sill between the painting and the room
			if (!P.bSillDone && P.Vel.Y > 0.f && P.Pos.X > 0.f && P.Pos.X < Aspect)
			{
				const int32 Bin = BinOf(P.Pos.X);
				const float Top = SillY - SillPile[Bin];
				if (PrevY + R < SillY + 0.012f && P.Pos.Y + R >= Top)
				{
					if (P.bPassSill || P.Kind == Fruit)
					{
						P.bSillDone = true;
						if (P.Kind == Petal)
						{
							P.Vel.Y *= 0.2f;
							AddImpact(FVector2f(P.Pos.X, SillY), 0, 0.3f);
						}
						else
						{
							// it knocks on the edge once and tips over it
							P.Pos.Y = Top - R;
							P.Vel.Y *= -(P.Kind == Seed ? 0.42f : 0.30f);
							P.Vel.X += Rand.FRandRange(-0.06f, 0.06f);
							AddImpact(FVector2f(P.Pos.X, SillY), 1, FMath::Clamp(FMath::Abs(P.Vel.Y) * 2.2f, 0.25f, 1.f));
							if (P.Kind == Fruit) { WantSound(int32(P.Seed * 3.99f), 0.26f); }
						}
					}
					else if (P.Kind == Petal || FMath::Abs(P.Vel.Y) < 0.22f)
					{
						Land(P, OnSill, Bin, Top);
						return;
					}
					else
					{
						P.Pos.Y = Top - R;
						P.Vel.Y *= -0.40f;
						P.Vel.X *= 0.8f;
						AddImpact(FVector2f(P.Pos.X, SillY), 1, 0.5f);
					}
				}
			}

			// ---- the lower edge of the mounting board: a real ledge ------------------
			if (!P.bBoardDone && P.Vel.Y > 0.f && P.Pos.X > BoardX0 && P.Pos.X < BoardX1)
			{
				const int32 Bin = BinOf(P.Pos.X);
				const float Top = BoardY1 - BoardPile[Bin];
				if (PrevY + R < BoardY1 + 0.012f && P.Pos.Y + R >= Top)
				{
					if (P.Kind == Petal)
					{
						// a few slip over the edge and go on down the wall
						if (P.Seed > 0.86f)
						{
							P.bBoardDone = true;
							P.Vel.Y *= 0.3f;
							AddImpact(FVector2f(P.Pos.X, BoardY1), 0, 0.3f);
						}
						else
						{
							Land(P, OnBoard, Bin, Top);
							return;
						}
					}
					else if (P.Kind == Seed)
					{
						if (FMath::Abs(P.Vel.Y) < 0.20f)
						{
							Land(P, OnBoard, Bin, Top);
							return;
						}
						P.Pos.Y = Top - R;
						P.Vel.Y *= -0.42f;
						P.Vel.X *= 0.85f;
						AddImpact(FVector2f(P.Pos.X, BoardY1), 1, FMath::Clamp(FMath::Abs(P.Vel.Y) * 2.f, 0.2f, 1.f));
					}
					else
					{
						P.Pos.Y = BoardY1 - R;
						AddImpact(FVector2f(P.Pos.X, BoardY1), 1, FMath::Clamp(FMath::Abs(P.Vel.Y) * 1.6f, 0.3f, 1.f));
						if (FMath::Abs(P.Vel.Y) < 0.16f)
						{
							P.State = Rolling;
							P.Vel.Y = 0.f;
							if (FMath::Abs(P.Vel.X) < 0.07f) { P.Vel.X = (P.Seed > 0.5f ? 1.f : -1.f) * 0.11f; }
						}
						else
						{
							P.Vel.Y *= -0.36f;
							WantSound(int32(P.Seed * 3.99f), 0.22f);
						}
					}
				}
			}

			if (P.Pos.Y > 1.78f || P.Pos.X < -1.05f || P.Pos.X > 2.3f || P.Pos.Y < -0.8f)
			{
				Kill(P);
			}
		}

		void Land(FParticle& P, ERest Where, int32 Bin, float Top)
		{
			float* Pile = (Where == OnSill) ? SillPile : BoardPile;
			// it slides to the lower neighbour if the heap is steep there
			if (Bin > 0 && Pile[Bin - 1] < Pile[Bin] - 0.006f && (Bin >= PileBins - 1 || Pile[Bin - 1] <= Pile[Bin + 1])) { --Bin; }
			else if (Bin < PileBins - 1 && Pile[Bin + 1] < Pile[Bin] - 0.006f) { ++Bin; }
			const float Thick = (P.Kind == Petal) ? 0.0032f : P.Size * 1.2f;
			P.State = Resting;
			P.Rest = Where;
			P.PileBin = Bin;
			P.PileAdd = FMath::Min(Thick, FMath::Max(0.f, 0.05f - Pile[Bin]));
			const float Ledge = (Where == OnSill) ? SillY : BoardY1;
			P.Pos.Y = Ledge - Pile[Bin] - ((P.Kind == Petal) ? 0.0028f : P.Size);
			Pile[Bin] += P.PileAdd;
			if (Bin > 0) { Pile[Bin - 1] += P.PileAdd * 0.5f; }
			if (Bin < PileBins - 1) { Pile[Bin + 1] += P.PileAdd * 0.5f; }
			P.Vel = FVector2f::ZeroVector;
			P.Angle = Rand.FRandRange(-0.28f, 0.28f);
			P.Phase = 1.5708f + Rand.FRandRange(-0.5f, 0.5f); // lying nearly flat, seen edge-on
			P.Timer = 1e6f;
			AddImpact(FVector2f(P.Pos.X, Ledge), P.Kind == Petal ? 0 : 1, P.Kind == Petal ? 0.5f : 0.35f);
			if (P.bLeaving) { P.Life = FMath::Min(P.Life, 9.f); }
		}

		void StepRolling(FParticle& P, float Dt)
		{
			// a fruit rolling along the lower edge of the board
			P.Pos.X += P.Vel.X * Dt;
			P.Angle += P.Vel.X / FMath::Max(P.Size, 0.004f) * Dt;
			P.Vel.X *= FMath::Exp(-Dt * 0.55f);
			for (const FVector2f& S : Screws)
			{
				if (FMath::Abs(P.Pos.X - S.X) < ScrewR + P.Size && FMath::Abs(P.Pos.Y - S.Y) < ScrewR + P.Size && (S.X - P.Pos.X) * P.Vel.X > 0.f)
				{
					P.Vel.X *= -0.5f;
					AddImpact(S, 1, 0.4f);
				}
			}
			if (P.Pos.X < BoardX0 - P.Size * 0.3f || P.Pos.X > BoardX1 + P.Size * 0.3f)
			{
				P.State = Falling;
				P.bBoardDone = true;
				P.Spin = P.Vel.X / FMath::Max(P.Size, 0.004f);
			}
			else if (FMath::Abs(P.Vel.X) < 0.012f)
			{
				P.State = Resting;
				P.Rest = OnBoard;
				P.Timer = 1e6f;
			}
		}

		void StepResting(FParticle& P, float Dt, float Air)
		{
			if (P.Rest == OnThing)
			{
				// it lies on a painted shoulder for a moment, then slides off along the outline
				P.Timer -= Dt;
				if (P.Timer <= 0.f)
				{
					const FVector2f Tangent = P.Vel;
					P.State = Falling;
					P.Rest = OnNothing;
					P.Vel = Tangent * 0.09f + FVector2f(0.f, 0.02f);
					P.Pos += Tangent * 0.004f;
					P.Age = 0.f;
					return;
				}
			}
			// a strong breath lifts what lies loose
			const float Blow = FMath::Abs(Air) - 0.30f;
			if (P.Kind == Petal && Blow > 0.f && Rand.FRand() < Blow * Dt * 3.5f)
			{
				Release(P);
				P.State = Falling;
				P.Vel = FVector2f(Air * Rand.FRandRange(0.5f, 0.9f), -Rand.FRandRange(0.18f, 0.42f));
				P.bSillDone = P.Pos.Y > SillY - 0.02f;
				P.bPassSill = true;
				P.Age = 0.5f;
			}
		}

		void StepOrbit(FParticle& P, float Dt)
		{
			// The wreath: a rounded rectangle on the white board, half way between picture and edge.
			P.Theta += P.LaneSpeed * (1.f + 0.6f * Pulse) * Dt;
			const float S = 1.f + P.Lane + 0.07f * Pulse;
			const float Cs = FMath::Cos(P.Theta), Sn = FMath::Sin(P.Theta);
			const FVector2f Target(
				Centre.X + 0.795f * S * FMath::Sign(Cs) * FMath::Sqrt(FMath::Abs(Cs)),
				Centre.Y + 0.690f * S * FMath::Sign(Sn) * FMath::Sqrt(FMath::Abs(Sn)));
			FVector2f Want = (Target - P.Pos) * 3.2f;
			const float Speed = Want.Size();
			if (Speed > 1.1f) { Want *= 1.1f / Speed; }
			P.Vel += (Want - P.Vel) * FMath::Min(1.f, 5.f * Dt);
			P.Pos += P.Vel * Dt;
			P.Phase += P.Rate * 0.7f * Dt;
			if (P.Kind == Petal)
			{
				P.Angle = FMath::Atan2(P.Vel.Y, P.Vel.X) + 0.5f * FMath::Sin(P.Phase);
			}
			else
			{
				P.Angle += 2.f * Dt;
			}
		}

		void StepReturning(FParticle& P, float Dt)
		{
			const FVector2f To = P.Home - P.Pos;
			const float Dist = To.Size();
			if (Dist < 0.014f)
			{
				AddImpact(P.Home, 3, P.Kind == Petal ? 0.6f : 0.9f);
				Kill(P);
				return;
			}
			FVector2f Want = To * 2.6f;
			const float Speed = Want.Size();
			if (Speed > 0.85f) { Want *= 0.85f / Speed; }
			if (Speed < 0.16f) { Want *= 0.16f / FMath::Max(Speed, 1e-4f); }
			P.Vel += (Want - P.Vel) * FMath::Min(1.f, 4.f * Dt);
			P.Pos += P.Vel * Dt;
			P.Phase += P.Rate * Dt;
			P.Angle = (P.Kind == Petal) ? FMath::Atan2(P.Vel.Y, P.Vel.X) + 0.6f * FMath::Sin(P.Phase) : P.Angle + 3.f * Dt;
		}

	private:
		FParticle Particles[MaxParticles];
		FImpact Impacts[MaxImpacts];
		float SillPile[PileBins];
		float BoardPile[PileBins];
		TArray<FPending> Pending;
		FRandomStream Rand;
		float Clock = 0.f;
		float LastShowT = -1.f;
		float Wind = 0.f;
		float GustWind = 0.f;
		float GustSign = 1.f;
		float Fill3[3] = { 0.f, 0.f, 0.f };
		float Wreath = 0.f;
		float Pulse = 0.f;
		float NextIdlePetal = 2.5f;
		float LastSoundClock = -10.f;
		float SoundVolume = 0.f;
		int32 SoundNote = -1;
		int32 ImpactCursor = 0;
		int32 FruitCount = 0;
	};
}

FHarmonySim* CreateHarmonyStillSim()
{
	return new HarmonyStillImpl::FStillSim();
}
