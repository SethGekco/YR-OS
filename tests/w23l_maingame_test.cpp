// VERIFIES 0x48E0B0
// VERIFIES 0x4A4130
//
// Wave 23b, lower range: the network statistics Main_Game writes when an
// internet game ends (Game::Write_MP_Stats 0x48E0B0) and the card's
// memory WinMain asks for (Video_Memory_Size 0x4A4130). Main_Game itself
// (0x48CCC0) is run by tests/w23a_winmain_test.cpp (its Init_Game gives
// up at the disc). Expected values by hand from the disassembly.
//
// The statistics file is written into this test's own directory,
// w23l_maingame.d. DirectDraw is a test object (its caps) and the platform
// shim's handlers (made, the display mode, released).
#include "drawing/videomodeset.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/winmain.h"
#include "ipx/ipxaddressclass.h"
#include "platform/ddraw.h"
#include "platform/ddrawmode.h"
#include "session/sessionclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <sys/stat.h>
#include <unistd.h>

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

std::string ReadFile(char const * name, bool & exists)
{
	std::string text;
	exists = false;
	if (std::FILE * const file = std::fopen(name, "rb")) {
		exists = true;
		char buffer[512];
		std::size_t got;
		while ((got = std::fread(buffer, 1, sizeof(buffer), file)) > 0) {
			text.append(buffer, got);
		}
		std::fclose(file);
	}
	return text;
}

// The text as a "wt" file holds it: each line ends in CR LF on Windows (the
// runtime's text mode, as in the game), in LF alone on POSIX.
std::string Text(std::string const & lines)
{
#ifdef _WIN32
	std::string out;
	for (char const c : lines) {
		if (c == '\n') {
			out.push_back('\r');
		}
		out.push_back(c);
	}
	return out;
#else
	return lines;
#endif
}

// The interface's local addresses: the second is missing (skipped).
struct Net : WinsockInterfaceClass
{
	int Asked = 0;
	unsigned char First[4] = {192, 168, 1, 20};
	unsigned char Third[4] = {10, 0, 0, 255};
	int Slot_18() override
	{
		++Asked;
		return 3;
	}
	unsigned char * Slot_19(int index) override
	{
		return index == 0 ? First : index == 2 ? Third : nullptr;
	}
};

void TestStats()
{
	SessionClass & session = SessionClass::Instance;
	std::remove("mpstats.txt");

	// Not an internet game: nothing written.
	session.GameMode = 3;
	Game::Write_MP_Stats();
	bool exists = true;
	ReadFile("mpstats.txt", exists);
	Check("stats: only mode 4 writes", !exists);

	// Mode 4, no interface, no time counted: an average of 0, no names.
	session.GameMode = 4;
	Unsorted::CurrentFrame = 1234;
	FPSCounter::TotalFramesElapsed = 900;
	FPSCounter::TotalTimeElapsed = 0;
	session.MaxMaxAhead = 18;
	Game::Network::LatencyFudge = 2;
	GameOptionsClass::Instance.GameSpeed = 1;
	WinsockInterfaceClass::Instance = nullptr;
	for (SessionClass::MPStatsType & stats : session.MPStats) {
		stats = SessionClass::MPStatsType{};
	}
	Game::Write_MP_Stats();
	std::string text = ReadFile("mpstats.txt", exists);
	Check("stats: the header alone", exists
		&& text == Text("Frames: 1234\nAverage FPS: 0\nMax MaxAhead: 18\nLatency setting: 2\nGame speed setting: 1\n"));

	// The interface's addresses (asked for the count each round: 4 times
	// for 3), two named players (slots 0 and 2), the average 900 / 30.
	FPSCounter::TotalTimeElapsed = 30;
	Net net;
	WinsockInterfaceClass::Instance = &net;
	SessionClass::MPStatsType & first = session.MPStats[0];
	std::strcpy(first.Name, "Alpha");
	first.MaxRoundTrip = 300;
	first.Resends = 4;
	first.Lost = 5;
	first.PercentLost = 6;
	first.MaxAvgRoundTrip = 120;
	first.FrameSyncStalls = 7;
	first.CommandCoundStalls = 8;
	unsigned char const node[6] = {1, 2, 3, 4, 5, 6};
	unsigned char const network[4] = {0, 0, 0, 0};
	first.Address = IPXAddressClass(network, node, 0);
	first.Address.NetworkNumber[0] = 0x39; // port 12345 under protocol 2
	first.Address.NetworkNumber[1] = 0x30;
	SessionClass::MPStatsType & third = session.MPStats[2];
	std::strcpy(third.Name, "Gamma");
	third.MaxRoundTrip = -1;
	third.Address = first.Address;
	int const protocol = IPXAddressClass::Protocol;
	IPXAddressClass::Protocol = IPXAddressClass::ProtocolPort;
	Game::Write_MP_Stats();
	IPXAddressClass::Protocol = protocol;
	WinsockInterfaceClass::Instance = nullptr;
	text = ReadFile("mpstats.txt", exists);
	std::string const expected = "Frames: 1234\nAverage FPS: 30\nMax MaxAhead: 18\nLatency setting: 2\n"
								 "Game speed setting: 1\n"
								 "Local address: 192.168.1.20\nLocal address: 10.0.0.255\n"
								 "\nName: Alpha\nAddress: 1.2.3.4 ; 12345\nMax avg round trip: 120\n"
								 "Max round trip: 300\nResends: 4\nFrame sync stalls: 7\nCommand cound stalls: 8\n"
								 "Lost: 5\nPercent lost: 6\n"
								 "\nName: Gamma\nAddress: 1.2.3.4 ; 12345\nMax avg round trip: 0\n"
								 "Max round trip: -1\nResends: 0\nFrame sync stalls: 0\nCommand cound stalls: 0\n"
								 "Lost: 0\nPercent lost: 0\n";
	Check("stats: the addresses and the named players", text == Text(expected));
	Check("stats: the count asked each round", net.Asked == 4);
	for (SessionClass::MPStatsType & stats : session.MPStats) {
		stats = SessionClass::MPStatsType{};
	}
	session.GameMode = 0;
}

// The card: its total memory and whether it answers.
struct Card : Platform::IDirectDraw
{
	unsigned Memory = 0;
	int Answer = Platform::DD_OK;
	unsigned SizeAsked = 0;
	bool HelAsked = true;
	int CreateSurface(Platform::DDSurfaceDesc *, Platform::IDirectDrawSurface **, void *) override
	{
		return Platform::DDERR_UNSUPPORTED;
	}
	int GetCaps(Platform::DDCaps * driverCaps, Platform::DDCaps * helCaps) override
	{
		SizeAsked = driverCaps->Size;
		HelAsked = helCaps != nullptr;
		driverCaps->VidMemTotal = Memory;
		return Answer;
	}
};

Card card;
std::vector<std::string> calls;
int createAnswer = Platform::DD_OK;
int modeAnswer = Platform::DD_OK;
unsigned released = 0;
std::vector<int> reported;

void InstallCard()
{
	Platform::DirectDrawCreate = [](Platform::IDirectDraw ** object) {
		calls.push_back("create");
		if (createAnswer == Platform::DD_OK) {
			*object = &card;
		}
		return createAnswer;
	};
	Platform::GetDisplayMode = [](Platform::IDirectDraw * object, Platform::DDSurfaceDesc * desc) {
		calls.push_back("mode " + std::to_string(desc->Size) + (object == &card ? " card" : " other"));
		desc->Width = 1024;
		desc->Height = 768;
		desc->PixelFormat.RGBBitCount = 32;
		return modeAnswer;
	};
	Platform::ReleaseDirectDraw = [](Platform::IDirectDraw * object) {
		calls.push_back(std::string("release") + (object == &card ? " card" : " other"));
		return released;
	};
	Drawing::DirectDrawErrorHandler = [](int error) { reported.push_back(error); };
}

void TestVideoMemory()
{
	InstallCard();
	using Calls = std::vector<std::string>;

	// Made here: the card's 0x3F0000 plus the screen's 1024 x 768 x 4
	// (0x300000) is 0x6F0000; + 0x20000 is 0x710000, in megabytes 0x700000.
	// Released, the pointer cleared.
	Platform::DirectDraw = nullptr;
	card.Memory = 0x3F0000;
	unsigned size = Video_Memory_Size();
	Check("memory: made, the screen added, whole megabytes", size == 0x700000u);
	Check("memory: made, asked, released", calls == Calls{"create", "mode 108 card", "release card"}
		&& Platform::DirectDraw == nullptr && reported.empty());
	Check("memory: the caps' size, no emulation caps", card.SizeAsked == 0x13C && !card.HelAsked);

	// Rounded up from 0xE0000 into the next megabyte: 0x1E0000 + 0x300000
	// is 0x4E0000, + 0x20000 = 0x500000.
	calls.clear();
	card.Memory = 0x1E0000;
	size = Video_Memory_Size();
	Check("memory: 0x4E0000 rounds up", size == 0x500000u);
	// 0x1DFFFF + 0x300000 = 0x4DFFFF, + 0x20000 = 0x4FFFFF: down.
	card.Memory = 0x1DFFFF;
	size = Video_Memory_Size();
	Check("memory: 0x4DFFFF rounds down", size == 0x400000u);

	// An object already there: not made, not released.
	calls.clear();
	Platform::DirectDraw = &card;
	card.Memory = 0x800000;
	size = Video_Memory_Size();
	Check("memory: held: 0xB00000 + 0x20000, 0xB00000", size == 0xB00000u);
	Check("memory: held: asked, kept", calls == Calls{"mode 108 card"} && Platform::DirectDraw == &card);

	// No display mode: the card's memory alone, rounded.
	calls.clear();
	modeAnswer = static_cast<int>(0x80004005u);
	card.Memory = 0x7F0000;
	size = Video_Memory_Size();
	Check("memory: no mode: 0x7F0000 + 0x20000, 0x800000", size == 0x800000u);
	modeAnswer = Platform::DD_OK;

	// The caps refused: 0, the mode not asked.
	calls.clear();
	card.Answer = static_cast<int>(0x80004001u);
	size = Video_Memory_Size();
	Check("memory: no caps: 0", size == 0 && calls.empty());
	card.Answer = Platform::DD_OK;

	// Not made: reported, 0, nothing released.
	calls.clear();
	Platform::DirectDraw = nullptr;
	createAnswer = static_cast<int>(0x80004005u);
	size = Video_Memory_Size();
	Check("memory: not made: reported, 0", size == 0 && calls == Calls{"create"}
		&& reported == std::vector<int>{static_cast<int>(0x80004005u)} && Platform::DirectDraw == nullptr);
	createAnswer = Platform::DD_OK;

	// References left at the release: reported as an error code (a quirk).
	calls.clear();
	reported.clear();
	released = 3;
	card.Memory = 0x3F0000;
	size = Video_Memory_Size();
	Check("memory: references left reported", size == 0x700000u && reported == std::vector<int>{3}
		&& calls.back() == "release card" && Platform::DirectDraw == nullptr);
	released = 0;
	reported.clear();
}

} // namespace

int main()
{
	mkdir("w23l_maingame.d", 0755);
	if (chdir("w23l_maingame.d") != 0) {
		std::printf("FAIL own directory\n");
		return 1;
	}
	TestStats();
	TestVideoMemory();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w23l_maingame: all passed\n");
	return 0;
}
