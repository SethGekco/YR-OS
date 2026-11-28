// The all-players sync file (wave 18a): EventClass::Print_CRCs_All_Players
// writes a frame slot's sync log; its callees, the build stamp
// (BuildInfo's date, number and builder) and the processor's kind and
// name, are checked first. The file is compared byte for byte with a text
// written by hand from the disassembly's formats and argument orders (the
// line feeds made CR LF as the runtime's text mode writes them); the build
// dates' expected values come from Python's datetime (FILETIME 100 ns steps
// from 1601-01-01).
// VERIFIES 0x6516F0
// VERIFIES 0x777AC0
// VERIFIES 0x777B30
// VERIFIES 0x777B50
// VERIFIES 0x777B60
// VERIFIES 0x4E6190
// VERIFIES 0x4E62B0
#include "event/eventclass.h"
#include "game/buildinfo.h"
#include "game/fpscounter.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/synclog.h"
#include "house/houseclass.h"
#include "platform/cpu.h"
#include "platform/versionresource.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

// The processor the shim answers for: the vendor's twelve characters, the
// family and model of leaf 1, MMX (feature bit 23); `cpuid` false for a
// processor without CPUID (the ID flag cannot be flipped).
struct FakeProcessor
{
	char Vendor[13];
	unsigned Family;
	unsigned Model;
	bool MMX;
	bool CPUID;
};
FakeProcessor fake{};

void UseProcessor(char const * vendor, unsigned family, unsigned model, bool mmx, bool cpuid = true)
{
	std::memset(&fake, 0, sizeof(fake));
	std::strncpy(fake.Vendor, vendor, 12);
	fake.Family = family;
	fake.Model = model;
	fake.MMX = mmx;
	fake.CPUID = cpuid;
	Platform::Processor.FlippableFlags = [](unsigned mask) -> unsigned {
		return mask == 0x200000 && !fake.CPUID ? 0 : mask;
	};
	Platform::Processor.Cpuid = [](unsigned leaf, Platform::CpuidRegisters * out) {
		*out = {};
		if (leaf == 0) {
			out->eax = 1;
			std::memcpy(&out->ebx, fake.Vendor + 0, 4);
			std::memcpy(&out->edx, fake.Vendor + 4, 4);
			std::memcpy(&out->ecx, fake.Vendor + 8, 4);
		} else {
			out->eax = (fake.Family << 8) | (fake.Model << 4);
			out->edx = fake.MMX ? 0x800000u : 0u;
		}
	};
}

void TestBuildInfo()
{
	char buffer[0x80];
	std::memset(buffer, 'x', sizeof(buffer));
	BuildInfo::Date(buffer, 0x80);
	Check("date: the executable's stamp", std::strcmp(buffer, "10/30/2001 - 17:31:36") == 0);
	unsigned long long const saved = BuildInfo::Time;
	BuildInfo::Time = 0x1BF831115051300ull; // 2000-02-29 23:59:58
	BuildInfo::Date(buffer, 0x80);
	Check("date: a leap day", std::strcmp(buffer, "02/29/2000 - 23:59:58") == 0);
	BuildInfo::Time = 0x1BF5321FB9C1680ull; // 1999-12-31 00:00:01
	BuildInfo::Date(buffer, 0x80);
	Check("date: the last day of a year", std::strcmp(buffer, "12/31/1999 - 00:00:01") == 0);
	BuildInfo::Time = 0;
	BuildInfo::Date(buffer, 0x80);
	Check("date: the epoch", std::strcmp(buffer, "01/01/1601 - 00:00:00") == 0);
	BuildInfo::Time = 0x24C85A5ED1C03FFFull; // 9999-12-31 23:59:59.9999999
	BuildInfo::Date(buffer, 0x80);
	Check("date: the year 9999", std::strcmp(buffer, "12/31/9999 - 23:59:59") == 0);
	std::strcpy(buffer, "kept");
	BuildInfo::Time = 0x8000000000000000ull; // FileTimeToSystemTime fails
	BuildInfo::Date(buffer, 0x80);
	Check("date: not convertible, untouched", std::strcmp(buffer, "kept") == 0);
	BuildInfo::Time = saved;

	std::memset(buffer, 'x', sizeof(buffer));
	Check("number: the text, the buffer answered",
		BuildInfo::Number_Text(buffer, 0x80) == buffer && std::strcmp(buffer, "25") == 0);
	Check("number: the value", BuildInfo::Number_Value() == 25);
	std::memset(buffer, 'x', sizeof(buffer));
	bool padded = true;
	Check("builder: the buffer answered", BuildInfo::Builder_Name(buffer, 4) == buffer);
	for (int i = 9; i < 0x20; ++i) {
		padded = padded && buffer[i] == '\0';
	}
	Check("builder: the name, zero-filled to 32 whatever the size",
		std::strcmp(buffer, "gsmallwoo") == 0 && padded && buffer[0x20] == 'x');
}

void TestProcessor()
{
	struct Case
	{
		char const * Vendor;
		unsigned Family;
		unsigned Model;
		int Kind;
		char const * Name;
	};
	Case const cases[] = {
		{"GenuineIntel", 4, 1, 0, "486"},
		{"GenuineIntel", 5, 2, 1, "Pentium"},
		{"GenuineIntel", 6, 1, 2, "Pentium Pro"},
		{"GenuineIntel", 6, 3, 3, "Pentium II"},
		{"GenuineIntel", 6, 5, 3, "Pentium II"},
		{"GenuineIntel", 6, 6, 5, "Celeron"},
		{"GenuineIntel", 6, 7, 4, "Pentium III"},
		{"GenuineIntel", 6, 8, 4, "Pentium III"},
		{"GenuineIntel", 6, 9, 2, "Pentium Pro"},
		{"GenuineIntel", 6, 10, 4, "Pentium III"},
		{"GenuineIntel", 6, 11, 2, "Pentium Pro"},
		{"GenuineIntel", 15, 2, 6, "Pentium 4"},
		{"GenuineIntel", 7, 1, 6, "Pentium 4"},
		// Quirk: the vendor text has a space behind it, never "AuthenticAMD".
		{"AuthenticAMD", 6, 2, 2, "Pentium Pro"},
		{"CyrixInstead", 5, 4, 1, "Pentium"},
		{"GenuineIntel", 6, 0, -1, "Unknown"},
		{"GenuineIntel", 0, 3, -1, "Unknown"},
	};
	for (Case const & c : cases) {
		UseProcessor(c.Vendor, c.Family, c.Model, false);
		int const kind = Game::Processor_Kind();
		char const * const name = Game::Processor_Name();
		if (kind != c.Kind || std::strcmp(name, c.Name) != 0) {
			std::printf("  %s %u/%u: %d %s\n", c.Vendor, c.Family, c.Model, kind, name);
		}
		Check("processor: kind and name", kind == c.Kind && std::strcmp(name, c.Name) == 0);
	}
	// No CPUID: family 4 and model 0.
	UseProcessor("GenuineIntel", 6, 8, false, false);
	Check("processor: no CPUID", Game::Processor_Kind() == -1 && std::strcmp(Game::Processor_Name(), "Unknown") == 0);
	Platform::Processor = Platform::HostProcessor();
}

// This computer's two addresses: one, then none.
class FakeWinsock : public WinsockInterfaceClass
{
public:
	int Slot_18() override
	{
		return 2;
	}
	unsigned char * Slot_19(int index) override
	{
		static unsigned char address[4] = {192, 168, 1, 5};
		return index == 0 ? address : nullptr;
	}
};

void SetText(char * field, char const * text)
{
	std::strcpy(field, text);
}

SyncLogTechno Techno(int house, int coords, int type, char const * id, char const * target, int targetID,
	char const * destination, int destinationID, int facing, int mission)
{
	SyncLogTechno record{};
	record.Coords = coords;
	record.TypeIndex = type;
	SetText(record.TypeID, id);
	record.House = static_cast<unsigned char>(house);
	record.TargetID = targetID;
	SetText(record.TargetKind, target);
	record.DestinationID = destinationID;
	SetText(record.DestinationKind, destination);
	record.Facing = static_cast<unsigned char>(facing);
	record.Mission = static_cast<unsigned char>(mission);
	return record;
}

SyncLogObject Object(int coords, int type, char const * id, int house, short kind)
{
	SyncLogObject object{};
	object.Coords = coords;
	object.TypeIndex = type;
	SetText(object.TypeID, id);
	object.House = static_cast<unsigned char>(house);
	object.Kind = kind;
	return object;
}

std::string ReadAll(char const * name)
{
	std::string text;
	if (std::FILE * const file = std::fopen(name, "rb")) {
		char buffer[4096];
		std::size_t got = 0;
		while ((got = std::fread(buffer, 1, sizeof(buffer), file)) > 0) {
			text.append(buffer, got);
		}
		std::fclose(file);
	}
	return text;
}

// The runtime's text mode: each line feed written as CR LF.
std::string TextMode(std::string const & text)
{
	std::string bytes;
	for (char const c : text) {
		if (c == '\n') {
			bytes += '\r';
		}
		bytes += c;
	}
	return bytes;
}

// The frame record of slot 7 and the technos and objects it lists.
SyncLogTechno technos[6];
SyncLogObject layer0[1];
SyncLogObject layer2[1];
SyncLogObject layer3[1];
SyncLogObject logic[2];

void FillFrame()
{
	SyncLogFrame & frame = Game::SyncLog[7];
	frame = SyncLogFrame{};
	frame.CRC = 0x1111;
	frame.Random = -5;
	frame.Frame = 1200;
	SetText(frame.Houses[0].Name, "Alice");
	frame.Houses[0].IsHuman = 1;
	SetText(frame.Houses[0].ColorScheme, "Gold");
	frame.Houses[0].Index = 0;
	SetText(frame.Houses[0].Country, "Americans");
	// A name of 20 characters: no terminator, it runs on into IsHuman and
	// the colour scheme.
	std::memcpy(frame.Houses[1].Name, "ABCDEFGHIJKLMNOPQRST", 20);
	frame.Houses[1].IsHuman = 1;
	SetText(frame.Houses[1].ColorScheme, "Red");
	frame.Houses[1].Index = 1;
	SetText(frame.Houses[1].Country, "Russians");
	SetText(frame.Houses[2].Name, "Neutral");
	frame.Houses[2].IsHuman = 0;
	SetText(frame.Houses[2].ColorScheme, "LightGrey");
	frame.Houses[2].Index = 2;
	SetText(frame.Houses[2].Country, "Neutral");
	for (int i = 3; i < 8; ++i) {
		SetText(frame.Houses[i].Name, "Stale");
		frame.Houses[i].Index = -1;
	}

	// Infantry: one of house 0, one of house 2 (not printed: the last
	// line's house), one of house 1.
	technos[0] = Techno(0, 0x120034, 4, "E1", "Unit", 77, "Cell", 4660, 64, 5);
	technos[0].Speed = 0xC0; // printed signed: -64
	technos[1] = Techno(2, 0x99, 9, "E9", "Unit", 1, "Cell", 1, 1, 1);
	technos[2] = Techno(1, 0x50006, 2, "E2", "", 0, "", 0, 0, 1);
	technos[2].Speed = 0x40;
	// A unit of house 0.
	technos[3] = Techno(0, 0xAB00CD, 11, "MTNK", "Building", 5, "Cell", 9, 128, 3);
	technos[3].TurretFacing = 32;
	technos[3].TrackNumber = -1;
	technos[3].TrackIndex = 7;
	technos[3].SpeedAccum = 300;
	// An aircraft of house 1.
	technos[4] = Techno(1, 0x10, 1, "ORCA", "Unit", 8, "Cell", 10, 200, 6);
	// A building of house 0.
	technos[5] = Techno(0, 0x30003, 3, "GAPOWR", "", -1, "", 0, 0, 7);
	frame.TechnoCount = 6;
	frame.InfantryCount = 3;
	frame.UnitCount = 1;
	frame.AircraftCount = 1;
	frame.BuildingCount = 1;
	frame.Technos = technos;

	layer0[0] = Object(0x40004, 3, "GAPOWR", 0, 6);
	layer2[0] = Object(0x50005, -1, "", 0xFF, 0x2B);
	layer3[0] = Object(1, 11, "MTNK", 9, 1); // an owner past the eight lines
	logic[0] = Object(7, -1, "", 1, 0x13);
	logic[1] = Object(0x120034, 4, "E1", 0, 15);
	frame.LayerCounts[0] = 1;
	frame.Layers[0] = layer0;
	frame.LayerCounts[2] = 1;
	frame.Layers[2] = layer2;
	frame.LayerCounts[3] = 1;
	frame.Layers[3] = layer3;
	frame.LogicCount = 2;
	frame.Logic = logic;
}

// The owner name printed for house line 9: none in the fixed build (FIX
// CrcPrintHouseNameBound); the executable reads "%s" from where a ninth
// line would start, past the eight (the frame's own later bytes here).
std::string PastTheLines()
{
	if constexpr (Fixes::Enabled) {
		return {};
	}
	char const * const at = reinterpret_cast<char const *>(&Game::SyncLog[7].Houses[0]) + 9 * sizeof(SyncLogHouse);
	return std::string(at);
}

std::string Expected(bool withExtras)
{
	std::string text = "RA2 Sync\n"
					   "\nVersion 1.006\n"
					   "Internal Version 1.001\n"
					   "Release Build: 25 by gsmallwoo - 10/30/2001 - 17:31:36\r\n"
					   "CPU Pentium III, MMX Yes, Vendor: GenuineIntel \r\n"
					   "Frames: 1234\n"
					   "Average FPS: 30\n"
					   "Max MaxAhead: 9\n"
					   "Latency setting: 3\n"
					   "Game speed setting: 4\n"
					   "FrameSendRate: 2\n"
					   "\nFrame: 1200\n"
					   "Slot: 7\n";
	if (withExtras) {
		text += "Local address: 192.168.1.5\n";
	}
	text += "\nName: Alice\n"
			"Address: 10.0.0.7\n"
			"Max avg round trip: 120\n"
			"Max round trip: 250\n"
			"Resends: 3\n"
			"Frame sync stalls: 4\n"
			"Command cound stalls: 5\n"
			"Lost: 6\n"
			"Percent lost: 7\n";
	for (int i = 0; i < 256; ++i) {
		char line[64];
		if (i == 7) {
			std::snprintf(line, sizeof(line), "CRC[%d]=deadbeef  *****\n", i);
		} else {
			std::snprintf(line, sizeof(line), "CRC[%d]=%x\n", i, static_cast<unsigned>(i * 0x1001));
		}
		text += line;
	}
	std::string const bob = "ABCDEFGHIJKLMNOPQRST\x01Red";
	text += "Alice: IsHuman:1  Color:Gold  ID:0  HouseType:Americans\n";
	text += bob + ": IsHuman:1  Color:Red  ID:1  HouseType:Russians\n";
	text += "Neutral: IsHuman:0  Color:LightGrey  ID:2  HouseType:Neutral\n";
	text += "-------------------- Alice Infantry -------------------\n"
			"COORD:120034   Facing:64   Mission:5   Type:4(E1)   Tgt:Unit(77) Speed:-64 NavCom:Cell(4660)\n";
	text += "-------------------- " + bob + " Infantry -------------------\n";
	text += "COORD:50006   Facing:0   Mission:1   Type:2(E2)   Tgt:(0) Speed:64 NavCom:(0)\n";
	text += "-------------------- Alice Units -------------------\n"
			"COORD:ab00cd   Facing:128   Facing2:32   Mission:3   Type:11(MTNK)   Tgt:Building(5)  NavCom:Cell(9)   "
			"TrkNum:-1 TrkInd:7 SpdAc:300\n";
	text += "-------------------- " + bob + " Units -------------------\n";
	text += "-------------------- Alice Aircraft -------------------\n";
	text += "-------------------- " + bob + " Aircraft -------------------\n";
	text += "COORD:10   Facing:200   Mission:6   Type:1(ORCA)   Tgt:Unit(8)  NavCom:Cell(10)\n";
	text += "-------------------- Alice Buildings -------------------\n"
			"COORD:30003   Facing:0   Mission:7   Type:3(GAPOWR)   Tgt:(-1)\n";
	text += "-------------------- " + bob + " Buildings -------------------\n";
	text += ">>>> MAP LAYER 0 <<<<\n"
			"Object 0: 40004 Building\t(Type:3(GAPOWR)) Owner: Alice\n"
			">>>> MAP LAYER 1 <<<<\n"
			">>>> MAP LAYER 2 <<<<\n"
			"Object 0: 50005 Wave\t(Type:0) Owner: None\n"
			">>>> MAP LAYER 3 <<<<\n"
			"Object 0: 1 Unit\t(Type:11(MTNK)) Owner: ";
	text += PastTheLines() + "\n"
			">>>> MAP LAYER 4 <<<<\n"
			">>>> LOGIC LAYER <<<<\n";
	text += "Object 0: 7 Light\t(Type:0) Owner: " + bob + "\n";
	text += "Object 1: 120034 Infantry\t(Type:4(E1)) Owner: Alice\n"
			"\nRandom Number:-5\n";
	if (withExtras) {
		text += "Offending event:\n"
				"Type:         28\n"
				"Frame:        1199\n"
				"ID:           ffffffff\n"
				"CRC:          cafebabe\n"
				"CommandCount: 4660\n"
				"Delay:        200\n";
	}
	return TextMode(text);
}

// Where the first difference is, for a failure's report.
void ShowDifference(std::string const & got, std::string const & want)
{
	std::size_t at = 0;
	while (at < got.size() && at < want.size() && got[at] == want[at]) {
		++at;
	}
	std::printf("  differs at %zu of %zu/%zu: got '%s'\n  want '%s'\n", at, got.size(), want.size(),
		got.substr(at, 60).c_str(), want.substr(at, 60).c_str());
}

void TestPrint()
{
	// Product_Version_Text (converted in wave 18b) reads the version
	// resource once: "1.006" under the decimal translation sub-block.
	Platform::GetVersionResourceHandler = [](Platform::VersionResource * resource) {
		*resource = Platform::VersionResource();
		resource->Found = true;
		resource->HasTranslation = true;
		resource->Language = 0x0409;
		resource->CodePage = 0x04B0;
		resource->Strings.push_back({"\\StringFileInfo\\10331200\\ProductVersion", "1.006"});
	};
	auto * const player = new HouseClass; // left alive
	player->ArrayIndex = 2;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = player;
	UseProcessor("GenuineIntel", 6, 8, true);
	Unsorted::CurrentFrame = 1234;
	FPSCounter::TotalFramesElapsed = 600;
	FPSCounter::TotalTimeElapsed = 20;
	SessionClass::Instance.MaxMaxAhead = 9;
	Game::Network::LatencyFudge = 3;
	GameOptionsClass::Instance.GameSpeed = 4;
	Game::Network::FrameSendRate = 2;
	for (SessionClass::MPStatsType & stats : SessionClass::Instance.MPStats) {
		stats.Name[0] = '\0';
	}
	SessionClass::MPStatsType & stats = SessionClass::Instance.MPStats[3];
	SetText(stats.Name, "Alice");
	unsigned char const node[6] = {10, 0, 0, 7, 99, 98};
	stats.Address.SetNode(node);
	stats.MaxAvgRoundTrip = 120;
	stats.MaxRoundTrip = 250;
	stats.Resends = 3;
	stats.FrameSyncStalls = 4;
	stats.CommandCoundStalls = 5;
	stats.Lost = 6;
	stats.PercentLost = 7;
	for (int i = 0; i < 256; ++i) {
		EventClass::LatestFramesCRC[i] = static_cast<unsigned>(i * 0x1001);
	}
	EventClass::LatestFramesCRC[7] = 0xDEADBEEF;
	FillFrame();

	EventClass event(0, EventType::FrameInfo);
	event.HouseIndex = -1;
	event.Frame = 1199;
	event.FrameInfo.CRC = 0xCAFEBABE;
	event.FrameInfo.CommandCount = 0x1234;
	event.FrameInfo.Delay = 200;
	FakeWinsock winsock;
	WinsockInterfaceClass * const savedWinsock = WinsockInterfaceClass::Instance;
	WinsockInterfaceClass::Instance = &winsock;

	std::remove("SYNC2_007.TXT");
	EventClass::Print_CRCs_All_Players(7, &event);
	std::string got = ReadAll("SYNC2_007.TXT");
	std::string want = Expected(true);
	if (got != want) {
		ShowDifference(got, want);
	}
	Check("print: the whole file", got == want);
	Check("print: the build line's CR LF becomes CR CR LF", got.find("17:31:36\r\r\n") != std::string::npos);

	// No network interface, no event: neither part.
	WinsockInterfaceClass::Instance = nullptr;
	EventClass::Print_CRCs_All_Players(7, nullptr);
	got = ReadAll("SYNC2_007.TXT");
	want = Expected(false);
	if (got != want) {
		ShowDifference(got, want);
	}
	Check("print: without an interface or an event", got == want);
	std::remove("SYNC2_007.TXT");

	// A file that cannot be opened (a directory of that name): nothing.
	::mkdir("SYNC2_008.TXT", 0700);
	EventClass::Print_CRCs_All_Players(8, nullptr);
	struct stat info{};
	Check("print: not opened", ::stat("SYNC2_008.TXT", &info) == 0 && S_ISDIR(info.st_mode));
	::rmdir("SYNC2_008.TXT");

	WinsockInterfaceClass::Instance = savedWinsock;
	HouseClass::CurrentPlayer = savedPlayer;
	Platform::Processor = Platform::HostProcessor();
	Game::SyncLog[7] = SyncLogFrame{};
}

} // namespace

int main()
{
	TestBuildInfo();
	TestProcessor();
	TestPrint();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
