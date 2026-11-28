// GadgetClass's deleting destructor (wave 18, lower range): the same body as
// the plain one (0x4E1390), then the block freed. Expected states by hand
// from the disassembly: every static that points at the gadget is
// cleared and the gadget leaves its list.
// VERIFIES 0x4E1A60
#include "runtime/fixes.h"
#include "ui/gadgetclass.h"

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

void Test()
{
	GadgetClass head(0, 0, 10, 10, 0, false);
	GadgetClass * const doomed = new GadgetClass(5, 5, 4, 4, static_cast<unsigned>(GadgetFlag::Keyboard), false);
	GadgetClass tail(20, 0, 10, 10, 0, false);
	doomed->AddTail(head);
	tail.AddTail(head);
	Check("set up: three in a row", head.GetNext() == doomed && doomed->GetNext() == &tail);

	GadgetClass::Focused = doomed;
	GadgetClass::StuckOn = doomed;
	GadgetClass::LastList = doomed;
	GadgetClass::Hovered = doomed;
	delete doomed; // through slot 0: the deleting variant
	Check("delete: the statics forgotten", GadgetClass::Focused == nullptr && GadgetClass::StuckOn == nullptr
		&& GadgetClass::LastList == nullptr);
	if constexpr (Fixes::Enabled) {
		// FIX GadgetHoveredFreed: the hovered gadget is forgotten too.
		Check("delete: Hovered forgotten (fix)", GadgetClass::Hovered == nullptr);
	} else {
		// The executable leaves Hovered on the freed gadget (the next Input
		// tells it OnMouseLeave through freed memory); the test compares the
		// address only and forgets it itself.
		Check("delete: Hovered left on the freed gadget", GadgetClass::Hovered == doomed);
		GadgetClass::Hovered = nullptr;
	}
	Check("delete: out of the list", head.GetNext() == &tail && tail.GetPrev() == &head);

	// Statics pointing elsewhere are left alone.
	GadgetClass * const other = new GadgetClass(1, 1, 1, 1, 0, false);
	GadgetClass::Focused = &head;
	GadgetClass::StuckOn = &tail;
	GadgetClass::LastList = &head;
	delete static_cast<LinkClass *>(other);
	Check("delete: others kept", GadgetClass::Focused == &head && GadgetClass::StuckOn == &tail
		&& GadgetClass::LastList == &head);
	GadgetClass::Focused = nullptr;
	GadgetClass::StuckOn = nullptr;
	GadgetClass::LastList = nullptr;
	tail.Remove();
}

} // namespace

int main()
{
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_gadgetdelete: all passed\n");
	return 0;
}
