#pragma once

// The screen flash of the nuclear strike (YRpp SuperClass.h, class
// NukeFlash): globals and static functions. Status takes the values of
// YRpp's NukeFlashStatus: 0 inactive, 1 fading in, 2 fading out.
class NukeFlash
{
public:
	static unsigned Status;  // 0xA9FABC

	static bool IsFadingIn();
	static bool IsFadingOut();
};
