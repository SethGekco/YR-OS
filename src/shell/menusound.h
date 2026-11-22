#pragma once

#include "runtime/wstring.h"

#include <cstdint>

// The graphic menu items' sound (wave 22b, middle range; 0x10 bytes,
// graphicmenu/graphicmenu.h MenuSoundSize; names chosen by behavior). Made
// from an INI key ("SelectSound", "HighlightSound") and the key's value,
// "<sound>,<volume>" with the volume in percent.
class MenuSound
{
public:
	// The name "" (an empty text, not a null one), +0x04 and +0x08 zero,
	// the volume 0xFF. Then, when `key` is not a null Wstring (an empty
	// text passes) and the game has a sound device (Audio::HasDevice):
	// the first and second comma-separated tokens of `value` taken; a
	// second token gives the volume, cut to 0..100 and scaled to
	// volume * 255 / 100 (toward zero); when the volume is then above 0 and
	// a first token was found, the name is set. Quirk kept: the name set is
	// the KEY's text, not the sound's (the first token is only tested).
	MenuSound(Wstring const & key, Wstring const & value);

	// The name destroyed (0x5D0580, a thunk to Wstring::~Wstring; the
	// callers free the block).
	~MenuSound();

	// Plays nothing: an empty function in the executable.
	void Play();

	Wstring Name;              // +0x00
	bool Flag04 = false;       // +0x04 (?) never read here
	std::int32_t Field08 = 0;  // +0x08 (?) never read here
	std::int32_t Volume = 0xFF; // +0x0C 0..255
};
