#pragma once

#include "CoreMinimal.h"

/** Typed memories used by native mob decisions. */
enum class EMobMemoryType : uint8
{
	TargetActor = 0,
	LastSeenLocation,
	WanderLocation,
	HurtSource,
	HomeLocation
};

/**
 * Expiring memory store. Actor memories hold a weak reference; location memories hold a value.
 * Time is supplied by the caller so the bank is deterministic and unit-testable.
 */
class MINECRAFTDEWISH_API FMobMemoryBank
{
public:
	void SetActor(EMobMemoryType Type, AActor* Actor, double NowSeconds, double DurationSeconds);
	void SetLocation(EMobMemoryType Type, const FVector& Location, double NowSeconds, double DurationSeconds);
	void SetTarget(AActor* Actor, const FVector& Location, double NowSeconds, double DurationSeconds);

	AActor* GetActor(EMobMemoryType Type, double NowSeconds) const;
	bool GetLocation(EMobMemoryType Type, double NowSeconds, FVector& OutLocation) const;
	bool Has(EMobMemoryType Type, double NowSeconds) const;

	void Clear(EMobMemoryType Type);
	void ClearExpired(double NowSeconds);
	void Reset();

	int32 Num() const { return Memories.Num(); }

private:
	struct FEntry
	{
		TWeakObjectPtr<AActor> Actor;
		FVector Location = FVector::ZeroVector;
		double ExpirySeconds = 0.0;
		bool bHasActor = false;
		bool bHasLocation = false;
	};

	TMap<EMobMemoryType, FEntry> Memories;
};
