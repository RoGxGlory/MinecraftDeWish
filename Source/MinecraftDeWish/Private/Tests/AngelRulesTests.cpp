#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AI/WeepingAngelRules.h"
#include "MobTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAngelObservationRulesTest,
	"MinecraftDeWish.Angel.ObservationRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAngelObservationRulesTest::RunTest(const FString& Parameters)
{
	const FVector Observer = FVector::ZeroVector;
	const FVector Forward = FVector::ForwardVector;
	const FVector Target = FVector(500.0f, 0.0f, 0.0f);

	TestTrue(TEXT("target in front and in range is observed"),
		AngelRules::IsWithinObservationCone(Observer, Forward, Target, 55.0f, 2500.0f));
	TestFalse(TEXT("target behind the observer is not observed"),
		AngelRules::IsWithinObservationCone(Observer, Forward, FVector(-500.0f, 0.0f, 0.0f), 55.0f, 2500.0f));
	TestFalse(TEXT("target outside the half-angle is not observed"),
		AngelRules::IsWithinObservationCone(Observer, Forward, FVector(500.0f, 700.0f, 0.0f), 45.0f, 2500.0f));
	TestFalse(TEXT("target beyond range is not observed"),
		AngelRules::IsWithinObservationCone(Observer, Forward, FVector(3000.0f, 0.0f, 0.0f), 55.0f, 2500.0f));

	TestFalse(TEXT("latch is not active before its duration"),
		AngelRules::IsObservationLatched(0.10f, 0.15f));
	TestTrue(TEXT("latch is active at its duration"),
		AngelRules::IsObservationLatched(0.15f, 0.15f));

	TestTrue(TEXT("a dark unobserved Angel can move"),
		AngelRules::CanMove(true, false));
	TestFalse(TEXT("an observed Angel cannot move"),
		AngelRules::CanMove(true, true));
	TestFalse(TEXT("a lit Angel cannot move even unobserved"),
		AngelRules::CanMove(false, false));

	TestEqual(TEXT("three walls reduce a loudness of 12 by 12"),
		AngelRules::EffectiveNoiseRadius(12, 3, 4), 0);
	TestEqual(TEXT("one wall reduces a loudness of 12 to 8"),
		AngelRules::EffectiveNoiseRadius(12, 1, 4), 8);

	TestTrue(TEXT("contact at 150 units kills"),
		AngelRules::IsContactKill(150.0f, 150.0f));
	TestFalse(TEXT("contact beyond 150 units is not a kill"),
		AngelRules::IsContactKill(151.0f, 150.0f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FAngelDefinitionTest,
	"MinecraftDeWish.Angel.Definition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAngelDefinitionTest::RunTest(const FString& Parameters)
{
	const FMobDefinition Angel = FMobDefinition::GetDefaultDefinition(EMobType::WeepingAngel);
	TestEqual(TEXT("Angel has a dedicated mob type"), Angel.MobType, EMobType::WeepingAngel);
	TestTrue(TEXT("Angel uses custom behavior"), Angel.bUseCustomBehavior);
	TestTrue(TEXT("Angel is invulnerable before the Source dies"), Angel.bInvulnerable);
	TestTrue(TEXT("Angel kills on contact"), Angel.bInstantKillOnContact);
	TestFalse(TEXT("Angel does not burn in sunlight"), Angel.bBurnsInSunlight);
	TestEqual(TEXT("Angel does not drop XP"), Angel.XPDrop, 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
