// The "Tide" version: sound as real waves.
//
// A ripple tank the shape of the wall, solved on the CPU (the plain 2D wave equation on a
// grid, 200 cells per painting height). The painted things are slower glass set into the
// tank, so waves bend into them, ring inside them and throw reflections; the edge of the
// picture and the edge of the mounting board are ridges that send part of every wave back,
// which is what lets standing figures build up inside the frame. Every note of the score
// drives the tank where the thing that plays it is painted, at a frequency that keeps the
// music's own ratios, so a chord in tune settles into a still figure and the open fifth at
// the end freezes.

#include "HarmonySim.h"
#include "HarmonyFieldData.h"
#include "HarmonyScoreData.h"

namespace HarmonyTideImpl
{
	const int32 GridW = 650, GridH = 500;
	const float Dx = 0.005f;
	const float X0 = -1.0f, Y0 = -0.75f;
	const int32 PicI0 = 200, PicJ0 = 150; // the printed image is cells [200,450) x [150,350)
	const float Aspect = 1.25f;
	const float BoardX0 = -0.214f * Aspect, BoardX1 = 1.203f * Aspect, BoardY0 = -0.254f, BoardY1 = 1.286f;
	const float StepDt = 1.f / 180.f;
	const float BaseHz = 2.8f;
	const float TwoPi = 6.2831853f;

	// just intonation above D: chords in tune are whole-number ratios, and only those stand still
	const float Just[12] = { 1.f, 16.f / 15.f, 9.f / 8.f, 6.f / 5.f, 5.f / 4.f, 4.f / 3.f, 45.f / 32.f, 3.f / 2.f, 8.f / 5.f, 5.f / 3.f, 9.f / 5.f, 15.f / 8.f };

	enum EEmitter : int32 { EmitCello = 0, EmitBowl, EmitCup, EmitPlate, EmitVase, EmitFigure, EmitFlowers, EmitFrame, EmitPoint };

	struct FVoice
	{
		int32 Emitter = EmitPoint;
		int32 Cell = 0;
		float Start = 0.f, Dur = 0.f, Freq = 1.f, Amp = 0.f, Attack = 0.05f, Release = 0.3f;
		bool bPulse = false;
	};

	class FTideSim final : public FHarmonySim
	{
	public:
		FTideSim()
		{
			const int32 N = GridW * GridH;
			U.SetNumZeroed(N);
			Prev.SetNumZeroed(N);
			Env.SetNumZeroed(N);
			Wake.SetNumZeroed(N);
			Coef.SetNumZeroed(N);
			Keep.SetNumZeroed(N);
			BuildMedium();
			Reset();
		}

		virtual void Reset() override
		{
			FMemory::Memzero(U.GetData(), U.Num() * sizeof(float));
			FMemory::Memzero(Prev.GetData(), Prev.Num() * sizeof(float));
			FMemory::Memzero(Env.GetData(), Env.Num() * sizeof(float));
			FMemory::Memzero(Wake.GetData(), Wake.Num() * sizeof(float));
			Voices.Reset();
			Rand.Initialize(4099);
			SimT = 0.f;
			LastShowT = -1.f;
			Level = 0.f;
			NextIdleDrop = 1.5f;
			StepCount = 0;
		}

		virtual float StepSeconds() const override { return StepDt; }
		virtual int32 TexWidth() const override { return GridW; }
		virtual int32 TexHeight() const override { return GridH; }

		virtual void Audience(int32 Spot, float Strength) override
		{
			AddPoint(FruitCell(SpotFruit(Spot)), 0.26f, 1.1f * (0.45f + Strength));
		}

		virtual FVector4f Aux(int32 Index) const override
		{
			if (Index == 0) { return FVector4f(Level, 0.f, 0.f, SimT); }
			return FVector4f(0.f, 0.f, 0.f, 0.f);
		}

		virtual void Fill(TArray<FLinearColor>& Out) const override
		{
			const int32 N = GridW * GridH;
			Out.SetNumUninitialized(N);
			const float* Up = U.GetData();
			const float* Ep = Env.GetData();
			const float* Wp = Wake.GetData();
			FLinearColor* O = Out.GetData();
			for (int32 i = 0; i < N; ++i)
			{
				O[i].R = Up[i];
				O[i].G = FMath::Sqrt(Ep[i]);
				O[i].B = FMath::Sqrt(Wp[i]);
				O[i].A = 1.f;
			}
		}

		virtual void Step(float ShowT, int32 HoldSpot, float HoldCharge) override
		{
			const float Dt = StepDt;
			SimT += Dt;
			++StepCount;
			const bool bShow = ShowT >= 0.f;
			if (bShow)
			{
				float PrevT = LastShowT;
				if (PrevT < 0.f || ShowT < PrevT)
				{
					Voices.Reset();
					PrevT = -0.001f;
				}
				EmitScore(PrevT, ShowT);
			}
			else if (SimT >= NextIdleDrop)
			{
				// asleep: now and then one drop falls on a fruit
				NextIdleDrop = SimT + Rand.FRandRange(4.5f, 8.f);
				AddPoint(FruitCell(Rand.RandRange(0, HmScore::FRUIT_COUNT - 1)), 0.30f, 0.55f);
			}
			LastShowT = ShowT;

			// the held breath before the last act, and the end: the water is made to lie still
			float Extra = bShow ? 0.f : 0.35f;
			if (bShow)
			{
				Extra += 3.2f * FMath::SmoothStep(HmScore::ACT_HARMONY - 1.8f, HmScore::ACT_HARMONY - 1.0f, ShowT) * (ShowT < HmScore::ACT_HARMONY ? 1.f : 0.f);
				Extra += 1.6f * FMath::SmoothStep(71.5f, 75.5f, ShowT);
			}

			// ---- the wave equation -------------------------------------------------
			const float ExtraKeep = Extra * Dt;
			const float EnvA = Dt / 0.42f;
			const float WakeUp = Dt / 0.10f, WakeDown = Dt / 2.4f;
			float* RESTRICT Up = U.GetData();
			float* RESTRICT Pp = Prev.GetData();
			const float* RESTRICT Kp = Coef.GetData();
			const float* RESTRICT Dp = Keep.GetData();
			float* RESTRICT Ep = Env.GetData();
			float* RESTRICT Wp = Wake.GetData();
			for (int32 j = 1; j < GridH - 1; ++j)
			{
				const int32 Row = j * GridW;
				for (int32 i = 1; i < GridW - 1; ++i)
				{
					const int32 c = Row + i;
					const float u = Up[c];
					const float Lap = Up[c - 1] + Up[c + 1] + Up[c - GridW] + Up[c + GridW] - 4.f * u;
					// the new value is written over the one from two steps ago
					const float n = u + (Dp[c] - ExtraKeep) * (u - Pp[c]) + Kp[c] * Lap;
					Pp[c] = n;
					const float e = Ep[c] + (n * n - Ep[c]) * EnvA;
					Ep[c] = e;
					const float d = e - Wp[c];
					Wp[c] += d * (d > 0.f ? WakeUp : WakeDown);
				}
			}
			Swap(U, Prev);

			// ---- what is sounding --------------------------------------------------
			float* Now = U.GetData();
			for (int32 v = Voices.Num() - 1; v >= 0; --v)
			{
				const FVoice& V = Voices[v];
				const float D = SimT - V.Start;
				if (D < 0.f)
				{
					continue;
				}
				float A;
				if (V.bPulse)
				{
					if (D >= V.Dur) { Voices.RemoveAtSwap(v, EAllowShrinking::No); continue; }
					const float S = FMath::Sin(PI * D / V.Dur);
					A = V.Amp * FMath::Sin(TwoPi * D / V.Dur) * S * S;
				}
				else
				{
					if (D >= V.Dur + V.Release) { Voices.RemoveAtSwap(v, EAllowShrinking::No); continue; }
					const float Gate = FMath::SmoothStep(0.f, V.Attack, D) * (1.f - FMath::SmoothStep(V.Dur, V.Dur + V.Release, D));
					A = V.Amp * Gate * FMath::Sin(TwoPi * V.Freq * D);
				}
				Drive(Now, V.Emitter, V.Cell, A);
			}
			if (bShow && HoldCharge > 0.01f)
			{
				// Space held down: the chosen fruit hums, louder the longer it is held
				Drive(Now, EmitPoint, FruitCell(SpotFruit(HoldSpot)), 0.55f * HoldCharge * FMath::Sin(TwoPi * BaseHz * 1.5f * SimT));
			}

			if (StepCount % 30 == 0)
			{
				double Sum = 0.0;
				for (int32 j = PicJ0; j < PicJ0 + GHarmonyGridH; j += 4)
				{
					const float* Row = Env.GetData() + j * GridW + PicI0;
					for (int32 i = 0; i < GHarmonyGridW; i += 4) { Sum += Row[i]; }
				}
				const float Rms = FMath::Sqrt(float(Sum / double((GHarmonyGridW / 4) * (GHarmonyGridH / 4))));
				Level += (Rms - Level) * 0.35f;
			}
		}

	private:
		static int32 SpotFruit(int32 Spot)
		{
			return int32(HmScore::PLUCK_SPOT[FMath::Clamp(Spot, 0, HmScore::PLUCK_SPOT_COUNT - 1)][0] + 0.5f);
		}

		static int32 CellAt(float Qx, float Qy)
		{
			const int32 I = FMath::Clamp(FMath::FloorToInt32((Qx - X0) / Dx), 4, GridW - 5);
			const int32 J = FMath::Clamp(FMath::FloorToInt32((Qy - Y0) / Dx), 4, GridH - 5);
			return J * GridW + I;
		}

		static int32 FruitCell(int32 Fruit)
		{
			Fruit = FMath::Clamp(Fruit, 0, HmScore::FRUIT_COUNT - 1);
			return CellAt(HmScore::FRUIT[Fruit][0] * Aspect, HmScore::FRUIT[Fruit][1]);
		}

		void BuildMedium()
		{
			TArray<float> Speed;
			Speed.SetNumZeroed(GridW * GridH);
			TArray<uint8> Zone; // 0 wall, 1 board, 2 picture
			Zone.SetNumZeroed(GridW * GridH);
			for (int32 j = 0; j < GridH; ++j)
			{
				for (int32 i = 0; i < GridW; ++i)
				{
					const float X = X0 + (float(i) + 0.5f) * Dx, Y = Y0 + (float(j) + 0.5f) * Dx;
					const bool bPic = i >= PicI0 && i < PicI0 + GHarmonyGridW && j >= PicJ0 && j < PicJ0 + GHarmonyGridH;
					const bool bBoard = X > BoardX0 && X < BoardX1 && Y > BoardY0 && Y < BoardY1;
					float C = 0.30f;
					if (bBoard) { C = 0.40f; }
					if (bPic)
					{
						const uint8 Bits = GHarmonyThingBits[(j - PicJ0) * GHarmonyGridW + (i - PicI0)];
						C = (Bits & 0x3F) ? 0.26f : ((Bits & 0x40) ? 0.38f : 0.50f);
					}
					Speed[j * GridW + i] = C;
					Zone[j * GridW + i] = bPic ? 2 : (bBoard ? 1 : 0);
				}
			}
			// ridges: the first cells outside the picture, and outside the board
			TArray<float> Ridge = Speed;
			for (int32 j = 2; j < GridH - 2; ++j)
			{
				for (int32 i = 2; i < GridW - 2; ++i)
				{
					const int32 c = j * GridW + i;
					const uint8 Z = Zone[c];
					auto Higher = [&](int32 o) { return Zone[c + o] > Z; };
					if (Higher(-1) || Higher(1) || Higher(-GridW) || Higher(GridW))
					{
						Ridge[c] = (Z == 1) ? 0.18f : 0.15f;
					}
				}
			}
			// a light blur: the grid should not see staircases
			for (int32 j = 1; j < GridH - 1; ++j)
			{
				for (int32 i = 1; i < GridW - 1; ++i)
				{
					const int32 c = j * GridW + i;
					const float C = (Ridge[c] * 4.f + Ridge[c - 1] + Ridge[c + 1] + Ridge[c - GridW] + Ridge[c + GridW]) / 8.f;
					Coef[c] = FMath::Square(C * StepDt / Dx);

					const float X = X0 + (float(i) + 0.5f) * Dx, Y = Y0 + (float(j) + 0.5f) * Dx;
					float Gamma = 0.10f;
					if (Zone[c] == 1) { Gamma = 0.24f; }
					if (Zone[c] == 0)
					{
						const float Ox = FMath::Max3(BoardX0 - X, X - BoardX1, 0.f), Oy = FMath::Max3(BoardY0 - Y, Y - BoardY1, 0.f);
						const float Out = FMath::Sqrt(Ox * Ox + Oy * Oy);
						Gamma = 0.55f + 3.0f * Out;
					}
					const int32 Edge = FMath::Min(FMath::Min(i, GridW - 1 - i), FMath::Min(j, GridH - 1 - j));
					if (Edge < 16)
					{
						Gamma += 9.f * FMath::Square(1.f - float(Edge) / 16.f);
					}
					Keep[c] = 1.f - Gamma * StepDt;
				}
			}

			// where each thing touches the water: the cells along its outline
			for (int32 t = 0; t < 7; ++t)
			{
				const uint8 Bit = uint8(1 << t);
				for (int32 j = 1; j < GHarmonyGridH - 1; ++j)
				{
					for (int32 i = 1; i < GHarmonyGridW - 1; ++i)
					{
						const int32 g = j * GHarmonyGridW + i;
						if ((GHarmonyThingBits[g] & Bit) && (!(GHarmonyThingBits[g - 1] & Bit) || !(GHarmonyThingBits[g + 1] & Bit)
							|| !(GHarmonyThingBits[g - GHarmonyGridW] & Bit) || !(GHarmonyThingBits[g + GHarmonyGridW] & Bit)))
						{
							Rims[t].Add((j + PicJ0) * GridW + i + PicI0);
						}
					}
				}
			}
			for (int32 i = 2; i < GHarmonyGridW - 2; ++i)
			{
				Rims[EmitFrame].Add((PicJ0 + 2) * GridW + PicI0 + i);
				Rims[EmitFrame].Add((PicJ0 + GHarmonyGridH - 3) * GridW + PicI0 + i);
			}
			for (int32 j = 3; j < GHarmonyGridH - 3; ++j)
			{
				Rims[EmitFrame].Add((PicJ0 + j) * GridW + PicI0 + 2);
				Rims[EmitFrame].Add((PicJ0 + j) * GridW + PicI0 + GHarmonyGridW - 3);
			}
		}

		void Drive(float* Now, int32 Emitter, int32 Cell, float A) const
		{
			if (Emitter == EmitPoint)
			{
				// a soft dot five cells wide
				static const float Kernel[5] = { 0.14f, 0.61f, 1.f, 0.61f, 0.14f };
				for (int32 dj = -2; dj <= 2; ++dj)
				{
					for (int32 di = -2; di <= 2; ++di)
					{
						Now[Cell + dj * GridW + di] += A * 0.30f * Kernel[dj + 2] * Kernel[di + 2];
					}
				}
				return;
			}
			const TArray<int32>& Rim = Rims[Emitter];
			const float S = A * 0.055f;
			for (const int32 c : Rim)
			{
				Now[c] += S;
			}
		}

		void AddPoint(int32 Cell, float Dur, float Amp)
		{
			FVoice V;
			V.Emitter = EmitPoint;
			V.Cell = Cell;
			V.Start = SimT;
			V.Dur = Dur;
			V.Amp = Amp;
			V.bPulse = true;
			Voices.Add(V);
		}

		void AddTone(int32 Emitter, float Freq, float Dur, float Amp, float Attack, float Release, float Delay = 0.f)
		{
			FVoice V;
			V.Emitter = Emitter;
			V.Start = SimT + Delay;
			V.Dur = Dur;
			V.Freq = Freq;
			V.Amp = Amp;
			V.Attack = Attack;
			V.Release = Release;
			Voices.Add(V);
		}

		static float JustHz(float SemisAboveD, float ShowT)
		{
			const int32 Pc = ((FMath::RoundToInt32(SemisAboveD) % 12) + 12) % 12;
			// in the C major bar the G is a fifth above C, not a fourth above D
			if (Pc == 5 && ShowT >= 59.f && ShowT < 63.f) { return 27.f / 20.f; }
			return Just[Pc];
		}

		static bool Crossed(float From, float To, float At) { return From < At && At <= To; }

		void EmitScore(float From, float Now)
		{
			using namespace HmScore;
			const bool bHarmony = Now >= ACT_HARMONY && Now < ACT_AFTERGLOW;
			for (int32 i = 0; i < BOW_COUNT; ++i)
			{
				const float* B = BOW[i];
				if (!Crossed(From, Now, B[0]))
				{
					continue;
				}
				const int32 Kind = int32(BOW_INFO[i][0] + 0.5f);
				const float Ratio = JustHz(12.f * BOW_INFO[i][1] - 2.f, B[0]);
				if (Kind == 0)
				{
					AddTone(EmitCello, BaseHz * Ratio, B[1], 0.42f * B[3], 0.9f, 1.4f);
				}
				else if (Kind == 1)
				{
					AddTone(EmitCello, BaseHz * Ratio, B[1], 0.95f * B[3], 0.3f, 0.8f);
				}
				else
				{
					// the bass is the frame itself humming, an octave down: long slow swells
					AddTone(EmitFrame, BaseHz * 0.5f * Ratio, B[1], 0.30f * B[3], 0.6f, 0.9f);
				}
			}
			for (int32 i = 0; i < CHIME_COUNT; ++i)
			{
				const float* C = CHIME[i];
				if (Crossed(From, Now, C[0]))
				{
					const int32 Vessel = FMath::Clamp(int32(C[1] + 0.5f), 0, 3);
					AddTone(EmitBowl + Vessel, BaseHz * JustHz(12.f * C[3], C[0]), 0.35f, 1.5f * C[2], 0.02f, 1.3f);
				}
			}
			for (int32 i = 0; i < FRUIT_NOTE_COUNT; ++i)
			{
				const float* F = FRUIT_NOTE[i];
				if (Crossed(From, Now, F[0]))
				{
					AddPoint(FruitCell(int32(F[1] + 0.5f)), 0.22f, (bHarmony ? 0.42f : 0.85f) * F[2]);
				}
			}
			for (int32 i = 0; i < BELL_COUNT; ++i)
			{
				const float* Bl = BELL[i];
				if (Crossed(From, Now, Bl[0]))
				{
					const int32 Idx = FMath::Clamp(int32(Bl[1] + 0.5f), 0, BLOSSOM_COUNT - 1);
					AddPoint(CellAt(BLOSSOM[Idx][0] * Aspect, BLOSSOM[Idx][1]), 0.13f, (bHarmony ? 0.30f : 0.50f) * Bl[2]);
				}
			}
			for (int32 i = 0; i < STRING_PLUCK_COUNT; ++i)
			{
				const float* S = STRING_PLUCK[i];
				if (Crossed(From, Now, S[0]))
				{
					static const float Open[5] = { 9.f / 5.f, 4.f / 3.f, 1.f, 3.f / 2.f, 9.f / 8.f }; // C G D A E
					AddTone(EmitCello, BaseHz * Open[FMath::Clamp(int32(S[1] + 0.5f), 0, 4)], 0.25f, 1.1f * S[2], 0.02f, 1.8f);
				}
			}
			for (int32 i = 0; i < BOOM_COUNT; ++i)
			{
				if (Crossed(From, Now, BOOM[i][0]))
				{
					FVoice V;
					V.Emitter = EmitFrame;
					V.Start = SimT;
					V.Dur = 0.55f;
					V.Amp = 2.6f * BOOM[i][1];
					V.bPulse = true;
					Voices.Add(V);
				}
			}
			// The chords of the last act, held by the vessels, the vase and the figure, in tune.
			static const float Chords[5][3] = {
				{ 1.0f, 1.2f, 1.5f },      // D minor   10 : 12 : 15
				{ 1.6f, 1.0f, 1.2f },      // B flat     4 :  5 :  6
				{ 1.2f, 1.5f, 1.8f },      // F          4 :  5 :  6
				{ 1.8f, 1.125f, 1.35f },   // C          4 :  5 :  6
				{ 1.0f, 1.5f, 1.0f },      // the open fifth on D: nothing left to beat
			};
			for (int32 k = 0; k < 5; ++k)
			{
				const float At = ACT_HARMONY + 4.f * float(k);
				if (Crossed(From, Now, At))
				{
					const float Dur = (k == 4) ? 5.6f : 3.5f;
					const float Amp = (k == 4) ? 0.62f : 0.50f;
					AddTone(EmitBowl, BaseHz * Chords[k][0], Dur, Amp, 0.7f, 0.9f);
					AddTone(EmitVase, BaseHz * Chords[k][0], Dur, Amp, 0.7f, 0.9f);
					AddTone(EmitCup, BaseHz * Chords[k][1], Dur, Amp, 0.7f, 0.9f);
					AddTone(EmitFigure, BaseHz * Chords[k][1], Dur, Amp * 0.8f, 0.7f, 0.9f);
					AddTone(EmitPlate, BaseHz * Chords[k][2], Dur, Amp, 0.7f, 0.9f);
				}
			}
		}

	private:
		TArray<float> U, Prev, Env, Wake, Coef, Keep;
		TArray<int32> Rims[8];
		TArray<FVoice> Voices;
		FRandomStream Rand;
		float SimT = 0.f;
		float LastShowT = -1.f;
		float Level = 0.f;
		float NextIdleDrop = 1.5f;
		int32 StepCount = 0;
	};
}

FHarmonySim* CreateHarmonyTideSim()
{
	return new HarmonyTideImpl::FTideSim();
}
