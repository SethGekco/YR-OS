// The command line (Init.CPP, wave 23a): every argument after the
// program's name, upper-cased in place and matched against the switches.

#include "game/init.h"

#include "audio/audiocontroller.h"
#include "event/eventclass.h"
#include "file/cdfileclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "game/synclog.h"
#include "graphics/surface.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "pending/seams_media.h"
#include "platform/crtfile.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "winsock/firewallhelperclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

int Game::RecordMode = 0;   // 0xA8F784
bool Game::Switch16 = true;  // 0x8175B0, 1 in the executable's data

namespace {

char const InitFile[] = "D:\\ra2mdpost\\Init.CPP"; // 0x825FB8

// _strupr (0x7DCFC4) in the C locale: the ASCII letters upper-cased in
// place; the same string answered.
char * Upper(char * text)
{
	for (char * at = text; *at != 0; ++at) {
		if (*at >= 'a' && *at <= 'z') {
			*at = static_cast<char>(*at - 'a' + 'A');
		}
	}
	return text;
}

// The help (/?, -?, -h, /h): six lines of the string table on the
// standard output (_putws 0x7CB12E), at the lines 0xD56 to 0xD5B.
void Print_Help()
{
	static char const * const labels[6] = {
		"TXT_OPTION_HELP_01", "TXT_OPTION_HELP_02", "TXT_OPTION_HELP_03", // 0x8264DC, 0x8264C8, 0x8264B4
		"TXT_OPTION_HELP_04", "TXT_OPTION_HELP_05", "TXT_OPTION_HELP_06", // 0x8264A0, 0x82648C, 0x826478
	};
	for (int i = 0; i < 6; ++i) {
		Platform::Crt_Put_Wide_Line(StringTable::LoadString(labels[i], nullptr, InitFile, 0xD56 + i)); // 0x734E60
	}
}

// -DESTNET: the parts after its eight characters (of the argument, wherever
// the switch was found), split at '.' (strtok 0x7C9CC2), each read as hex
// (sscanf "%x", 0x825BD4) and its low byte kept. The first four are the
// network; with four or more the session takes it as its destination
// network, with the node FF FF FF FF FF FF and socket 0. The executable
// stores the fifth and later bytes at esp+0x20 plus the part's number:
// the fifth to tenth over the node it then fills with 0xFF, the eleventh
// to 24th in the frame's unused bytes, and from the 25th over its return
// address (FIX DestNetPartsBound). A part that is not hex repeats the one
// before it (sscanf writes nothing); before any, the executable's stack
// word is read uninitialized (FIX DestNetValueZeroed).
void Read_Dest_Net(char * arg)
{
	// The executable's frame from the network on (esp+0x1C): the network,
	// the argument count (esp+0x20), the node (esp+0x24) and fourteen
	// unused bytes (esp+0x2A to 0x37).
	unsigned char frame[28];
	unsigned char * const network = frame;
	unsigned char * const node = frame + 8;
	int count = 0;
	unsigned value;
	if constexpr (Fixes::Enabled) {
		// FIX DestNetValueZeroed (named in Parse_Command_Line): the
		// executable's word stays uninitialized; this starts from 0.
		value = 0;
	}
	for (char * part = std::strtok(arg + 8, "."); part != nullptr; part = std::strtok(nullptr, ".")) { // 0x826598
		std::sscanf(part, "%x", &value);
		if (count < 4) {
			network[count] = static_cast<unsigned char>(value);
		} else if constexpr (Fixes::Enabled) {
			// FIX DestNetPartsBound (named in Parse_Command_Line): no
			// store past the frame's unused bytes.
			if (count < 24) {
				frame[4 + count] = static_cast<unsigned char>(value);
			}
		} else {
			frame[4 + count] = static_cast<unsigned char>(value);
		}
		++count;
	}
	if (count < 4) {
		return;
	}
	std::memset(node, 0xFF, 6);
	SessionClass & session = SessionClass::Instance;
	session.HasDestNet = 1;                              // 0xA8D5FC
	session.DestNet = IPXAddressClass(network, node, 0); // 0x53ECE0; 0xA8D600
}

} // namespace

// gamemd 0x52F620 Game::Parse_Command_Line(int, char * *) (?)
bool Game::Parse_Command_Line(int argc, char ** argv)
{
	ScenarioFlags::Reset(EventClass::SpecialFlags); // 0x6B8AE0; 0xA8E960
	Unsorted::ArmageddonMode = false;              // 0xA8ED6B
	for (int index = 1; index < argc; ++index) {
		char * const arg = Upper(argv[index]); // 0x7DCFC4
		// _stricmp (0x7C8D20) for the first switches.
		if (Game_stricmp("-jabber", arg) == 0) { // 0x8265E8
			StringTable::Set_Jabber(1); // 0x734F50
			continue;
		}
		if (Game_stricmp("-str", arg) == 0) { // 0x8265E0
			StringTable::Set_Show_Strings(1); // 0x734F80
			continue;
		}
		if (Game_stricmp("-nostr", arg) == 0) { // 0x8265D8
			StringTable::Set_Show_Strings(0);
			continue;
		}
		if (Game_stricmp("-noaudio", arg) == 0) { // 0x8265CC
			Audio::SoundAllowed = 0; // 0x840A70
			continue;
		}
		if (Game_stricmp("-record", arg) == 0) { // 0x8265C4
			RecordMode = 1;
			continue;
		}
		if (Game_stricmp("-play", arg) == 0) { // 0x8265BC
			RecordMode = 2;
			continue;
		}
		if (Game_stricmp("/?", arg) == 0 || Game_stricmp("-?", arg) == 0 || Game_stricmp("-h", arg) == 0
			|| Game_stricmp("/h", arg) == 0) { // 0x8265B8, 0x8265B4, 0x8265B0, 0x8265AC
			Print_Help();
			return false;
		}
		if (static_cast<unsigned>(Command_Line_Code(arg)) == 0xD95C68A2u) { // 0x5F9E80
			EventClass::SpecialFlags |= 4; // 0xA8E960
			continue;
		}
		// From here strstr (0x7CA4B0): a switch anywhere in the argument.
		if (std::strstr(arg, "-CD") != nullptr) { // 0x8265A8
			Seam::Media_NoCD = true;            // 0x89E3A0
			CDFileClass::SetSearchPaths(arg + 3); // 0x47AB10; the argument's own start, the answer dropped
			continue;
		}
		if (std::strstr(arg, "-DESTNET") != nullptr) { // 0x82659C
			// In line in the executable, the blocks in Read_Dest_Net:
			// FIX DestNetValueZeroed: the executable reads its uninitialized
			// stack word when the first part is not hex (garbage C++ cannot
			// reproduce); this starts from 0.
			// FIX DestNetPartsBound: from the 25th part the executable
			// writes over its return address; this stores none past the
			// frame's unused bytes.
			Read_Dest_Net(arg);
			continue;
		}
		if (std::strstr(arg, "-SOCKET") != nullptr) { // 0x826590
			// Quirk kept: the number is read past strlen("SOCKET") (six,
			// 0x826588), so "-SOCKET1234" reads "T1234": 0.
			int const number = std::atoi(arg + 6) + 0x4000; // 0x7C9BFD
			unsigned short const socket = static_cast<unsigned short>(number);
			if (socket >= 0x4000 && socket < 0x8000) {
				IPXManagerClass::Instance.Set_Socket(number); // 0x542430; 0xA8E9C0
			}
			continue;
		}
		WinsockInterfaceClass::Set_Unknown_B780A0(0); // 0x7B2720
		if (std::strstr(arg, "-MPDEBUG") != nullptr) { // 0x82657C
			EnableMPSyncDebug = true;        // 0xB04880
			Unsorted::EnableMPDebug = true;  // 0xA8B8B4
		}
		if (std::strstr(arg, "-DROP=") != nullptr) { // 0x826574
			WinsockInterfaceClass::Set_Unknown_B780A0(std::atoi(arg + 6) & 0xFFFF); // strlen("-DROP=")
			continue;
		}
		if (std::strstr(arg, "-SPEEDCONTROL") != nullptr) { // 0x826564
			SpeedControl = true; // 0xA8EDDC
		}
		if (std::strstr(arg, "-DLINK1") != nullptr) { // 0x82655C
			WOL::RouterKind = 1; // 0xB77E18
		}
		if (std::strstr(arg, "-NETGEAR") != nullptr) { // 0x826550
			WOL::RouterKind = 2;
		}
		if (std::strstr(arg, "-NOROUTER") != nullptr) { // 0x826544
			SessionClass::Instance.UseRouter = false; // 0xA8E2C8
		}
		if (std::strstr(arg, "-STEALTH") != nullptr) { // 0x826538
			SessionClass::Instance.unknown_23D4 = true; // 0xA8D60C
			continue;
		}
		if (std::strstr(arg, "-MESSAGES") != nullptr) { // 0x82652C
			SessionClass::Instance.unknown_23D5 = false; // 0xA8D60D
			continue;
		}
		if (std::strstr(arg, "-ATTRACT") != nullptr) { // 0x826520
			Unsorted::RecordingFlag |= 4; // 0xA8D5F8
			continue;
		}
		// isdigit (0x7C998C) of the second character, sign-extended.
		bool digit;
		if constexpr (Fixes::Enabled) {
			// FIX CmdLineDigitBound: for a byte of 0x80 or more the
			// executable indexes the runtime's table with a negative
			// number (its data before the table, garbage C++ cannot
			// reproduce); this takes such a byte as no digit.
			digit = arg[1] >= '0' && arg[1] <= '9';
		} else {
			digit = std::isdigit(static_cast<int>(static_cast<char>(arg[1]))) != 0;
		}
		if (digit) {
			GameOptionsClass & options = GameOptionsClass::Instance; // 0xA8EB60
			std::sscanf(arg, "-%dX%d", &options.ScreenWidth, &options.ScreenHeight); // 0x7CA530; 0x826518; +0x24, +0x28
			continue;
		}
		// Quirk kept: the next two are never reached, their second
		// character being a digit ("-480" and "-16" are read as widths
		// above).
		if (std::strcmp(arg, "-480") == 0) { // in line; 0x826510
			GameOptionsClass::Instance.ScreenHeight = 480; // 0xA8EB88
			continue;
		}
		if (std::strcmp(arg, "-16") == 0) { // in line; 0x82650C
			Switch16 = true;
			continue;
		}
		if (Game_stricmp(arg, "-WIN") == 0) { // 0x826504
			DSurface::WindowedMode = true; // 0x89F978
			continue;
		}
		// _strnicmp (0x7CD680) over strlen("-O") (0x826500) characters of
		// "-X" (0x8264FC): every character after "-X" must be Q (upper-
		// cased, 0x7C97D3), each switching the music off; anything else
		// prints TXT_INVALID and ends the parse.
		if (Game_strnicmp(arg, "-X", std::strlen("-O")) == 0) {
			for (char const * at = arg + std::strlen("-X"); *at != 0; ++at) {
				char const c = *at >= 'a' && *at <= 'z' ? static_cast<char>(*at - 'a' + 'A') : *at;
				if (c != 'Q') {
					Platform::Crt_Put_Wide_Line(StringTable::LoadString("TXT_INVALID", nullptr, InitFile, 0xE94)); // 0x8264F0
					return false;
				}
				ThemeClass::MusicOff = true; // 0xA8ED64
			}
		}
	}
	return true;
}
