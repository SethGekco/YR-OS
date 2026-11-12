// The screen's button list (wave 11b, lower range).
// VERIFIES 0x4E1470 (GadgetClass::IsEnabled (?))
// VERIFIES 0x4F43F0 (GScreenClass slot 11, DisplayClass::IsButtonListed (?))
// VERIFIES 0x4F4410 (GScreenClass::AddButton)
// VERIFIES 0x4F4450 (GScreenClass::RemoveButton)
//
// Expected values by hand from the disassembly.
#include "display/displayclass.h"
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

} // namespace

int main()
{
	GadgetClass first(0, 0, 10, 10, 0, false);
	GadgetClass second(10, 0, 10, 10, 0, false);
	GadgetClass third(20, 0, 10, 10, 0, false);

	// IsEnabled: Disabled clear.
	Check("enabled", first.IsEnabled());
	first.Disabled = true;
	Check("disabled", !first.IsEnabled());
	first.Disabled = false;

	DisplayClass & map = DisplayClass::Instance;
	GadgetClass * const oldButtons = DisplayClass::Buttons;
	DisplayClass::Buttons = nullptr;

	// An empty list: the first button becomes the list.
	Check("not listed while the list is empty", !map.IsButtonListed(&first));
	Check("first added", map.AddButton(&first) && DisplayClass::Buttons == &first);
	Check("first listed", map.IsButtonListed(&first));
	Check("first again: refused", !map.AddButton(&first) && DisplayClass::Buttons == &first);

	// Later buttons go to the end of the list.
	Check("second added", map.AddButton(&second) && DisplayClass::Buttons == &first);
	Check("third added", map.AddButton(&third) && DisplayClass::Buttons == &first);
	Check("order: first, second, third", first.GetNext() == &second && second.GetNext() == &third
		&& third.GetNext() == nullptr && map.IsButtonListed(&third));

	// Removing: the list becomes what the button left (its head).
	Check("second removed", map.RemoveButton(&second) && DisplayClass::Buttons == &first
		&& first.GetNext() == &third && !map.IsButtonListed(&second));
	Check("second again: refused", !map.RemoveButton(&second));
	Check("the head removed: the next one heads the list", map.RemoveButton(&first) && DisplayClass::Buttons == &third);
	Check("the last removed: empty", map.RemoveButton(&third) && DisplayClass::Buttons == nullptr);

	DisplayClass::Buttons = oldButtons;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
