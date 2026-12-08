#pragma once

#include "CoreMinimal.h"

class AWorldGenerator;
class UDayNightCycleSystem;

/**
 * Shared voxel light sampling used by spawning and specialized enemies.
 *
 * This is the current approximation: sky exposure plus day/night ambient, raised by a nearby
 * torch. It is not the incremental light field planned by ADR-0011, but it keeps every caller
 * on one rule until that field exists.
 */
namespace VoxelLightQuery
{
	MINECRAFTDEWISH_API bool IsExposedToSky(const AWorldGenerator* WorldGenerator, const FIntVector& Voxel);

	MINECRAFTDEWISH_API bool HasNearbyTorch(
		const AWorldGenerator* WorldGenerator,
		const FIntVector& Voxel,
		int32 RadiusBlocks = 5);

	MINECRAFTDEWISH_API int32 CalculateLightLevel(
		const AWorldGenerator* WorldGenerator,
		const UDayNightCycleSystem* DayNight,
		const FIntVector& Voxel,
		int32 TorchRadius = 5);
}
