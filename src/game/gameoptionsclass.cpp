#include "game/gameoptionsclass.h"

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "audio/volumestruct.h"
#include "audio/voxclass.h"
#include "command/commandclass.h"
#include "display/displayclass.h"
#include "file/ccfileclass.h"
#include "ini/cciniclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "library/performance.h"
#include "map/mouseclass.h"
#include "movie/movie.h"
#include "platform/window.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "game/globals.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/keymapchecks.h"
#include "platform/windowops.h"
#include "platform/wcsicmp.h"
#include "game/init.h"
#include "file/rawfileclass.h"

#include <cctype>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

// gamemd 0x4E7E20 GameOptionsClass::Instance initializer (?)
// The initializer tail-calls the constructor (0x5FA350) on 0xA8EB60; no
// exit routine.
GameOptionsClass GameOptionsClass::Instance; // 0xA8EB60

bool Game::AllowModeToggle = false; // 0xA8ED63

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
	if constexpr (Library::Points) {
		// LIBRARY Performance (Udo's Revenge): its settings beside.
		Library::Performance::Save_Settings(ini);
	}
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
		// Modelling: from the fifth on, the executable writes the bytes on
		// past its four (into the node and the address written below, from
		// the 25th into its return address); the stack frame is not laid
		// out as the executable's, so only four are kept here.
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
	// The executable's data from 0x832BEC to 0x832DEC: the table (words 72
	// to 103) and what lies around it (tables of pointers, and text), which
	// a negative rate or a game speed outside 0 to 7 reads as speeds.
	static unsigned const Image[128] = {
		0x646E756F, 0x00000000, 0x73757243, 0x756F5368, 0x0000646E, 0x68706C41, 0x616D4961, 0x00006567,
		0x20000800, 0x00100400, 0x80000010, 0x04000040, 0x00000000, 0x0082618C, 0x00832F64, 0xFFFFFFFF,
		0x00000000, 0x00832F58, 0x00832F48, 0x00000002, 0x00832F3C, 0x00832F2C, 0x00000002, 0x00832F20,
		0x00832F10, 0x00000002, 0x00832F04, 0x00832EF4, 0x00000002, 0x00832EE8, 0x00832ED8, 0x00000002,
		0x00832ECC, 0x00832EBC, 0x00000002, 0x00832EB0, 0x00832EA0, 0x00000002, 0x00832E94, 0x00832E80,
		0x00000002, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00832E74, 0x00832E64, 0x00000002,
		0x00832E58, 0x00832E48, 0x00000002, 0x00832E3C, 0x00832E2C, 0x00000002, 0x00832E20, 0x00832E10,
		0x00000002, 0x00832E04, 0x00832DF4, 0x00000002, 0x00832DE8, 0x00832DD8, 0x00000002, 0x00832DCC,
		0x00832DBC, 0x00000002, 0x00832DB0, 0x00832D9C, 0x00000002, 0x00000000, 0x00000000, 0x00000000,
		0x00000002, 0x00000002, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001, 0x00000001,
		0x00000003, 0x00000003, 0x00000003, 0x00000002, 0x00000002, 0x00000002, 0x00000001, 0x00000001,
		0x00000005, 0x00000004, 0x00000004, 0x00000003, 0x00000003, 0x00000002, 0x00000002, 0x00000001,
		0x00000007, 0x00000006, 0x00000005, 0x00000004, 0x00000004, 0x00000004, 0x00000003, 0x00000002,
		0xFFFFFFFF, 0x486E6957, 0x656B746F, 0x00007379, 0x656D614E, 0x766F533A, 0x616E6946, 0x766F4D6C,
		0x00006569, 0x5F383053, 0x65303046, 0x00000000, 0x656D614E, 0x766F533A, 0x444D3730, 0x00000000,
		0x5F373053, 0x65303046, 0x00000000, 0x656D614E, 0x766F533A, 0x444D3630, 0x00000000, 0x5F363053,
	};
	// LIBRARY Performance (Udo's Revenge): a local game's animations take
	// the 30-a-second speed's steps at every one of its speeds.
	int const speed = Library::Points ? Library::Performance::Anim_Column(GameSpeed) : GameSpeed;
	if (rate == 0) {
		return 0;
	}
	if (rate < 5) {
		if constexpr (Fixes::Enabled) {
			// FIX anim-speed-index: the executable reads the word at
			// 0x832CEC + (rate * 8 + GameSpeed) * 4 unchecked, so a
			// negative rate or a game speed outside 0 to 7 takes the data
			// around the table (pointers, text) as the speed; this answers
			// 0 for them.
			if (rate < 0 || speed < 0 || speed > 7) {
				return 0;
			}
			return Table[rate - 1][speed];
		} else {
			long long const word = static_cast<long long>(rate) * 8 + speed + 64; // into Image
			if (word >= 0 && word < 128) {
				return static_cast<int>(Image[word]);
			}
			// Modelling: farther from the table than the 0x200 bytes held
			// here the executable reads on through its image (or faults
			// outside it); 0 here.
			return 0;
		}
	}
	// Signed division; a game speed of -1 divides by zero in the original
	// as well.
	return (rate << 3) / (speed + 1);
}

// gamemd 0x5FBF70 GameOptionsClass::GetScrollMethod() (?)
int GameOptionsClass::GetScrollMethod() const
{
	return ScrollMethod; // +0x0C
}

// gamemd 0x5FA430 GameOptionsClass::One_Time() (?)
void GameOptionsClass::One_Time()
{
}

namespace {

char const * On_Off(bool value)
{
	return value ? "ON" : "OFF"; // 0x82C460, 0x82C45C
}

// A volume read as a double and capped at 1.0 (fcom against 1.0: anything
// not below it, so not a NaN, becomes 1.0).
double Capped_Double(double volume)
{
	return volume < 1.0 || volume != volume ? volume : 1.0;
}

// wcstol base 10 (0x7CB9B8) of a token: blanks, a sign and the digits;
// out of range saturates as the runtime's does.
long long Wide_To_Long(WideChar const * text)
{
	while (*text == u' ' || (*text >= 0x09 && *text <= 0x0D)) {
		++text;
	}
	bool negative = false;
	if (*text == u'-' || *text == u'+') {
		negative = *text == u'-';
		++text;
	}
	long long value = 0;
	for (; *text >= u'0' && *text <= u'9'; ++text) {
		value = value * 10 + (*text - u'0');
		if (value > 0x80000000LL) {
			value = 0x80000000LL;
		}
	}
	if (!negative && value > 0x7FFFFFFFLL) {
		return 0x7FFFFFFFLL;
	}
	return negative ? -value : value;
}

// wcstok (0x7CB911) with L" " (0x82083C): the next token from `*next`,
// null when none is left.
WideChar * Next_Token(WideChar *& next)
{
	while (*next == u' ') {
		++next;
	}
	if (*next == 0) {
		return nullptr;
	}
	WideChar * const start = next;
	while (*next != 0 && *next != u' ') {
		++next;
	}
	if (*next != 0) {
		*next++ = 0;
	}
	return start;
}

// A 32-bit wcstol answer less one (dec: the lowest wraps to the highest).
int Less_One(long long value)
{
	return static_cast<int>(static_cast<std::uint32_t>(value) - 1u);
}

// A level set asked for a volume read as a double times 16384 (exact),
// truncated; null level sets as in Set_Level.
void Set_Level_From(AudioLevelsTag * levels, double volume)
{
	int const level = FPU::Ftol(volume * 16384.0); // 0x7EF38C; 0x7C5F00
	if (levels != nullptr) {
		levels->Volume.Set(level); // 0x407150
	}
}

} // namespace

// gamemd 0x5FA620 GameOptionsClass::Load_Settings() (?)
void GameOptionsClass::Load_Settings()
{
	// "--------- Loading SUN.INI settings ---------------" (0x8332F4) and
	// each value below go to the compiled-out debug print (0x4068E0).
	CCINIClass & ini = CCINIClass::INI_RA2MD; // 0x8870C0
	char const * const options = "Options"; // 0x8254DC
	GameSpeed = ini.ReadInteger(options, "GameSpeed", GameSpeed); // +0x00; 0x5276D0
	Debug::Log("GameSpeed = %d\n", GameSpeed);
	if constexpr (Library::Points) {
		// LIBRARY Performance (Udo's Revenge): [Performance] SpeedLevel=,
		// RenderFPS=, BusyRenderFPS=.
		Library::Performance::Load_Settings(ini, GameSpeed);
	}
	int difficulty = ini.ReadInteger(options, "Difficulty", Difficulty); // +0x04
	if (difficulty > 3) {
		difficulty = 4;
	}
	Difficulty = difficulty < 1 ? 0 : difficulty;
	Debug::Log("Difficulty = %d\n", Difficulty);
	int campaign = ini.ReadInteger(options, "CampDifficulty", CampDifficulty); // +0x08
	if (campaign > 1) {
		campaign = 2;
	}
	CampDifficulty = campaign < 1 ? 0 : campaign;
	Debug::Log("CampDifficulty = %d\n", CampDifficulty);
	ScrollMethod = ini.ReadInteger(options, "ScrollMethod", ScrollMethod); // +0x0C
	Debug::Log("ScrollMethod = %d\n", ScrollMethod);
	ScrollRate = ini.ReadInteger(options, "ScrollRate", ScrollRate); // +0x10
	Debug::Log("ScrollRate = %d\n", ScrollRate);
	AutoScroll = ini.ReadBool(options, "AutoScroll", AutoScroll); // +0x14; 0x5295F0
	Debug::Log("AutoScroll is %s\n", On_Off(AutoScroll));
	int detail = ini.ReadInteger(options, "DetailLevel", DetailLevel); // +0x18
	if (detail > 1) {
		detail = 2;
	}
	DetailLevel = detail < 1 ? 0 : detail;
	Debug::Log("DetailLevel = %d\n", DetailLevel);
	SidebarMode = true; // +0x1C
	Debug::Log("SideBar on %s\n", "RIGHT"); // 0x833200, 0x833210
	SidebarCameoText = ini.ReadBool(options, "SidebarCameoText", SidebarCameoText); // +0x1D
	Debug::Log("Sidebar Text is %s\n", On_Off(SidebarCameoText));
	UnitActionLines = ini.ReadBool(options, "UnitActionLines", UnitActionLines); // +0x1E
	Debug::Log("ActionLines are %s\n", On_Off(UnitActionLines));
	ShowHidden = ini.ReadBool(options, "ShowHidden", ShowHidden); // +0x1F
	Debug::Log("ShowHidden is %s\n", On_Off(ShowHidden));
	Tooltips = ini.ReadBool(options, "ToolTips", Tooltips); // +0x20
	Debug::Log("ToolTips are %s\n", On_Off(Tooltips));

	char const * const video = "Video"; // 0x833160
	ScreenWidth = ini.ReadInteger(video, "ScreenWidth", ScreenWidth);    // +0x24
	ScreenHeight = ini.ReadInteger(video, "ScreenHeight", ScreenHeight); // +0x28
	Debug::Log("Resolution = %d X %d\n", ScreenWidth, ScreenHeight);
	bool const stretch = ini.ReadBool(video, "StretchMovies", StretchMovies); // +0x34
	StretchMovies = stretch && Game::CanStretchBlit; // 0x8A0DEE
	Debug::Log("StretchMovies is %s\n", On_Off(StretchMovies));
	AllowHiResModes = ini.ReadBool(video, "AllowHiResModes", AllowHiResModes); // +0x35
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 resolutions (0.1): AllowHiResModes on, the modes
		// up to 4096 x 4096 offered (not written back).
		if (Library::Gamma1::Hi_Res_Modes()) {
			AllowHiResModes = true;
		}
	}
	Debug::Log("AllowHiRes is %s\n", On_Off(AllowHiResModes));
	Game::AllowModeToggle = ini.ReadBool(video, "AllowModeToggle", Game::AllowModeToggle); // 0xA8ED63
	AllowVRAMSidebar = ini.ReadBool(video, "AllowVRAMSidebar", AllowVRAMSidebar); // +0x36

	// The volumes: the double read is kept on the FPU stack for the
	// products that follow the store (fsts), the stored float reloaded for
	// the others. Under the game's chopping mode a product by 255 can come
	// out one lower than the nearest-rounded one, hence FPU::Chop_Multiply.
	char const * const audio = "Audio"; // 0x8330B4
	double const sound = Capped_Double(ini.ReadDouble(audio, "SoundVolume", static_cast<double>(SoundVolume))); // 0x5283D0; 0x7E1718
	SoundVolume = FPU::Chop_To_Float(sound); // +0x38
	Set_Level_From(Audio::EffectLevels, sound); // 0x87E748
	Debug::Log("SoundVolume = %f\n", static_cast<double>(SoundVolume));

	double const voice = Capped_Double(ini.ReadDouble(audio, "VoiceVolume", static_cast<double>(VoiceVolume)));
	VoiceVolume = FPU::Chop_To_Float(voice); // +0x3C
	VoxClass::SetVolumeLevel(FPU::Ftol(FPU::Chop_Multiply(voice, 255.0))); // 0x7EAA50; 0x7C5F00, 0x752AB0
	Set_Level(Audio::SpeechLevels, VoiceVolume); // 0x87E740
	Debug::Log("VoiceVolume = %f\n", static_cast<double>(VoiceVolume));

	double const score = Capped_Double(ini.ReadDouble(audio, "ScoreVolume", static_cast<double>(MovieVolume)));
	MovieVolume = FPU::Chop_To_Float(score); // +0x40
	Set_Level_From(Audio::MusicLevels, score); // 0x87E744
	ThemeClass::Instance.SetVolume(FPU::Ftol(FPU::Chop_Multiply(MovieVolume, 255.0))); // 0x721290 on 0xA83D10
	Debug::Log("ScoreVolume = %f\n", static_cast<double>(MovieVolume));

	IsScoreRepeat = ini.ReadBool(audio, "IsScoreRepeat", IsScoreRepeat); // +0x44
	ThemeClass::Instance.IsScoreRepeat = IsScoreRepeat; // 0xA83D20
	Debug::Log("ScoreRepeat is %s\n", On_Off(IsScoreRepeat));
	IsScoreShuffle = ini.ReadBool(audio, "IsScoreShuffle", IsScoreShuffle); // +0x46
	ThemeClass::Instance.IsScoreShuffle = IsScoreShuffle; // 0xA83D22
	Debug::Log("ScoreShuffle is %s\n", On_Off(IsScoreShuffle));
	InGameMusic = ini.ReadBool(audio, "InGameMusic", InGameMusic); // +0x45

	char const * const network = "Network"; // 0x833060
	LastUnlockedSovMovie = -1; // +0x4C
	LastUnlockedAllMovie = -1; // +0x50
	WideChar unlocked[202];
	ini.ReadUnicodeString(network, "NetID", u"", unlocked, 200); // 0x887734; 0x528F00
	if (unlocked[0] != 0) {
		WideChar * at = unlocked;
		do {
			WideChar const flipped = static_cast<WideChar>(~*at);
			*at = flipped == 0 ? static_cast<WideChar>(0xFFFF) : flipped;
			++at;
		} while (*at != 0);
		WideChar * next = unlocked;
		if (WideChar const * const first = Next_Token(next)) {
			LastUnlockedSovMovie = Less_One(Wide_To_Long(first)); // 0x7CB9B8 base 10
			if (WideChar const * const second = Next_Token(next)) {
				LastUnlockedAllMovie = Less_One(Wide_To_Long(second));
			}
		}
	}
	if (LastUnlockedSovMovie < -1 || LastUnlockedSovMovie > 7) {
		LastUnlockedSovMovie = -1;
	}
	if (LastUnlockedAllMovie < -1 || LastUnlockedAllMovie > 7) {
		LastUnlockedAllMovie = -1;
	}
	SoundLatency = static_cast<short>(ini.ReadInteger(audio, "SoundLatency", static_cast<unsigned short>(SoundLatency))); // +0x48
	Debug::Log("Emulated sound card latency default = %d\n", static_cast<unsigned short>(SoundLatency));
	Socket = static_cast<short>(ini.ReadInteger(network, "Socket", static_cast<unsigned short>(Socket))); // +0x4A
	NetCard = ini.ReadInteger(network, "NetCard", NetCard); // +0x54
	// DestNet goes into NetID with room for 64 bytes: NetID and the 32
	// bytes after it (+0x78). Read into a copy of those 64 bytes and
	// copied back, so the bytes it leaves alone stay as they were.
	char destination[0x40];
	std::memcpy(destination, NetID, sizeof NetID);
	std::memcpy(destination + sizeof NetID, unknown_78, sizeof unknown_78);
	ini.ReadString(network, "DestNet", "", destination, sizeof destination); // 0x889F64; 0x528A10
	std::memcpy(NetID, destination, sizeof NetID);
	std::memcpy(unknown_78, destination + sizeof NetID, sizeof unknown_78);
	// "--------- Complete -------------------------------" (0x832FD8).

	MouseClass::Instance.SetCameoTextShown(SidebarCameoText); // 0x6A4FF0 on 0x87F7E8; +0x1D
	TechnoClass::Set_843108(UnitActionLines); // +0x1E; 0x70D180, the value in CL
	Set_Network(); // 0x5FB050
}

// gamemd 0x5FA440 GameOptionsClass::SetScoreShuffle(bool) (?)
void GameOptionsClass::SetScoreShuffle(bool shuffle)
{
	IsScoreShuffle = shuffle; // +0x46
	ThemeClass::Instance.IsScoreShuffle = shuffle; // 0xA83D22
	Debug::Log("ScoreShuffle is %s\n", On_Off(IsScoreShuffle)); // 0x832F74
}

// gamemd 0x5FA470 GameOptionsClass::SetScoreRepeat(bool) (?)
void GameOptionsClass::SetScoreRepeat(bool repeat)
{
	IsScoreRepeat = repeat; // +0x44
	ThemeClass::Instance.IsScoreRepeat = repeat; // 0xA83D20
	Debug::Log("ScoreRepeat is %s\n", On_Off(IsScoreRepeat)); // 0x832F88
}

// gamemd 0x5FBEF0 GameOptionsClass::Run_Keyboard_Dialog() (?)
bool GameOptionsClass::Run_Keyboard_Dialog()
{
	int answer = -1;
	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xA3)),
		&Keyboard_Dialog_Procedure, 0); // 0x622650; 0x5FB320
	if (dialog != nullptr) {
		Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // 0x7E1470; DWL_USER
		UI::FocusOnWindow(dialog); // 0x622800
		while (answer < 0) {
			if (UI::Updated()) { // 0x623120
				answer = 2;
			}
			if (!Game::IsActive) { // 0xA8E9A0
				Refresh_Dialog_Frame(false); // 0x532100
			}
		}
		UI::EndDialog(dialog); // 0x622720
	}
	return true;
}

// gamemd 0x5FA2E0 GameOptionsClass::Game_Key(unsigned short) (?)
unsigned short GameOptionsClass::Game_Key(unsigned short hotkey)
{
	unsigned key = hotkey & 0xFFu;
	if ((hotkey & 0x400) != 0) { // HOTKEYF_ALT
		key |= 0x400;
	}
	if ((hotkey & 0x200) != 0) { // HOTKEYF_CONTROL
		key |= 0x200;
	}
	if ((hotkey & 0x100) != 0) { // HOTKEYF_SHIFT
		key |= 0x100;
	}
	if ((hotkey & 0x800) != 0) { // HOTKEYF_EXT: no key
		key = 0;
	}
	return static_cast<unsigned short>(key);
}

// gamemd 0x5FA310 GameOptionsClass::Hotkey_Word(int) (?)
unsigned short GameOptionsClass::Hotkey_Word(int key)
{
	unsigned const bits = static_cast<unsigned>(key);
	unsigned modifiers = 0;
	if ((bits & 0x400) != 0) {
		modifiers = 4;
	}
	if ((bits & 0x200) != 0) {
		modifiers |= 2;
	}
	if ((bits & 0x100) != 0) {
		modifiers |= 1;
	}
	if ((bits & 0x1000) != 0) {
		modifiers |= 8;
	}
	// The executable answers the whole dword; it is below 0x1000.
	return static_cast<unsigned short>((modifiers << 8) | (bits & 0xFF));
}

// gamemd 0x5FB310 GameOptionsClass::Scale_By_Sound_Volume(int) const (?)
int GameOptionsClass::Scale_By_Sound_Volume(int value) const
{
	// fild, fmul DWORD [ecx+0x38], _ftol (0x7C5F00).
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(value), static_cast<double>(SoundVolume))); // +0x38
}

// ---- Wave 24d: the keyboard dialog's procedure (0x5FB320, about 3 KB; read
// from the disassembly; checked against the pseudocode and marked in wave
// 26). The executable has Game_Key, Hotkey_Word and the hot keys' table
// work (Is_Present, operator[], Remove_Index, Add_Index) in line.

int GameOptionsClass::LastKeyboardCategory = -1; // 0x832D8C

namespace {

// Whether CommandClass::Hotkeys (0x87F680) has `command`, its key put in
// `key`: the pairs walked in order (sorted first when they are not: the
// table sorted, the archive forgotten, inside the walk), the first with
// the command.
bool Find_Key(CommandClass const * command, int & key)
{
	IndexClass<CommandClass *> & keys = CommandClass::Hotkeys;
	for (int i = 0; i < keys.IndexCount; ++i) { // 0x87F684, read each round
		keys.Sort_Table(); // qsort 0x7C8B48 with 0x48BC20
		if (keys.IndexTable[i].Data == command) {
			key = keys.IndexTable[i].ID;
			return true;
		}
	}
	return false;
}

// The selected command of the list (0x4C8): its item data, null without a
// selection (LB_GETCURSEL -1).
CommandClass * Selected_Command(void * dialog, bool & selected)
{
	void * const list = Platform::Get_Dialog_Item(dialog, 0x4C8); // 0x7E14A8
	std::intptr_t const item = Platform::Send_Message(list, 0x188, 0, 0); // LB_GETCURSEL; 0x7E14A4
	selected = item != -1;
	if (!selected) {
		return nullptr;
	}
	return reinterpret_cast<CommandClass *>(Platform::Send_Message(list, 0x199, static_cast<std::uintptr_t>(item), 0)); // LB_GETITEMDATA
}

void Set_Text(void * dialog, int id, WideChar const * text)
{
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, id), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
}

} // namespace

// gamemd 0x5FB320 GameOptionsClass::Keyboard_Dialog_Procedure(void *, unsigned, std::uintptr_t, std::intptr_t) (?)
std::intptr_t GameOptionsClass::Keyboard_Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	std::intptr_t const standard = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (standard != 0) {
		return standard;
	}
	// Where Run_Keyboard_Dialog waits for the answer (DWL_USER).
	auto * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	IndexClass<CommandClass *> & keys = CommandClass::Hotkeys; // 0x87F680
	switch (message) {
	case 0x111: { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		unsigned const code = static_cast<unsigned>(wParam >> 16);
		switch (id) {
		case 2: // IDCANCEL: the saved keys read again
			if (code != 0) {
				return 1;
			}
			Game::Load_Keyboard_Settings(); // 0x533D20
			*answer = 2;
			return 1;

		case 0x4C7: // the categories (CBN_SELCHANGE)
			if (code == 1) {
				Platform::Send_Message(dialog, 0x464, 0, 0);
			}
			return 1;

		case 0x4C8: // the commands (LBN_SELCHANGE): shown, the hot key focused
			if (code != 1) {
				return 1;
			}
			Platform::Send_Message(dialog, 0x465, 0, 0);
			if (void * const hotkey = Platform::Get_Dialog_Item(dialog, 0x4CD)) {
				Platform::Set_Focus(hotkey); // 0x7E13CC
			}
			return 1;

		case 0x4CD: { // the hot key (EN_CHANGE): the command it has now
			if (code != 0x300) {
				return 1;
			}
			Set_Text(dialog, 0x63D, u""); // 0x887734
			int const key = static_cast<int>(GameOptionsClass::Game_Key(static_cast<unsigned short>(Platform::Send_Message(reinterpret_cast<void *>(lParam), 0x402, 0, 0)))); // HKM_GETHOTKEY
			WideChar const * text = u"";
			if (keys.Is_Present(key)) {
				// operator[] in line: the archive is the pair just found.
				// (Its fallback, the static zero's slot 2 through null, is
				// not reached.)
				WideChar const * const name = keys[key]->GetUIName(); // slot 2 (+0x08)
				if (name != nullptr) {
					text = name;
				}
			}
			Set_Text(dialog, 0x63B, text);
			return 1;
		}

		case 0x4CF: // assign: the key set, the command shown again
			Platform::Send_Message(dialog, 0x466, 0, 0);
			Platform::Send_Message(dialog, 0x465, 0, 0);
			return 1;

		case 0x4D0: { // the default keys: the player's file deleted and the keys read
			if (code != 0) {
				return 1;
			}
			Debug::Log("Deleting users KEYBOARDMD.INI\n"); // 0x83338C; 0x4068E0
			CCFileClass file("KEYBOARDMD.INI"); // 0x827B88; 0x4739F0
			file.DeleteFile();                 // 0x65D190
			Game::Load_Keyboard_Settings();
			Platform::Send_Message(dialog, 0x467, 0, 0);
			return 1;
		}

		case 0x686: { // OK: every pair written to KeyboardMD.ini
			if (code != 0) {
				return 1;
			}
			CCINIClass ini; // 0x52ACE0, the vtables 0x7E1AFC and 0x7E1AF4
			ini.Clear(nullptr, nullptr); // 0x5257C0
			for (int i = 0; i < keys.IndexCount; ++i) { // read each round
				keys.Sort_Table();
				IndexClass<CommandClass *>::NodeElement const & pair = keys.IndexTable[i];
				ini.WriteInteger("Hotkey", pair.Data->GetName(), pair.ID, false); // 0x827B80; slot 1 (+0x04); 0x5275C0
			}
			RawFileClass out("KeyboardMD.ini"); // 0x8333AC; 0x65CA80
			ini.WriteCCFile(&out, false); // 0x474430
			*answer = 1;
			return 1;
		}

		default:
			return 1;
		}
	}

	case 0x464: { // the commands of the chosen category listed
		void * const combo = Platform::Get_Dialog_Item(dialog, 0x4C7);
		if (static_cast<int>(Platform::Send_Message(combo, 0x147, 0, 0)) == LastKeyboardCategory) { // CB_GETCURSEL
			return 1;
		}
		LastKeyboardCategory = static_cast<int>(Platform::Send_Message(combo, 0x147, 0, 0));
		WideChar category[64];
		Platform::Send_Message(combo, 0x4B3, 0x40, reinterpret_cast<std::intptr_t>(category));
		void * const list = Platform::Get_Dialog_Item(dialog, 0x4C8);
		Platform::Send_Message(list, 0x184, 0, 0); // LB_RESETCONTENT
		for (int i = 0; i < CommandClass::Array.Count; ++i) { // 0x87F668, read each round
			CommandClass * const command = CommandClass::Array.Items[i]; // 0x87F65C
			if (Platform_Wcsicmp(command->GetUICategory(), category) != 0) { // slot 3 (+0x0C); _wcsicmp 0x7DD0F8
				continue;
			}
			std::intptr_t const item = Platform::Send_Message(list, 0x4CD, 0, reinterpret_cast<std::intptr_t>(command->GetUIName()));
			if (item != -1) {
				Platform::Send_Message(list, 0x19A, static_cast<std::uintptr_t>(item), reinterpret_cast<std::intptr_t>(command)); // LB_SETITEMDATA
			}
		}
		Set_Text(dialog, 0x4CB, u"");
		Set_Text(dialog, 0x63C, u"");
		void * const current = Platform::Get_Dialog_Item(dialog, 0x63B);
		Platform::Send_Message(current, 0x4B2, 0, reinterpret_cast<std::intptr_t>(u""));
		// Quirk kept: LB_SETCURSEL goes to the current command's text (0x63B),
		// not to the list.
		Platform::Send_Message(current, 0x186, 0, 0);
		Platform::Send_Message(dialog, 0x465, 0, 0);
		return 1;
	}

	case 0x465: { // the selected command shown: its description and key
		bool selected = false;
		CommandClass * const command = Selected_Command(dialog, selected);
		if (!selected) {
			return 1;
		}
		Set_Text(dialog, 0x4CB, command->GetUIDescription()); // slot 4 (+0x10)
		WideChar name[0x40];
		int key = 0; // 0 without one
		Find_Key(command, key);
		UI::GetKeyboardKeyString(GameOptionsClass::Hotkey_Word(key), name); // 0x61EF70
		Set_Text(dialog, 0x63C, name);
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x4CD), 0x401, 0, 0); // HKM_SETHOTKEY: cleared
		Set_Text(dialog, 0x63B, u"");
		return 1;
	}

	case 0x466: { // the hot key's key given to the selected command
		bool selected = false;
		CommandClass * const command = Selected_Command(dialog, selected);
		if (!selected) {
			return 1;
		}
		unsigned const key = GameOptionsClass::Game_Key(static_cast<unsigned short>(Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x4CD), 0x402, 0, 0)));
		if (!KeyMapChecks::Can_Map(command, key)) { // 0x48BB40
			Set_Text(dialog, 0x63D, StringTable::LoadString("Error:CannotMap", nullptr, "D:\\ra2mdpost\\Options.CPP", 0x3EC)); // 0x833360, 0x833370
			return 1;
		}
		if (!KeyMapChecks::Can_Remap(key)) { // 0x48BB60
			Set_Text(dialog, 0x63D, StringTable::LoadString("Error:CannotRemap", nullptr, "D:\\ra2mdpost\\Options.CPP", 0x3F4)); // 0x83334C
			return 1;
		}
		// The command's old key let go (Remove_Index in line, with this
		// dialog's search 0x5FC120); none given: nothing more.
		int old = 0;
		if (Find_Key(command, old)) {
			keys.Remove_Index(old);
		}
		if (key == 0) {
			return 1;
		}
		// The key's old command let go, then the pair added (Add_Index in
		// line: the table grown by its size, or to 10, when full; nothing
		// more when that fails), the table unsorted.
		keys.Remove_Index(static_cast<int>(key));
		keys.Add_Index(static_cast<int>(key), command);
		return 1;
	}

	case 0x467: { // the categories listed, the first chosen
		void * const combo = Platform::Get_Dialog_Item(dialog, 0x4C7);
		Platform::Send_Message(combo, 0x14B, 0, 0); // CB_RESETCONTENT
		for (int i = 0; i < CommandClass::Array.Count; ++i) {
			CommandClass * const command = CommandClass::Array.Items[i];
			if (Platform::Send_Message(combo, 0x4BE, 0, reinterpret_cast<std::intptr_t>(command->GetUICategory())) == -1) {
				Platform::Send_Message(combo, 0x4C2, 0, reinterpret_cast<std::intptr_t>(command->GetUICategory()));
			}
		}
		Platform::Send_Message(combo, 0x14E, 0, 0); // CB_SETCURSEL 0
		LastKeyboardCategory = -1;
		Platform::Send_Message(dialog, 0x464, 0, 0);
		return 1;
	}

	case 0x497: // the dialog's start
		Platform::Send_Message(dialog, 0x467, 0, 0);
		return 0;

	default:
		return 0;
	}
}

// The keyboard dialog's own copy of the hot keys' binary search (its
// procedure 0x5FB320 calls it twice on CommandClass::Hotkeys, 0x87F680; a
// __fastcall: the table in ECX, the count in EDX, a pointer to the key on
// the stack).
// gamemd 0x5FC120 IndexClass<CommandClass *>::Search_Sorted(NodeElement *, int, int)
template IndexClass<CommandClass *>::NodeElement * IndexClass<CommandClass *>::Search_Sorted(
	IndexClass<CommandClass *>::NodeElement *, int, int);

namespace {

// One movie added to the list box (see Fill_Movie_List).
void Add_Movie(void * listBox, MovieUnlockableInfo const * movie)
{
	WideChar const * const text =
		StringTable::LoadString(movie->Description, nullptr, "D:\\ra2mdpost\\Options.CPP", 0x4F1); // 0x833370; 0x734E60
	std::intptr_t const item = Platform::Send_Message(listBox, 0x4CD, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E14A4
	if (item != -1) {
		Platform::Send_Message(listBox, 0x19A, static_cast<std::uintptr_t>(item), reinterpret_cast<std::intptr_t>(movie)); // LB_SETITEMDATA
	}
}

// The movies of one side up to `last` (see Fill_Movie_List).
void Add_Movies(void * listBox, MovieUnlockableInfo const * movies, int last)
{
	if (last < 0) {
		return;
	}
	MovieUnlockableInfo const * movie = movies;
	for (int left = last + 1; movie->Filename != nullptr && left > 0; --left, ++movie) {
		if (movie->Filename != nullptr && movie->Description != nullptr) {
			Add_Movie(listBox, movie);
		}
	}
}

} // namespace

// gamemd 0x5FC000 GameOptionsClass::Fill_Movie_List(HWND) const (?)
void GameOptionsClass::Fill_Movie_List(void * listBox) const
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma10 (Ares 0.E): moviemd.ini's list, when it has
		// movies.
		if (Library::Gamma10::Fill_Movies(listBox)) {
			return;
		}
	}
	MovieUnlockableInfo const * const intro = &MovieUnlockableInfo::Common[0]; // 0x832C20
	if (intro->Filename != nullptr && intro->Description != nullptr) {
		Add_Movie(listBox, intro);
	}
	Add_Movies(listBox, MovieUnlockableInfo::Soviet, LastUnlockedSovMovie); // 0x832CA0; +0x4C
	Add_Movies(listBox, MovieUnlockableInfo::Allied, LastUnlockedAllMovie); // 0x832C30; +0x50
}

// gamemd 0x5F9E80 Command_Line_Code(const char *) (?)
int Command_Line_Code(char const * text)
{
	if (text == nullptr) {
		return 0;
	}
	// 128 bytes (filled with 0xA5, which strncpy's padding overwrites),
	// the last kept 0: the top of the executable's frame (esp+0x2C), its
	// return address right after. Four more under the fix below.
	unsigned char buffer[0x80 + (Fixes::Enabled ? 4 : 0)];
	std::memset(buffer, 0xA5, sizeof buffer);
	std::strncpy(reinterpret_cast<char *>(buffer), text, 0x80); // 0x7C91D0
	buffer[0x7F] = 0;
	int const length = static_cast<int>(std::strlen(reinterpret_cast<char const *>(buffer)));
	for (int i = 0; i < length; ++i) { // _strupr (0x7DCFC4), the C locale's ASCII path
		if (buffer[i] >= 'a' && buffer[i] <= 'z') {
			buffer[i] = static_cast<unsigned char>(buffer[i] - 'a' + 'A');
		}
	}
	for (int i = 0; i < length; ++i) {
		bool graph; // isgraph (0x7C9A8D) of the sign-extended byte
		if constexpr (Fixes::Enabled) {
			// FIX CmdLineCodeGraphBound: for a byte at 0x80 or above the
			// executable indexes the runtime's table with a negative number
			// (its data before the table, garbage C++ cannot reproduce);
			// this takes such a byte as not printable.
			graph = buffer[i] >= 0x21 && buffer[i] <= 0x7E;
		} else {
			graph = std::isgraph(static_cast<int>(static_cast<signed char>(buffer[i]))) != 0;
		}
		if (!graph) {
			buffer[i] = static_cast<unsigned char>('A' + i % 26);
		}
	}
	int size = length;
	if (length < 16 || (length & 3) != 0) {
		int const rounded = (length + 3) & 0xFC;
		int const target = rounded > 16 ? rounded : 16;
		for (; size < target; ++size) {
			int const source = static_cast<signed char>(buffer[size - length]);
			buffer[size] = static_cast<unsigned char>(((source ^ 0x3F) + size) % 26 + 'A');
		}
		// FIX CmdLineCodePadBound: for a text of 125 or more characters
		// (all longer ones are cut to 127) the executable writes this end
		// mark at its 129th byte, the low byte of its return address, and
		// returns elsewhere; this buffer has four bytes more (see above).
		buffer[size] = 0;
	}
	auto reverse = [&buffer]() { // _strrev (0x7DDE50)
		std::size_t const count = std::strlen(reinterpret_cast<char const *>(buffer));
		for (std::size_t i = 0; i < count / 2; ++i) {
			unsigned char const keep = buffer[i];
			buffer[i] = buffer[count - 1 - i];
			buffer[count - 1 - i] = keep;
		}
	};
	CRCEngine(0)(buffer, size); // 0x4A1DE0, its answer dropped
	reverse();
	unsigned running = CRCEngine(0)(buffer, size);
	reverse();
	for (int i = 0; i < size; ++i) {
		running ^= buffer[i];
		buffer[i] = static_cast<unsigned char>(buffer[i] ^ running);
		running = (running << 24) | static_cast<unsigned>(static_cast<int>(running) >> 8);
	}
	static unsigned char const Set[8] = {0x10, 0x00, 0x00, 0x80, 0x40, 0x00, 0x00, 0x04};   // 0x832C14
	static unsigned char const Clear[8] = {0x00, 0x08, 0x00, 0x20, 0x00, 0x04, 0x10, 0x00}; // 0x832C0C
	for (int i = 0; i < size; ++i) {
		buffer[i] = static_cast<unsigned char>((Set[i & 7] | buffer[i]) & ~Clear[i & 7]);
	}
	for (int i = 0; i < size; i += 4) {
		unsigned char const a = buffer[i];
		unsigned char const b = buffer[i + 1];
		unsigned char const c = buffer[i + 2];
		unsigned char const d = buffer[i + 3];
		unsigned char const c2 = static_cast<unsigned char>(c * 2);
		unsigned char const b2 = static_cast<unsigned char>(b * 2);
		unsigned char const aa = static_cast<unsigned char>(a * a);
		unsigned char const x = static_cast<unsigned char>((c2 ^ aa) * a);
		unsigned char const d2 = static_cast<unsigned char>(d * d);
		unsigned char const y = static_cast<unsigned char>(((d2 ^ b2) + x) * c);
		unsigned char const z = static_cast<unsigned char>(x + y);
		buffer[i] = static_cast<unsigned char>(aa ^ y);
		buffer[i + 1] = static_cast<unsigned char>(c2 ^ y);
		buffer[i + 2] = static_cast<unsigned char>(b2 ^ z);
		buffer[i + 3] = static_cast<unsigned char>(d2 ^ z);
	}
	return static_cast<int>(CRCEngine(0)(buffer, size));
}
