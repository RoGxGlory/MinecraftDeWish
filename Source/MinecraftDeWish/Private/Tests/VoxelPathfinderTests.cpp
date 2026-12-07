#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Navigation/VoxelPathfinder.h"
#include "VoxelDataTypes.h"

namespace VoxelPathfinderTest
{
	using FBlockMap = TMap<FIntVector, uint8>;

	void AddFloor(FBlockMap& Blocks, int32 X0, int32 X1, int32 Y0, int32 Y1, int32 Z, uint8 BlockID = 4)
	{
		for (int32 X = X0; X <= X1; ++X)
		{
			for (int32 Y = Y0; Y <= Y1; ++Y)
			{
				Blocks.Add(FIntVector(X, Y, Z), BlockID);
			}
		}
	}

	void AddBox(FBlockMap& Blocks, int32 X0, int32 X1, int32 Y0, int32 Y1, int32 Z0, int32 Z1, uint8 BlockID = 4)
	{
		for (int32 X = X0; X <= X1; ++X)
		{
			for (int32 Y = Y0; Y <= Y1; ++Y)
			{
				for (int32 Z = Z0; Z <= Z1; ++Z)
				{
					Blocks.Add(FIntVector(X, Y, Z), BlockID);
				}
			}
		}
	}

	struct FBlockQueryCallable
	{
		const FBlockMap& Blocks;

		bool operator()(int32 X, int32 Y, int32 Z, uint8& OutBlockID) const
		{
			const uint8* Found = Blocks.Find(FIntVector(X, Y, Z));
			OutBlockID = Found ? *Found : static_cast<uint8>(EBlockType::Air);
			return true;
		}
	};

	FBlockQueryCallable MakeQuery(const FBlockMap& Blocks)
	{
		return FBlockQueryCallable{Blocks};
	}

	int32 DistanceToGoal(const FVoxelPathResult& Result, const FIntVector& Target)
	{
		if (Result.Nodes.IsEmpty())
		{
			return MAX_int32;
		}
		const FIntVector& Last = Result.Nodes.Last();
		return FMath::Abs(Last.X - Target.X)
			+ FMath::Abs(Last.Y - Target.Y)
			+ FMath::Abs(Last.Z - Target.Z);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FVoxelPathfinderStraightCorridorTest,
	"MinecraftDeWish.Navigation.StraightCorridor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelPathfinderStraightCorridorTest::RunTest(const FString& Parameters)
{
	VoxelPathfinderTest::FBlockMap Blocks;
	VoxelPathfinderTest::AddFloor(Blocks, 0, 8, 0, 2, 0);

	FVoxelPathRequest Request;
	Request.Start = FIntVector(0, 1, 0);
	Request.Target = FIntVector(8, 1, 0);
	const FVoxelPathResult Result = FVoxelPathfinder::FindPath(
		Request, VoxelPathfinderTest::MakeQuery(Blocks));

	TestTrue(TEXT("straight corridor reaches the target"), Result.bReachedTarget);
	TestFalse(TEXT("straight corridor is not partial"), Result.bPartial);
	TestTrue(TEXT("path starts at the start node"), !Result.Nodes.IsEmpty() && Result.Nodes[0] == Request.Start);
	TestTrue(TEXT("path ends within the target reach range"),
		VoxelPathfinderTest::DistanceToGoal(Result, Request.Target) <= Request.TargetReachRange);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FVoxelPathfinderDetourTest,
	"MinecraftDeWish.Navigation.DetoursAroundWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelPathfinderDetourTest::RunTest(const FString& Parameters)
{
	VoxelPathfinderTest::FBlockMap Blocks;
	VoxelPathfinderTest::AddFloor(Blocks, 0, 6, 0, 4, 0);
	VoxelPathfinderTest::AddBox(Blocks, 3, 3, 0, 3, 1, 2);

	FVoxelPathRequest Request;
	Request.Start = FIntVector(0, 1, 0);
	Request.Target = FIntVector(6, 1, 0);
	const FVoxelPathResult Result = FVoxelPathfinder::FindPath(
		Request, VoxelPathfinderTest::MakeQuery(Blocks));

	TestTrue(TEXT("wall detour reaches the target"), Result.bReachedTarget);
	bool bWentAround = false;
	for (const FIntVector& Node : Result.Nodes)
	{
		bWentAround |= Node.Y >= 4;
	}
	TestTrue(TEXT("path goes around the wall"), bWentAround);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FVoxelPathfinderStepUpTest,
	"MinecraftDeWish.Navigation.StepsUpOneBlock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelPathfinderStepUpTest::RunTest(const FString& Parameters)
{
	VoxelPathfinderTest::FBlockMap Blocks;
	VoxelPathfinderTest::AddFloor(Blocks, 0, 0, 0, 0, 0);
	VoxelPathfinderTest::AddFloor(Blocks, 1, 3, 0, 0, 1);

	FVoxelPathRequest Request;
	Request.Start = FIntVector(0, 0, 0);
	Request.Target = FIntVector(3, 0, 1);
	const FVoxelPathResult Result = FVoxelPathfinder::FindPath(
		Request, VoxelPathfinderTest::MakeQuery(Blocks));

	TestTrue(TEXT("one-block step-up is traversable"), Result.bReachedTarget);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FVoxelPathfinderDropLimitTest,
	"MinecraftDeWish.Navigation.RejectsExcessiveDrop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelPathfinderDropLimitTest::RunTest(const FString& Parameters)
{
	VoxelPathfinderTest::FBlockMap Blocks;
	VoxelPathfinderTest::AddFloor(Blocks, 0, 0, 0, 0, 0);
	VoxelPathfinderTest::AddFloor(Blocks, 1, 1, 0, 0, -4);

	FVoxelPathRequest Request;
	Request.Start = FIntVector(0, 0, 0);
	Request.Target = FIntVector(1, 0, -4);
	Request.MaxFallDistance = 3;
	const FVoxelPathResult Result = FVoxelPathfinder::FindPath(
		Request, VoxelPathfinderTest::MakeQuery(Blocks));

	TestFalse(TEXT("a four-block drop is not traversable"), Result.bReachedTarget);
	TestTrue(TEXT("an unreachable target returns a partial path"), Result.bPartial);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FVoxelPathfinderCornerTest,
	"MinecraftDeWish.Navigation.BlocksDiagonalCornerCut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelPathfinderCornerTest::RunTest(const FString& Parameters)
{
	VoxelPathfinderTest::FBlockMap Blocks;
	VoxelPathfinderTest::AddFloor(Blocks, 0, 1, 0, 1, 0);
	VoxelPathfinderTest::AddBox(Blocks, 1, 1, 0, 0, 1, 2);
	VoxelPathfinderTest::AddBox(Blocks, 0, 0, 1, 1, 1, 2);

	FVoxelPathRequest Request;
	Request.Start = FIntVector(0, 0, 0);
	Request.Target = FIntVector(1, 1, 0);
	const FVoxelPathResult Result = FVoxelPathfinder::FindPath(
		Request, VoxelPathfinderTest::MakeQuery(Blocks));

	TestFalse(TEXT("a blocked diagonal corner is not traversed"), Result.bReachedTarget);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FVoxelPathfinderBudgetTest,
	"MinecraftDeWish.Navigation.RespectsVisitedBudget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVoxelPathfinderBudgetTest::RunTest(const FString& Parameters)
{
	VoxelPathfinderTest::FBlockMap Blocks;
	VoxelPathfinderTest::AddFloor(Blocks, 0, 20, 0, 20, 0);

	FVoxelPathRequest Request;
	Request.Start = FIntVector(0, 0, 0);
	Request.Target = FIntVector(20, 20, 0);
	Request.MaxVisitedNodes = 16;
	const FVoxelPathResult Result = FVoxelPathfinder::FindPath(
		Request, VoxelPathfinderTest::MakeQuery(Blocks));

	TestFalse(TEXT("a small budget prevents reaching a distant target"), Result.bReachedTarget);
	TestTrue(TEXT("visited count never exceeds the budget"), Result.VisitedNodes <= Request.MaxVisitedNodes);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
