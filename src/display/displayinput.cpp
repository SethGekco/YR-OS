#include "display/displayclass.h"

#include "graphics/surface.h"
#include "tactical/tacticalclass.h"
#include "ui/gadgetclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

// gamemd 0x4F4320 GScreenClass::GetInputAndUpdate(DWORD &, int &, int &)
void DisplayClass::GetInputAndUpdate(unsigned & key, int & x, int & y)
{
	x = WWMouseClass::Instance->GetX(); // 0x887640, slot 11 (+0x2C)
	y = WWMouseClass::Instance->GetY(); // slot 12 (+0x30)
	if (Buttons != nullptr) { // 0xA8EF54
		if (Buttons->IsListToRedraw()) { // slot 23 (+0x5C)
			RedrawSidebar(0); // slot 14 (+0x38), 0x4F42F0 on the map object
		}
		// The gadgets draw on the hidden surface while they take input.
		Surface * const temp = DSurface::Temp; // 0x887314
		DSurface::Temp = DSurface::Hidden;     // 0x88730C
		key = Buttons->Input();                // slot 10 (+0x28), the whole value
		DSurface::Temp = temp;
	} else {
		key = InputManagerClass::Instance->Check(); // 0x87F770; 0x54F000, cut to the word
		if (key != 0) {
			key = InputManagerClass::Instance->Get(); // 0x54F050
		}
	}
	Point2D const mouse{x, y};
	// Slot 10 (+0x28) of the map object, a MouseClass in the executable:
	// MouseClass::Update (0x5BDDC0).
	MouseUpdate(reinterpret_cast<int const &>(key), mouse);
}

// gamemd 0x4A9700 DisplayClass::Update(int const &, Point2D const &) (?)
void DisplayClass::Update(int const & key, Point2D const & mouse)
{
	GScreenUpdate(key, mouse); // 0x4F4BB0
}

// gamemd 0x4A9840 DisplayClass::ScrollMap(int, int *, bool)
bool DisplayClass::ScrollMap(int direction, int * distance, bool really)
{
	if (!really) {
		if (*distance == 0) {
			return false;
		}
		return TacticalClass::Instance->ScrollDirection(direction) != -1; // 0x887324; 0x6DA230
	}
	TacticalClass::Instance->ScrollBy(direction, *distance); // 0x6D8530
	return true;
}
