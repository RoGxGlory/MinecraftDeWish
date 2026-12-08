#pragma once

#include "ActiveGameplayEffectHandle.h"
#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "CharacterGameplayEffects.generated.h"

class UAbilitySystemComponent;

/**
 * Instant damage effect driven by the Data.Damage SetByCaller tag.
 * The effect writes into the Damage meta attribute; UCharacterAttributeSet consumes it and
 * applies the result to Health, so every damage source goes through GAS.
 */
UCLASS()
class MINECRAFTDEWISH_API UCharacterDamageEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UCharacterDamageEffect();
};

/** Instant healing effect driven by the Data.Healing SetByCaller tag. */
UCLASS()
class MINECRAFTDEWISH_API UCharacterHealingEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UCharacterHealingEffect();
};

/**
 * Periodic burning effect: 1 damage per period through the Damage meta attribute.
 * Refreshes its duration on reapplication and does not stack, so sunlight/fire refreshes are safe.
 */
UCLASS()
class MINECRAFTDEWISH_API UCharacterBurningEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UCharacterBurningEffect();
};

/**
 * Periodic poison effect: writes into the Poison meta attribute, which clamps health at 1.
 * Refreshes its duration on reapplication and keeps its tick timer, so a fast attacker cannot
 * starve the DOT by refreshing it every frame.
 */
UCLASS()
class MINECRAFTDEWISH_API UCharacterPoisoningEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UCharacterPoisoningEffect();
};

namespace CharacterGameplayEffects
{
	/** Apply an instant damage effect. Returns false when the ASC or amount is invalid. */
	MINECRAFTDEWISH_API bool ApplyDamage(UAbilitySystemComponent* AbilitySystem, float DamageAmount);

	/** Apply an instant healing effect. Returns false when the ASC or amount is invalid. */
	MINECRAFTDEWISH_API bool ApplyHealing(UAbilitySystemComponent* AbilitySystem, float HealingAmount);

	/** Apply or refresh burning. Returns the active effect handle, invalid on failure. */
	MINECRAFTDEWISH_API FActiveGameplayEffectHandle ApplyBurning(
		UAbilitySystemComponent* AbilitySystem,
		float DamagePerTick = 1.0f,
		float DurationSeconds = 4.0f);

	/** Apply or refresh poison. Returns the active effect handle, invalid on failure. */
	MINECRAFTDEWISH_API FActiveGameplayEffectHandle ApplyPoisoning(
		UAbilitySystemComponent* AbilitySystem,
		float DamagePerTick = 1.0f,
		float DurationSeconds = 6.0f);
}
