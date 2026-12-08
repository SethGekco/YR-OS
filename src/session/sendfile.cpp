// The file sender of a network game (session/sendfile.h), wave 21b.

#include "session/sendfile.h"

#include "cddrive/cd.h"
#include "cddrive/cddrivemanagerclass.h"
#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "ini/iniclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "session/globalpackettype.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "ui/inputmanagerclass.h"
#include "ui/progressscreenclass.h"
#include "ui/titlepicture.h"
#include "wol/lists.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {

#pragma pack(push, 1)
// (?) The file's announcement on the global channel (command 0x11).
struct FileInfoPacket
{
	int Command;        // +0x00
	char Sender[0xAB];  // +0x04  the first node's name, narrow
	int Size;           // +0xAF
	char Name[0x114];   // +0xB3
};
// (?) The same on the serial line (command 0x6F).
struct SerialFileInfoPacket
{
	int Command;        // +0x00
	char Unused[0x9A];  // +0x04
	int Size;           // +0x9E
	char Unused2;       // +0xA2
	char Name[0x57];    // +0xA3
};
// (?) One chunk of the file (0x12 on the channel, 0x70 on the serial
// line, which leaves the name unwritten).
struct FileChunkPacket
{
	int Command;              // +0x00
	char Sender[0x14];        // +0x04
	unsigned short Index;     // +0x18
	unsigned short Length;    // +0x1A
	unsigned char Data[0xC0]; // +0x1C
};
// A packet as the channel hands it over: the command first.
struct ReceivedPacket
{
	int Command;
	unsigned char Rest[0x1C7 - 4];
};
#pragma pack(pop)

static_assert(sizeof(FileInfoPacket) == 0x1C7, "the announcement is 0x1C7 bytes");
static_assert(sizeof(SerialFileInfoPacket) == 0xFA, "the serial announcement is 0xFA bytes");
static_assert(sizeof(FileChunkPacket) == 0xDC, "a chunk is 0xDC bytes");

// The packets are stack buffers in the executable, sent with whatever the
// stack held in the bytes not written (see FIX SendFilePacketsZeroed in
// Send_Remote_File).
template<typename T>
void Clear_Packet(T & packet)
{
	if constexpr (Fixes::Enabled) {
		std::memset(&packet, 0, sizeof(packet)); // FIX SendFilePacketsZeroed
	} else {
		(void)packet;
	}
}

// The texts are strcpy'd unbounded (the names are short, so nothing runs
// over in the game; see FIX SendFileTextBound in Send_Remote_File).
template<std::size_t N>
void Copy_Text(char (&field)[N], char const * text)
{
	if constexpr (Fixes::Enabled) {
		std::strncpy(field, text, N - 1); // FIX SendFileTextBound
		field[N - 1] = 0;
	} else {
		std::strcpy(field, text);
	}
}

// A countdown on the system clock started now (its Clock word gets a stack
// word in the executable; it carries no data).
void Restart(CDTimerClass & timer, int ticks)
{
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	timer.TimeLeft = ticks;
}

// The first node's name narrow (0x7350C0; the node is read unchecked).
char const * Own_Name()
{
	return WideToCharRing(NodeNameType::Array.Items[0]->Name); // 0xA8DA78
}

// The node the session lists at `place` (a signed byte, +0x8D8).
NodeNameType * Listed_Node(int place)
{
	return NodeNameType::Array.Items[SessionClass::Instance.unknown_8D8[place]]; // 0xA8BB10
}

// A chunk to `node` until the channel takes it (no time-out), the idle
// work run after each try.
void Send_Chunk(FileChunkPacket const & chunk, NodeNameType const * node)
{
	int sent = 0;
	do {
		sent = IPXManagerClass::Instance.Send_Named_Message(&chunk, 0xDC, 1, node->Name); // 0xA8E9C0; 0x541260
		Game::CallBack(); // 0x48D080
	} while (sent == 0);
}

} // namespace

// gamemd 0x694760 Send_Remote_File(char const *, int, bool, bool) (?)
bool Send_Remote_File(char const * name, int gameMode, bool toEveryone, bool showProgress)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	IPXManagerClass & manager = IPXManagerClass::Instance; // 0xA8E9C0
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	bool const serial = gameMode == 1 || gameMode == 2;
	bool sent = false;
	CDTimerClass timer;
	Restart(timer, 0); // read before it is started again
	Debug::Log("Send file %s to clients\n", name); // 0x83EB28
	CCFileClass file(name); // 0x4739F0; destroyed on every return (0x43AE50, 0x431B80)
	if (!file.Exists(false)) { // 0x473C50
		return false;
	}
	int const size = file.GetFileSize(); // 0x473C00
	int remaining = size;
	Restart(timer, 0xE10);
	Debug::Log("Sending file info to clients\n"); // 0x83EB08

	// The announcement.
	// FIX SendFilePacketsZeroed: the executable sends its stack buffers
	// with whatever the stack held in the bytes it does not write (garbage
	// C++ cannot reproduce); this zeroes them first (Clear_Packet).
	// FIX SendFileTextBound: the executable strcpy's the file's and the
	// sender's names unbounded into the packets' fields; this cuts them to
	// their fields (Copy_Text).
	if (!serial) {
		FileInfoPacket info;
		Clear_Packet(info);
		info.Command = 0x11;
		Copy_Text(info.Name, name);
		info.Size = size;
		Copy_Text(info.Sender, Own_Name());
		if (toEveryone) {
			// The count is read again each round (0xA8DA84).
			for (int i = 1; i < NodeNameType::Array.Count; ++i) {
				do {
					Game::CallBack();
					if (manager.Send_Named_Message(&info, 0x1C7, 1, NodeNameType::Array.Items[i]->Name) != 0) {
						break;
					}
				} while (timer.GetSystemTimeLeft() != 0);
			}
		} else {
			for (int i = 0; i < session.unknown_8E0; ++i) { // 0xA8BB18
				do {
					Game::CallBack();
					// The node's address goes to %d.
					Debug::Log("Sending file info packet to player %d\n",
						static_cast<int>(reinterpret_cast<std::uintptr_t>(Listed_Node(i)))); // 0x83EAE0
					if (manager.Send_Named_Message(&info, 0x1C7, 1, Listed_Node(i)->Name) != 0) {
						break;
					}
				} while (timer.GetSystemTimeLeft() != 0);
			}
		}
		while (manager.Global_Num_Send() > 0 && timer.GetSystemTimeLeft() != 0) { // 0x5422D0
			Game::CallBack();
		}
	} else {
		SerialFileInfoPacket info;
		Clear_Packet(info);
		info.Command = 0x6F;
		Copy_Text(info.Name, name);
		info.Size = size;
		modem.Send_Message(&info, 0xFA, 1); // 0x5F1BF0
		while (modem.Num_Send() > 0 && timer.GetSystemTimeLeft() != 0) { // 0x5F1EA0
			Game::CallBack();
		}
	}
	if (timer.GetSystemTimeLeft() == 0) {
		Debug::Log("File info send timed out\n"); // 0x83EAC4
		return false;
	}

	// The answers.
	IPXAddressClass from; // 0x53ECB0
	int const expected = toEveryone ? NodeNameType::Array.Count - 1 : session.unknown_8E0;
	Restart(timer, 0xE10);
	if (!serial) {
		// The executable's buffer (0x1B8 bytes) ends below the four
		// registers it saved, yet 0x1C7 bytes are offered: a whole packet
		// overwrites them there.
		unsigned char small[0x1B8];
		ReceivedPacket whole;
		unsigned char * buffer = small;
		if constexpr (Fixes::Enabled) {
			// FIX SendFileAckBuffer: the executable takes an answer of up to
			// 0x1C7 bytes into a buffer of 0x1B8, overwriting the registers
			// it saved (which C++ cannot reproduce); this takes it into a
			// whole packet's room.
			buffer = reinterpret_cast<unsigned char *>(&whole);
		}
		int acks = 0;
		do {
			Game::CallBack();
			int length = 0x1C7;
			unsigned short product = 0;
			if (manager.Get_Global_Message(buffer, &length, &from, &product) != 0) { // 0x541370
				int command = 0;
				std::memcpy(&command, buffer, 4);
				if (command == 0x15) {
					++acks;
				}
			}
		} while (timer.GetSystemTimeLeft() != 0 && acks < expected);
	} else {
		ReceivedPacket packet{};
		for (;;) {
			Game::CallBack();
			// The length word is not set before the call in the executable.
			int length = 0;
			if (modem.Get_Message(&packet, &length) > 0 && packet.Command == 0x71) { // 0x5F1C30
				Debug::Log("Client responded with file info ack\n"); // 0x83EA9C
				break;
			}
			if (timer.GetSystemTimeLeft() == 0 || expected <= 0) {
				break;
			}
		}
	}

	// The chunks.
	int const chunks = (size + 0xBF) / 0xC0;
	file.Open(FileAccessMode::Read); // 0x473D10, its answer dropped
	int index = 0;
	ProgressScreenClass & progress = ProgressScreenClass::Instance; // 0xAC4F58
	if (showProgress) {
		progress.Start(100.0, 1, nullptr); // 0x642A60
		progress.LoadShape("PROGBARM.SHP", nullptr, 0); // 0x642C20; 0x83DA30
		WideChar const * const title = StringTable::LoadString("GUI:MapTransfer", nullptr,
			"D:\\ra2mdpost\\SendFile.CPP", 0x292); // 0x734E60; 0x83E9E4, 0x83E9C8
		progress.SetLayout(-1, -1, const_cast<WideChar *>(title), 0, 1); // 0x642C80
		Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
		progress.Draw(-1, -1); // 0x643AE0
		progress.SetPlayerProgress(0, 0.0, -1, -1); // 0x643C50
	}
	int const ticks = gameMode == 4 ? 0x2A30 : 0xE10;
	Restart(timer, ticks);
	if (session.GameMode == 4) {
		manager.SaveGlobalTiming(); // 0x540D40
		manager.SetGlobalTiming(0xF0, -1, 0x4B0); // 0x540D10
	}
	Restart(timer, ticks);
	int done = 0; // a hundred a chunk
	FileChunkPacket chunk;
	Clear_Packet(chunk);
	while (timer.GetSystemTimeLeft() != 0) {
		Message_Pump(); // 0x5D4D50
		Game::CallBack();
		if (index >= chunks) {
			if (serial) {
				if (modem.Num_Send() == 0) {
					sent = true;
					if (showProgress) {
						progress.SetPlayerProgress(0, 100.0, -1, -1);
					}
					break;
				}
				continue;
			}
			if (manager.Global_Num_Send() != 0 || manager.Global_Num_Send() != 0) {
				continue;
			}
			Debug::Log("We sent the file properly with %d seconds left!\n", timer.GetSystemTimeLeft()); // 0x83EA40
			sent = true;
			if (showProgress) {
				progress.SetPlayerProgress(0, 100.0, -1, -1);
			}
			break;
		}
		if (serial ? modem.Num_Send() >= 2 : manager.Global_Num_Send() >= 10) {
			continue;
		}
		chunk.Command = serial ? 0x70 : 0x12;
		chunk.Index = static_cast<unsigned short>(index);
		chunk.Length = static_cast<unsigned short>(remaining >= 0xC0 ? 0xC0 : remaining);
		if (!serial) {
			Copy_Text(chunk.Sender, Own_Name());
		}
		remaining -= chunk.Length;
		if (file.ReadBytes(chunk.Data, chunk.Length) == chunk.Length) { // 0x473B10
			// The third number is ticks, not seconds.
			Debug::Log("Sending file chunk %d/%d, %d sec left\n", index, chunks, timer.GetSystemTimeLeft()); // 0x83EA74
			if (serial) {
				modem.Send_Message(&chunk, 0xDC, 1);
			} else if (toEveryone) {
				for (int i = 1; i < NodeNameType::Array.Count; ++i) {
					Send_Chunk(chunk, NodeNameType::Array.Items[i]);
				}
			} else {
				for (int i = 0; i < session.unknown_8E0; ++i) {
					Send_Chunk(chunk, Listed_Node(i));
				}
			}
		}
		done += 100;
		++index;
		if (showProgress) {
			progress.SetPlayerProgress(0, static_cast<double>(done / chunks), -1, -1);
		}
	}
	if (session.GameMode == 4) {
		manager.RestoreGlobalTiming(); // 0x540D60
	}
	Debug::Log("File upload completed - %s\n", sent ? "success" : "failure"); // 0x83EA14, 0x83EA38, 0x83EA30
	return sent;
}

// gamemd 0x6951F0 Find_Scenario_File(char *, int, char const *, bool, bool) (?)
bool Find_Scenario_File(char * fileName, int size, char const * digest, bool unused, bool checkCD)
{
	(void)unused;
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (Game_stricmp(fileName, "RandMap.Sed") == 0) { // 0x7C8D20; 0x82BC30
		return false;
	}
	for (int i = 0; i < session.MultiMission.Count; ++i) { // 0xA8B8D8
		MultiMission const * const mission = session.MultiMission.Items[i]; // 0xA8B8CC
		if (Game_stricmp(mission->FileName, fileName) != 0) { // +0x58
			continue;
		}
		CCFileClass file(mission->FileName); // 0x4739F0
		if (!file.Exists(false) && checkCD) { // 0x473C50
			if (!mission->Allows_Players(CDDriveManagerClass::GetCurrentCDNumber(60))) { // 0x4790A0 (ECX 0x3C), 0x69AC30
				CDDriveManagerClass::SetRequiredCD(mission->First_Players()); // 0x69ACC0, 0x4790B0
			}
			++session.Suspended; // 0xA8DAB4
			CD check; // on the stack, its vtable (0x7E4C30) alone written
			if (!check.ForceAvailable(Game::RequiredCD)) { // 0x81C1D0; slot 0 (0x4790E0) called directly
				--session.Suspended;
				return false;
			}
			--session.Suspended;
		}
		if (file.Exists(false) && file.GetFileSize() == size) { // 0x473C00
			INIClass ini; // 0x52ACE0 (its list), vtable 0x7E1AFC
			ini.Load(file, false); // 0x525A10
			char found[0x20];
			ini.ReadString("Digest", "1", "No digest here mate. Nope.", found, 0x20); // 0x81BFE0, 0x831898, 0x83189C; 0x528A10
			// No digest asked (null or empty): any matches.
			if (digest == nullptr || digest[0] == 0 || std::strcmp(digest, found) == 0) {
				std::strcpy(fileName, mission->FileName);
				return true;
			}
		}
	}
	return false;
}

namespace {

// The countdown's ticks left, as the loops below read them: the whole
// allowance while it is stopped (StartTime -1), else what is left of it,
// 0 once it ran out.
int Ticks_Left(CDTimerClass const & timer)
{
	return timer.GetSystemTimeLeft();
}

// Whether a channel packet came from the host: the session's route
// address (0xA8BB1C); on the internet (GameMode 4) instead the sender's
// name against the first flagged user's (the host), without case.
bool From_Host(IPXAddressClass const & from, char const * sender)
{
	SessionClass & session = SessionClass::Instance;
	bool host = from.IsSameNode(session.RouterAddress); // 0x53EF30; +0x8E4
	if (session.GameMode == 4) {
		WOL::TUser const * const user = WOL::First_Flagged_User(); // 0x7931A0
		host = user != nullptr && Game_stricmp(user->name, sender) == 0; // +0x24
	}
	return host;
}

} // namespace

// gamemd 0x6941A0 Receive_Remote_File(char const *, unsigned, int, bool) (?)
bool Receive_Remote_File(char const * name, unsigned size, int gameMode, bool showProgress)
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & manager = IPXManagerClass::Instance; // 0xA8E9C0
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	CDTimerClass timer;
	Restart(timer, 0);
	IPXAddressClass from; // 0x53ECB0
	bool received = false;
	// The packet buffer (0x1E7 bytes, operator new, not cleared).
	std::vector<unsigned char> packet(0x1E7);
	Debug::Log("Receiving download of file %s\n", name); // 0x83E9F4
	RawFileClass file(name); // 0x65CA80
	if (file.Exists(false)) { // 0x65CBF0
		file.DeleteFile(); // 0x65D190
	}
	file.Open(FileAccessMode::Write); // 0x65CB50
	unsigned const chunks = size / 0xC0 + (size % 0xC0 != 0 ? 1 : 0);
	std::vector<unsigned char> got(chunks, 0); // one flag a chunk (operator new, zeroed)
	unsigned count = 0;
	// The file's bytes (operator new of `size`, not cleared: a chunk that
	// never comes is written as the allocator's bytes).
	unsigned char * const data = static_cast<unsigned char *>(::operator new(size)); // 0x7C8E17
	if constexpr (Fixes::Enabled) {
		// FIX ReceiveFileZeroed: the executable leaves the file's block and
		// the packet buffer as the allocator gave them, so a missing chunk
		// is written as garbage C++ cannot reproduce; this zeroes them.
		std::memset(data, 0, size);
		std::fill(packet.begin(), packet.end(), 0);
	}
	ProgressScreenClass & progress = ProgressScreenClass::Instance; // 0xAC4F58
	if (showProgress) {
		progress.Start(100.0, 1, nullptr); // 0x642A60
		progress.LoadShape("PROGBARM.SHP", nullptr, 0); // 0x642C20; 0x83DA30
		WideChar const * const title = StringTable::LoadString("GUI:MapTransfer", nullptr,
			"D:\\ra2mdpost\\SendFile.CPP", 0x163); // 0x734E60; 0x83E9E4, 0x83E9C8
		progress.SetLayout(-1, -1, const_cast<WideChar *>(title), 0, 1); // 0x642C80
		Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
		progress.Draw(-1, -1); // 0x643AE0
		progress.SetPlayerProgress(0, 0.0, -1, -1); // 0x643C50
	}
	// Mode 4 (the internet) waits 10,800 ticks, every other mode 3,600.
	int const ticks = gameMode == 4 ? 0x2A30 : 0xE10;
	Restart(timer, ticks);
	if (session.GameMode == 4) {
		manager.SaveGlobalTiming(); // 0x540D40
		manager.SetGlobalTiming(0x78, -1, 0x4B0); // 0x540D10
	}
	Restart(timer, ticks);
	int done = 0; // a hundred a chunk
	bool const serial = gameMode == 1 || gameMode == 2;
	do {
		Message_Pump(); // 0x5D4D50
		Game::CallBack(); // 0x48D080
		auto * const chunk = reinterpret_cast<FileChunkPacket const *>(packet.data());
		bool take = false;
		if (serial) {
			int length = 0;
			take = modem.Get_Message(packet.data(), &length) > 0 && chunk->Command == 0x70; // 0x5F1C30
		} else {
			int length = 0x1E7;
			unsigned short product = 0;
			if (manager.Get_Global_Message(packet.data(), &length, &from, &product) != 0) { // 0x541370
				take = chunk->Command == 0x12 && From_Host(from, chunk->Sender);
			}
		}
		// The flag and the copy at the packet's index and length,
		// unchecked: a chunk past the file marks and writes past the
		// blocks.
		if constexpr (Fixes::Enabled) {
			// FIX ReceiveFileChunkBound: the executable marks and copies at
			// the packet's index and length unchecked (past the flags and
			// the file's block for a chunk outside the file); this drops
			// such a chunk and cuts the bytes to the chunk and the file.
			if (take && chunk->Index >= chunks) {
				continue;
			}
		}
		if (!take || got[chunk->Index] != 0) {
			continue;
		}
		got[chunk->Index] = 1;
		++count;
		if (serial) {
			Restart(timer, 0x708);
			Debug::Log("Received file chunk %d\n", static_cast<int>(static_cast<short>(chunk->Index))); // 0x83E980
		} else {
			Restart(timer, ticks / 2);
			Debug::Log("Received file chunk %d/%d with %d seconds left\n", static_cast<int>(static_cast<short>(chunk->Index)),
				static_cast<int>(chunks), Ticks_Left(timer)); // 0x83E998
		}
		std::size_t const at = static_cast<std::size_t>(chunk->Index) * 0xC0;
		std::size_t length = chunk->Length; // +0x1A, up to 0xFFFF
		if constexpr (Fixes::Enabled) {
			if (length > 0xC0) { // FIX ReceiveFileChunkBound (as above)
				length = 0xC0;
			}
			if (at + length > size) {
				length = size - at;
			}
		}
		std::memcpy(data + at, chunk->Data, length);
		if (showProgress) {
			progress.SetPlayerProgress(0, static_cast<double>((done + 100) / static_cast<int>(chunks)), -1, -1);
		}
		if (count == chunks) {
			if (showProgress) {
				progress.SetPlayerProgress(0, 100.0, -1, -1);
			}
			received = true;
			break;
		}
		done += 100;
	} while (Ticks_Left(timer) != 0);
	if (session.GameMode == 4) {
		manager.RestoreGlobalTiming(); // 0x540D60
	}
	// Written whether or not every chunk came (a partial file is deleted
	// below).
	file.WriteBytes(data, static_cast<int>(size)); // 0x65CDD0
	::operator delete(data); // 0x7C8B3D
	Debug::Log(received ? "File download completed OK\n" : "File download failed to complete\n"); // 0x83E964, 0x83E940
	file.Close(); // 0x65CCA0
	Debug::Log("Download file closed\n"); // 0x83E928
	if (!received && file.Exists(false)) {
		file.DeleteFile();
		Debug::Log("Partial file deleted\n"); // 0x83E910
	}
	return received;
}

// gamemd 0x693B70 Get_Scenario_From_Host(char *, int, bool) (?)
bool Get_Scenario_From_Host(char * fileName, int gameMode, bool showProgress)
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & manager = IPXManagerClass::Instance;
	NullModemClass & modem = NullModemClass::Instance;
	bool const serial = gameMode == 1 || gameMode == 2;
	IPXAddressClass from; // 0x53ECB0
	CDTimerClass timer;
	Debug::Log("Getting file from host\n"); // 0x83E8F8
	Debug::Log("Requesting file download\n"); // 0x83E8DC
	Restart(timer, 0xE10);

	// REQ_SCENARIO: 0x6E on the serial line; 0x10 with the first node's
	// name on the channel, to the route address in GameMode 3, else to the
	// host by name (nothing without one). The sends waited for.
	if (serial) {
		SerialFileInfoPacket request{};
		request.Command = 0x6E;
		modem.Send_Message(&request, 0xFA, 1); // 0x5F1BF0
		while (modem.Num_Send() > 0 && Ticks_Left(timer) != 0) { // 0x5F1EA0
			Game::CallBack();
		}
	} else {
		GlobalPacketType request{};
		request.Command = 0x10;
		WideToCharString(request.Name, NodeNameType::Array.Items[0]->Name, -1); // 0x735090; 0xA8DA78
		if (session.GameMode == 3) {
			manager.Send_Global_Message(&request, 0x1C7, 1, &session.RouterAddress, 0, 0); // 0x5410F0; 0xA8BB1C
		} else if (WOL::TUser const * const host = WOL::First_Flagged_User()) {
			manager.Send_Named_Message(&request, 0x1C7, 1, CharToWideRing(host->name)); // 0x735120; 0x541260
		}
		while (manager.Global_Num_Send() > 0 && Ticks_Left(timer) != 0) { // 0x5422D0
			Game::CallBack();
		}
	}
	if (Ticks_Left(timer) == 0) {
		Debug::Log("Timeout waiting for REQ_SCENARIO packet send\n"); // 0x83E8AC
		return false;
	}

	// The file's announcement: 0x6F on the serial line, 0x11 from the host
	// on the channel; its name copied out.
	Restart(timer, 0xE10);
	bool announced = false;
	unsigned size = 0; // the announced size (+0x9E serial, +0xAF channel)
	if (serial) {
		do {
			Game::CallBack();
			SerialFileInfoPacket info{};
			int length = 0;
			if (modem.Get_Message(&info, &length) > 0 && info.Command == 0x6F) { // 0x5F1C30
				std::strcpy(fileName, info.Name); // +0xA3
				size = static_cast<unsigned>(info.Size);
				announced = true;
				break;
			}
		} while (Ticks_Left(timer) != 0);
	} else {
		do {
			Game::CallBack();
			FileInfoPacket info{};
			int length = 0x1C7;
			unsigned short product = 0;
			if (manager.Get_Global_Message(&info, &length, &from, &product) != 0) { // 0x541370
				if (info.Command == 0x11 && From_Host(from, info.Sender)) {
					std::strcpy(fileName, info.Name); // +0xB3
					size = static_cast<unsigned>(info.Size);
					announced = true;
					break;
				}
			}
		} while (Ticks_Left(timer) != 0);
	}
	if (announced) {
		Debug::Log("Host responded with file info\n"); // 0x83E88C
		Debug::Log("File name is %s\n", fileName); // 0x83E878
	}
	if (Ticks_Left(timer) == 0) {
		Debug::Log("Timeout waiting for host to respond to file info request\n"); // 0x83E83C
		return false;
	}

	// The acknowledgement: 0x71 on the serial line; 0x15 with the first
	// node's name on the channel, to the host by name in GameMode 4, else
	// to the route address.
	Debug::Log("Sending file info received ack\n"); // 0x83E81C
	Restart(timer, 0xE10);
	if (serial) {
		SerialFileInfoPacket ack{};
		ack.Command = 0x71;
		modem.Send_Message(&ack, 0xFA, 1);
		while (modem.Num_Send() > 0 && Ticks_Left(timer) != 0) {
			Game::CallBack();
		}
	} else {
		GlobalPacketType ack{};
		ack.Command = 0x15;
		std::strcpy(ack.Name, Own_Name()); // 0x7350C0
		if (session.GameMode == 4) {
			if (WOL::TUser const * const host = WOL::First_Flagged_User()) {
				manager.Send_Named_Message(&ack, 0x1C7, 1, CharToWideRing(host->name));
			}
		} else {
			manager.Send_Global_Message(&ack, 0x1C7, 1, &session.RouterAddress, 0, 0);
		}
		while (manager.Global_Num_Send() > 0 && Ticks_Left(timer) != 0) {
			Game::CallBack();
		}
	}
	if (Ticks_Left(timer) == 0) {
		Debug::Log("Timeout waiting for FILE_INFO_ACK send\n"); // 0x83E7F4
		return false;
	}
	bool const received = Receive_Remote_File(fileName, size, gameMode, showProgress); // 0x6941A0
	Debug::Log("Receive_Remote_File returned %s\n", received ? "true" : "false"); // 0x83E7D0; 0x81C5F0, 0x81C5E8
	return received;
}

// gamemd 0x693B50 Transfer_Timeout(int) (?)
int Transfer_Timeout(int gameMode)
{
	return gameMode == 4 ? 0x2A30 : 0xE10;
}
