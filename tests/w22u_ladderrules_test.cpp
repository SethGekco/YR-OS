// VERIFIES 0x7B0390
// VERIFIES 0x765380
// VERIFIES 0x766060
// The ladder rules' look-up (wave 22u): WOL::Ladder_Rules finds in the
// held campaign (0xB77F68) the first conflict whose target's key (+0x08)
// is the one asked and puts that target in the result, or nothing;
// Campaign::Find_Conflict answers the cursor there (Count when none);
// Conflict::Key is the target's key, 0 without a target. Expected values
// by hand from the disassembly.
#include "runtime/refcountptr.h"
#include "runtime/fixes.h"
#include "wol/wdt.h"

#include <cstdio>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using WorldDominationTour::Campaign;
using WorldDominationTour::Conflict;
using WorldDominationTour::ConflictTarget;

ConflictTarget * Target(int key)
{
	auto * const target = new ConflictTarget;
	target->Key = key;
	return target;
}

} // namespace

int main()
{
	// No campaign: nothing (FIX WDTLadderRulesNoCampaign; the executable
	// reads through null).
	if constexpr (Fixes::Enabled) {
		RefCountPtr none;
		Check("no campaign: nothing", WOL::Ladder_Rules(&none, 5) == &none && none.Pointer == nullptr);
	}

	ConflictTarget * const five = Target(5);
	ConflictTarget * const seven = Target(7);
	ConflictTarget * const sevenAgain = Target(7);
	rc_ptr<Conflict> items[4];
	Conflict * conflicts[4];
	for (Conflict *& conflict : conflicts) {
		conflict = new Conflict;
	}
	conflicts[0]->unknown_08.Assign(five);
	// conflicts[1] refers to nothing: key 0.
	conflicts[2]->unknown_08.Assign(seven);
	conflicts[3]->unknown_08.Assign(sevenAgain);
	for (int i = 0; i < 4; ++i) {
		items[i].Assign(conflicts[i]);
	}
	Check("key: the target's", conflicts[0]->Key() == 5 && conflicts[2]->Key() == 7);
	Check("key: no target, 0", conflicts[1]->Key() == 0);

	auto * const campaign = new Campaign;
	campaign->Conflicts.Items = items;
	campaign->Conflicts.Count = 4;
	WOL::CurrentCampaign.Assign(campaign);

	ConflictCursor const first = campaign->Find_Conflict(7);
	Check("find: the first of the key", first.Vector == &campaign->Conflicts && first.Index == 2);
	Check("find: key 0, the empty one", campaign->Find_Conflict(0).Index == 1);
	Check("find: none, past the last", campaign->Find_Conflict(9).Index == 4 && !campaign->Find_Conflict(9).IsValid());

	RefCountPtr found;
	Check("rules: the target", WOL::Ladder_Rules(&found, 7) == &found && found.Pointer == seven
		&& seven->RefCount == 2);
	RefCountPtr missing;
	Check("rules: none", WOL::Ladder_Rules(&missing, 9) == &missing && missing.Pointer == nullptr);
	// A conflict without a target matches key 0 and gives nothing.
	RefCountPtr empty;
	Check("rules: the empty conflict, nothing", WOL::Ladder_Rules(&empty, 0) == &empty && empty.Pointer == nullptr);
	found.Assign(nullptr);
	Check("rules: released", seven->RefCount == 1);

	WOL::CurrentCampaign.Assign(nullptr);
	for (rc_ptr<Conflict> & item : items) {
		item.Assign(nullptr);
	}
	if (failures == 0) {
		std::printf("w22u_ladderrules: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
