#include "AI/WeepingAngelRules.h"

namespace AngelRules
{
	bool IsWithinObservationCone(
		const FVector& ObserverLocation,
		const FVector& ObserverForward,
		const FVector& TargetLocation,
		const float HalfAngleDegrees,
		const float RangeUnits)
	{
		const FVector ToTarget = TargetLocation - ObserverLocation;
		const float DistanceSquared = ToTarget.SizeSquared();
		if (DistanceSquared <= UE_SMALL_NUMBER || DistanceSquared > FMath::Square(RangeUnits))
		{
			return false;
		}

		const FVector Direction = ToTarget.GetSafeNormal();
		const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(HalfAngleDegrees, 0.0f, 180.0f)));
		return FVector::DotProduct(ObserverForward.GetSafeNormal(), Direction) >= CosHalfAngle;
	}

	bool IsObservationLatched(const float ObservationSeconds, const float LatchSeconds)
	{
		return LatchSeconds <= 0.0f || ObservationSeconds >= LatchSeconds;
	}

	bool CanMove(const bool bDark, const bool bObserved)
	{
		return bDark && !bObserved;
	}

	int32 EffectiveNoiseRadius(
		const int32 Loudness,
		const int32 SolidBlocksBetween,
		const int32 WallPenalty)
	{
		return FMath::Max(0, Loudness - FMath::Max(0, SolidBlocksBetween) * FMath::Max(0, WallPenalty));
	}

	bool IsContactKill(const float DistanceUnits, const float AttackRangeUnits)
	{
		return DistanceUnits <= AttackRangeUnits;
	}
}
