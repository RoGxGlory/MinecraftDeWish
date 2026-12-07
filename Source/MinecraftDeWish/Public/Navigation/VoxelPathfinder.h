#pragma once

#include "CoreMinimal.h"

/** Bounded A* request over floor voxel nodes. */
struct MINECRAFTDEWISH_API FVoxelPathRequest
{
	FIntVector Start = FIntVector::ZeroValue;
	FIntVector Target = FIntVector::ZeroValue;
	int32 MaxVisitedNodes = 1024;
	int32 MaxPathCost = 128;
	int32 MaxSearchRadius = 64;
	int32 MaxFallDistance = 3;
	int32 MaxStepHeight = 1;
	int32 TargetReachRange = 1;
};

/** Result of a bounded voxel path search. */
struct MINECRAFTDEWISH_API FVoxelPathResult
{
	/** Floor voxel nodes in movement order, including the start node when available. */
	TArray<FIntVector> Nodes;
	bool bReachedTarget = false;
	bool bPartial = false;
	int32 VisitedNodes = 0;
};

/**
 * Pure bounded A* over a caller-supplied voxel query.
 *
 * Nodes represent the solid floor voxel a character stands on. The character occupies the two
 * air voxels above it. The query is called on the calling thread only.
 */
class MINECRAFTDEWISH_API FVoxelPathfinder
{
public:
	using FBlockQuery = TFunctionRef<bool(int32 X, int32 Y, int32 Z, uint8& OutBlockID)>;

	static FVoxelPathResult FindPath(const FVoxelPathRequest& Request, FBlockQuery Query);

	/** Floor blocks a humanoid mob may stand on. */
	static bool IsWalkableFloor(uint8 BlockID);

	/** True when the two voxels above FloorZ are air. */
	static bool HasHeadroom(int32 X, int32 Y, int32 FloorZ, FBlockQuery Query);
};
