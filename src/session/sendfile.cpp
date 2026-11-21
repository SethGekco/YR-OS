// The file sender of a network game (session/sendfile.h), wave 21b.

#include "session/sendfile.h"

#include "file/ccfileclass.h"
#include "game/game.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "runtime/debuglog.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/inputmanagerclass.h"
#include "ui/progressscreenclass.h"
#include "ui/titlepicture.h"

#include <cstdint>
#include <cstring>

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
// stack held in the bytes not written; zeros here (deliberate change). The
// texts are strcpy'd; cut to their fields here (deliberate change: the
// names are short, so nothing is cut in the game).
template<std::size_t N>
void Copy_Text(char (&field)[N], char const * text)
{
	std::strncpy(field, text, N - 1);
	field[N - 1] = 0;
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
	if (!serial) {
		FileInfoPacket info{};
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
		SerialFileInfoPacket info{};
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
		// Deliberate change: the executable's buffer (0x1B8 bytes) ends
		// below the four registers it saved; a whole packet (0x1C7)
		// overwrites them there.
		ReceivedPacket packet{};
		int acks = 0;
		do {
			Game::CallBack();
			int length = 0x1C7;
			unsigned short product = 0;
			if (manager.Get_Global_Message(&packet, &length, &from, &product) != 0 && packet.Command == 0x15) { // 0x541370
				++acks;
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
	FileChunkPacket chunk{};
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
