// The online dialogs' controls (wave 20a, WOL pass):
// WonlineStringDialogControl's constructor (no result, not done, a null
// string), the three deleting destructors (through a DialogControl
// pointer: the string freed with the object), slot 4 (WOL::Pump, the
// pending 0x77F900, answered: its false) and the base's slots 1 to 3 kept.
// Expected values by hand from the disassembly.
// VERIFIES 0x7AC610
// VERIFIES 0x7A2E70
// VERIFIES 0x7AC5D0
// VERIFIES 0x7AC630
// VERIFIES 0x77D200
#include "runtime/pending.h"
#include "wol/dialogcontrols.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int pumps = 0;

void TestControls()
{
	Pending::Handler pump(0x77F900, []() -> bool {
		++pumps;
		return false;
	});

	auto * const text = new WonlineStringDialogControl;
	Check("string control: made", text->ResultValue == 0 && !text->Done && text->Text.Buffer == nullptr);
	text->Text.Set("lobby");
	Check("string control: pumps, never stops", !text->ShouldStop() && pumps == 1);
	OwnerDraw::DialogControl * control = text;
	control->End(nullptr, 7);
	Check("string control: the base's End, IsDone and GetResult", control->IsDone() && control->GetResult() == 7);
	delete control; // 0x7AC5D0 with 1: the string and the block freed

	auto * const simple = new SimpleWonlineDialogControl;
	Check("simple control: pumps", !simple->ShouldStop() && pumps == 2);
	control = simple;
	delete control; // 0x7A2E70

	auto * const create = new CreateGameDialogControl;
	create->Text.Set("game");
	Check("create control: pumps", !create->ShouldStop() && pumps == 3 && std::strcmp(create->Text.PeekBuffer(), "game") == 0);
	control = create;
	delete control; // 0x7AC630
}

} // namespace

int main()
{
	TestControls();
	if (failures == 0) {
		std::printf("w20w_dialogcontrols_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
