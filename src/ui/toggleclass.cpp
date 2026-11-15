#include "ui/toggleclass.h"

#include "ui/wwmouseclass.h"

// The function at 0x4B5810 is in the ledger's function list as
// FUN_004B5810: slot 0 of ToggleClass's vtable (0x7E8118), the deleting
// destructor; it calls GadgetClass's destructor (0x4E1390) directly, then
// frees the block when bit 0 of its flag is set.
// gamemd 0x4B5810 ToggleClass::~ToggleClass() (deleting)
ToggleClass::~ToggleClass() = default;

// gamemd 0x723EA0 ToggleClass::TurnOn()
void ToggleClass::TurnOn()
{
	IsOn = true;
	MarkRedraw();
}

// gamemd 0x723EB0 ToggleClass::TurnOff()
void ToggleClass::TurnOff()
{
	IsOn = false;
	MarkRedraw();
}

// gamemd 0x723E60 ToggleClass::ToggleClass(unsigned int, int, int, int, int)
ToggleClass::ToggleClass(unsigned id, int x, int y, int width, int height)
	: ControlClass(id, x, y, width, height, 5, true)
{
	// The original stores the vtable pointer and zeroes the three fields,
	// which the member initializers do.
	IsPressed = false;
	IsOn = false;
	ToggleType = 0;
}

// gamemd 0x723EC0 ToggleClass::Action(unsigned int, unsigned int *, KeyModifier)
bool ToggleClass::Action(unsigned flags, unsigned * key, KeyModifier modifier)
{
	(void)modifier; // not passed on
	WWMouseClass * const mouse = WWMouseClass::Instance; // 0x887640
	bool over = false;
	if (static_cast<unsigned>(mouse->GetX() - X) < static_cast<unsigned>(Width)) { // slot 11; +0x0C, +0x14
		over = static_cast<unsigned>(mouse->GetY() - Y) < static_cast<unsigned>(Height); // slot 12; +0x10, +0x18
	}
	if (flags == 0) {
		if (over) {
			if (!IsPressed) { // +0x2C
				IsPressed = true;
				MarkRedraw(); // slot 18
			}
		} else if (IsPressed) {
			IsPressed = false;
			MarkRedraw();
		}
	}
	StickyProcess(flags); // slot 30
	if ((flags & 0x11) != 0) { // LeftPress | RightPress
		IsPressed = true;
		MarkRedraw();
		ControlClass::Action(flags & ~0x11u, key, KeyModifier::None); // 0x48E5A0
		*key = 0;
		return true;
	}
	if ((flags & 0x44) != 0) { // LeftRelease | RightRelease
		if (!IsPressed) {
			flags &= ~0x44u;
		} else {
			if (over) {
				if (ToggleType == 1) { // +0x30
					IsOn = !IsOn; // +0x2D
				} else if (ToggleType == 2 && !IsOn) {
					IsOn = true;
				}
			}
			IsPressed = false;
			MarkRedraw();
		}
	}
	return ControlClass::Action(flags, key, KeyModifier::None);
}
