#include "GAS/CharacterAttributeSet.h"

#include "GameplayEffect.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"

UCharacterAttributeSet::UCharacterAttributeSet()
{
	InitMaxHealth(20.0f);
	InitHealth(20.0f);
	InitMaxStamina(100.0f);
	InitStamina(100.0f);
	InitArmor(0.0f);
	InitAttackPower(0.0f);
	InitMoveSpeed(200.0f);
	InitDamage(0.0f);
	InitHealing(0.0f);
	InitPoison(0.0f);
}

void UCharacterAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UCharacterAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UCharacterAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UCharacterAttributeSet, Stamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UCharacterAttributeSet, MaxStamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UCharacterAttributeSet, Armor, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UCharacterAttributeSet, AttackPower, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UCharacterAttributeSet, MoveSpeed, COND_None, REPNOTIFY_Always);
}

void UCharacterAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetMaxHealthAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
	}
	else if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
	else if (Attribute == GetMaxStaminaAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetStaminaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxStamina());
	}
	else if (Attribute == GetArmorAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, 20.0f);
	}
	else if (Attribute == GetAttackPowerAttribute()
		|| Attribute == GetMoveSpeedAttribute()
		|| Attribute == GetDamageAttribute()
		|| Attribute == GetHealingAttribute()
		|| Attribute == GetPoisonAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
}

void UCharacterAttributeSet::PostAttributeChange(
	const FGameplayAttribute& Attribute,
	const float OldValue,
	const float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);

	// Lowering a maximum must not leave the current value above it.
	if (Attribute == GetMaxHealthAttribute() && GetHealth() > NewValue)
	{
		SetHealth(NewValue);
	}
	else if (Attribute == GetMaxStaminaAttribute() && GetStamina() > NewValue)
	{
		SetStamina(NewValue);
	}
}

void UCharacterAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetDamageAttribute())
	{
		const float LocalDamage = GetDamage();
		SetDamage(0.0f);
		if (LocalDamage > 0.0f)
		{
			SetHealth(FMath::Clamp(GetHealth() - LocalDamage, 0.0f, GetMaxHealth()));
		}
	}
	else if (Data.EvaluatedData.Attribute == GetHealingAttribute())
	{
		const float LocalHealing = GetHealing();
		SetHealing(0.0f);
		if (LocalHealing > 0.0f)
		{
			SetHealth(FMath::Clamp(GetHealth() + LocalHealing, 0.0f, GetMaxHealth()));
		}
	}
	else if (Data.EvaluatedData.Attribute == GetPoisonAttribute())
	{
		const float LocalPoison = GetPoison();
		SetPoison(0.0f);
		// Minecraft poison never kills: it leaves the target at half a heart.
		if (LocalPoison > 0.0f && GetHealth() > 1.0f)
		{
			SetHealth(FMath::Max(1.0f, GetHealth() - LocalPoison));
		}
	}
}

void UCharacterAttributeSet::InitializeAttributes(
	const float InMaxHealth,
	const float InMaxStamina,
	const float InArmor,
	const float InAttackPower,
	const float InMoveSpeed)
{
	InitMaxHealth(FMath::Max(1.0f, InMaxHealth));
	InitHealth(GetMaxHealth());
	InitMaxStamina(FMath::Max(0.0f, InMaxStamina));
	InitStamina(GetMaxStamina());
	InitArmor(FMath::Clamp(InArmor, 0.0f, 20.0f));
	InitAttackPower(FMath::Max(0.0f, InAttackPower));
	InitMoveSpeed(FMath::Max(0.0f, InMoveSpeed));
	InitDamage(0.0f);
	InitHealing(0.0f);
	InitPoison(0.0f);
}

float UCharacterAttributeSet::ComputeDamageAfterArmor(const float DamageAmount, const float ArmorValue)
{
	if (DamageAmount <= 0.0f)
	{
		return 0.0f;
	}

	const float ClampedArmor = FMath::Clamp(ArmorValue, 0.0f, 20.0f);
	if (ClampedArmor <= 0.0f)
	{
		return DamageAmount;
	}

	// Minecraft formula for zero armor toughness.
	const float Reduction = FMath::Min(
		20.0f,
		FMath::Max(ClampedArmor / 5.0f, ClampedArmor - DamageAmount / 2.0f));
	return DamageAmount * (1.0f - Reduction / 25.0f);
}

void UCharacterAttributeSet::OnRep_Health(const FGameplayAttributeData& OldHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UCharacterAttributeSet, Health, OldHealth);
}

void UCharacterAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldMaxHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UCharacterAttributeSet, MaxHealth, OldMaxHealth);
}

void UCharacterAttributeSet::OnRep_Stamina(const FGameplayAttributeData& OldStamina)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UCharacterAttributeSet, Stamina, OldStamina);
}

void UCharacterAttributeSet::OnRep_MaxStamina(const FGameplayAttributeData& OldMaxStamina)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UCharacterAttributeSet, MaxStamina, OldMaxStamina);
}

void UCharacterAttributeSet::OnRep_Armor(const FGameplayAttributeData& OldArmor)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UCharacterAttributeSet, Armor, OldArmor);
}

void UCharacterAttributeSet::OnRep_AttackPower(const FGameplayAttributeData& OldAttackPower)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UCharacterAttributeSet, AttackPower, OldAttackPower);
}

void UCharacterAttributeSet::OnRep_MoveSpeed(const FGameplayAttributeData& OldMoveSpeed)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UCharacterAttributeSet, MoveSpeed, OldMoveSpeed);
}
