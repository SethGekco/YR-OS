#include "building/buildingclass.h"

#include "anim/animclass.h"

// gamemd 0x451E40 BuildingClass::DestroyNthAnim(BuildingAnimSlot)
void BuildingClass::DestroyNthAnim(BuildingAnimSlot slot)
{
	// The animation is deleted through its vtable (slot 8, the deleting
	// destructor) after its pointer is cleared. No other slot value is
	// checked; None (-1) would read the word before the array.
	if (slot == BuildingAnimSlot::All) {
		for (AnimClass *& anim : Anims) {
			if (anim != nullptr) {
				AnimClass * const doomed = anim;
				anim = nullptr;
				delete doomed;
			}
		}
		return;
	}
	AnimClass *& anim = Anims[static_cast<int>(slot)];
	if (anim != nullptr) {
		AnimClass * const doomed = anim;
		anim = nullptr;
		delete doomed;
	}
}

// gamemd 0x4521C0 BuildingClass::DisableTemporal()
void BuildingClass::DisableTemporal()
{
	HasPower = false;
	for (AnimClass * anim : Anims) {
		if (anim != nullptr) {
			anim->Paused = true;
			anim->Unpaused = false;
			anim->PausedAnimFrame = anim->Animation.Value;
			anim->UnderTemporal = true;
		}
	}
}

// gamemd 0x452210 BuildingClass::EnableTemporal()
void BuildingClass::EnableTemporal()
{
	HasPower = true;
	for (AnimClass * anim : Anims) {
		if (anim != nullptr) {
			anim->Paused = false;
			anim->Unpaused = true;
			anim->UnderTemporal = false;
		}
	}
}
