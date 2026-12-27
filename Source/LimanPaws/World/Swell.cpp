#include "World/Swell.h"

namespace LimanSwell
{
	struct FWave
	{
		double Way;    // degrees from inland towards +Y
		double Length; // cm
		double High;   // cm
		double Sharp;  // 0 is a sine, 1 as sharp as it can be
	};
	constexpr FWave Waves[] = { { 8, 2100, 15.0, 0.80 }, { -24, 1250, 11.0, 0.80 }, { 37, 760, 7.5, 0.82 }, { -52, 440, 4.6, 0.82 }, { 71, 270, 2.8, 0.80 }, { -14, 175, 1.7, 0.75 } };
	constexpr double Near = 0.48, Far = 1.05, Top = 42.0;

	/** Where boats lie, and which way they point: around them the sea is calm. */
	constexpr double Boats[][3] = { { -1870, -4300, 82 }, { -1890, -2400, 96 }, { -2400, -585, 4 }, { -3600, -1615, -3 }, { -1870, 2700, 88 } };

	double Saturate(double Value)
	{
		return FMath::Clamp(Value, 0.0, 1.0);
	}
}

FVector LimanSwell::Move(const FVector2D& Still, double Time)
{
	const double X = Still.X, Y = Still.Y;
	const double Cell = 36.0 + 0.075 * FMath::Max3(-6500.0 - X, FMath::Abs(Y) - 6600.0, 0.0); // cm between the corners of the drawn sea
	double Calm = 1.0;
	for (const double (&Boat)[3] : Boats)
	{
		const FVector2D From = FVector2D(X - Boat[0], Y - Boat[1]).GetRotated(-Boat[2]);
		Calm = FMath::Min(Calm, FMath::SmoothStep(0.80, 2.1, FVector2D(From.X / 400.0, From.Y / 165.0).Size()));
	}
	const double Rise = FMath::Lerp(Near, Far, Saturate((-1700.0 - X) / 9000.0)) * FMath::Lerp(0.13, 1.0, Calm);

	FVector Moved = FVector::ZeroVector;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Waves); ++Index)
	{
		const FWave& Wave = Waves[Index];
		const double Phase = 1.7 * Index, K = UE_DOUBLE_TWO_PI / Wave.Length, Speed = FMath::Sqrt(981.0 * K);
		const double DX = FMath::Cos(FMath::DegreesToRadians(Wave.Way)), DY = FMath::Sin(FMath::DegreesToRadians(Wave.Way));
		const double Groups = 4.3 + 0.37 * Index, Aside = K / (3.4 + 0.29 * Index), Bend = K / (5.2 - 0.31 * Index);
		const double Group = 1.0 + 0.62 * FMath::Sin((DX * X + DY * Y) * K / Groups - Speed / Groups * 0.5 * Time + Phase)
			+ 0.42 * FMath::Sin((-DY * X + DX * Y) * Aside + 0.11 * Time + Phase * 2.3);
		const double Bent = ((-DY * 0.8 + DX * 0.6) * X + (DX * 0.8 + DY * 0.6) * Y) * Bend + 0.07 * Time + Phase * 1.4;
		const double Run = K * (DX * X + DY * Y) - Speed * Time + 0.9 * FMath::Sin(Bent);
		const double High = Wave.High * Rise * Saturate(2.0 - Cell * 6.0 / Wave.Length) * FMath::Max(Group, 0.1);
		const double Along = FMath::Cos(Run) * Wave.Sharp / UE_ARRAY_COUNT(Waves) / K * Saturate(High / Wave.High);
		Moved += FVector(DX * Along, DY * Along, High * FMath::Sin(Run));
	}
	if (Moved.Z > Top)
	{
		Moved.Z = Top + (Moved.Z - Top) * 0.3;
	}
	return Moved;
}

float LimanSwell::HeightAt(const FVector2D& Place, double Time)
{
	// Waves also push water sideways: look for the water that has ended up here.
	FVector2D Still = Place;
	for (int32 Turn = 0; Turn < 2; ++Turn)
	{
		Still = Place - FVector2D(Move(Still, Time));
	}
	return Move(Still, Time).Z;
}
