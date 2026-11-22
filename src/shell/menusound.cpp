#include "shell/menusound.h"

#include "audio/audiocontroller.h"

// gamemd 0x5D0470 MenuSound::MenuSound(Wstring const &, Wstring const &) (?)
MenuSound::MenuSound(Wstring const & key, Wstring const & value)
	: Name(nullptr) // 0x7B4630 with null
{
	Flag04 = false; // +0x04
	Field08 = 0;    // +0x08
	Volume = 0xFF;  // +0x0C
	if (!(key != nullptr) || !Audio::HasDevice()) { // 0x7B47F0, 0x407000
		return;
	}
	Wstring sound;  // 0x7B4620
	int const next = value.GetToken(0, ",", sound); // 0x7B5F10, delimiters 0x817F70
	Wstring volume; // 0x7B4620
	// A missing first token answers -1, and the second search starting at
	// -1 finds nothing either.
	value.GetToken(next, ",", volume);
	if (volume != nullptr) {
		int percent = volume.ToInteger(); // 0x7B6280
		if (percent > 100) {
			percent = 100;
		} else if (percent < 0) {
			percent = 0;
		}
		Volume = percent * 255 / 100; // +0x0C
	}
	if (Volume > 0 && sound != nullptr) {
		// Quirk kept: the key's text is taken, not the sound's.
		Name = key; // 0x7B4940
	}
	// The two tokens destroyed (0x7B46F0).
}

// gamemd 0x5D0580 MenuSound::~MenuSound() (?)
MenuSound::~MenuSound()
{
	// A thunk to Wstring::~Wstring (0x7B46F0) on the name at +0x00: the
	// member's own destructor.
}

// gamemd 0x5D0590 MenuSound::Play() (?)
void MenuSound::Play()
{
	// An empty function (a lone ret) in the executable.
}
