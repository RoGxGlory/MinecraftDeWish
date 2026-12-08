#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "CharacterAttributeSet.generated.h"

struct FGameplayEffectModCallbackData;

/**
 * Shared GAS attributes for the player and every enemy.
 *
 * Health is the authoritative life value. Stamina and Armor are first-class stats even before
 * every consumer uses them, so future abilities, damage mitigation, and HUD bindings do not need
 * a second stat model. Damage and Healing are meta attributes consumed by gameplay effects.
 */
UCLASS()
class MINECRAFTDEWISH_API UCharacterAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UCharacterAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	/** Initialize base and current values from the owning actor's definition. */
	void InitializeAttributes(
		float InMaxHealth,
		float InMaxStamina,
		float InArmor,
		float InAttackPower,
		float InMoveSpeed);

	/**
	 * Minecraft armor mitigation with zero toughness.
	 * reduction = min(20, max(armor / 5, armor - damage / 2)); result = damage * (1 - reduction / 25).
	 * Armor is clamped to [0, 20] (one armor bar = 1 point).
	 */
	static float ComputeDamageAfterArmor(float DamageAmount, float ArmorValue);

	/** Current life. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "Attributes|Vitals")
	FGameplayAttributeData Health;
	ATTRIBUTE_ACCESSORS_BASIC(UCharacterAttributeSet, Health);

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxHealth, Category = "Attributes|Vitals")
	FGameplayAttributeData MaxHealth;
	ATTRIBUTE_ACCESSORS_BASIC(UCharacterAttributeSet, MaxHealth);

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Stamina, Category = "Attributes|Vitals")
	FGameplayAttributeData Stamina;
	ATTRIBUTE_ACCESSORS_BASIC(UCharacterAttributeSet, Stamina);

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxStamina, Category = "Attributes|Vitals")
	FGameplayAttributeData MaxStamina;
	ATTRIBUTE_ACCESSORS_BASIC(UCharacterAttributeSet, MaxStamina);

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Armor, Category = "Attributes|Combat")
	FGameplayAttributeData Armor;
	ATTRIBUTE_ACCESSORS_BASIC(UCharacterAttributeSet, Armor);

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_AttackPower, Category = "Attributes|Combat")
	FGameplayAttributeData AttackPower;
	ATTRIBUTE_ACCESSORS_BASIC(UCharacterAttributeSet, AttackPower);

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MoveSpeed, Category = "Attributes|Movement")
	FGameplayAttributeData MoveSpeed;
	ATTRIBUTE_ACCESSORS_BASIC(UCharacterAttributeSet, MoveSpeed);

	/** Meta attribute consumed by instant damage effects. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Meta")
	FGameplayAttributeData Damage;
	ATTRIBUTE_ACCESSORS_BASIC(UCharacterAttributeSet, Damage);

	/** Meta attribute consumed by instant healing effects. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Meta")
	FGameplayAttributeData Healing;
	ATTRIBUTE_ACCESSORS_BASIC(UCharacterAttributeSet, Healing);

	/** Meta attribute consumed by poison ticks; poison cannot reduce health below 1. */
	UPROPERTY(BlueprintReadOnly, Category = "Attributes|Meta")
	FGameplayAttributeData Poison;
	ATTRIBUTE_ACCESSORS_BASIC(UCharacterAttributeSet, Poison);

protected:
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldHealth);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldMaxHealth);

	UFUNCTION()
	void OnRep_Stamina(const FGameplayAttributeData& OldStamina);

	UFUNCTION()
	void OnRep_MaxStamina(const FGameplayAttributeData& OldMaxStamina);

	UFUNCTION()
	void OnRep_Armor(const FGameplayAttributeData& OldArmor);

	UFUNCTION()
	void OnRep_AttackPower(const FGameplayAttributeData& OldAttackPower);

	UFUNCTION()
	void OnRep_MoveSpeed(const FGameplayAttributeData& OldMoveSpeed);
};
