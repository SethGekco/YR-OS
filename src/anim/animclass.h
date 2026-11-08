#pragma once

#include "object/objectclass.h"
#include "stage/stageclass.h"

class AnimTypeClass;

// A playing animation (YRpp AnimClass.h): an ObjectClass (0xAC bytes)
// followed by its stage counter and state. Only the fields the converted
// functions touch are declared, with their original offsets (MERGE: the
// constructor, Update, the vtable; the ObjectClass virtuals stay pure).
class AnimClass : public ObjectClass
{
public:
	// 0x426580: mov eax, 4.
	AbstractType WhatAmI() const override { return AbstractType::Anim; }

	// Slot 116 (+0x1D0). 0x425630 is vtable-only: Location.Z, plus the
	// owner object's Location.Z when the animation is attached to one.
	int GetZ() const override
	{
		if (OwnerObject != nullptr) {
			return Location.Z + OwnerObject->Location.Z;
		}
		return Location.Z;
	}

	StageClass Animation;             // +0xAC  Value is the current frame
	AnimTypeClass * Type = nullptr;   // +0xC8
	ObjectClass * OwnerObject = nullptr; // +0xCC  the object the animation follows
	bool IsBuildingAnim = false;      // +0x118
	bool UnderTemporal = false;       // +0x119  the building it belongs to is being warped out
	bool Paused = false;              // +0x11A  does not advance or deal damage
	bool Unpaused = false;            // +0x11B  set when unpaused
	int PausedAnimFrame = 0;          // +0x11C  the frame it was paused at
};
