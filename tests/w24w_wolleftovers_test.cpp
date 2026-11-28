// The WOL range's small leftovers (wave 24w, fork G). Expected values by
// hand from the disassembly:
//  - SimpleWonlineDialogControl's out-of-line constructor (0x77D1D0): the
//    base's fields (no result, not done).
//  - The fifth copy of the name's scalar deleting destructor (0x7AED20,
//    WOL::Destroy_Name): `name` answered, the string emptied, deleted
//    with bit 0.
//  - The tour announcer's busy test (0x7717F0, a jump to VoxClass::IsBusy):
//    the sound system is not started, so never busy.
// VERIFIES 0x77D1D0
// VERIFIES 0x7AED20
// VERIFIES 0x7717F0
#include "runtime/wstring.h"
#include "wol/dialogcontrols.h"
#include "wol/lists.h"
#include "wol/wdtvoices.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	SimpleWonlineDialogControl control;
	Check("control: no result, not done", control.GetResult() == 0 && !control.IsDone());
	control.End(nullptr, 7);
	Check("control: ended with 7", control.GetResult() == 7 && control.IsDone());

	Wstring stack("score");
	Check("destroy name: this answered, emptied", WOL::Destroy_Name(&stack, 0) == &stack && stack.Length() == 0);
	Wstring * const heap = new Wstring("old");
	Check("destroy name: deleted with bit 0", WOL::Destroy_Name(heap, 1) == heap);

	WorldDominationTour::Voices const voices(3);
	Check("announcer: not busy", !voices.Is_Busy());

	if (failures == 0) {
		std::printf("w24w_wolleftovers: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
