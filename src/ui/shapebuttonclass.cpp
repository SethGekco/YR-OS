#include "ui/shapebuttonclass.h"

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

ShapeButtonClass ShapeButtonClass::Buttons[25] = {};
int ShapeButtonClass::ButtonSlots[ShapeButtonClass::ButtonCount] = {};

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
// ClearShape's body inline, then GadgetClass's destructor (the base chain
// here).
ShapeButtonClass::~ShapeButtonClass()
{
	ClearShape();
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
