#pragma once

// Engine-independent ballistics maths, so it can be unit tested without Unreal
// (see Tests/Ballistics). SI units throughout; Z is up.
//
// Point-mass model: gravity, G7 drag, wind and air density. Not modelled: spin
// drift, Coriolis and aerodynamic jump.

#include <cmath>

namespace Ballistics
{
constexpr double Pi = 3.14159265358979323846;
constexpr double Gravity = 9.80665;

struct Vec3
{
	double X = 0, Y = 0, Z = 0;
	Vec3 operator+(const Vec3& O) const { return {X + O.X, Y + O.Y, Z + O.Z}; }
	Vec3 operator-(const Vec3& O) const { return {X - O.X, Y - O.Y, Z - O.Z}; }
	Vec3 operator*(double S) const { return {X * S, Y * S, Z * S}; }
	double Dot(const Vec3& O) const { return X * O.X + Y * O.Y + Z * O.Z; }
	double Length() const { return std::sqrt(Dot(*this)); }
};

struct Projectile
{
	double MassKg = 0.01134;
	double DiameterM = 0.00782;
	double MuzzleSpeed = 792.0;
	double G7BC = 0.243; // lb/in^2, as printed by bullet makers
};

struct Environment
{
	double TemperatureC = 15.0;
	double PressureHPa = 1013.25; // station pressure, not sea-level corrected
	double Humidity = 0.0;        // 0..1
	Vec3 Wind;                    // direction the air moves

	double AirDensity() const
	{
		const double Saturation = 610.78 * std::exp(17.27 * TemperatureC / (TemperatureC + 237.3));
		const double Vapour = Humidity * Saturation;
		const double Kelvin = TemperatureC + 273.15;
		return (PressureHPa * 100.0 - Vapour) / (287.058 * Kelvin) + Vapour / (461.495 * Kelvin);
	}
	double SpeedOfSound() const { return 331.3 * std::sqrt((TemperatureC + 273.15) / 273.15); }
};

struct State
{
	Vec3 Position;
	Vec3 Velocity;
	double Time = 0;
};

/** Drag coefficient of the G7 reference projectile. */
inline double G7Drag(double Mach)
{
	static constexpr double Table[][2] = {
		{0.00, .1198}, {0.05, .1197}, {0.10, .1196}, {0.15, .1194}, {0.20, .1193}, {0.25, .1194},
		{0.30, .1194}, {0.35, .1194}, {0.40, .1193}, {0.45, .1193}, {0.50, .1194}, {0.55, .1193},
		{0.60, .1194}, {0.65, .1197}, {0.70, .1202}, {0.725, .1207}, {0.75, .1215}, {0.775, .1226},
		{0.80, .1242}, {0.825, .1266}, {0.85, .1306}, {0.875, .1368}, {0.90, .1464}, {0.925, .1660},
		{0.95, .2054}, {0.975, .2993}, {1.00, .3803}, {1.025, .4015}, {1.05, .4043}, {1.075, .4034},
		{1.10, .4014}, {1.125, .3987}, {1.15, .3955}, {1.20, .3884}, {1.25, .3810}, {1.30, .3732},
		{1.35, .3657}, {1.40, .3580}, {1.50, .3440}, {1.55, .3376}, {1.60, .3315}, {1.65, .3260},
		{1.70, .3209}, {1.75, .3160}, {1.80, .3117}, {1.85, .3078}, {1.90, .3042}, {1.95, .3010},
		{2.00, .2980}, {2.05, .2951}, {2.10, .2922}, {2.15, .2892}, {2.20, .2864}, {2.25, .2835},
		{2.30, .2807}, {2.35, .2779}, {2.40, .2752}, {2.45, .2725}, {2.50, .2697}, {2.55, .2670},
		{2.60, .2643}, {2.65, .2615}, {2.70, .2588}, {2.75, .2561}, {2.80, .2533}, {2.85, .2506},
		{2.90, .2479}, {2.95, .2451}, {3.00, .2424}, {3.10, .2368}, {3.20, .2313}, {3.30, .2258},
		{3.40, .2205}, {3.50, .2154}, {3.60, .2106}, {3.70, .2060}, {3.80, .2017}, {3.90, .1975},
		{4.00, .1935}, {4.20, .1861}, {4.40, .1793}, {4.60, .1730}, {4.80, .1672}, {5.00, .1618}};
	constexpr int Count = sizeof(Table) / sizeof(Table[0]);

	if (Mach >= Table[Count - 1][0])
	{
		return Table[Count - 1][1];
	}
	int Low = 0, High = Count - 1;
	while (High - Low > 1)
	{
		const int Mid = (Low + High) / 2;
		(Table[Mid][0] <= Mach ? Low : High) = Mid;
	}
	const double Alpha = (Mach - Table[Low][0]) / (Table[High][0] - Table[Low][0]);
	return Table[Low][1] + Alpha * (Table[High][1] - Table[Low][1]);
}

/** Per-shot constants, computed once so the integrator does not repeat them. */
struct Flight
{
	double DragScale;
	double SoundSpeed;
	Vec3 Wind;

	Flight(const Projectile& P, const Environment& E)
		: DragScale(E.AirDensity() * Pi / (8.0 * P.G7BC * 703.0696))
		, SoundSpeed(E.SpeedOfSound())
		, Wind(E.Wind)
	{
	}

	Vec3 Acceleration(const Vec3& Velocity) const
	{
		const Vec3 Air = Velocity - Wind;
		const double Speed = Air.Length();
		Vec3 A = Air * (-DragScale * G7Drag(Speed / SoundSpeed) * Speed);
		A.Z -= Gravity;
		return A;
	}

	/** One RK4 step. */
	State Step(const State& S, double Dt) const
	{
		const Vec3 V1 = S.Velocity, A1 = Acceleration(V1);
		const Vec3 V2 = S.Velocity + A1 * (Dt / 2), A2 = Acceleration(V2);
		const Vec3 V3 = S.Velocity + A2 * (Dt / 2), A3 = Acceleration(V3);
		const Vec3 V4 = S.Velocity + A3 * Dt, A4 = Acceleration(V4);
		State R;
		R.Position = S.Position + (V1 + V2 * 2 + V3 * 2 + V4) * (Dt / 6);
		R.Velocity = S.Velocity + (A1 + A2 * 2 + A3 * 2 + A4) * (Dt / 6);
		R.Time = S.Time + Dt;
		return R;
	}
};

constexpr double StepSeconds = 0.005;

/** Fires along +X from SightHeight below the sight line; false if it never gets to Range. */
inline bool StateAtRange(const Projectile& P, const Environment& E, double Elevation,
	double SightHeight, double Range, State& Out)
{
	const Flight F(P, E);
	State S;
	S.Position.Z = -SightHeight;
	S.Velocity = {P.MuzzleSpeed * std::cos(Elevation), 0, P.MuzzleSpeed * std::sin(Elevation)};
	while (S.Time < 15.0 && S.Velocity.X > 1.0)
	{
		const State Next = F.Step(S, StepSeconds);
		if (Next.Position.X >= Range)
		{
			const double Part = (Range - S.Position.X) / (Next.Position.X - S.Position.X);
			Out = F.Step(S, Part * StepSeconds);
			return true;
		}
		S = Next;
	}
	return false;
}

/** Bore angle above the sight line (radians) that puts the bullet on it at ZeroRange. */
inline bool SolveZero(const Projectile& P, const Environment& E, double SightHeight,
	double ZeroRange, double& OutElevation)
{
	double Elevation = 0;
	for (int i = 0; i < 30; ++i)
	{
		State S;
		if (!StateAtRange(P, E, Elevation, SightHeight, ZeroRange, S))
		{
			return false;
		}
		if (std::fabs(S.Position.Z) < 1e-5)
		{
			OutElevation = Elevation;
			return true;
		}
		Elevation -= std::atan(S.Position.Z / ZeroRange);
	}
	return false;
}

/**
 * Angles (radians) to add to the line of sight to hit a target at Range, allowing for
 * drop and wind. E.Wind must be relative to the line of sight: X away, Y right.
 */
inline bool SolveAim(const Projectile& P, const Environment& E, double Range, double& OutElevation, double& OutAzimuth)
{
	State S;
	if (!SolveZero(P, E, 0, Range, OutElevation) || !StateAtRange(P, E, OutElevation, 0, Range, S))
	{
		return false;
	}
	OutAzimuth = -std::atan(S.Position.Y / Range);
	return true;
}

/** Gameplay-tuned material resistance, not measured terminal ballistics data. */
struct Barrier
{
	double StrengthPa = 650e6;
	double Density = 2300;
	double RicochetAngle = 0.17;  // largest grazing angle that ricochets, radians
	double RicochetEnergy = 0.5;  // fraction of tangential energy kept
};

// Poncelet model: resisting force = area * (strength + 0.5 * Cd * density * v^2).
constexpr double NoseDrag = 0.3;

inline double Area(const Projectile& P) { return Pi * P.DiameterM * P.DiameterM / 4; }

inline double MaxPenetration(const Projectile& P, const Barrier& B, double Speed)
{
	const double Drag = 0.5 * NoseDrag * B.Density;
	return P.MassKg / (2 * Drag * Area(P)) * std::log(1 + Drag * Speed * Speed / B.StrengthPa);
}

/** Speed after passing through Thickness metres; 0 if the bullet stops inside. */
inline double ExitSpeed(const Projectile& P, const Barrier& B, double Speed, double Thickness)
{
	const double Drag = 0.5 * NoseDrag * B.Density;
	const double Ratio = B.StrengthPa / Drag;
	const double Squared =
		(Speed * Speed + Ratio) * std::exp(-2 * Drag * Area(P) * Thickness / P.MassKg) - Ratio;
	return Squared > 0 ? std::sqrt(Squared) : 0;
}

/** Normal must be unit length. Returns false if the impact is too steep to ricochet. */
inline bool Ricochet(const Vec3& Velocity, const Vec3& Normal, const Barrier& B, Vec3& Out)
{
	const double Into = -Velocity.Dot(Normal);
	const double Speed = Velocity.Length();
	if (Into <= 0 || Speed <= 0 || std::asin(std::fmin(1.0, Into / Speed)) > B.RicochetAngle)
	{
		return false;
	}
	const Vec3 Tangent = Velocity + Normal * Into;
	Out = Tangent * std::sqrt(B.RicochetEnergy) + Normal * (Into * 0.4);
	return true;
}
} // namespace Ballistics
