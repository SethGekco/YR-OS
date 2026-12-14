#include "ui/shapebuttonclass.h"

#include "library/delta2.h"
#include "library/library.h"
#include "sidebar/sidebarclass.h"

// gamemd 0x69DFF0 ShapeButtonClass::StopFlashing()
bool ShapeButtonClass::StopFlashing()
{
	if (FlashDelay != 0) {
		IsToFlash = false;
		FlashCounter = 0;
		FlashDelay = 0;
		return true;
	}
	return false;
}

#include <cstring>

char const * const ShapeButtonClass::ButtonNames[ShapeButtonClass::ButtonCount] = {
	"Team01", "Team02", "Team03", "TypeSelect", "Deploy", "AttackMove",
	"Guard", "Beacon", "Stop", "PlanningMode", "Cheer",
};

// gamemd 0x6CFBA0 ShapeButtonClass::Buttons initializer (?)
// gamemd 0x6CFBD0 ShapeButtonClass::Buttons exit routine (?)
// The constructor (0x69DCF0) on each of the 25; the exit routine 0x6CFBD0
// runs the destructors (0x69DDC0), the last first, once (a guard bit at
// 0xB0C1AC: the language runs a static array's destructors once).
ShapeButtonClass ShapeButtonClass::Buttons[25] = {}; // 0xB0C1C0
int ShapeButtonClass::ButtonSlots[ShapeButtonClass::SlotCount] = {}; // 0xB0CB78

// gamemd 0x6CFCC0 ShapeButtonClass::FindIndex(const char*)
int ShapeButtonClass::FindIndex(char const * name)
{
	// strcmp against each name in turn (byte compare in the original);
	// past the table's end the -1 stored before it is the answer.
	for (int i = 0; i < ButtonCount; ++i) {
		if (std::strcmp(ButtonNames[i], name) == 0) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x6CFD40 ShapeButtonClass::GetButton(int)
ShapeButtonClass * ShapeButtonClass::GetButton(int index)
{
	int const slot = ButtonSlots[index];
	if (slot >= 0 && slot < 25) {
		return &Buttons[slot];
	}
	return nullptr;
}

// gamemd 0x6CFD20 ShapeButtonClass::SetSlot(int, int) (?)
void ShapeButtonClass::SetSlot(int index, int slot)
{
	ButtonSlots[index] = slot; // 0xB0CB78
}

// gamemd 0x6CFD30 ShapeButtonClass::GetSlot(int) (?)
// (?) no caller in the executable.
int ShapeButtonClass::GetSlot(int index)
{
	return ButtonSlots[index]; // 0xB0CB78
}

// gamemd 0x6CFD60 ShapeButtonClass::Slot_Rect(int) (?)
// (?) no caller in the executable.
RectangleStruct * ShapeButtonClass::Slot_Rect(RectangleStruct * out, int index)
{
	RectangleStruct const & cell = *TabClass::unknown_B0FC68; // 0xB0FC68
	out->X = ButtonSlots[index] * TabClass::CommandButtonStep + cell.X; // 0xB0CB78, 0xB0CC38
	out->Y = TabClass::CommandButtonY; // 0xB0CC24 (the cell's Y is read and not used)
	out->Width = cell.Width;
	out->Height = cell.Height;
	return out;
}

// gamemd 0x69DFC0 ShapeButtonClass::StartFlashing(int, int, bool)
bool ShapeButtonClass::StartFlashing(int delay, int initialDelay, bool start)
{
	if (FlashDelay == 0) {
		FlashDelay = delay;
		FlashCounter = delay + initialDelay;
		IsToFlash = start;
		return true;
	}
	return false;
}

// gamemd 0x69E010 ShapeButtonClass::AI()
bool ShapeButtonClass::AI()
{
	if (Disabled) {
		if (FlashDelay != 0) {
			IsToFlash = false;
			FlashCounter = 0;
			FlashDelay = 0;
			return true;
		}
		return false;
	}
	if (FlashCounter != 0) {
		if (--FlashCounter == 0) {
			IsToFlash = !IsToFlash;
			FlashCounter = FlashDelay;
			return true;
		}
	}
	return false;
}

// gamemd 0x69E050 ShapeButtonClass::IsFlashing()
bool ShapeButtonClass::IsFlashing() const
{
	return FlashDelay != 0;
}

// gamemd 0x69E060 ShapeButtonClass::ToFlash()
// (?) named by behavior, see the header
bool ShapeButtonClass::ToFlash() const
{
	return IsToFlash;
}

// gamemd 0x69DEA0 ShapeButtonClass::SetLoadedStatus()
void ShapeButtonClass::SetLoadedStatus(bool loaded)
{
	IsShapeLoaded = loaded;
}

#include "graphics/shpstruct.h"

#include <new>

ConvertClass * ShapeButtonClass::PalettePal = nullptr;

// gamemd 0x69DCF0 ShapeButtonClass::ShapeButtonClass()
// IsDrawn (+0x54) and ShapeData (+0x58) are not written here: the
// executable's buttons are statics, so both start as zero; they do here too.
ShapeButtonClass::ShapeButtonClass()
	: ToggleClass(0, 0, 0, 0, 0)
{
	IsToFlash = false;
	FlashDelay = 0;
	FlashCounter = 0;
	UseFlash = false;
	DrawPosition.X = 0;
	DrawPosition.Y = 0;
	UseSidebarSurface = false;
	Drawer = PalettePal;
	IsAlpha = false;
	IsShapeLoaded = false;
}

// gamemd 0x69DD30 ShapeButtonClass::ShapeButtonClass(unsigned int, SHPStruct*, int, int, int, int, bool)
// The second argument is the shape (YRpp's declaration has six arguments;
// the function pops seven). FlashCounter (+0x3C) and IsDrawn (+0x54) are not
// written: zero here.
ShapeButtonClass::ShapeButtonClass(unsigned id, SHPStruct * shape, int x, int y, int width, int height, bool isAlpha)
	: ToggleClass(id, x, y, 0, 0)
{
	IsToFlash = false;
	FlashDelay = 0;
	UseFlash = false;
	DrawPosition.X = 0;
	DrawPosition.Y = 0;
	UseSidebarSurface = false;
	Drawer = PalettePal;
	IsAlpha = isAlpha;
	IsShapeLoaded = false;
	ShapeData = shape;
	if (shape != nullptr) {
		Width = shape->Width;
		Height = shape->Height;
	} else {
		Width = 0;
		Height = 0;
	}
	if (width != 0) {
		Width = width;
	}
	if (height != 0) {
		Height = height;
	}
}

// gamemd 0x69DDC0 ShapeButtonClass::~ShapeButtonClass() (?)
// gamemd 0x4B57F0 ShapeButtonClass::~ShapeButtonClass() (deleting)
// ClearShape's body inline, then GadgetClass's destructor (the base chain
// here). The deleting form (vtable 0x7E8088 slot 0, FUN_004B57F0 in the
// ledger) calls it, then frees the block when bit 0 of its flag is set.
ShapeButtonClass::~ShapeButtonClass()
{
	ClearShape();
}

// gamemd 0x4B5630 ShapeButtonClass::operator=(ShapeButtonClass const&)
ShapeButtonClass & ShapeButtonClass::operator=(ShapeButtonClass & other)
{
	LinkClass::operator=(other); // 0x556600
	X = other.X;                       // +0x0C
	Y = other.Y;                       // +0x10
	Width = other.Width;               // +0x14
	Height = other.Height;             // +0x18
	NeedsRedraw = other.NeedsRedraw;   // +0x1C
	IsSticky = other.IsSticky;         // +0x1D
	Disabled = other.Disabled;         // +0x1E
	Flags = other.Flags;               // +0x20
	ID = other.ID;                     // +0x24
	SendTo = other.SendTo;             // +0x28
	IsPressed = other.IsPressed;       // +0x2C
	IsOn = other.IsOn;                 // +0x2D
	ToggleType = other.ToggleType;     // +0x30
	IsToFlash = other.IsToFlash;       // +0x34
	FlashDelay = other.FlashDelay;     // +0x38
	FlashCounter = other.FlashCounter; // +0x3C
	UseFlash = other.UseFlash;         // +0x40
	DrawPosition = other.DrawPosition; // +0x44
	UseSidebarSurface = other.UseSidebarSurface; // +0x4C
	Drawer = other.Drawer;             // +0x50
	IsDrawn = other.IsDrawn;           // +0x54
	IsAlpha = other.IsAlpha;           // +0x55
	ShapeData = other.ShapeData;       // +0x58
	IsShapeLoaded = other.IsShapeLoaded; // +0x5C
	return *this;
}

// gamemd 0x69DE00 ShapeButtonClass::SetShape(SHPStruct*, int, int) (?)
void ShapeButtonClass::SetShape(SHPStruct * shape, int width, int height)
{
	ClearShape();
	ShapeData = shape;
	if (shape != nullptr) {
		Width = shape->Width;
		Height = shape->Height;
	} else {
		Width = 0;
		Height = 0;
	}
	if (width != 0) {
		Width = width;
	}
	if (height != 0) {
		Height = height;
	}
}

// gamemd 0x69DE70 ShapeButtonClass::ClearShape()
// The memory is handed to operator delete as it is: no SHPStruct destructor
// runs.
void ShapeButtonClass::ClearShape()
{
	if (IsShapeLoaded && ShapeData != nullptr) {
		::operator delete(ShapeData);
		ShapeData = nullptr;
		IsShapeLoaded = false;
		Width = 0;
		Height = 0;
	}
}

#include "drawing/shapedraw.h"
#include "graphics/surface.h"
#include "ui/tooltipmanager.h"

// gamemd 0x69DEB0 ShapeButtonClass::Draw(bool)
bool ShapeButtonClass::Draw(bool forced)
{
	if (!ControlClass::Draw(forced) || ShapeData == nullptr) { // 0x48E620; +0x58
		return false;
	}
	int frame;
	if (Disabled) { // +0x1E
		frame = 2;
	} else if (UseFlash) { // +0x40
		if (IsToFlash) { // +0x34
			frame = 3 + (IsOn ? 1 : 0); // +0x2D
		} else {
			frame = IsOn ? 1 : 0;
		}
	} else {
		frame = IsPressed ? 1 : 0; // +0x2C
	}
	Surface * const surface = UseSidebarSurface ? DSurface::Sidebar : DSurface::Temp; // +0x4C; 0x887300, 0x887314
	RectangleStruct rect;
	RectangleStruct const bounds = *surface->GetRect(&rect); // slot 30
	Point2D const where{X + DrawPosition.X, Y + DrawPosition.Y}; // +0x0C/+0x44, +0x10/+0x48
	CC_Draw_Shape(surface, Drawer, ShapeData, frame, &where, &bounds, IsAlpha ? 0x800u : 0u, nullptr, 0, 0, 1000, 0,
		nullptr, 0, 0, 0); // 0x4AED70; +0x50, +0x55
	if constexpr (Library::Points) {
		// LIBRARY Delta2 producing progress (Phobos 0.2.2): over a tab.
		Library::Delta2::Draw_Tab_Progress(this, surface, where, bounds);
	}
	IsDrawn = true; // +0x54
	return true;
}

// gamemd 0x6D09C0 ShapeButtonClass::SetToolTip(ShapeButtonClass*, const char*)
void ShapeButtonClass::SetToolTip(ShapeButtonClass * button, char const * text)
{
	if (button == nullptr) {
		return;
	}
	ToolTip tip;
	tip.GadgetID = button->ID;                                              // +0x24
	tip.Bounds = RectangleStruct{button->X, button->Y, button->Width, button->Height}; // +0x0C..+0x18
	tip.Text = text;
	tip.Unknown_18 = false;
	ToolTipManager::GameInstance->Remove(button->ID); // 0x887368; 0x724730
	ToolTipManager::GameInstance->Add(tip);           // 0x724580
}
