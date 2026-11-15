// The shape button's copy and the button destructors' deleting forms
// (wave 17a, shell pass).
// VERIFIES 0x4B5630
// VERIFIES 0x4B57F0
// VERIFIES 0x4B5810
//
// Expected values by hand from the disassembly.
#include "ui/shapebuttonclass.h"

#include "convert/convertclass.h"
#include "graphics/shpstruct.h"

#include <cstdio>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

void TestCopy()
{
	// The source: second in a list of three (head, other, tail).
	ShapeButtonClass head;
	ShapeButtonClass other;
	ShapeButtonClass tail;
	other.Add(head);
	tail.Add(other);
	SHPStruct * const shape = static_cast<SHPStruct *>(::operator new(sizeof(SHPStruct)));
	ConvertClass * const drawer = reinterpret_cast<ConvertClass *>(&head);
	other.X = 1;
	other.Y = 2;
	other.Width = 3;
	other.Height = 4;
	other.NeedsRedraw = true;
	other.IsSticky = true;
	other.Disabled = true;
	other.Flags = 0x55;
	other.ID = 0x1234;
	other.SendTo = &tail;
	other.IsPressed = true;
	other.IsOn = true;
	other.ToggleType = 2;
	other.IsToFlash = true;
	other.FlashDelay = 7;
	other.FlashCounter = 9;
	other.UseFlash = true;
	other.DrawPosition = Point2D{11, 12};
	other.UseSidebarSurface = true;
	other.Drawer = drawer;
	other.IsDrawn = true;
	other.IsAlpha = true;
	other.ShapeData = shape;
	other.IsShapeLoaded = true;

	// The copy: in a list of its own (before, copy).
	ShapeButtonClass before;
	ShapeButtonClass copy;
	copy.Add(before);
	ShapeButtonClass & answer = (copy = other);
	Check("copy: itself", &answer == &copy);
	Check("copy: out of its list", before.Next == nullptr && before.Prev == nullptr);
	Check("copy: right after the source", other.Next == &copy && copy.Prev == &other && copy.Next == &tail
		&& tail.Prev == &copy && head.Next == &other);
	Check("copy: the gadget", copy.X == 1 && copy.Y == 2 && copy.Width == 3 && copy.Height == 4 && copy.NeedsRedraw
		&& copy.IsSticky && copy.Disabled && copy.Flags == 0x55);
	Check("copy: the control and toggle", copy.ID == 0x1234 && copy.SendTo == &tail && copy.IsPressed && copy.IsOn
		&& copy.ToggleType == 2);
	Check("copy: the flash", copy.IsToFlash && copy.FlashDelay == 7 && copy.FlashCounter == 9 && copy.UseFlash);
	Check("copy: the drawing", copy.DrawPosition.X == 11 && copy.DrawPosition.Y == 12 && copy.UseSidebarSurface
		&& copy.Drawer == drawer && copy.IsDrawn && copy.IsAlpha);
	Check("copy: the shape, owned by both", copy.ShapeData == shape && copy.IsShapeLoaded && other.ShapeData == shape
		&& other.IsShapeLoaded);
	Check("copy: the source unchanged", other.X == 1 && other.ID == 0x1234 && other.Prev == &head);

	// Back again: copied from a button with nothing set.
	ShapeButtonClass blank;
	copy = blank;
	Check("copy back: after the blank one", blank.Next == &copy && copy.Prev == &blank && other.Next == &tail
		&& tail.Prev == &other);
	Check("copy back: the fields", copy.X == 0 && copy.ID == 0 && !copy.IsOn && copy.ShapeData == nullptr
		&& !copy.IsShapeLoaded && copy.Drawer == blank.Drawer);

	// Onto itself: the links stay, the fields too.
	other = other;
	Check("onto itself", other.Next == &tail && other.Prev == &head && other.ID == 0x1234 && other.ShapeData == shape);

	// One owner left to free the shape.
	other.ClearShape();
	Check("the shape freed once", other.ShapeData == nullptr);
}

void TestDeleting()
{
	// Deleted through the base: the button's ClearShape and GadgetClass's
	// destructor both run (the statics forget it).
	ShapeButtonClass * const button = new ShapeButtonClass;
	button->ShapeData = static_cast<SHPStruct *>(::operator new(sizeof(SHPStruct)));
	button->IsShapeLoaded = true;
	GadgetClass * const asGadget = button;
	GadgetClass::Focused = asGadget;
	GadgetClass::StuckOn = asGadget;
	delete asGadget;
	Check("shape button deleted: forgotten", GadgetClass::Focused == nullptr && GadgetClass::StuckOn == nullptr);

	// A toggle: GadgetClass's destructor, out of its list.
	ToggleClass head(1, 0, 0, 10, 10);
	ToggleClass * const toggle = new ToggleClass(2, 0, 0, 10, 10);
	toggle->Add(head);
	GadgetClass::LastList = toggle;
	GadgetClass * const second = toggle;
	delete second;
	Check("toggle deleted: forgotten and unlinked", GadgetClass::LastList == nullptr && head.Next == nullptr);
}

} // namespace

int main()
{
	TestCopy();
	TestDeleting();
	if (failures == 0) {
		std::printf("w17s_shapecopy_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
