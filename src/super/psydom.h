#pragma once

#include "core/basicstructures.h"

class AnimClass;
class HouseClass;

// The psychic dominator superweapon's running state (YRpp SuperClass.h,
// class PsyDom): globals and static functions. Status takes the values of
// YRpp's PsychicDominatorStatus: 0 inactive, 1 first animation, 2 fire,
// 3 second animation, 4 reset, 5 over.
class PsyDom
{
public:
	static unsigned Status;  // 0xA9FAC0
	static CellStruct Coords;  // 0xA9FA48  the target cell
	static AnimClass * Anim;   // 0xA9FAC4  the first animation
	static HouseClass * Owner; // 0xA9FAC8  the house that fired it

	// Anything but inactive.
	static bool Active();

	// (?) 0x53B3F0: an empty function (a lone `ret`, no caller, between
	// Fire and Active). Named by behavior.
	static void Empty();

	// Fires at `coords` for `owner` when the rules name both dominator
	// animations: DominatorFirstAnim 750 leptons above the cell's centre,
	// status 1 and the light.
	static void Start(HouseClass * owner, CellStruct coords);

	// One logic frame: 1 goes to 2; 2 fires (status 3) once the first
	// animation has shown DominatorFireAtPercentage percent of its frames;
	// 3 goes to 4 within 10 frames of its end, 4 to 5 within 1 (the
	// coordinates and the animation forgotten, the light); 5 is over once
	// the ambient light has reached its target.
	static void Update();

	// The dominator's blast and capture at Coords.
	static void Fire();

	// The "Msg:DominatorActive" line in the player's colour.
	static void PrintMessage();
};
