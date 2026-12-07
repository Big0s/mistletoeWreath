#if WITH_DEV_AUTOMATION_TESTS

#include "Foliage/MWHarvestLedger.h"
#include "Misc/AutomationTest.h"

namespace
{
	/** Owns the three fields the ledger views, mirroring the SaveGame fields on the subsystem. */
	struct FLedgerFixture
	{
		TSet<uint64> Keys;
		EMWFicsmasSeasonState State = EMWFicsmasSeasonState::Unknown;
		int32 SeasonId = 0;

		FMWHarvestLedger Ledger() { return FMWHarvestLedger(Keys, State, SeasonId); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWSeasonTransitionsTest,
	"MistletoeWreath.Subsystems.MistletoeSpawn.SeasonTransitions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWSeasonTransitionsTest::RunTest(const FString& Parameters)
{
	// Season id = start year of the season (FICSMAS spans New Year).
	TestEqual(TEXT("Dec 2026 -> 2026"), FMWHarvestLedger::ComputeSeasonId(FDateTime(2026, 12, 20)), 2026);
	TestEqual(TEXT("Jan 2027 -> 2026"), FMWHarvestLedger::ComputeSeasonId(FDateTime(2027, 1, 2)), 2026);
	TestEqual(TEXT("Jul 2027 -> 2027"), FMWHarvestLedger::ComputeSeasonId(FDateTime(2027, 7, 1)), 2027);
	TestEqual(TEXT("Jun 2027 -> 2026"), FMWHarvestLedger::ComputeSeasonId(FDateTime(2027, 6, 30)), 2026);

	struct FCase
	{
		EMWFicsmasSeasonState Previous;
		int32 PreviousId;
		bool bActiveNow;
		int32 CurrentId;
		EMWFicsmasSeasonState Expected;
		int32 ExpectedId;
		bool bExpectedReset;
	};

	using S = EMWFicsmasSeasonState;
	const FCase Cases[] = {
		{ S::Unknown, 0, true, 2026, S::Active, 2026, false },
		{ S::Unknown, 0, false, 2026, S::Inactive, 0, false },
		{ S::Inactive, 0, true, 2026, S::Active, 2026, true },
		{ S::Inactive, 2025, true, 2026, S::Active, 2026, true },
		{ S::Active, 2026, true, 2026, S::Active, 2026, false },
		{ S::Active, 2025, true, 2026, S::Active, 2026, true },
		{ S::Active, 0, true, 2026, S::Active, 2026, false },
		{ S::Active, 2026, false, 2026, S::Inactive, 2026, false },
		{ S::Inactive, 2026, false, 2026, S::Inactive, 2026, false },
	};

	for (const FCase& Case : Cases)
	{
		const FMWFicsmasSeasonTransition Result = FMWHarvestLedger::EvaluateTransition(
			Case.Previous, Case.PreviousId, Case.bActiveNow, Case.CurrentId);
		const FString Label = FString::Printf(
			TEXT("Previous=%d(%d), ActiveNow=%d(%d)"),
			static_cast<int32>(Case.Previous), Case.PreviousId, Case.bActiveNow ? 1 : 0, Case.CurrentId);
		TestEqual(*(Label + TEXT(" -> NewState")), Result.NewState, Case.Expected);
		TestEqual(*(Label + TEXT(" -> NewSeasonId")), Result.NewSeasonId, Case.ExpectedId);
		TestEqual(*(Label + TEXT(" -> reset")), Result.bResetHarvestedSlots, Case.bExpectedReset);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMWSeasonResetFlowTest,
	"MistletoeWreath.Subsystems.MistletoeSpawn.SeasonResetFlow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMWSeasonResetFlowTest::RunTest(const FString& Parameters)
{
	FLedgerFixture Fixture;
	FMWHarvestLedger Ledger = Fixture.Ledger();

	TestEqual(TEXT("Default season state is Unknown"), Ledger.GetSeasonState(), EMWFicsmasSeasonState::Unknown);
	TestEqual(TEXT("Default season id is 0"), Ledger.GetSeasonId(), 0);

	// Unknown -> Active keeps collected slots (mod added during a running FICSMAS) and adopts the season id.
	Ledger.MarkCollected(0x1u, 0);
	Ledger.MarkCollected(0x2u, 1);
	TestFalse(TEXT("Unknown -> Active does not report a reset"), Ledger.ObserveSeason(true, 2026));
	TestEqual(TEXT("Unknown -> Active keeps slots"), Ledger.Num(), 2);
	TestEqual(TEXT("State is Active"), Ledger.GetSeasonState(), EMWFicsmasSeasonState::Active);
	TestEqual(TEXT("Season id adopted"), Ledger.GetSeasonId(), 2026);

	// Active -> Active in the same season (restart) keeps slots.
	TestFalse(TEXT("Same season does not report a reset"), Ledger.ObserveSeason(true, 2026));
	TestEqual(TEXT("Same season keeps slots"), Ledger.Num(), 2);

	// Active -> Active in a new season (never restarted off-season) resets.
	TestTrue(TEXT("New season while Active reports a reset"), Ledger.ObserveSeason(true, 2027));
	TestEqual(TEXT("New season while Active resets slots"), Ledger.Num(), 0);
	TestEqual(TEXT("Season id updated"), Ledger.GetSeasonId(), 2027);

	// Active -> Inactive keeps slots; Inactive -> Active resets them exactly once.
	Ledger.MarkCollected(0x3u, 0);
	TestFalse(TEXT("Active -> Inactive does not report a reset"), Ledger.ObserveSeason(false, 2027));
	TestEqual(TEXT("State is Inactive"), Ledger.GetSeasonState(), EMWFicsmasSeasonState::Inactive);
	TestEqual(TEXT("Active -> Inactive keeps slots"), Ledger.Num(), 1);
	TestTrue(TEXT("Collected slot is reported"), Ledger.IsCollected(0x3u, 0));
	TestFalse(TEXT("Other slot of the same tree is not reported"), Ledger.IsCollected(0x3u, 1));

	TestTrue(TEXT("Inactive -> Active reports a reset"), Ledger.ObserveSeason(true, 2027));
	TestEqual(TEXT("Inactive -> Active resets slots"), Ledger.Num(), 0);
	Ledger.MarkCollected(0x4u, 0);
	TestFalse(TEXT("Second observation in the same season does not reset again"), Ledger.ObserveSeason(true, 2027));
	TestEqual(TEXT("Second observation keeps slots"), Ledger.Num(), 1);

	// A second view over the same fields sees the same data (the ledger owns nothing).
	FMWHarvestLedger OtherView = Fixture.Ledger();
	TestTrue(TEXT("Another view sees the collected slot"), OtherView.IsCollected(0x4u, 0));
	TestEqual(TEXT("Another view sees the season state"), OtherView.GetSeasonState(), EMWFicsmasSeasonState::Active);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
