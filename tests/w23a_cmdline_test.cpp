// VERIFIES 0x52F620
// VERIFIES 0x734F50
// VERIFIES 0x734F80
//
// Wave 23a (foundation): the command line (Game::Parse_Command_Line) and
// the string table's two switches it calls. The arguments are writable
// copies (the parser upper-cases them in place); the help and error lines
// go to a recording handler (no table is loaded, so each is the table's
// fatal text). The code switch (Command_Line_Code 0xD95C68A2) is not
// reached: no argument here has that code. Expected values by hand from
// the disassembly.
#include "audio/audiocontroller.h"
#include "event/eventclass.h"
#include "file/cdfileclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/init.h"
#include "game/mainloop.h"
#include "game/synclog.h"
#include "graphics/surface.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "pending/seams_media.h"
#include "platform/crtfile.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "winsock/firewallhelperclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::vector<std::string> Lines;

// The arguments as writable strings, the program's name first.
struct Args
{
	explicit Args(std::vector<std::string> list)
		: Text(std::move(list))
	{
		Text.insert(Text.begin(), "gamemd.exe");
		for (std::string & text : Text) {
			Pointers.push_back(text.data());
		}
	}

	bool Parse() { return Game::Parse_Command_Line(static_cast<int>(Pointers.size()), Pointers.data()); }

	std::vector<std::string> Text;
	std::vector<char *> Pointers;
};

void TestHelp()
{
	Lines.clear();
	Audio::SoundAllowed = 1;
	Args args({"-x", "/?", "-noaudio"});
	Check("help: false", !args.Parse());
	Check("help: six lines", Lines.size() == 6
		&& Lines[0] == "***FATAL*** String Manager failed to initilaized properly");
	Check("help: upper-cased in place", std::strcmp(args.Pointers[1], "-X") == 0 && args.Text[0] == "gamemd.exe");
	Check("help: the rest not read", Audio::SoundAllowed == 1);

	for (char const * help : {"-?", "-H", "/h"}) {
		Lines.clear();
		Args other({help});
		Check("help: the other spellings", !other.Parse() && Lines.size() == 6);
	}
}

void TestSwitches()
{
	Lines.clear();
	EventClass::SpecialFlags = 0xFFFFFFFFu;
	Unsorted::ArmageddonMode = true;
	Audio::SoundAllowed = 1;
	Game::RecordMode = 0;
	Seam::Media_NoCD = false;
	CDFileClass::RawPath[0] = 0;
	SessionClass & session = SessionClass::Instance;
	session.HasDestNet = 0;
	session.UseRouter = true;
	session.unknown_23D4 = false;
	session.unknown_23D5 = true;
	Game::EnableMPSyncDebug = false;
	Unsorted::EnableMPDebug = false;
	Game::SpeedControl = false;
	WOL::RouterKind = 0;
	Unsorted::RecordingFlag = 1;
	GameOptionsClass::Instance.ScreenWidth = 640;
	GameOptionsClass::Instance.ScreenHeight = 400;
	Game::Switch16 = false;
	DSurface::WindowedMode = false;
	ThemeClass::MusicOff = false;
	WinsockInterfaceClass::Set_Unknown_B780A0(9);

	Args args({"-noaudio", "-record", "-cd", "-destnet1a.2b.3c.4d.5e", "-mpdebug", "-speedcontrol-netgear",
		"-norouter", "-stealth", "-messages", "-attract", "-1024x768", "-16", "-win", "-xqq"});
	Check("switches: true", args.Parse() && Lines.empty());
	Check("switches: the special flags reset", EventClass::SpecialFlags == 0xFFF88088u);
	Check("switches: Armageddon off", !Unsorted::ArmageddonMode);
	Check("switches: no audio", Audio::SoundAllowed == 0);
	Check("switches: record", Game::RecordMode == 1);
	Check("switches: no CDs, the empty list added", Seam::Media_NoCD && std::strcmp(CDFileClass::RawPath, ";") == 0);
	unsigned char network[4] = {};
	unsigned char node[6] = {};
	session.DestNet.Get(network, node);
	Check("switches: the destination network", session.HasDestNet == 1 && network[0] == 0x1A && network[1] == 0x2B
		&& network[2] == 0x3C && network[3] == 0x4D && node[0] == 0xFF && node[5] == 0xFF);
	Check("switches: MP debug", Game::EnableMPSyncDebug && Unsorted::EnableMPDebug);
	Check("switches: speed control and Netgear in one", Game::SpeedControl && WOL::RouterKind == 2);
	Check("switches: no router", !session.UseRouter);
	Check("switches: stealth, messages", session.unknown_23D4 && !session.unknown_23D5);
	Check("switches: attract", Unsorted::RecordingFlag == 5);
	// "-1024X768" sets both; then "-16" (quirk kept: its own branch is
	// never reached, the digit test comes first) is a width of 16.
	Check("switches: the screen", GameOptionsClass::Instance.ScreenWidth == 16
		&& GameOptionsClass::Instance.ScreenHeight == 768);
	Check("switches: -WIN, -XQQ, no Switch16", !Game::Switch16 && DSurface::WindowedMode && ThemeClass::MusicOff);
	// Every argument past the socket switch cleared the drop value.
	Check("switches: the drop value cleared", WinsockInterfaceClass::Get_Unknown_B780A0() == 0);
}

void TestOthers()
{
	// -SOCKET (quirk kept: "T1234" reads 0, so the socket is 0x4000, kept
	// byte-swapped), -DROP= (its low word), -480 (quirk kept: a width of
	// 480, as "-16"), -PLAY, -DLINK1; three DESTNET parts change nothing.
	SessionClass & session = SessionClass::Instance;
	session.HasDestNet = 0;
	IPXManagerClass::Instance.Socket = 0;
	GameOptionsClass::Instance.ScreenWidth = 800;
	GameOptionsClass::Instance.ScreenHeight = 600;
	Args args({"-socket1234", "-drop=70000", "-480", "-play", "-dlink1", "-destnet1.2.3"});
	Check("others: true", args.Parse());
	Check("others: socket 0x4000", IPXManagerClass::Instance.Socket == 0x0040);
	Check("others: the drop value cleared by later arguments", WinsockInterfaceClass::Get_Unknown_B780A0() == 0);
	Check("others: 480 is a width", GameOptionsClass::Instance.ScreenWidth == 480
		&& GameOptionsClass::Instance.ScreenHeight == 600);
	Check("others: play, D-Link", Game::RecordMode == 2 && WOL::RouterKind == 1);
	Check("others: three parts are not a network", session.HasDestNet == 0);

	// -DROP= last: its low word stays.
	Args drop({"-drop=70000"});
	Check("drop: kept", drop.Parse() && WinsockInterfaceClass::Get_Unknown_B780A0() == (70000 & 0xFFFF));

	// -X with anything but Q: the error line, false, the rest not read.
	Lines.clear();
	ThemeClass::MusicOff = false;
	Args bad({"-xqa", "-16"});
	Game::Switch16 = false;
	Check("bad -X: false", !bad.Parse() && Lines.size() == 1);
	Check("bad -X: the Q before it counted, the rest not read", ThemeClass::MusicOff && !Game::Switch16);
	// "-4800": the width 4800, no height ("-%dX%d" stops).
	GameOptionsClass::Instance.ScreenWidth = 640;
	GameOptionsClass::Instance.ScreenHeight = 480;
	Args digits({"-4800"});
	Check("digits: width only", digits.Parse() && GameOptionsClass::Instance.ScreenWidth == 4800
		&& GameOptionsClass::Instance.ScreenHeight == 480);
}

void TestStringSwitches()
{
	// -JABBER, -STR and -NOSTR: a new value unloads the table and loads it
	// again from its name (none here: it stays unloaded); the same value
	// does nothing.
	StringTable::FileName = nullptr;
	StringTable::IsLoaded = true;
	StringTable::Jabber = 0;
	StringTable::ShowStrings = 0;
	Args args({"-jabber", "-str"});
	Check("strings: true", args.Parse());
	Check("strings: both set, the table unloaded", StringTable::Jabber == 1 && StringTable::ShowStrings == 1
		&& !StringTable::IsLoaded);
	StringTable::IsLoaded = true;
	StringTable::Set_Jabber(1);
	StringTable::Set_Show_Strings(1);
	Check("strings: the same value does nothing", StringTable::IsLoaded);
	Args off({"-nostr"});
	Check("strings: -nostr", off.Parse() && StringTable::ShowStrings == 0 && !StringTable::IsLoaded);
}

} // namespace

int main()
{
	// Before anything sets it: the executable's data byte at 0x8175B0 is 1
	// (16-bit display modes unless a start-up check says otherwise).
	Check("Switch16: true at start", Game::Switch16);
	Platform::PutWideLineHandler = [](char16_t const * text) {
		std::string line;
		for (; text != nullptr && *text != 0; ++text) {
			line += static_cast<char>(*text);
		}
		Lines.push_back(line);
		return 0;
	};
	TestHelp();
	TestSwitches();
	TestOthers();
	TestStringSwitches();
	Platform::PutWideLineHandler = nullptr;
	if (failures == 0) {
		std::printf("w23a_cmdline: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
