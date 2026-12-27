#include "Ballistics/BallisticsCore.h"

#include <cstdio>
#include <initializer_list>

using namespace Ballistics;

static int Failures = 0;

static void Near(const char* What, double Actual, double Expected, double Tolerance)
{
	const bool Ok = std::fabs(Actual - Expected) <= Tolerance;
	Failures += !Ok;
	std::printf("%s %-28s got %10.4f  want %10.4f +/- %.4f\n", Ok ? "ok  " : "FAIL", What, Actual, Expected, Tolerance);
}

static void True(const char* What, bool Ok)
{
	Failures += !Ok;
	std::printf("%s %s\n", Ok ? "ok  " : "FAIL", What);
}

int main()
{
	const Projectile P; // .308 175 gr, G7 BC 0.243, 792 m/s
	Environment Calm;
	Environment Windy;
	Windy.Wind = {0, 4, 0};
	const double Sight = 0.05;

	Near("air density", Calm.AirDensity(), 1.225, 0.001);
	Near("speed of sound", Calm.SpeedOfSound(), 340.3, 0.2);

	double Zero = 0;
	True("zero at 100 m solves", SolveZero(P, Calm, Sight, 100, Zero));

	// Reference: py_ballisticcalc, same load, 100 m zero, 15 C, 1013.25 hPa, dry, 4 m/s crosswind.
	struct { double Range, Height, Drift, Speed, Time; } const Reference[] = {
		{100, 0.0, 0.0206, 731.0736, 0.1314},
		{300, -0.4851, 0.2014, 617.5901, 0.4291},
		{500, -2.0119, 0.6108, 514.1763, 0.7840},
		{800, -7.3523, 1.8276, 375.3001, 1.4670},
		{1000, -14.2278, 3.1821, 315.1758, 2.0582}};
	for (const auto& R : Reference)
	{
		State S;
		std::printf("-- %.0f m\n", R.Range);
		True("reaches range", StateAtRange(P, Windy, Zero, Sight, R.Range, S));
		const double Mil = R.Range / 1000; // 0.05 mil: half a scope click
		Near("height m", S.Position.Z, R.Height, 0.05 * Mil);
		Near("drift m", S.Position.Y, R.Drift, 0.05 * Mil);
		Near("speed m/s", S.Velocity.Length(), R.Speed, 1.0);
		Near("time s", S.Time, R.Time, 0.005);
	}

	std::printf("-- zeroing\n");
	for (double Range : {50.0, 300.0, 1000.0})
	{
		double Angle = 0;
		State S;
		True("solves", SolveZero(P, Calm, Sight, Range, Angle) && StateAtRange(P, Calm, Angle, Sight, Range, S));
		Near("on sight line m", S.Position.Z, 0, 1e-4);
	}
	double Unused = 0;
	True("impossible zero is refused", !SolveZero(P, Calm, Sight, 50000, Unused));

	std::printf("-- aiming\n");
	Projectile Enemy; // 5.56 mm
	Enemy.MassKg = 0.004;
	Enemy.DiameterM = 0.0057;
	Enemy.MuzzleSpeed = 930;
	Enemy.G7BC = 0.151;
	Environment Breeze;
	Breeze.Wind = {1, 3, 0};
	for (double Range : {150.0, 320.0, 450.0})
	{
		double Up1 = 0, Right = 0;
		True("aim solves", SolveAim(Enemy, Breeze, Range, Up1, Right));
		True("aims into the wind", Right < 0);
		// Fly the solution in 3D and check that it lands on the target.
		State S;
		const double V = Enemy.MuzzleSpeed * std::cos(Up1);
		S.Velocity = {V * std::cos(Right), V * std::sin(Right), Enemy.MuzzleSpeed * std::sin(Up1)};
		const Flight F(Enemy, Breeze);
		while (S.Position.X < Range)
		{
			S = F.Step(S, 0.0001);
		}
		Near("lands at height m", S.Position.Z, 0, 0.02);
		Near("lands at side m", S.Position.Y, 0, 0.02);
		std::printf("     arrives at %.0f m/s after %.2f s\n", S.Velocity.Length(), S.Time);
	}

	std::printf("-- barriers\n");
	const Barrier Wood{60e6, 500, 0.09, 0.5};
	const double Depth = MaxPenetration(P, Wood, 792);
	Near("exit speed, zero thickness", ExitSpeed(P, Wood, 792, 0), 792, 1e-6);
	Near("exit speed, max depth", ExitSpeed(P, Wood, 792, Depth * 0.999999), 0, 2);
	True("stops past max depth", ExitSpeed(P, Wood, 792, Depth * 1.01) == 0);
	True("thicker is slower", ExitSpeed(P, Wood, 792, 0.2) < ExitSpeed(P, Wood, 792, 0.1));

	Vec3 Out;
	const Vec3 Up{0, 0, 1};
	True("shallow hit ricochets", Ricochet({500, 0, -20}, Up, Wood, Out) && Out.Z > 0);
	True("ricochet loses energy", Out.Length() < 500);
	True("steep hit does not", !Ricochet({500, 0, -300}, Up, Wood, Out));
	True("head-on hit does not", !Ricochet({0, 0, -500}, Up, Wood, Out));

	std::printf("\n%d failure(s)\n", Failures);
	return Failures != 0;
}
