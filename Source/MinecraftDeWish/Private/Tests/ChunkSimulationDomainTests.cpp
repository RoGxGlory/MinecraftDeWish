#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "World/ChunkSimulationDomains.h"

namespace ChunkDomainTests
{
	FChunkTicket MakeTicket(
		const EChunkTicketSource Source,
		const uint64 OwnerId,
		const int32 X,
		const int32 Y,
		const int32 Radius,
		const EChunkDomainFlags Domains)
	{
		FChunkTicket Ticket;
		Ticket.Source = Source;
		Ticket.OwnerId = OwnerId;
		Ticket.Center = FChunkCoord(X, Y);
		Ticket.RadiusChunks = Radius;
		Ticket.Domains = Domains;
		return Ticket;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FChunkDomainSingleTicketTest,
	"MinecraftDeWish.World.ChunkDomains.SingleTicket",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FChunkDomainSingleTicketTest::RunTest(const FString& Parameters)
{
	FChunkTicketManager Manager;
	Manager.SetTicket(ChunkDomainTests::MakeTicket(
		EChunkTicketSource::Player,
		0,
		10,
		20,
		1,
		EChunkDomainFlags::Loaded | EChunkDomainFlags::Visible | EChunkDomainFlags::EntityTicking));

	TestTrue(TEXT("center is loaded"), Manager.HasDomain(FChunkCoord(10, 20), EChunkDomainFlags::Loaded));
	TestTrue(TEXT("center is visible"), Manager.HasDomain(FChunkCoord(10, 20), EChunkDomainFlags::Visible));
	TestTrue(TEXT("center is entity-ticking"), Manager.IsEntityTicking(FChunkCoord(10, 20)));
	TestTrue(TEXT("radius 1 includes the four axial neighbours"),
		Manager.IsEntityTicking(FChunkCoord(11, 20))
		&& Manager.IsEntityTicking(FChunkCoord(9, 20))
		&& Manager.IsEntityTicking(FChunkCoord(10, 21))
		&& Manager.IsEntityTicking(FChunkCoord(10, 19)));
	TestFalse(TEXT("radius 1 excludes the diagonal corner"),
		Manager.IsEntityTicking(FChunkCoord(11, 21)));
	TestFalse(TEXT("outside the radius is not loaded"),
		Manager.HasDomain(FChunkCoord(12, 20), EChunkDomainFlags::Loaded));
	TestEqual(TEXT("ticket count is one"), Manager.GetTicketCount(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FChunkDomainUnionAndRemovalTest,
	"MinecraftDeWish.World.ChunkDomains.UnionAndRemoval",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FChunkDomainUnionAndRemovalTest::RunTest(const FString& Parameters)
{
	FChunkTicketManager Manager;
	Manager.SetTicket(ChunkDomainTests::MakeTicket(
		EChunkTicketSource::Player, 0, 0, 0, 2, EChunkDomainFlags::Loaded | EChunkDomainFlags::Visible));
	Manager.SetTicket(ChunkDomainTests::MakeTicket(
		EChunkTicketSource::POI, 7, 0, 0, 1, EChunkDomainFlags::BlockTicking | EChunkDomainFlags::EntityTicking));

	const FChunkCoord Center(0, 0);
	TestTrue(TEXT("player contributes loaded"), Manager.HasDomain(Center, EChunkDomainFlags::Loaded));
	TestTrue(TEXT("POI contributes entity ticking"), Manager.IsEntityTicking(Center));
	TestTrue(TEXT("POI contributes block ticking"), Manager.IsBlockTicking(Center));
	TestEqual(TEXT("two tickets are stored"), Manager.GetTicketCount(), 2);

	Manager.RemoveTicket(EChunkTicketSource::POI, 7);
	TestTrue(TEXT("player remains loaded after POI removal"),
		Manager.HasDomain(Center, EChunkDomainFlags::Loaded));
	TestFalse(TEXT("POI entity ticking is gone"), Manager.IsEntityTicking(Center));
	TestFalse(TEXT("POI block ticking is gone"), Manager.IsBlockTicking(Center));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FChunkDomainClearSourceTest,
	"MinecraftDeWish.World.ChunkDomains.ClearSource",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FChunkDomainClearSourceTest::RunTest(const FString& Parameters)
{
	FChunkTicketManager Manager;
	Manager.SetTicket(ChunkDomainTests::MakeTicket(
		EChunkTicketSource::Player, 0, 0, 0, 1, EChunkDomainFlags::Loaded));
	Manager.SetTicket(ChunkDomainTests::MakeTicket(
		EChunkTicketSource::Player, 1, 0, 0, 1, EChunkDomainFlags::EntityTicking));
	Manager.SetTicket(ChunkDomainTests::MakeTicket(
		EChunkTicketSource::Persistence, 9, 5, 5, 1, EChunkDomainFlags::Loaded));

	Manager.ClearSource(EChunkTicketSource::Player);
	TestFalse(TEXT("player loaded ticket is cleared"), Manager.HasDomain(FChunkCoord(0, 0), EChunkDomainFlags::Loaded));
	TestFalse(TEXT("player entity ticket is cleared"), Manager.IsEntityTicking(FChunkCoord(0, 0)));
	TestTrue(TEXT("persistence ticket remains"), Manager.HasDomain(FChunkCoord(5, 5), EChunkDomainFlags::Loaded));
	TestEqual(TEXT("one ticket remains"), Manager.GetTicketCount(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FChunkDomainReplacementTest,
	"MinecraftDeWish.World.ChunkDomains.ReplacesExistingTicket",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FChunkDomainReplacementTest::RunTest(const FString& Parameters)
{
	FChunkTicketManager Manager;
	Manager.SetTicket(ChunkDomainTests::MakeTicket(
		EChunkTicketSource::Player, 0, 0, 0, 3, EChunkDomainFlags::Loaded));
	Manager.SetTicket(ChunkDomainTests::MakeTicket(
		EChunkTicketSource::Player, 0, 10, 10, 1, EChunkDomainFlags::Visible));

	TestFalse(TEXT("old player ticket no longer covers the origin"),
		Manager.HasDomain(FChunkCoord(0, 0), EChunkDomainFlags::Loaded));
	TestTrue(TEXT("new player ticket covers its new center"),
		Manager.HasDomain(FChunkCoord(10, 10), EChunkDomainFlags::Visible));
	TestEqual(TEXT("replacement keeps one ticket"), Manager.GetTicketCount(), 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
