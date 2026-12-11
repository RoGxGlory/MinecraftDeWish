#include "World/ChunkSimulationDomains.h"

void FChunkTicketManager::Reset()
{
	Tickets.Reset();
	DomainsByChunk.Reset();
}

void FChunkTicketManager::SetTicket(const FChunkTicket& Ticket)
{
	if (Ticket.Domains == EChunkDomainFlags::None)
	{
		RemoveTicket(Ticket.Source, Ticket.OwnerId);
		return;
	}

	Tickets.Add(MakeTicketKey(Ticket.Source, Ticket.OwnerId), Ticket);
	Rebuild();
}

void FChunkTicketManager::RemoveTicket(const EChunkTicketSource Source, const uint64 OwnerId)
{
	if (Tickets.Remove(MakeTicketKey(Source, OwnerId)) > 0)
	{
		Rebuild();
	}
}

void FChunkTicketManager::ClearSource(const EChunkTicketSource Source)
{
	const uint64 SourceMask = static_cast<uint64>(Source) << 56;
	bool bRemoved = false;
	for (auto It = Tickets.CreateIterator(); It; ++It)
	{
		if ((It.Key() & 0xFF00000000000000ull) == SourceMask)
		{
			It.RemoveCurrent();
			bRemoved = true;
		}
	}

	if (bRemoved)
	{
		Rebuild();
	}
}

EChunkDomainFlags FChunkTicketManager::GetDomains(const FChunkCoord& Coord) const
{
	const EChunkDomainFlags* Found = DomainsByChunk.Find(Coord);
	return Found ? *Found : EChunkDomainFlags::None;
}

bool FChunkTicketManager::HasDomain(const FChunkCoord& Coord, const EChunkDomainFlags Domain) const
{
	return EnumHasAnyFlags(GetDomains(Coord), Domain);
}

bool FChunkTicketManager::IsEntityTicking(const FChunkCoord& Coord) const
{
	return HasDomain(Coord, EChunkDomainFlags::EntityTicking);
}

bool FChunkTicketManager::IsBlockTicking(const FChunkCoord& Coord) const
{
	return HasDomain(Coord, EChunkDomainFlags::BlockTicking);
}

int32 FChunkTicketManager::GetChunkCountWithDomain(const EChunkDomainFlags Domain) const
{
	int32 Count = 0;
	for (const TPair<FChunkCoord, EChunkDomainFlags>& Pair : DomainsByChunk)
	{
		Count += EnumHasAnyFlags(Pair.Value, Domain) ? 1 : 0;
	}
	return Count;
}

void FChunkTicketManager::Rebuild()
{
	DomainsByChunk.Reset();
	for (const TPair<uint64, FChunkTicket>& Pair : Tickets)
	{
		const FChunkTicket& Ticket = Pair.Value;
		const int32 Radius = FMath::Max(Ticket.RadiusChunks, 0);
		const int32 RadiusSquared = Radius * Radius;
		for (int32 Dx = -Radius; Dx <= Radius; ++Dx)
		{
			for (int32 Dy = -Radius; Dy <= Radius; ++Dy)
			{
				if (Dx * Dx + Dy * Dy > RadiusSquared)
				{
					continue;
				}

				const FChunkCoord Coord(Ticket.Center.X + Dx, Ticket.Center.Y + Dy);
				EChunkDomainFlags& Flags = DomainsByChunk.FindOrAdd(Coord);
				Flags |= Ticket.Domains;
			}
		}
	}
}
