#pragma once

#include "CoreMinimal.h"
#include "VoxelDataTypes.h"

/** Independent chunk simulation states. A chunk can be loaded without being simulated. */
enum class EChunkDomainFlags : uint8
{
	None            = 0,
	Loaded          = 1 << 0,
	Visible         = 1 << 1,
	BlockTicking    = 1 << 2,
	EntityTicking   = 1 << 3,
	CollisionActive = 1 << 4
};
ENUM_CLASS_FLAGS(EChunkDomainFlags)

/** Why a chunk is resident. Multiple sources can contribute to one chunk. */
enum class EChunkTicketSource : uint8
{
	Player      = 0,
	POI         = 1,
	Persistence = 2,
	Spawn       = 3,
	Teleport    = 4,
	Debug       = 5
};

/** One residency request. Radius is circular in chunk coordinates. */
struct MINECRAFTDEWISH_API FChunkTicket
{
	EChunkTicketSource Source = EChunkTicketSource::Debug;
	uint64 OwnerId = 0;
	FChunkCoord Center;
	int32 RadiusChunks = 0;
	EChunkDomainFlags Domains = EChunkDomainFlags::None;
};

/**
 * Small authoritative ticket-to-domain resolver.
 *
 * Tickets are keyed by (source, owner). Rebuilding is cheap at the current chunk counts and keeps
 * the domain query a single map lookup. Entity/block simulation must ask this manager rather than
 * inferring state from Actor existence.
 */
class MINECRAFTDEWISH_API FChunkTicketManager
{
public:
	void Reset();

	/** Add or replace one ticket and rebuild the derived chunk domains. */
	void SetTicket(const FChunkTicket& Ticket);

	/** Remove one ticket, leaving every other source intact. */
	void RemoveTicket(EChunkTicketSource Source, uint64 OwnerId);

	/** Remove every ticket from one source (e.g. all player tickets before re-adding). */
	void ClearSource(EChunkTicketSource Source);

	EChunkDomainFlags GetDomains(const FChunkCoord& Coord) const;
	bool HasDomain(const FChunkCoord& Coord, EChunkDomainFlags Domain) const;
	bool IsEntityTicking(const FChunkCoord& Coord) const;
	bool IsBlockTicking(const FChunkCoord& Coord) const;

	int32 GetTicketCount() const { return Tickets.Num(); }
	int32 GetDomainChunkCount() const { return DomainsByChunk.Num(); }
	int32 GetChunkCountWithDomain(EChunkDomainFlags Domain) const;

	static uint64 MakeTicketKey(EChunkTicketSource Source, uint64 OwnerId)
	{
		return (static_cast<uint64>(Source) << 56) | (OwnerId & 0x00FFFFFFFFFFFFFFull);
	}

private:
	void Rebuild();

	TMap<uint64, FChunkTicket> Tickets;
	TMap<FChunkCoord, EChunkDomainFlags> DomainsByChunk;
};
