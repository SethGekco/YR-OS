#pragma once

#include "core/basicstructures.h"

class Blitter;
class Surface;

// (?) A cross dissolve between two pictures on the dropship loadout screen
// (Dropship_Loadout, 0x4B6C30): the RTTI names the class, which has no
// vtable; 0x4C bytes from operator new. The field names are by behavior.
//
// Each step draws FromRect of From at DestRect (unless an earlier effect
// covers the same rectangle), fills the alpha buffer there with Step and
// draws ToRect of To over it; Step runs from 0 to 255 over about 1.1
// seconds, after which the loop deletes the effect and both surfaces
// (the screen's background surface excepted).
class CrossDissolveEffect
{
public:
	RectangleStruct FromRect{};       // +0x00
	RectangleStruct ToRect{};         // +0x10
	RectangleStruct DestRect{};       // +0x20
	Surface * From = nullptr;         // +0x30
	Surface * To = nullptr;           // +0x34
	int Step = 0;                     // +0x38  0 to 255, the alpha last filled
	unsigned StartTime = 0;           // +0x3C  timeGetTime when it began
	Blitter * FromBlitter = nullptr;  // +0x40
	Blitter * ToBlitter = nullptr;    // +0x44
	bool Done = false;                // +0x48  drawn at least once
};
