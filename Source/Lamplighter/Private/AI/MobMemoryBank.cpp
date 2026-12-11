#include "AI/MobMemoryBank.h"

namespace
{
	bool IsFresh(const double ExpirySeconds, const double NowSeconds)
	{
		return ExpirySeconds > NowSeconds;
	}
}

void FMobMemoryBank::SetActor(
	const EMobMemoryType Type,
	AActor* Actor,
	const double NowSeconds,
	const double DurationSeconds)
{
	if (!Actor)
	{
		return;
	}

	FEntry& Entry = Memories.FindOrAdd(Type);
	Entry.Actor = Actor;
	Entry.bHasActor = true;
	Entry.ExpirySeconds = NowSeconds + FMath::Max(DurationSeconds, 0.0);
}

void FMobMemoryBank::SetLocation(
	const EMobMemoryType Type,
	const FVector& Location,
	const double NowSeconds,
	const double DurationSeconds)
{
	FEntry& Entry = Memories.FindOrAdd(Type);
	Entry.Location = Location;
	Entry.bHasLocation = true;
	Entry.ExpirySeconds = NowSeconds + FMath::Max(DurationSeconds, 0.0);
}

void FMobMemoryBank::SetTarget(
	AActor* Actor,
	const FVector& Location,
	const double NowSeconds,
	const double DurationSeconds)
{
	SetActor(EMobMemoryType::TargetActor, Actor, NowSeconds, DurationSeconds);
	SetLocation(EMobMemoryType::LastSeenLocation, Location, NowSeconds, DurationSeconds);
}

AActor* FMobMemoryBank::GetActor(const EMobMemoryType Type, const double NowSeconds) const
{
	const FEntry* Entry = Memories.Find(Type);
	if (!Entry || !Entry->bHasActor || !IsFresh(Entry->ExpirySeconds, NowSeconds))
	{
		return nullptr;
	}
	return Entry->Actor.Get();
}

bool FMobMemoryBank::GetLocation(
	const EMobMemoryType Type,
	const double NowSeconds,
	FVector& OutLocation) const
{
	const FEntry* Entry = Memories.Find(Type);
	if (!Entry || !Entry->bHasLocation || !IsFresh(Entry->ExpirySeconds, NowSeconds))
	{
		return false;
	}
	OutLocation = Entry->Location;
	return true;
}

bool FMobMemoryBank::Has(const EMobMemoryType Type, const double NowSeconds) const
{
	const FEntry* Entry = Memories.Find(Type);
	if (!Entry || !IsFresh(Entry->ExpirySeconds, NowSeconds))
	{
		return false;
	}
	return (Entry->bHasActor && Entry->Actor.IsValid()) || Entry->bHasLocation;
}

void FMobMemoryBank::Clear(const EMobMemoryType Type)
{
	Memories.Remove(Type);
}

void FMobMemoryBank::ClearExpired(const double NowSeconds)
{
	for (auto It = Memories.CreateIterator(); It; ++It)
	{
		const FEntry& Entry = It.Value();
		const bool bActorAlive = Entry.bHasActor && Entry.Actor.IsValid();
		if (!IsFresh(Entry.ExpirySeconds, NowSeconds)
			|| (!bActorAlive && !Entry.bHasLocation))
		{
			It.RemoveCurrent();
		}
	}
}

void FMobMemoryBank::Reset()
{
	Memories.Reset();
}
