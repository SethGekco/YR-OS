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
