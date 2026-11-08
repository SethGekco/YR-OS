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
	AbstractType WhatAmI() const override { return AbstractType::Anim; }

	StageClass Animation;             // +0xAC  Value is the current frame
	AnimTypeClass * Type = nullptr;   // +0xC8
	bool IsBuildingAnim = false;      // +0x118
	bool UnderTemporal = false;       // +0x119  the building it belongs to is being warped out
	bool Paused = false;              // +0x11A  does not advance or deal damage
	bool Unpaused = false;            // +0x11B  set when unpaused
	int PausedAnimFrame = 0;          // +0x11C  the frame it was paused at
};
