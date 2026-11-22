// Wave 22b (middle range): the graphic menu items' sound, MenuSound
// (0x5D0470 constructor, 0x5D0580 destructor, 0x5D0590 Play). Expected
// values by hand from the disassembly: the volume is the value's second
// comma token cut to 0..100, times 255, divided by 100 toward zero; the
// name is the KEY's text (quirk kept) when the volume is above 0 and a
// first token exists; nothing is parsed without a sound device or with a
// null key.
// VERIFIES 0x5D0470
// VERIFIES 0x5D0580
// VERIFIES 0x5D0590
#include "audio/audiocontroller.h"
#include "runtime/wstring.h"
#include "shell/menusound.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

bool NameIs(MenuSound const & sound, char const * text)
{
	char const * const buffer = sound.Name.PeekBuffer();
	return buffer != nullptr && std::strcmp(buffer, text) == 0;
}

void Case(char const * what, char const * value, int volume, char const * name)
{
	Wstring const key("HighlightSound");
	Wstring const text(value);
	MenuSound const sound(key, text);
	char line[160];
	std::snprintf(line, sizeof line, "%s: volume %d", what, volume);
	Check(line, sound.Volume == volume);
	std::snprintf(line, sizeof line, "%s: name \"%s\"", what, name);
	Check(line, NameIs(sound, name));
	Check("the two zero fields", !sound.Flag04 && sound.Field08 == 0);
}

} // namespace

int main()
{
	AudioDeviceTag * const savedDevice = Audio::Device;
	alignas(8) static unsigned char deviceBytes[8];

	// No device: nothing parsed, the name "" (not null), the volume 0xFF.
	Audio::Device = nullptr;
	Case("no device", "MenuClick,50", 0xFF, "");

	Audio::Device = reinterpret_cast<AudioDeviceTag *>(deviceBytes);
	// 50 * 255 / 100 = 127 (127.5 toward zero); the key's text taken.
	Case("half", "MenuClick,50", 127, "HighlightSound");
	Case("full", "MenuClick,100", 255, "HighlightSound");
	Case("over 100 cut", "MenuClick,250", 255, "HighlightSound");
	// 1 * 255 / 100 = 2.
	Case("one percent", "MenuClick,1", 2, "HighlightSound");
	// Negative and zero volumes are 0: no name.
	Case("negative cut", "MenuClick,-5", 0, "");
	Case("zero", "MenuClick,0", 0, "");
	// Not a number: atoi answers 0.
	Case("text volume", "MenuClick,loud", 0, "");
	// No second token: the volume stays 0xFF and the name is set.
	Case("no volume", "MenuClick", 0xFF, "HighlightSound");
	// Leading and doubled commas are skipped as delimiters.
	Case("commas", ",,MenuClick,,,30", 76, "HighlightSound");
	// An empty value: no first token (-1), no second either.
	Case("empty value", "", 0xFF, "");
	// Only commas: the same.
	Case("only commas", ",,,", 0xFF, "");

	// An empty key text passes the null test (its buffer is allocated).
	{
		Wstring const key("");
		Wstring const text("Click,40");
		MenuSound const sound(key, text);
		Check("empty key: volume 102", sound.Volume == 102);
		Check("empty key: name \"\"", NameIs(sound, ""));
	}
	// A null key (a default Wstring): nothing parsed.
	{
		Wstring const key;
		Wstring const text("Click,40");
		MenuSound const sound(key, text);
		Check("null key: volume 0xFF", sound.Volume == 0xFF);
		Check("null key: name \"\"", NameIs(sound, ""));
	}

	// The callers' way: placement on a raw block, destroyed in place, the
	// block freed by the caller. Play does nothing.
	{
		void * const block = ::operator new(sizeof(MenuSound));
		Wstring const key("SelectSound");
		Wstring const text("Click,20");
		MenuSound * const sound = new (block) MenuSound(key, text);
		Check("placement: answers the block", static_cast<void *>(sound) == block);
		Check("placement: volume 51", sound->Volume == 51);
		Check("placement: key's text", NameIs(*sound, "SelectSound"));
		sound->Play();
		Check("play: nothing changed", sound->Volume == 51 && NameIs(*sound, "SelectSound"));
		sound->~MenuSound();
		::operator delete(block);
	}

	Audio::Device = savedDevice;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
