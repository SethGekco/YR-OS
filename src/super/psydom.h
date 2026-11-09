#pragma once

// The psychic dominator superweapon's running state (YRpp SuperClass.h,
// class PsyDom): globals and static functions. Status takes the values of
// YRpp's PsychicDominatorStatus: 0 inactive, 1 first animation, 2 fire,
// 3 second animation, 4 reset, 5 over.
class PsyDom
{
public:
	static unsigned Status;  // 0xA9FAC0

	// Anything but inactive.
	static bool Active();
};
