#pragma once

// The screen flash of the nuclear strike (YRpp SuperClass.h, class
// NukeFlash): globals and static functions. Status takes the values of
// YRpp's NukeFlashStatus: 0 inactive, 1 fading in, 2 fading out.
class NukeFlash
{
public:
	static unsigned Status;  // 0xA9FABC
	static int StartTime;    // 0x827FC8  the frame the current fade began (-1 at startup)
	static int Duration;     // 0x827FCC  frames it lasts (-1 at startup)

	static bool IsFadingIn();
	static bool IsFadingOut();

	// The flash brightens for 30 frames: the scenario's ambient light
	// heads for NukeAmbient and the light is recalculated with the
	// NukeLighting tint.
	static void FadeIn();

	// The flash fades for 15 frames; the scenario is relit.
	static void FadeOut();
};
