#include "Foliage/MWHarvestLedger.h"

#include "Foliage/MWActiveMistletoeRegistry.h"

bool FMWHarvestLedger::IsCollected(uint32 TreeLocationHash, int32 SlotIndex) const
{
	return CollectedKeys.Contains(FMWActiveMistletoeRegistry::PackSlotKey(TreeLocationHash, SlotIndex));
}

void FMWHarvestLedger::MarkCollected(uint32 TreeLocationHash, int32 SlotIndex)
{
	CollectedKeys.Add(FMWActiveMistletoeRegistry::PackSlotKey(TreeLocationHash, SlotIndex));
}

bool FMWHarvestLedger::ObserveSeason(bool bActive, int32 CurrentSeasonId)
{
	const FMWFicsmasSeasonTransition Transition = EvaluateTransition(SeasonState, SeasonId, bActive, CurrentSeasonId);
	SeasonState = Transition.NewState;
	SeasonId = Transition.NewSeasonId;

	if (Transition.bResetHarvestedSlots)
	{
		CollectedKeys.Empty();
		return true;
	}
	return false;
}

int32 FMWHarvestLedger::ComputeSeasonId(const FDateTime& DateTime)
{
	return DateTime.GetMonth() >= 7 ? DateTime.GetYear() : DateTime.GetYear() - 1;
}

FMWFicsmasSeasonTransition FMWHarvestLedger::EvaluateTransition(
	EMWFicsmasSeasonState Previous,
	int32 PreviousSeasonId,
	bool bActiveNow,
	int32 CurrentSeasonId)
{
	FMWFicsmasSeasonTransition Result;
	Result.NewState = bActiveNow ? EMWFicsmasSeasonState::Active : EMWFicsmasSeasonState::Inactive;
	Result.NewSeasonId = bActiveNow ? CurrentSeasonId : PreviousSeasonId;

	if (bActiveNow)
	{
		const bool bNewSeasonWhileActive = Previous == EMWFicsmasSeasonState::Active
			&& PreviousSeasonId != 0
			&& PreviousSeasonId != CurrentSeasonId;
		Result.bResetHarvestedSlots = Previous == EMWFicsmasSeasonState::Inactive || bNewSeasonWhileActive;
	}
	return Result;
}
