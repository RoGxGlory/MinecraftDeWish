#include "Navigation/VoxelPathfinder.h"

#include "Algo/Reverse.h"
#include "VoxelDataTypes.h"

namespace
{
	constexpr float CardinalCost = 1.0f;
	constexpr float DiagonalCost = 1.41421356f;
	constexpr float StepUpCost = 0.5f;
	constexpr float DropCost = 0.2f;
	constexpr float CostEpsilon = 1.0e-4f;

	struct FOpenNode
	{
		FIntVector Position = FIntVector::ZeroValue;
		float F = 0.0f;
	};

	struct FOpenPredicate
	{
		bool operator()(const FOpenNode& A, const FOpenNode& B) const
		{
			return A.F < B.F;
		}
	};

	struct FRecord
	{
		float G = TNumericLimits<float>::Max();
		float F = TNumericLimits<float>::Max();
		FIntVector Parent = FIntVector::ZeroValue;
		bool bClosed = false;
	};

	float Heuristic(const FIntVector& From, const FIntVector& To)
	{
		const float Dx = static_cast<float>(To.X - From.X);
		const float Dy = static_cast<float>(To.Y - From.Y);
		return FMath::Sqrt(Dx * Dx + Dy * Dy) + FMath::Abs(To.Z - From.Z) * 0.5f;
	}

	int32 Manhattan3D(const FIntVector& A, const FIntVector& B)
	{
		return FMath::Abs(A.X - B.X) + FMath::Abs(A.Y - B.Y) + FMath::Abs(A.Z - B.Z);
	}

	bool IsAir(FVoxelPathfinder::FBlockQuery Query, const int32 X, const int32 Y, const int32 Z)
	{
		uint8 BlockID = 0;
		return Query(X, Y, Z, BlockID) && BlockID == 0;
	}

	bool FindFloor(
		const int32 X,
		const int32 Y,
		const int32 CurrentFloorZ,
		const FVoxelPathRequest& Request,
		FVoxelPathfinder::FBlockQuery Query,
		int32& OutFloorZ)
	{
		const int32 Highest = CurrentFloorZ + FMath::Max(Request.MaxStepHeight, 0);
		const int32 Lowest = CurrentFloorZ - FMath::Max(Request.MaxFallDistance, 0);
		for (int32 Z = Highest; Z >= Lowest; --Z)
		{
			uint8 BlockID = 0;
			if (!Query(X, Y, Z, BlockID))
			{
				// Above the world, or an unloaded column. Keep scanning downward; an unloaded
				// column simply fails every probe and is rejected below.
				continue;
			}
			if (!FVoxelPathfinder::IsWalkableFloor(BlockID))
			{
				continue;
			}
			if (FVoxelPathfinder::HasHeadroom(X, Y, Z, Query))
			{
				OutFloorZ = Z;
				return true;
			}
		}
		return false;
	}

	bool HasDiagonalClearance(
		const FIntVector& From,
		const int32 Dx,
		const int32 Dy,
		FVoxelPathfinder::FBlockQuery Query)
	{
		// Prevent cutting through the corner of a wall.
		return IsAir(Query, From.X + Dx, From.Y, From.Z + 1)
			&& IsAir(Query, From.X + Dx, From.Y, From.Z + 2)
			&& IsAir(Query, From.X, From.Y + Dy, From.Z + 1)
			&& IsAir(Query, From.X, From.Y + Dy, From.Z + 2);
	}
}

bool FVoxelPathfinder::IsWalkableFloor(const uint8 BlockID)
{
	switch (static_cast<EBlockType>(BlockID))
	{
	case EBlockType::Air:
	case EBlockType::Leaves:
	case EBlockType::Torch:
	case EBlockType::Fence:
	case EBlockType::Fence_Door:
	case EBlockType::Door:
	case EBlockType::Water:
		return false;
	default:
		return true;
	}
}

bool FVoxelPathfinder::HasHeadroom(
	const int32 X,
	const int32 Y,
	const int32 FloorZ,
	const FBlockQuery Query)
{
	return IsAir(Query, X, Y, FloorZ + 1) && IsAir(Query, X, Y, FloorZ + 2);
}

FVoxelPathResult FVoxelPathfinder::FindPath(
	const FVoxelPathRequest& Request,
	const FBlockQuery Query)
{
	FVoxelPathResult Result;
	uint8 StartBlock = 0;
	if (!Query(Request.Start.X, Request.Start.Y, Request.Start.Z, StartBlock)
		|| !IsWalkableFloor(StartBlock)
		|| !HasHeadroom(Request.Start.X, Request.Start.Y, Request.Start.Z, Query))
	{
		return Result;
	}

	Result.Nodes.Add(Request.Start);
	if (Request.Start == Request.Target)
	{
		Result.bReachedTarget = true;
		return Result;
	}

	TMap<FIntVector, FRecord> Records;
	TArray<FOpenNode> OpenSet;
	OpenSet.Reserve(FMath::Max(Request.MaxVisitedNodes / 2, 16));

	FRecord& StartRecord = Records.FindOrAdd(Request.Start);
	StartRecord.G = 0.0f;
	StartRecord.F = Heuristic(Request.Start, Request.Target);
	StartRecord.Parent = Request.Start;
	OpenSet.HeapPush({Request.Start, StartRecord.F}, FOpenPredicate());

	FIntVector BestNode = Request.Start;
	int32 BestDistance = Manhattan3D(Request.Start, Request.Target);
	const int32 MaxVisited = FMath::Max(Request.MaxVisitedNodes, 1);
	const int32 MaxRadius = FMath::Max(Request.MaxSearchRadius, 1);
	const int32 ReachRange = FMath::Max(Request.TargetReachRange, 0);

	static constexpr int32 Directions[8][2] = {
		{1, 0}, {-1, 0}, {0, 1}, {0, -1},
		{1, 1}, {1, -1}, {-1, 1}, {-1, -1}
	};

	while (!OpenSet.IsEmpty() && Result.VisitedNodes < MaxVisited)
	{
		FOpenNode Current;
		OpenSet.HeapPop(Current, FOpenPredicate(), EAllowShrinking::No);

		FRecord* CurrentRecord = Records.Find(Current.Position);
		if (!CurrentRecord
			|| CurrentRecord->bClosed
			|| Current.F > CurrentRecord->F + CostEpsilon)
		{
			continue;
		}

		CurrentRecord->bClosed = true;
		++Result.VisitedNodes;
		const float CurrentG = CurrentRecord->G;

		const int32 Distance = Manhattan3D(Current.Position, Request.Target);
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			BestNode = Current.Position;
		}
		if (Distance <= ReachRange)
		{
			BestNode = Current.Position;
			Result.bReachedTarget = true;
			break;
		}

		if (CurrentG >= static_cast<float>(Request.MaxPathCost))
		{
			continue;
		}

		for (int32 DirectionIndex = 0; DirectionIndex < 8; ++DirectionIndex)
		{
			const int32 Dx = Directions[DirectionIndex][0];
			const int32 Dy = Directions[DirectionIndex][1];
			const bool bDiagonal = Dx != 0 && Dy != 0;
			if (bDiagonal && !HasDiagonalClearance(Current.Position, Dx, Dy, Query))
			{
				continue;
			}

			const int32 NextX = Current.Position.X + Dx;
			const int32 NextY = Current.Position.Y + Dy;
			if (FMath::Abs(NextX - Request.Start.X) > MaxRadius
				|| FMath::Abs(NextY - Request.Start.Y) > MaxRadius)
			{
				continue;
			}

			int32 NextFloorZ = 0;
			if (!FindFloor(NextX, NextY, Current.Position.Z, Request, Query, NextFloorZ))
			{
				continue;
			}

			const FIntVector NextPosition(NextX, NextY, NextFloorZ);
			FRecord* NextRecord = Records.Find(NextPosition);
			if (NextRecord && NextRecord->bClosed)
			{
				continue;
			}

			float StepCost = bDiagonal ? DiagonalCost : CardinalCost;
			if (NextFloorZ > Current.Position.Z)
			{
				StepCost += StepUpCost;
			}
			else if (NextFloorZ < Current.Position.Z)
			{
				StepCost += DropCost;
			}

			const float TentativeG = CurrentG + StepCost;
			if (TentativeG > static_cast<float>(Request.MaxPathCost))
			{
				continue;
			}

			if (!NextRecord)
			{
				NextRecord = &Records.Add(NextPosition);
			}
			if (TentativeG + CostEpsilon >= NextRecord->G)
			{
				continue;
			}

			NextRecord->G = TentativeG;
			NextRecord->F = TentativeG + Heuristic(NextPosition, Request.Target);
			NextRecord->Parent = Current.Position;
			OpenSet.HeapPush({NextPosition, NextRecord->F}, FOpenPredicate());
		}
	}

	Result.bPartial = !Result.bReachedTarget;

	TArray<FIntVector> ReversedPath;
	FIntVector Node = BestNode;
	ReversedPath.Add(Node);
	int32 SafetyCounter = 0;
	while (Node != Request.Start && SafetyCounter++ < Request.MaxPathCost + 8)
	{
		const FRecord* Record = Records.Find(Node);
		if (!Record)
		{
			break;
		}
		Node = Record->Parent;
		ReversedPath.Add(Node);
	}

	Algo::Reverse(ReversedPath);
	Result.Nodes = MoveTemp(ReversedPath);
	return Result;
}
