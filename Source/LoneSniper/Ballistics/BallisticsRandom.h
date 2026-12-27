#pragma once

#include "CoreMinimal.h"

namespace Ballistics
{
/** Normally distributed random number with a standard deviation of 1 (Box-Muller). */
inline double RandomNormal()
{
	const double U = 1.0 - FMath::FRand() * 0.999999;
	return FMath::Sqrt(-2.0 * FMath::Loge(U)) * FMath::Cos(2.0 * UE_DOUBLE_PI * FMath::FRand());
}
}
