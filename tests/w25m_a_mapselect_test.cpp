// VERIFIES 0x5AE500 (MapSelect::Play_Sound)
// VERIFIES 0x5AE530 (MapSelect::Set_Pending)
// VERIFIES 0x5CF840 (MapSelectData::Find_Sound)
//
// The campaign map selection's sound helpers, converted earlier without a
// marker (wave 25b, middle range). Expected values by hand from the
// disassembly. The sound device is a pointer that is never followed (as in
// w23d_mapselect_test.cpp); MenuSound::Play is an empty function.
#include "shell/mapselect.h"

#include "audio/audiocontroller.h"
#include "runtime/wstring.h"

#include <cstdint>
#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestSounds()
{
	AudioDeviceTag * const savedDevice = Audio::Device;
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(static_cast<std::uintptr_t>(0x5550));
	{
		MapSelect screen;
		MSSfxEntry * const click = new MSSfxEntry(Wstring("Click"), Wstring("CLICK.WAV,90"));
		MSSfxEntry * const other = new MSSfxEntry(Wstring("Hover"), Wstring("HOVER.WAV"));
		screen.Data.Sounds.AddItem(click);
		screen.Data.Sounds.AddItem(other);
		Check("find sound: either case, the first", screen.Data.Find_Sound(Wstring("CLICK")) == click
			&& screen.Data.Find_Sound(Wstring("hover")) == other);
		Check("find sound: none", screen.Data.Find_Sound(Wstring("Gone")) == nullptr
			&& screen.Data.Find_Sound(Wstring()) == nullptr);
		// Played (nothing to observe: Play is empty), and nothing for a
		// null name or one without a sound.
		screen.Play_Sound(Wstring("Click"));
		screen.Play_Sound(Wstring(static_cast<char const *>(nullptr)));
		screen.Play_Sound(Wstring("Gone"));
		Check("play sound: the sounds kept", screen.Data.Sounds.Count == 2 && screen.Data.Sounds.Items[0] == click);
		Audio::Device = nullptr;
		Check("find sound: no device, none", screen.Data.Find_Sound(Wstring("Click")) == nullptr);
		screen.Play_Sound(Wstring("Click"));

		screen.Set_Pending(Wstring("VOICE"), 45);
		Check("set pending: the name and the time", screen.PendingName == "VOICE" && screen.PendingTimer.TimeLeft == 45);
		screen.Set_Pending(Wstring("NEXT"), 0);
		Check("set pending: again", screen.PendingName == "NEXT" && screen.PendingTimer.TimeLeft == 0);
		Audio::Device = reinterpret_cast<AudioDeviceTag *>(static_cast<std::uintptr_t>(0x5550));
	}
	Audio::Device = savedDevice;
}

} // namespace

int main()
{
	TestSounds();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
