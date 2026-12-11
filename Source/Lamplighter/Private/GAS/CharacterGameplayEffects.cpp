#include "GAS/CharacterGameplayEffects.h"

#include "AbilitySystemComponent.h"
#include "GAS/CharacterAttributeSet.h"
#include "NativeGameplayTags.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Data_Damage, "Data.Damage");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Data_Healing, "Data.Healing");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Data_Poison, "Data.Poison");

namespace
{
	void ConfigureInstantEffect(
		UGameplayEffect* Effect,
		const FGameplayAttribute& Attribute,
		const FGameplayTag& SetByCallerTag)
	{
		Effect->DurationPolicy = EGameplayEffectDurationType::Instant;

		FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = EGameplayModOp::Additive;

		FSetByCallerFloat SetByCaller;
		SetByCaller.DataTag = SetByCallerTag;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
	}

	void ConfigurePeriodicEffect(
		UGameplayEffect* Effect,
		const FGameplayAttribute& Attribute,
		const FGameplayTag& SetByCallerTag,
		const float DefaultDuration)
	{
		Effect->DurationPolicy = EGameplayEffectDurationType::HasDuration;
		Effect->DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(DefaultDuration));
		Effect->Period = FScalableFloat(1.0f);
		Effect->bExecutePeriodicEffectOnApplication = false;

		PRAGMA_DISABLE_DEPRECATION_WARNINGS
		Effect->StackingType = EGameplayEffectStackingType::AggregateByTarget;
		PRAGMA_ENABLE_DEPRECATION_WARNINGS
		Effect->StackLimitCount = 1;
		Effect->StackDurationRefreshPolicy = EGameplayEffectStackingDurationPolicy::RefreshOnSuccessfulApplication;
		Effect->StackPeriodResetPolicy = EGameplayEffectStackingPeriodPolicy::NeverReset;
		Effect->StackExpirationPolicy = EGameplayEffectStackingExpirationPolicy::ClearEntireStack;

		FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = EGameplayModOp::Additive;

		FSetByCallerFloat SetByCaller;
		SetByCaller.DataTag = SetByCallerTag;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
	}

	FActiveGameplayEffectHandle ApplyPeriodicEffect(
		UAbilitySystemComponent* AbilitySystem,
		const TSubclassOf<UGameplayEffect> EffectClass,
		const FGameplayTag& SetByCallerTag,
		const float DamagePerTick,
		const float DurationSeconds)
	{
		if (!AbilitySystem || DamagePerTick <= 0.0f || DurationSeconds <= 0.0f)
		{
			return FActiveGameplayEffectHandle();
		}

		FGameplayEffectContextHandle Context = AbilitySystem->MakeEffectContext();
		Context.AddInstigator(AbilitySystem->GetOwnerActor(), AbilitySystem->GetAvatarActor());

		const FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(EffectClass, 1.0f, Context);
		if (!Spec.IsValid() || !Spec.Data.IsValid())
		{
			return FActiveGameplayEffectHandle();
		}

		Spec.Data->SetSetByCallerMagnitude(SetByCallerTag, DamagePerTick);
		Spec.Data->SetDuration(DurationSeconds, false);
		return AbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data);
	}
}

UCharacterDamageEffect::UCharacterDamageEffect()
{
	ConfigureInstantEffect(this, UCharacterAttributeSet::GetDamageAttribute(), TAG_Data_Damage);
}

UCharacterHealingEffect::UCharacterHealingEffect()
{
	ConfigureInstantEffect(this, UCharacterAttributeSet::GetHealingAttribute(), TAG_Data_Healing);
}

UCharacterBurningEffect::UCharacterBurningEffect()
{
	ConfigurePeriodicEffect(
		this,
		UCharacterAttributeSet::GetDamageAttribute(),
		TAG_Data_Damage,
		4.0f);
}

UCharacterPoisoningEffect::UCharacterPoisoningEffect()
{
	ConfigurePeriodicEffect(
		this,
		UCharacterAttributeSet::GetPoisonAttribute(),
		TAG_Data_Poison,
		6.0f);
}

bool CharacterGameplayEffects::ApplyDamage(
	UAbilitySystemComponent* AbilitySystem,
	const float DamageAmount)
{
	if (!AbilitySystem || DamageAmount <= 0.0f)
	{
		return false;
	}

	FGameplayEffectContextHandle Context = AbilitySystem->MakeEffectContext();
	Context.AddInstigator(AbilitySystem->GetOwnerActor(), AbilitySystem->GetAvatarActor());

	const FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(
		UCharacterDamageEffect::StaticClass(), 1.0f, Context);
	if (!Spec.IsValid() || !Spec.Data.IsValid())
	{
		return false;
	}

	Spec.Data->SetSetByCallerMagnitude(TAG_Data_Damage, DamageAmount);
	AbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data);
	return true;
}

bool CharacterGameplayEffects::ApplyHealing(
	UAbilitySystemComponent* AbilitySystem,
	const float HealingAmount)
{
	if (!AbilitySystem || HealingAmount <= 0.0f)
	{
		return false;
	}

	FGameplayEffectContextHandle Context = AbilitySystem->MakeEffectContext();
	Context.AddInstigator(AbilitySystem->GetOwnerActor(), AbilitySystem->GetAvatarActor());

	const FGameplayEffectSpecHandle Spec = AbilitySystem->MakeOutgoingSpec(
		UCharacterHealingEffect::StaticClass(), 1.0f, Context);
	if (!Spec.IsValid() || !Spec.Data.IsValid())
	{
		return false;
	}

	Spec.Data->SetSetByCallerMagnitude(TAG_Data_Healing, HealingAmount);
	AbilitySystem->ApplyGameplayEffectSpecToSelf(*Spec.Data);
	return true;
}

FActiveGameplayEffectHandle CharacterGameplayEffects::ApplyBurning(
	UAbilitySystemComponent* AbilitySystem,
	const float DamagePerTick,
	const float DurationSeconds)
{
	return ApplyPeriodicEffect(
		AbilitySystem,
		UCharacterBurningEffect::StaticClass(),
		TAG_Data_Damage,
		DamagePerTick,
		DurationSeconds);
}

FActiveGameplayEffectHandle CharacterGameplayEffects::ApplyPoisoning(
	UAbilitySystemComponent* AbilitySystem,
	const float DamagePerTick,
	const float DurationSeconds)
{
	return ApplyPeriodicEffect(
		AbilitySystem,
		UCharacterPoisoningEffect::StaticClass(),
		TAG_Data_Poison,
		DamagePerTick,
		DurationSeconds);
}
