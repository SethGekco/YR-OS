// The UI code between the functions (wave 25b): StaticButtonClass's two
// constructors 0x6C65D0 and 0x6C6540 (their bytes were read as the
// language's part before), ShapeButtonClass's slot read 0x6CFD30 and slot
// rectangle 0x6CFD60 (no callers), and the command buttons' exit routine
// 0x6CFBD0 (each of a static array's destructors, the last first: a
// button array going out of scope here). Expected values by hand from the
// pseudocode; the w15a test font (one column a glyph, 8 rows).
// VERIFIES 0x6C65D0
// VERIFIES 0x6C6540
// VERIFIES 0x6CFD30
// VERIFIES 0x6CFD60
// VERIFIES 0x6CFBD0
#include "w15a_textspy.h"

#include "sidebar/sidebarclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/staticbuttonclass.h"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

W15aText::Font font;

void TestStaticButton()
{
	StaticButtonClass empty;
	Check("default: no text, style 2", empty.Text == nullptr && empty.Style == 2 && empty.Background.Block == nullptr);
	Check("default: an empty gadget", empty.X == 0 && empty.Y == 0 && empty.Width == 0 && empty.Height == 0
		&& empty.Flags == 0 && !empty.IsSticky);

	WideChar const text[] = u"ABC";
	StaticButtonClass sized(7, text, 0x100, 3, 4);
	Check("made: the text copied", sized.Text != nullptr && sized.Text != text
		&& std::u16string(sized.Text) == u"ABC");
	Check("made: both sizes the font's", sized.Width == 3 && sized.Height == 8);
	Check("made: place and style", sized.X == 3 && sized.Y == 4 && sized.Style == 0x100);
	StaticButtonClass tall(7, text, 0, 3, 4, -1, 30);
	Check("made: width the font's, height given", tall.Width == 3 && tall.Height == 30);
	StaticButtonClass wide(7, text, 0, 3, 4, 40, -1);
	Check("made: width given, height the font's", wide.Width == 40 && wide.Height == 8);
	StaticButtonClass both(7, nullptr, 5, 1, 2, 30, 20);
	Check("made: no text, both given", both.Text == nullptr && both.Width == 30 && both.Height == 20
		&& both.Style == 5);
	Check("made: a plain gadget", both.Flags == 0 && !both.IsSticky);
}

void TestSlots()
{
	int const saved[3] = {ShapeButtonClass::ButtonSlots[0], ShapeButtonClass::ButtonSlots[4],
		ShapeButtonClass::ButtonSlots[9]};
	ShapeButtonClass::ButtonSlots[0] = 2;
	ShapeButtonClass::ButtonSlots[4] = -1;
	ShapeButtonClass::ButtonSlots[9] = 7;
	Check("slot: read as stored", ShapeButtonClass::GetSlot(0) == 2 && ShapeButtonClass::GetSlot(4) == -1
		&& ShapeButtonClass::GetSlot(9) == 7);

	RectangleStruct cell{100, 555, 32, 24};
	RectangleStruct * const savedCell = TabClass::unknown_B0FC68;
	int const savedStep = TabClass::CommandButtonStep;
	int const savedY = TabClass::CommandButtonY;
	TabClass::unknown_B0FC68 = &cell;
	TabClass::CommandButtonStep = 40;
	TabClass::CommandButtonY = 570;
	RectangleStruct out{-1, -1, -1, -1};
	RectangleStruct * const answer = ShapeButtonClass::Slot_Rect(&out, 9);
	// Slot 7 times the step, past the cell's X; the bar's Y, not the
	// cell's; the cell's size.
	Check("slot rect: answers the buffer", answer == &out);
	Check("slot rect: X by the slot", out.X == 7 * 40 + 100);
	Check("slot rect: the bar's Y, the cell's size", out.Y == 570 && out.Width == 32 && out.Height == 24);
	ShapeButtonClass::Slot_Rect(&out, 4);
	Check("slot rect: no slot, one step left of the cell", out.X == 100 - 40 && out.Y == 570);
	TabClass::unknown_B0FC68 = savedCell;
	TabClass::CommandButtonStep = savedStep;
	TabClass::CommandButtonY = savedY;
	ShapeButtonClass::ButtonSlots[0] = saved[0];
	ShapeButtonClass::ButtonSlots[4] = saved[1];
	ShapeButtonClass::ButtonSlots[9] = saved[2];
}

void TestExitRoutine()
{
	// What 0x6CFBD0 does for the 25: every button's destructor, each
	// leaving the gadget list it is in.
	ShapeButtonClass head;
	{
		ShapeButtonClass buttons[3];
		for (ShapeButtonClass & button : buttons) {
			button.Add(head);
		}
		int count = 0;
		for (GadgetClass * at = head.GetNext(); at != nullptr; at = at->GetNext()) {
			++count;
		}
		Check("exit routine: three listed", count == 3);
	}
	Check("exit routine: every button left the list", head.GetNext() == nullptr);
}

} // namespace

int main()
{
	TestStaticButton();
	TestSlots();
	TestExitRoutine();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_ui: all checks passed\n");
	return 0;
}
