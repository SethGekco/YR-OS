// GameOptionsClass: the scroll method, the three volumes and the in-game
// options dialog's settings (wave 18b, middle range), on the wave 10a
// world (its cells take the lighting reset, seen as the one plain light
// LightConvertClass::ResetAll leaves in the emptied list, as in
// tests/w18l_gamecontrols_test.cpp). Expected values by hand from
// the disassembly: levels are volume x 16384 and x 255 truncated (exact
// products), the sliders' positions x 0.1 chopped to a float.
//
// Set (the options handed to the sound system, the music player and the
// action lines) and Set_Network (the socket and the destination network
// from NetID) likewise by hand.
//
// Not covered: the music player's queue and stop on a music volume of 0
// and the beep (no sound device or voices in a test: both do nothing).
// VERIFIES 0x5FBF70
// VERIFIES 0x5FB160
// VERIFIES 0x5FB050
// VERIFIES 0x5FA4A0
// VERIFIES 0x5FA510
// VERIFIES 0x5FA590
// VERIFIES 0x55FAA0
#include "w10a_world.h"

#include "audio/audiocontroller.h"
#include "audio/volumestruct.h"
#include "audio/voxclass.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "lighting/lightconvertclass.h"
#include "platform/window.h"
#include "runtime/fpu.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "theme/themeclass.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>

using namespace W10a;

namespace {

class FakeSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

AudioLevelsTag music{};
AudioLevelsTag effects{};
AudioLevelsTag speech{};

// The level asked for at once: Immediate set, the target `level` << 16.
bool Asked(AudioLevelsTag const & levels, int level)
{
	return (levels.Volume.Flags & VolumeStruct::Immediate) != 0
		&& levels.Volume.Target == static_cast<int>(static_cast<unsigned>(level) << 16);
}

void Reset_Levels()
{
	music = AudioLevelsTag{};
	effects = AudioLevelsTag{};
	speech = AudioLevelsTag{};
}

void TestSet()
{
	GameOptionsClass options;
	options.SoundVolume = 1.5f;
	options.VoiceVolume = 0.5f;
	options.MovieVolume = 0.25f;
	options.IsScoreRepeat = true;
	options.IsScoreShuffle = false;
	options.UnitActionLines = true;
	ThemeClass::Instance.IsScoreShuffle = true;
	TechnoClass::Set_843108(false);
	Reset_Levels();
	options.Set();
	Check("set: the sound volume capped, its level 16384", options.SoundVolume == 1.0f && Asked(effects, 16384));
	// 0.5 x 255 = 127.5 and 0.25 x 255 = 63.75, truncated.
	Check("set: the voice level 8192, the announcer's 127", Asked(speech, 8192) && VoxClass::VolumeLevel == 127);
	Check("set: the music level 4096, the player's volume 63", Asked(music, 4096) && ThemeClass::Instance.Volume == 63);
	Check("set: repeat and shuffle copied", ThemeClass::Instance.IsScoreRepeat && !ThemeClass::Instance.IsScoreShuffle);
	Check("set: the action lines told", TechnoClass::Flag_843108);

	options.SoundVolume = 0.0f;
	options.VoiceVolume = 1.0f;
	options.MovieVolume = 1.0f;
	options.IsScoreRepeat = false;
	options.IsScoreShuffle = true;
	options.UnitActionLines = false;
	options.Set();
	Check("set again: levels 0, 16384, 16384", Asked(effects, 0) && Asked(speech, 16384) && Asked(music, 16384));
	Check("set again: the announcer's 255, the player's 255", VoxClass::VolumeLevel == 255
		&& ThemeClass::Instance.Volume == 255);
	Check("set again: repeat off, shuffle on, no action lines", !ThemeClass::Instance.IsScoreRepeat
		&& ThemeClass::Instance.IsScoreShuffle && !TechnoClass::Flag_843108);
	ThemeClass::Instance.IsScoreShuffle = false;
}

// The destination network's four bytes.
bool NetworkIs(unsigned char a, unsigned char b, unsigned char c, unsigned char d)
{
	unsigned char network[4] = {};
	unsigned char node[6] = {};
	SessionClass::Instance.DestNet.Get(network, node);
	unsigned char const all[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
	return network[0] == a && network[1] == b && network[2] == c && network[3] == d
		&& std::memcmp(node, all, 6) == 0;
}

void TestSetNetwork()
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	int const savedProtocol = IPXAddressClass::Protocol;
	IPXAddressClass::Protocol = 1; // the network number kept
	GameOptionsClass options;
	options.Socket = -1;

	// Socket -1: 0x8813, its bytes swapped; no NetID, no destination.
	session.HasDestNet = 0;
	ipx.Socket = 0;
	options.Set_Network();
	Check("network: socket -1 gives 0x8813", ipx.Socket == 0x1388);
	Check("network: no NetID, no destination", session.HasDestNet == 0);
	// Below 0x4000: moved up by 0x4000.
	options.Socket = 0x100;
	options.Set_Network();
	Check("network: socket 0x100 gives 0x4100", ipx.Socket == 0x0041);
	// 0x4000 or more: the socket left alone.
	options.Socket = 0x5000;
	ipx.Socket = 0xABCD;
	options.Set_Network();
	Check("network: socket 0x5000, nothing", ipx.Socket == 0xABCD);

	// Four hexadecimal numbers: the destination network, the broadcast
	// node.
	std::strcpy(options.NetID, "1.2.a.ff");
	options.Set_Network();
	Check("network: four numbers", session.HasDestNet == 1 && NetworkIs(0x01, 0x02, 0x0A, 0xFF));
	// Three: nothing.
	session.HasDestNet = 0;
	session.DestNet = IPXAddressClass();
	std::strcpy(options.NetID, "1.2.3");
	options.Set_Network();
	Check("network: three numbers, nothing", session.HasDestNet == 0);
	// Five: the first four.
	std::strcpy(options.NetID, "10.20.30.40.50");
	options.Set_Network();
	Check("network: five numbers, the first four", session.HasDestNet == 1 && NetworkIs(0x10, 0x20, 0x30, 0x40));
	// An unreadable number keeps the one before (0 for the first here).
	std::strcpy(options.NetID, "5.y.3.4");
	options.Set_Network();
	Check("network: an unreadable number repeats the one before", NetworkIs(0x05, 0x05, 0x03, 0x04));
	std::strcpy(options.NetID, "x.2.3.4");
	options.Set_Network();
	Check("network: an unreadable first number is 0", NetworkIs(0x00, 0x02, 0x03, 0x04));
	Check("network: NetID itself unchanged", std::strcmp(options.NetID, "x.2.3.4") == 0);

	session.HasDestNet = 0;
	session.DestNet = IPXAddressClass();
	ipx.Socket = 0;
	IPXAddressClass::Protocol = savedProtocol;
}

void TestScrollMethod()
{
	GameOptionsClass options;
	options.ScrollMethod = 7;
	CheckIs("scroll method", options.GetScrollMethod(), 7);
}

void TestVolumes()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	Reset_Levels();
	options.SetScoreVolume(0.5f, true);
	Check("score: kept", options.MovieVolume == 0.5f);
	Check("score: music level 8192", Asked(music, 8192));
	CheckIs("score: the player's volume 127", ThemeClass::Instance.Volume, 127);
	options.SetScoreVolume(1.5f, false);
	Check("score: capped at 1.0", options.MovieVolume == 1.0f && Asked(music, 16384));
	CheckIs("score: the player's volume 255", ThemeClass::Instance.Volume, 255);
	options.SetScoreVolume(0.3f, false);
	// 0.3f is 0.300000011920928955078125: x 16384 = 4915.2.., x 255 = 76.50..
	Check("score: 0.3 truncated", Asked(music, 4915) && ThemeClass::Instance.Volume == 76);
	options.SetScoreVolume(NAN, false);
	Check("score: a NaN is kept, its level the indefinite low word 0",
		std::isnan(options.MovieVolume) && Asked(music, 0) && ThemeClass::Instance.Volume == 0);

	Reset_Levels();
	options.SetSoundVolume(0.25f, true); // the beep: no voices, nothing
	Check("sound: kept, effects level 4096", options.SoundVolume == 0.25f && Asked(effects, 4096));
	Check("sound: the other levels untouched", music.Volume.Target == 0 && speech.Volume.Target == 0);
	options.SetSoundVolume(2.0f, false);
	Check("sound: capped", options.SoundVolume == 1.0f && Asked(effects, 16384));

	Reset_Levels();
	options.SetVoiceVolume(0.75f, false);
	Check("voice: kept, speech level 12288", options.VoiceVolume == 0.75f && Asked(speech, 12288));
	CheckIs("voice: the announcer's level 191", VoxClass::VolumeLevel, 191);
	options.SetVoiceVolume(1.0f, true);
	Check("voice: 1.0", Asked(speech, 16384) && VoxClass::VolumeLevel == 255);
}

// The dialog's controls by id: each control is its own map entry; the
// answer to WM_USER (a slider) or BM_GETCHECK is its value.
std::map<int, std::intptr_t> controls;
std::map<void *, int> ids;
std::map<int, int> asked;

void * Item(void * dialog, int id)
{
	if (dialog == nullptr || controls.count(id) == 0) {
		return nullptr;
	}
	return &controls[id];
}

std::intptr_t Send(void * window, unsigned message, std::uintptr_t, std::intptr_t)
{
	for (auto & [id, value] : controls) {
		if (&value == window) {
			++asked[id];
			bool const slider = id == 0x52B || id == 0x50F || id == 0x52A || id == 0x52F || id == 0x532 || id == 0x536;
			if ((slider && message == 0x400) || (!slider && message == 0xF0)) {
				return value;
			}
			return -99; // the wrong message
		}
	}
	return 0;
}

void TestDialog()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	Platform::DialogItemHandler = Item;
	Platform::SendMessageHandler = Send;
	int dialog = 0;

	// No controls: nothing changes.
	options.DetailLevel = 1;
	options.Difficulty = 4;
	options.ScrollRate = 9;
	options.UnitActionLines = options.ShowHidden = options.Tooltips = true;
	options.MovieVolume = options.SoundVolume = options.VoiceVolume = 0.5f;
	controls.clear();
	Apply_Options_Dialog(&dialog);
	Check("dialog: no controls, nothing", options.DetailLevel == 1 && options.Difficulty == 4 && options.ScrollRate == 9
		&& options.UnitActionLines && options.ShowHidden && options.Tooltips && options.MovieVolume == 0.5f);

	// Every control.
	controls = {{0x52B, 3}, {0x50F, 2}, {0x601, 1}, {0x604, 0}, {0x602, 2}, {0x52A, 4}, {0x52F, 7}, {0x532, 3},
		{0x536, 10}};
	asked.clear();
	Reset_Levels();
	TechnoClass::Set_843108(false);
	LightConvertClass::Array.Clear();
	Apply_Options_Dialog(&dialog);
	CheckIs("dialog: detail 2 (a position not 0)", options.DetailLevel, 2);
	CheckIs("dialog: a new detail level resets the lighting", LightConvertClass::Array.Count, 1);
	CheckIs("dialog: Difficulty the slider's position", options.Difficulty, 2);
	Check("dialog: action lines checked (1), told", options.UnitActionLines && TechnoClass::Flag_843108);
	Check("dialog: hidden unchecked, tooltips 2 is not checked", !options.ShowHidden && !options.Tooltips);
	CheckIs("dialog: scroll rate 6 - 4", options.ScrollRate, 2);
	float const seven = FPU::Chop_To_Float(FPU::Chop_Multiply(7.0, 0.1));
	Check("dialog: music 0.7 chopped", options.MovieVolume == seven && Asked(music, 11468));
	Check("dialog: sound 0.3 chopped", options.SoundVolume == FPU::Chop_To_Float(FPU::Chop_Multiply(3.0, 0.1))
		&& Asked(effects, 4915));
	Check("dialog: voice 1.0", options.VoiceVolume == 1.0f && Asked(speech, 16384));
	bool once = true;
	for (auto const & [id, count] : asked) {
		once = once && count == 1;
	}
	Check("dialog: each control asked once", once && asked.size() == 9);

	// The same detail level: no reset.
	LightConvertClass::Array.Clear();
	controls = {{0x52B, 5}};
	Apply_Options_Dialog(&dialog);
	Check("dialog: detail 2 again, no reset", options.DetailLevel == 2 && LightConvertClass::Array.Count == 0);
	// Position 0 gives 0.
	controls = {{0x52B, 0}};
	Apply_Options_Dialog(&dialog);
	Check("dialog: detail 0, reset", options.DetailLevel == 0 && LightConvertClass::Array.Count == 1);

	// A music volume of 0 (the theme's queue and stop do nothing here).
	controls = {{0x52F, 0}};
	Apply_Options_Dialog(&dialog);
	Check("dialog: music 0", options.MovieVolume == 0.0f);

	controls.clear();
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	TechnoClass::Set_843108(false);
}

} // namespace

int main()
{
	static World theWorld;
	FakeSurface surface;
	ScreenSurface::Primary = &surface;
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
	LightConvertClass::Array.Clear();
	Audio::MusicLevels = &music;
	Audio::EffectLevels = &effects;
	Audio::SpeechLevels = &speech;

	TestSet();
	TestSetNetwork();
	TestScrollMethod();
	TestVolumes();
	TestDialog();

	Audio::MusicLevels = nullptr;
	Audio::EffectLevels = nullptr;
	Audio::SpeechLevels = nullptr;
	// The lights the resets made, taken off the cells.
	MapClass::Instance.CellIteratorReset();
	while (CellClass * const each = MapClass::Instance.CellIteratorNext()) {
		each->LightConvert = nullptr;
	}
	MapClass::InvalidCell.LightConvert = nullptr;
	ScreenSurface::Primary = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
