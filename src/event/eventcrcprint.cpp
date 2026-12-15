// EventClass::Print_CRCs_All_Players (wave 18a): one frame slot's sync
// log written out as SYNC<player>_<slot>.TXT.
#include "event/eventclass.h"

#include "abstract/abstractclass.h"
#include "game/buildinfo.h"
#include "game/fpscounter.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/synclog.h"
#include "game/versionclass.h"
#include "house/houseclass.h"
#include "ipx/ipxaddressclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "platform/cpu.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

// The sync file. The executable opens it in the C runtime's text mode
// ("wt", 0x81D988), which writes each line feed as a carriage return and a
// line feed (the build line's own "\r\n" becomes "\r\r\n"). Here the file
// is opened in binary and that translation done on the way out, so its
// bytes are the executable's.
class SyncFile
{
public:
	explicit SyncFile(std::FILE * file) : File(file) {}

	// fprintf (0x7CA7D8).
	__attribute__((format(printf, 2, 3))) void Print(char const * format, ...)
	{
		va_list args;
		va_start(args, format);
		va_list again;
		va_copy(again, args);
		int const length = std::vsnprintf(nullptr, 0, format, args);
		va_end(args);
		if (length > 0) {
			std::string text(static_cast<std::size_t>(length) + 1, '\0');
			std::vsnprintf(text.data(), text.size(), format, again);
			text.resize(static_cast<std::size_t>(length));
			std::string bytes;
			bytes.reserve(text.size() * 2);
			for (char const c : text) {
				if (c == '\n') {
					bytes += '\r';
				}
				bytes += c;
			}
			std::fwrite(bytes.data(), 1, bytes.size(), File);
		}
		va_end(again);
	}

private:
	std::FILE * File;
};

// A text field of a record as "%s" reads it: up to its terminator, which
// Game::LogFrameCRC always writes at the end of the field and its
// terminator byte (`size`); without one the executable reads on (see FIX
// CrcPrintFieldBound in Print_CRCs_All_Players).
std::string Field(char const * text, std::size_t size)
{
	if constexpr (Fixes::Enabled) {
		return std::string(text, strnlen(text, size));
	}
	(void)size;
	return std::string(text);
}

// The name of house line `house` as "%s" reads it, from the line's Name
// on: a name of 20 characters has no terminator and runs on into the
// line's IsHuman byte and colour scheme (the lines' bytes are the
// executable's), and an index outside 0..7 reads past the lines, into the
// frame's counts or the next frame (see FIX CrcPrintHouseNameBound in
// Print_CRCs_All_Players).
std::string HouseName(SyncLogFrame const & frame, int house)
{
	if constexpr (Fixes::Enabled) {
		if (house < 0 || house >= 8) {
			return {};
		}
		char const * const start = frame.Houses[house].Name;
		char const * const end = reinterpret_cast<char const *>(frame.Houses + 8);
		return std::string(start, strnlen(start, static_cast<std::size_t>(end - start)));
	}
	return std::string(frame.Houses[house].Name);
}

// One object of a display layer or of the logic list (the executable has
// the lines twice, in line).
void PrintObject(SyncFile & out, SyncLogFrame const & frame, int index, SyncLogObject const & object)
{
	out.Print("Object %d: %x ", index, static_cast<unsigned>(object.Coords)); // 0x838AC4
	AbstractType const kind = static_cast<AbstractType>(object.Kind); // movsx
	if (object.Kind == 0x2B || object.Kind == 0x13) { // Wave, BuildingLight: no type
		out.Print("%s\t(Type:%d) ", AbstractClass::GetRTTIName(kind), 0); // 0x40DCB0; 0x838AA0
	} else {
		out.Print("%s\t(Type:%d(%s)) ", AbstractClass::GetRTTIName(kind), object.TypeIndex,
			Field(object.TypeID, sizeof(object.TypeID) + 1).c_str()); // 0x838AB0
	}
	if (object.House == 0xFF) {
		out.Print("Owner: None\n"); // 0x838EE8
	} else {
		out.Print("Owner: %s\n", HouseName(frame, static_cast<signed char>(object.House)).c_str()); // 0x83894C; movsx
	}
}

} // namespace

// gamemd 0x6516F0 EventClass::Print_CRCs_All_Players(int, EventClass*)
void EventClass::Print_CRCs_All_Players(int frameSlot, EventClass * event)
{
	SyncLogFrame const & frame = Game::SyncLog[frameSlot]; // 0xAC6660, 0x33C a slot
	// FIX CrcPrintFieldBound: the executable prints a record's text field
	// as "%s" up to a terminator wherever it is (one the log left
	// unterminated reads on into the next fields); this stops at the end of
	// the field and its terminator byte (Field).
	// FIX CrcPrintHouseNameBound: the executable reads a house line's name
	// on past the eight lines, and a line outside 0..7 past them (the
	// frame's counts or the next frame); this stops at the lines' end and
	// gives an empty name for such a line (HouseName).
	char filename[0x200];
	std::sprintf(filename, "SYNC%01d_%03d.TXT", HouseClass::CurrentPlayer->ArrayIndex, frameSlot); // 0x7C8EF4; 0x839194; 0xA83D4C, +0x30
	// Debug::Log "Writing sync data to file %s\n" (0x838E90): compiled out.
	std::FILE * const file = std::fopen(filename, "wb"); // 0x7CA845, "wt": see SyncFile
	if (file == nullptr) {
		// GetLastError (0x7E1200) for Debug::Log's "Error - failed to open
		// sync file for writing. Error code %d - %s\n" (0x838E4C, the null
		// file as the text): compiled out.
		return;
	}
	SyncFile out(file);
	out.Print("RA2 Sync\n");                                                     // 0x838E40
	out.Print("\nVersion %s\n", Product_Version_Text());                         // 0x838E30; 0x74FDC0
	out.Print("Internal Version %s\n", VersionClass::Instance.Version_Name());   // 0x838E18; 0xA8ECE0
	char date[0x80];
	date[0] = '\0';
	BuildInfo::Date(date, 0x80); // left empty when the time cannot be converted
	// Not cleared, as in the executable: a builder text of 32 characters
	// (strncpy leaves it unterminated) runs on into the stack's bytes.
	char builder[0x80];
	if constexpr (Fixes::Enabled) {
		// FIX CrcPrintBuilderUnterminated: the executable's buffer is not
		// cleared, so a builder text of 32 characters reads on into stack
		// garbage C++ cannot reproduce; this zeroes it first.
		std::memset(builder, 0, sizeof(builder));
	}
	char number[0x80];
	char const * const by = BuildInfo::Builder_Name(builder, 0x80);
	char const * const build = BuildInfo::Number_Text(number, 0x80);
	out.Print("Release Build: %s by %s - %s\r\n", build, by, date); // 0x821F0C
	int family = 5; // overwritten
	bool hasMMX = false;
	Game::IdentifyProcessor(&family, &hasMMX, nullptr, 0); // 0x4E6150
	char const * const mmx = hasMMX ? "Yes" : "No";         // 0x821F08, 0x821F04
	out.Print("CPU %s, MMX %s, Vendor: %s\r\n", Game::Processor_Name(), mmx, CPU::Vendor); // 0x821EE4; 0x4E62B0; 0x84E865
	out.Print("Frames: %d\n", Unsorted::CurrentFrame); // 0x81D970; 0xA8ED84
	unsigned const seconds = FPSCounter::TotalTimeElapsed; // 0xABCD4C
	out.Print("Average FPS: %d\n", static_cast<int>(seconds == 0 ? 0 : FPSCounter::TotalFramesElapsed / seconds)); // 0xABCD48
	out.Print("Max MaxAhead: %d\n", SessionClass::Instance.MaxMaxAhead);         // 0x81D948
	out.Print("Latency setting: %d\n", Game::Network::LatencyFudge);            // 0x81D930
	out.Print("Game speed setting: %d\n", GameOptionsClass::Instance.GameSpeed); // 0x81D918
	out.Print("FrameSendRate: %d\n", Game::Network::FrameSendRate);             // 0x838E04
	out.Print("\nFrame: %d\n", frame.Frame);                                    // 0x839188; +0x08
	out.Print("Slot: %d\n", frameSlot);                                         // 0x83917C

	// This computer's addresses (the count asked again each round).
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
		for (int i = 0; i < WinsockInterfaceClass::Instance->Slot_18(); ++i) { // slot 18 (+0x48)
			unsigned char const * const address = WinsockInterfaceClass::Instance->Slot_19(i); // slot 19 (+0x4C)
			if (address != nullptr) {
				out.Print("Local address: %d.%d.%d.%d\n", address[0], address[1], address[2], address[3]); // 0x81D8FC
			}
		}
	}

	// The connections' statistics, those with a name.
	for (SessionClass::MPStatsType const & stats : SessionClass::Instance.MPStats) { // +0x33C, 0x68 each
		if (stats.Name[0] == '\0') {
			continue;
		}
		unsigned char network[4];
		unsigned char node[6];
		stats.Address.Get(network, node); // 0x53EDA0; +0x5C
		out.Print("\nName: %s\n", Field(stats.Name, sizeof(stats.Name)).c_str()); // 0x81D8F0
		out.Print("Address: %d.%d.%d.%d\n", node[0], node[1], node[2], node[3]);  // 0x838DEC
		out.Print("Max avg round trip: %d\n", stats.MaxAvgRoundTrip);    // 0x81D8C8; +0x50
		out.Print("Max round trip: %d\n", stats.MaxRoundTrip);           // 0x81D8B4; +0x40
		out.Print("Resends: %d\n", stats.Resends);                       // 0x81D8A4; +0x44
		out.Print("Frame sync stalls: %d\n", stats.FrameSyncStalls);     // 0x81D88C; +0x54
		out.Print("Command cound stalls: %d\n", stats.CommandCoundStalls); // 0x81D870; +0x58
		out.Print("Lost: %d\n", stats.Lost);                             // 0x81D864; +0x48
		out.Print("Percent lost: %d\n", stats.PercentLost);              // 0x81D850; +0x4C
	}

	// Every slot's check value, this one marked.
	for (int i = 0; i < 256; ++i) {
		out.Print(i == frameSlot ? "CRC[%d]=%x  *****\n" : "CRC[%d]=%x\n", i, EventClass::LatestFramesCRC[i]); // 0x839168, 0x838DE0
	}

	// The players; `last` keeps the index of the last line that has a house.
	int last = 0;
	for (SyncLogHouse const & line : frame.Houses) { // +0x0C
		if (line.Index != -1) { // +0x38
			last = line.Index;
			out.Print("%s: IsHuman:%d  Color:%s  ID:%d  HouseType:%s\n",
				HouseName(frame, static_cast<int>(&line - frame.Houses)).c_str(),
				static_cast<unsigned char>(line.IsHuman), Field(line.ColorScheme, sizeof(line.ColorScheme) + 1).c_str(),
				line.Index, Field(line.Country, sizeof(line.Country) + 1).c_str()); // 0x839138
		}
	}

	// The technos by house, kind after kind. Quirk kept: the houses run
	// up to `last`, the last line's index, not past it, so the last house's
	// technos (and with one house, every techno) are not printed; a record
	// goes with a line by the line's place, which is its index; an index
	// past the eighth line reads on past the lines.
	int houses = last;
	if constexpr (Fixes::Enabled) {
		// FIX CrcPrintHouseLines: the executable reads lines past the eighth
		// when the last line's index is larger (the frame's counts and
		// records); this stops at eight.
		houses = last < 8 ? last : 8;
	}
	SyncLogTechno const * records = frame.Technos; // +0x300
	for (int house = 0; house < houses; ++house) {
		if (frame.Houses[house].Index == -1) {
			continue;
		}
		out.Print("-------------------- %s Infantry -------------------\n", HouseName(frame, house).c_str()); // 0x839100
		for (int i = 0; i < frame.InfantryCount; ++i) { // +0x2F0
			SyncLogTechno const & record = records[i];
			if (static_cast<signed char>(record.House) == house) {
				out.Print("COORD:%x   Facing:%d   Mission:%d   Type:%d(%s)   Tgt:%s(%d) Speed:%d NavCom:%s(%d)\n",
					static_cast<unsigned>(record.Coords), record.Facing, record.Mission, record.TypeIndex,
					Field(record.TypeID, 0x18).c_str(), Field(record.TargetKind, 0x18).c_str(), record.TargetID,
					static_cast<signed char>(record.Speed), Field(record.DestinationKind, 0x18).c_str(),
					record.DestinationID); // 0x8390A8; the speed movsx
			}
		}
	}
	records += frame.InfantryCount;
	for (int house = 0; house < houses; ++house) {
		if (frame.Houses[house].Index == -1) {
			continue;
		}
		out.Print("-------------------- %s Units -------------------\n", HouseName(frame, house).c_str()); // 0x839074
		for (int i = 0; i < frame.UnitCount; ++i) { // +0x2F4
			SyncLogTechno const & record = records[i];
			if (static_cast<signed char>(record.House) == house) {
				out.Print("COORD:%x   Facing:%d   Facing2:%d   Mission:%d   Type:%d(%s)   Tgt:%s(%d)  NavCom:%s(%d)   "
						  "TrkNum:%d TrkInd:%d SpdAc:%d\n",
					static_cast<unsigned>(record.Coords), record.Facing, record.TurretFacing, record.Mission,
					record.TypeIndex, Field(record.TypeID, 0x18).c_str(), Field(record.TargetKind, 0x18).c_str(),
					record.TargetID, Field(record.DestinationKind, 0x18).c_str(), record.DestinationID,
					record.TrackNumber, record.TrackIndex, record.SpeedAccum); // 0x838FF8
			}
		}
	}
	records += frame.UnitCount;
	for (int house = 0; house < houses; ++house) {
		if (frame.Houses[house].Index == -1) {
			continue;
		}
		out.Print("-------------------- %s Aircraft -------------------\n", HouseName(frame, house).c_str()); // 0x838FC0
		for (int i = 0; i < frame.AircraftCount; ++i) { // +0x2F8
			SyncLogTechno const & record = records[i];
			if (static_cast<signed char>(record.House) == house) {
				out.Print("COORD:%x   Facing:%d   Mission:%d   Type:%d(%s)   Tgt:%s(%d)  NavCom:%s(%d)\n",
					static_cast<unsigned>(record.Coords), record.Facing, record.Mission, record.TypeIndex,
					Field(record.TypeID, 0x18).c_str(), Field(record.TargetKind, 0x18).c_str(), record.TargetID,
					Field(record.DestinationKind, 0x18).c_str(), record.DestinationID); // 0x838F70
			}
		}
	}
	records += frame.AircraftCount;
	for (int house = 0; house < houses; ++house) {
		if (frame.Houses[house].Index == -1) {
			continue;
		}
		out.Print("-------------------- %s Buildings -------------------\n", HouseName(frame, house).c_str()); // 0x838F38
		for (int i = 0; i < frame.BuildingCount; ++i) { // +0x2FC
			SyncLogTechno const & record = records[i];
			if (static_cast<signed char>(record.House) == house) {
				out.Print("COORD:%x   Facing:%d   Mission:%d   Type:%d(%s)   Tgt:%s(%d)\n",
					static_cast<unsigned>(record.Coords), record.Facing, record.Mission, record.TypeIndex,
					Field(record.TypeID, 0x18).c_str(), Field(record.TargetKind, 0x18).c_str(),
					record.TargetID); // 0x838EF8
			}
		}
	}

	// The five display layers, then the logic list.
	for (int layer = 0; layer < 5; ++layer) {
		out.Print(">>>> MAP LAYER %d <<<<\n", layer); // 0x838AD4
		for (int i = 0; i < frame.LayerCounts[layer]; ++i) { // +0x304, +0x318
			PrintObject(out, frame, i, frame.Layers[layer][i]);
		}
	}
	out.Print(">>>> LOGIC LAYER <<<<\n"); // 0x838A54
	for (int i = 0; i < frame.LogicCount; ++i) { // +0x32C, +0x330
		PrintObject(out, frame, i, frame.Logic[i]);
	}
	out.Print("\nRandom Number:%d\n", frame.Random); // 0x838918; +0x04

	if (event != nullptr) {
		out.Print("Offending event:\n");                                         // 0x8388E4
		out.Print("Type:         %d\n", static_cast<int>(event->Type));          // 0x8388D0; +0x00
		out.Print("Frame:        %d\n", static_cast<int>(event->Frame));         // 0x8388BC; +0x03
		out.Print("ID:           %x\n", static_cast<unsigned>(static_cast<int>(event->HouseIndex))); // 0x8388A8; +0x02, movsx
		unsigned const crc = event->FrameInfo.CRC;
		unsigned short const commands = event->FrameInfo.CommandCount;
		unsigned char const delay = event->FrameInfo.Delay;
		out.Print("CRC:          %x\n", crc);           // 0x838894; +0x07
		out.Print("CommandCount: %d\n", commands);      // 0x838880; +0x0B
		out.Print("Delay:        %d\n", delay);         // 0x83886C; +0x0D
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3.0.1): the last random number calls and
		// target, destination and facing changes.
		Library::Delta3::Print_Sync_Notes(
			[](void * context, char const * line) { static_cast<SyncFile *>(context)->Print("%s", line); }, &out);
	}
	std::fclose(file); // 0x7CA75B
}
