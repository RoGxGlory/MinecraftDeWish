#pragma once

#include "CoreMinimal.h"

/**
 * Pure rules for the Weeping Angel. Kept free of UObject state so they can be unit-tested and
 * shared by the player observer and future camera observers.
 */
namespace AngelRules
{
	/** True when Target is inside the observer cone and range. Forward must be normalized. */
	MINECRAFTDEWISH_API bool IsWithinObservationCone(
		const FVector& ObserverLocation,
		const FVector& ObserverForward,
		const FVector& TargetLocation,
		float HalfAngleDegrees,
		float RangeUnits);

	/** The latch is active only after a continuous observed period. */
	MINECRAFTDEWISH_API bool IsObservationLatched(float ObservationSeconds, float LatchSeconds);

	/**
	 * Canonical movement gate.
	 *
	 * The GDD formula says (IsDark OR IsNight), but its prose and acceptance criteria require a
	 * lit room at night to freeze the Angel. Light already encodes night (moonlight is dark), so
	 * darkness AND not-observed is the implemented rule.
	 */
	MINECRAFTDEWISH_API bool CanMove(bool bDark, bool bObserved);

	/** Hearing range after solid-wall attenuation. */
	MINECRAFTDEWISH_API int32 EffectiveNoiseRadius(
		int32 Loudness,
		int32 SolidBlocksBetween,
		int32 WallPenalty);

	/** Contact is binary and measured in world units. */
	MINECRAFTDEWISH_API bool IsContactKill(float DistanceUnits, float AttackRangeUnits);
}
