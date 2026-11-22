#include "game/gameoptionsclass.h"

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "audio/volumestruct.h"
#include "audio/voxclass.h"
#include "display/displayclass.h"
#include "file/ccfileclass.h"
#include "ini/cciniclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "map/mouseclass.h"
#include "movie/movie.h"
#include "platform/window.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/fpu.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "theme/themeclass.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

GameOptionsClass GameOptionsClass::Instance; // 0xA8EB60 (initializer 0x4E7E20)

// gamemd 0x5FA350 GameOptionsClass::GameOptionsClass()
GameOptionsClass::GameOptionsClass()
{
	GameSpeed = 3;             // +0x00
	Difficulty = 1;            // +0x04
	ScrollMethod = 0;          // +0x0C
	ScrollRate = 3;            // +0x10
	AutoScroll = true;         // +0x14
	DetailLevel = 2;           // +0x18
	SidebarMode = true;        // +0x1C
	SidebarCameoText = true;   // +0x1D
	UnitActionLines = true;    // +0x1E
	Tooltips = true;           // +0x20
	InGameMusic = true;        // +0x45
	KeyForceMove1 = 0x12;      // +0x98  VK_MENU
	KeyForceMove2 = 0x12;      // +0x9C
	KeyForceFire1 = 0x11;      // +0xA0  VK_CONTROL
	KeyForceFire2 = 0x11;      // +0xA4
	ScreenWidth = -1;          // +0x24
	KeyForceSelect1 = 0x10;    // +0xA8  VK_SHIFT
	KeyForceSelect2 = 0x10;    // +0xAC
	ScreenHeight = -1;         // +0x28
	LastUnlockedSovMovie = -1; // +0x4C
	LastUnlockedAllMovie = -1; // +0x50
	ShowHidden = false;        // +0x1F
	ShellWidth = 800;          // +0x2C
	ShellHeight = 600;         // +0x30
	StretchMovies = false;     // +0x34
	AllowHiResModes = false;   // +0x35
	AllowVRAMSidebar = false;  // +0x36
	SoundVolume = 0.7f;        // +0x38  0x3F333333
	VoiceVolume = 0.7f;        // +0x3C  0x3F333333
	MovieVolume = 0.4f;        // +0x40  0x3ECCCCCD
	IsScoreRepeat = false;     // +0x44
	IsScoreShuffle = false;    // +0x46
	SoundLatency = 9;          // +0x48
	Socket = -1;               // +0x4A  0xFFFF
	NetCard = 0;               // +0x54
	KeyQueueMove1 = 0x51;      // +0xB0  'Q'
	KeyQueueMove2 = 0x51;      // +0xB4
	NetID[0] = '\0';           // +0x58  only the first byte
}

namespace {

// The place of `name` in a table ended by a null Filename (_stricmp), or
// -1.
int MovieIndex(MovieUnlockableInfo const * table, char const * name)
{
	for (int index = 0; table[index].Filename != nullptr; ++index) {
		if (Game_stricmp(name, table[index].Filename) == 0) { // 0x7C8D20
			return index;
		}
	}
	return -1;
}

// A volume capped at 1.0 (fcomp: anything not below 1.0, so not a NaN,
// becomes 1.0).
float Capped(float volume)
{
	return volume < 1.0f || volume != volume ? volume : 1.0f;
}

// The level sets are null only before the sound system starts (a state
// of this tree's stand-ins; the original reads the pointer unchecked).
void Set_Level(AudioLevelsTag * levels, float volume)
{
	// The products here are exact: a float times 16384 or 255.
	int const level = FPU::Ftol(static_cast<double>(volume) * 16384.0); // 0x7EF38C; 0x7C5F00
	if (levels != nullptr) {
		levels->Volume.Set(level); // 0x407150
	}
}

} // namespace

// gamemd 0x5FB160 GameOptionsClass::Set() (?)
void GameOptionsClass::Set()
{
	SoundVolume = Capped(SoundVolume); // +0x38
	Set_Level(Audio::EffectLevels, SoundVolume); // 0x87E748
	Debug::Log("SoundVolume = %f\n", static_cast<double>(SoundVolume));

	VoiceVolume = Capped(VoiceVolume); // +0x3C
	VoxClass::SetVolumeLevel(FPU::Ftol(static_cast<double>(VoiceVolume) * 255.0)); // 0x7EAA50; 0x752AB0
	Set_Level(Audio::SpeechLevels, VoiceVolume); // 0x87E740
	Debug::Log("VoiceVolume = %f\n", static_cast<double>(VoiceVolume));

	MovieVolume = Capped(MovieVolume); // +0x40
	Set_Level(Audio::MusicLevels, MovieVolume); // 0x87E744
	ThemeClass::Instance.SetVolume(FPU::Ftol(static_cast<double>(MovieVolume) * 255.0)); // 0x721290 on 0xA83D10
	Debug::Log("ScoreVolume = %f\n", static_cast<double>(MovieVolume));

	ThemeClass::Instance.IsScoreRepeat = IsScoreRepeat; // 0xA83D20; +0x44
	Debug::Log("ScoreRepeat is %s\n", IsScoreRepeat ? "ON" : "OFF"); // 0x82C460, 0x82C45C
	ThemeClass::Instance.IsScoreShuffle = IsScoreShuffle; // 0xA83D22; +0x46
	Debug::Log("ScoreShuffle is %s\n", IsScoreShuffle ? "ON" : "OFF");

	MouseClass::Instance.SetCameoTextShown(SidebarCameoText); // 0x6A4FF0 on 0x87F7E8; +0x1D
	TechnoClass::Set_843108(UnitActionLines); // +0x1E; 0x70D180, the value in CL
}

namespace {

// swprintf (0x7CA564) into `capacity` characters.
void Wide_Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

} // namespace

// gamemd 0x5FAD10 GameOptionsClass::Save_Settings() (?)
void GameOptionsClass::Save_Settings()
{
	CCFileClass file("RA2MD.INI"); // 0x4739F0; 0x826444
	// "Saving game settings\n" (0x833334) to the compiled-out debug print.
	CCINIClass & ini = CCINIClass::INI_RA2MD; // 0x8870C0
	Save_Settings_To(ini);
	ini.WriteCCFile(&file, false); // 0x474430, its answer dropped
	Set_Network(); // 0x5FB050
	// The file's destructor in line (0x43AE50, 0x431B80).
}

void GameOptionsClass::Save_Settings_To(CCINIClass & ini) const
{
	char const * const options = "Options"; // 0x8254DC
	ini.WriteInteger(options, "GameSpeed", GameSpeed, 0);            // +0x00; 0x5275C0
	ini.WriteInteger(options, "Difficulty", Difficulty, 0);          // +0x04
	ini.WriteInteger(options, "CampDifficulty", CampDifficulty, 0);  // +0x08
	ini.WriteInteger(options, "ScrollMethod", ScrollMethod, 0);      // +0x0C
	ini.WriteInteger(options, "ScrollRate", ScrollRate, 0);          // +0x10
	ini.WriteBool(options, "AutoScroll", AutoScroll);                // +0x14; 0x529560
	ini.WriteInteger(options, "DetailLevel", DetailLevel, 0);        // +0x18
	ini.WriteBool(options, "SidebarCameoText", SidebarCameoText);    // +0x1D
	ini.WriteBool(options, "UnitActionLines", UnitActionLines);      // +0x1E
	ini.WriteBool(options, "ShowHidden", ShowHidden);                // +0x1F
	ini.WriteBool(options, "ToolTips", Tooltips);                    // +0x20

	char const * const video = "Video"; // 0x833160
	ini.WriteInteger(video, "ScreenWidth", ScreenWidth, 0);          // +0x24
	ini.WriteInteger(video, "ScreenHeight", ScreenHeight, 0);        // +0x28
	ini.WriteBool(video, "StretchMovies", StretchMovies);            // +0x34

	char const * const audio = "Audio"; // 0x8330B4
	ini.WriteDouble(audio, "SoundVolume", static_cast<double>(SoundVolume)); // +0x38; 0x5285B0
	ini.WriteDouble(audio, "VoiceVolume", static_cast<double>(VoiceVolume)); // +0x3C
	ini.WriteDouble(audio, "ScoreVolume", static_cast<double>(MovieVolume)); // +0x40
	ini.WriteBool(audio, "IsScoreRepeat", IsScoreRepeat);            // +0x44
	ini.WriteBool(audio, "IsScoreShuffle", IsScoreShuffle);          // +0x46
	ini.WriteInteger(audio, "SoundLatency", static_cast<unsigned short>(SoundLatency), 0); // +0x48
	ini.WriteBool(audio, "InGameMusic", InGameMusic);                // +0x45

	char const * const network = "Network"; // 0x833060
	ini.WriteInteger(network, "Socket", static_cast<unsigned short>(Socket), 0); // +0x4A
	ini.WriteInteger(network, "NetCard", NetCard, 0);                // +0x54
	ini.WriteString(network, "DestNet", NetID);                      // +0x58; 0x528660
	WideChar unlocked[200];
	Wide_Format(unlocked, 200, u"%d %d", LastUnlockedSovMovie + 1, LastUnlockedAllMovie + 1); // 0x7CA564; 0x833328; +0x4C, +0x50
	for (WideChar * at = unlocked; *at != 0; ++at) {
		WideChar const flipped = static_cast<WideChar>(~*at);
		*at = flipped == 0 ? static_cast<WideChar>(0xFFFF) : flipped;
	}
	ini.WriteUnicodeString(network, "NetID", unlocked); // 0x528E00
}

// gamemd 0x5FB050 GameOptionsClass::Set_Network() (?)
void GameOptionsClass::Set_Network()
{
	unsigned short const socket = static_cast<unsigned short>(Socket); // +0x4A
	if (socket == 0xFFFF) {
		IPXManagerClass::Instance.Set_Socket(0x8813); // 0x542430 on 0xA8E9C0
	} else if (socket < 0x4000) {
		// The executable adds to EAX with only its low word loaded (the
		// high word is whatever the caller left); Set_Socket keeps the low
		// word only.
		IPXManagerClass::Instance.Set_Socket(socket + 0x4000);
	}

	std::size_t const length = std::strlen(NetID); // +0x58
	if (length == 0) {
		return;
	}
	// The executable tokenizes a copy made with operator new and never
	// frees it; a local copy here.
	std::string copy(NetID, length);
	unsigned char network[4] = {};
	int count = 0;
	// An unreadable token keeps the previous number (the first one reads
	// uninitialized stack in the executable; 0 here).
	unsigned value = 0;
	for (char * token = std::strtok(copy.data(), "."); token != nullptr; token = std::strtok(nullptr, ".")) { // 0x7C9CC2; 0x826598
		std::sscanf(token, "%x", &value); // 0x7CA530; 0x825BD4
		// Changed: from the fifth on, the executable writes the bytes on
		// past its four (into the node and the address written below, from
		// the 25th into its return address); only four are kept here.
		if (count < 4) {
			network[count] = static_cast<unsigned char>(value);
		}
		++count;
	}
	if (count < 4) {
		return;
	}
	unsigned char const node[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
	SessionClass::Instance.HasDestNet = 1; // 0xA8D5FC
	SessionClass::Instance.DestNet = IPXAddressClass(network, node, 0); // 0xA8D600; 0x53ECE0
}

// gamemd 0x5FA4A0 GameOptionsClass::SetScoreVolume(float, bool) (?)
void GameOptionsClass::SetScoreVolume(float volume, bool)
{
	MovieVolume = Capped(volume); // +0x40
	Set_Level(Audio::MusicLevels, MovieVolume); // 0x87E744
	ThemeClass::Instance.SetVolume(FPU::Ftol(static_cast<double>(MovieVolume) * 255.0)); // 0x7EAA50; 0x721290 on 0xA83D10
	Debug::Log("ScoreVolume = %f\n", static_cast<double>(MovieVolume));
}

// gamemd 0x5FA510 GameOptionsClass::SetSoundVolume(float, bool) (?)
void GameOptionsClass::SetSoundVolume(float volume, bool play)
{
	SoundVolume = Capped(volume); // +0x38
	Set_Level(Audio::EffectLevels, SoundVolume); // 0x87E748
	if (play) {
		VocClass::PlayGlobal(RulesClass::Instance->GenericBeep, 0x2000, 1.0f, nullptr); // +0x710; 0x750920
	}
	Debug::Log("SoundVolume = %f\n", static_cast<double>(SoundVolume));
}

// gamemd 0x5FA590 GameOptionsClass::SetVoiceVolume(float, bool) (?)
void GameOptionsClass::SetVoiceVolume(float volume, bool play)
{
	VoiceVolume = Capped(volume); // +0x3C
	VoxClass::SetVolumeLevel(FPU::Ftol(static_cast<double>(VoiceVolume) * 255.0)); // 0x752AB0
	Set_Level(Audio::SpeechLevels, VoiceVolume); // 0x87E740
	if (play) {
		VocClass::PlayGlobal(RulesClass::Instance->GenericBeep, 0x2000, VoiceVolume, nullptr);
	}
	Debug::Log("VoiceVolume = %f\n", static_cast<double>(VoiceVolume));
}

// gamemd 0x55FAA0 Apply_Options_Dialog(HWND) (?)
void Apply_Options_Dialog(void * dialog)
{
	GameOptionsClass & options = GameOptionsClass::Instance; // 0xA8EB60
	unsigned const position = 0x400; // WM_USER: a slider's position
	unsigned const checked = 0xF0;   // BM_GETCHECK
	if (void * control = Platform::Get_Dialog_Item(dialog, 0x52B)) {
		int const detail = Platform::Send_Message(control, position, 0, 0) != 0 ? 2 : 0;
		if (options.DetailLevel != detail) { // +0x18
			options.DetailLevel = detail;
			DisplayClass::Instance.ResetAllLighting(); // 0x4AE450 on 0x87F7E8
		}
	}
	if (void * control = Platform::Get_Dialog_Item(dialog, 0x50F)) {
		options.Difficulty = static_cast<int>(Platform::Send_Message(control, position, 0, 0)); // +0x04
	}
	if (void * control = Platform::Get_Dialog_Item(dialog, 0x601)) {
		options.UnitActionLines = Platform::Send_Message(control, checked, 0, 0) == 1; // +0x1E
		TechnoClass::Set_843108(options.UnitActionLines); // 0x70D180, the value in CL
	}
	if (void * control = Platform::Get_Dialog_Item(dialog, 0x604)) {
		options.ShowHidden = Platform::Send_Message(control, checked, 0, 0) == 1; // +0x1F
	}
	if (void * control = Platform::Get_Dialog_Item(dialog, 0x602)) {
		options.Tooltips = Platform::Send_Message(control, checked, 0, 0) == 1; // +0x20
	}
	if (void * control = Platform::Get_Dialog_Item(dialog, 0x52A)) {
		options.ScrollRate = 6 - static_cast<int>(Platform::Send_Message(control, position, 0, 0)); // +0x10
	}
	// The sliders' positions x 0.1 (0x7E3860) stored to a float, both
	// chopped.
	auto const volume = [](std::intptr_t at) {
		return FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(static_cast<int>(at)), 0.1));
	};
	if (void * control = Platform::Get_Dialog_Item(dialog, 0x52F)) {
		options.SetScoreVolume(volume(Platform::Send_Message(control, position, 0, 0)), false);
		if (options.MovieVolume == 0.0f) { // 0xA8EBA0; 0x7E1748
			ThemeClass & theme = ThemeClass::Instance; // 0xA83D10
			int const index = theme.LastTheme != -1 ? theme.LastTheme : theme.QueuedTheme; // +0x04; +0x08
			theme.Queue(index); // 0x720B20
			theme.Stop(false);  // 0x720EA0
		}
	}
	if (void * control = Platform::Get_Dialog_Item(dialog, 0x532)) {
		options.SetSoundVolume(volume(Platform::Send_Message(control, position, 0, 0)), false);
	}
	if (void * control = Platform::Get_Dialog_Item(dialog, 0x536)) {
		options.SetVoiceVolume(volume(Platform::Send_Message(control, position, 0, 0)), false);
	}
}

// gamemd 0x5FBF80 GameOptionsClass::UnlockMovie(const char *) (?)
void GameOptionsClass::UnlockMovie(char const * name)
{
	int const soviet = MovieIndex(MovieUnlockableInfo::Soviet, name); // 0x832CA0
	if (LastUnlockedSovMovie < soviet) { // +0x4C
		LastUnlockedSovMovie = soviet;
	}
	int const allied = MovieIndex(MovieUnlockableInfo::Allied, name); // 0x832C30
	if (LastUnlockedAllMovie < allied) { // +0x50
		LastUnlockedAllMovie = allied;
	}
}

// gamemd 0x5FB2E0 GameOptionsClass::GetAnimSpeed(int)
int GameOptionsClass::GetAnimSpeed(int rate) const
{
	// The table at 0x832D0C: one row per rate 1 to 4, one column per game
	// speed 0 to 7 (the executable indexes from 0x832CEC with rate * 8).
	static int const Table[4][8] = {
		{2, 2, 1, 1, 1, 1, 1, 1},
		{3, 3, 3, 2, 2, 2, 1, 1},
		{5, 4, 4, 3, 3, 2, 2, 1},
		{7, 6, 5, 4, 4, 4, 3, 2},
	};
	if (rate == 0) {
		return 0;
	}
	if (rate < 5) {
		// Deliberate change: a negative rate or a game speed outside 0 to
		// 7 reads other data around the table in the original; here it
		// answers 0.
		if (rate < 0 || GameSpeed < 0 || GameSpeed > 7) {
			return 0;
		}
		return Table[rate - 1][GameSpeed];
	}
	// Signed division; a game speed of -1 divides by zero in the original
	// as well.
	return (rate << 3) / (GameSpeed + 1);
}

// gamemd 0x5FBF70 GameOptionsClass::GetScrollMethod() (?)
int GameOptionsClass::GetScrollMethod() const
{
	return ScrollMethod; // +0x0C
}
