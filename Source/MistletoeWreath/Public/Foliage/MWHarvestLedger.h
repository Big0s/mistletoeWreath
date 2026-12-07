#pragma once

#include "CoreMinimal.h"
#include "MWHarvestLedger.generated.h"

/**
 * Persisted knowledge about whether FICSMAS was active when the subsystem last observed it.
 * Enumerator names are serialized into save games - do not rename them.
 */
UENUM()
enum class EMWFicsmasSeasonState : uint8
{
	/** Not observed yet (new mod or old save): never resets collected slots. */
	Unknown = 0,
	Inactive = 1,
	Active = 2
};

/** Result of evaluating a FICSMAS season transition. */
struct MISTLETOEWREATH_API FMWFicsmasSeasonTransition
{
	EMWFicsmasSeasonState NewState = EMWFicsmasSeasonState::Unknown;
	int32 NewSeasonId = 0;
	bool bResetHarvestedSlots = false;
};

/**
 * Pure ledger of collected (TreeLocationHash, SlotIndex) pairs together with the FICSMAS season rule,
 * with no UWorld dependency.
 *
 * Save compatibility: the three SaveGame properties (HarvestedSlotKeys, FicsmasSeasonState, FicsmasSeasonId) stay on the
 * owning actor under their original names. The ledger is a lightweight VIEW over those fields (it holds references,
 * owns no data), so the actor can create one on demand and the serialized format is untouched. The referenced fields must
 * outlive the view; do not store a ledger beyond the scope of the owner.
 */
class MISTLETOEWREATH_API FMWHarvestLedger
{
public:
	FMWHarvestLedger(TSet<uint64>& InCollectedKeys, EMWFicsmasSeasonState& InSeasonState, int32& InSeasonId)
		: CollectedKeys(InCollectedKeys)
		, SeasonState(InSeasonState)
		, SeasonId(InSeasonId)
	{
	}

	/** True if the given (TreeLocationHash, SlotIndex) has already been collected or destroyed. */
	bool IsCollected(uint32 TreeLocationHash, int32 SlotIndex) const;

	/** Records (TreeLocationHash, SlotIndex) as collected or destroyed. */
	void MarkCollected(uint32 TreeLocationHash, int32 SlotIndex);

	/** Number of collected slots. */
	int32 Num() const { return CollectedKeys.Num(); }

	EMWFicsmasSeasonState GetSeasonState() const { return SeasonState; }

	/** Start year of the last observed active season; 0 = unknown/legacy. */
	int32 GetSeasonId() const { return SeasonId; }

	/**
	 * Applies the season transition rule to the persisted state. Returns true when collected slots were reset
	 * (Inactive -> Active, or Active -> Active with a different known season id). Call only with an event state
	 * that is known to be valid.
	 */
	bool ObserveSeason(bool bActive, int32 CurrentSeasonId);

	/**
	 * Season id = the calendar year in which the FICSMAS season STARTED. FICSMAS spans New Year
	 * (December -> early January), so months July..December map to Year and January..June to Year - 1.
	 */
	static int32 ComputeSeasonId(const FDateTime& DateTime);

	/**
	 * Pure season transition rule. Resets collected slots on Inactive -> Active, and on Active -> Active when a
	 * known previous season id (non-zero) differs from the current one. Unknown -> Active and a legacy id of 0
	 * keep the slots (protects progress when the mod is added during a running FICSMAS) and just adopt the current id.
	 */
	static FMWFicsmasSeasonTransition EvaluateTransition(
		EMWFicsmasSeasonState Previous,
		int32 PreviousSeasonId,
		bool bActiveNow,
		int32 CurrentSeasonId);

private:
	TSet<uint64>& CollectedKeys;
	EMWFicsmasSeasonState& SeasonState;
	int32& SeasonId;
};
