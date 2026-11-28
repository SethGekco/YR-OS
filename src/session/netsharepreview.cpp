// The random map's preview sent to the other players (wave 20b, middle
// range; netsharelobby.h).

#include "session/netsharelobby.h"

#include "file/rawfileclass.h"
#include "game/game.h"
#include "game/initialvalues.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "mapseed/rmgcells.h"
#include "runtime/bufferpipe.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/lzopipe.h"
#include "runtime/systemtimer.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sendfile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "winsock/firewallhelperclass.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

IPXAddressClass Address_Of(NodeNameType const * node)
{
	IPXAddressClass address;
	std::memcpy(&address, node->Address, sizeof(address)); // +0x28
	return address;
}

// A countdown on the system clock, as the original keeps it on its stack:
// the start and the ticks allowed; what is left (0 once they have passed;
// all of them for a start of -1).
struct Countdown
{
	unsigned Start;
	int Ticks;

	int Left() const
	{
		if (Start == 0xFFFFFFFFu) {
			return Ticks;
		}
		int const elapsed = static_cast<int>(SystemTimer::GetTime() - Start); // 0x6C8C40
		if (elapsed >= Ticks) {
			return 0;
		}
		return Ticks - elapsed;
	}
};

} // namespace

// gamemd 0x5E7EB0 NetShare::Send_Preview(PreviewClass *) (?)
void NetShare::Send_Preview(PreviewClass * preview)
{
	// (A countdown of 0 ticks is started here and never read.)
	SystemTimer::GetTime(); // 0x6C8C40
	if (preview == nullptr || NodeNameType::Array.Count <= 1) { // 0xA8DA84
		return;
	}
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	char options[0x400] = {}; // 256 bytes in the original (sprintf and strcat, unbounded)
	if (ScenarioClass * const scenario = ScenarioClass::Instance) { // 0xA8B230
		// "W" and the map's settings, then each start's tile and its
		// waypoint's cell (the "no cell" 0xAC0B90 when the waypoint is not
		// set).
		std::snprintf(options, sizeof options, "%c%d,%d,%d,%d,%d", 'W', scenario->Width, scenario->Height, // 0x831C18; 0x7C8EF4
			scenario->StartX, scenario->StartY, scenario->NumberStartingPoints); // +0x1134, +0x1138, +0x112C, +0x1130, +0x113C
		for (int i = 0; i < 8; ++i) {
			Point2D tile;
			RMG::StartTile(&tile, i); // 0x58BB00
			CellStruct cell{InitialValues::g_ac0b90, InitialValues::g_ac0b92}; // 0xAC0B90
			if (scenario->IsDefinedWaypoint(i)) { // 0x68BD80
				scenario->GetWaypointCoords(&cell, i); // 0x68BCC0
			}
			char part[64];
			std::snprintf(part, sizeof part, ",%d,%d,%d,%d", tile.X, tile.Y, cell.X, cell.Y); // 0x831C08
			std::strncat(options, part, sizeof options - std::strlen(options) - 1);
		}
		Send_Public_Game_Options(options); // 0x5E3720
	}
	if (session.GameMode == 4) {
		// On the internet no preview gets through a firewall: this
		// machine's behaviour known and without bit 0, or a player's so,
		// or a player whose local address is not the one the session
		// knows. The chat object is told "Z3" instead.
		unsigned const own = FirewallHelperClass::Instance.Behavior; // 0xABFEC8
		bool blocked = own != 0 && (own & 1) == 0;
		for (int i = 1; !blocked && i < NodeNameType::Array.Count; ++i) {
			int const row = session.Row_Of_Node(i); // 0x69BC60
			if (row < 0 || row >= 8) {
				continue;
			}
			NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
			unsigned const behavior = session.PlayerFirewall[row]; // 0xA8DC2C, +0x29F4
			if (behavior != 0 && (behavior & 1) == 0) {
				Debug::Log("Player %s has a NAT - no preview download possible\n", WideToCharRing(node->Name)); // 0x831BD4; 0x7350C0
				blocked = true;
			} else if (!session.unknown_2994[row].IsSameNode(Address_Of(node))) { // 0xA8DBCC; 0x53EF30
				Debug::Log("Player %s has different local and external IPs - no preview download possible\n", // 0x831B84
					WideToCharRing(node->Name));
				blocked = true;
			}
		}
		if (blocked) {
			options[0] = 'Z';
			options[1] = '3';
			options[2] = '\0';
			Debug::Log("Sending public options string %s\n", options); // 0x831B60
			if constexpr (Fixes::Enabled) {
				// FIX PreviewChatNull: the executable calls the chat object
				// without looking at it (a fault when there is none); this
				// sends nothing then.
				if (WOL::Chat != nullptr) { // 0xAC116C
					WOL::Chat->RequestPublicGameOptions(options); // slot 15 (+0x3C)
				}
			} else {
				WOL::Chat->RequestPublicGameOptions(options);
			}
			return;
		}
	}

	Debug::Log("Starting map preview upload\n"); // 0x82CCC4
	// The request: command 0x19 and the player's handle (strcpy of
	// 0xA8B380), the rest of the 0x1C7 bytes zero.
	unsigned char packet[0x1C7] = {};
	int const request = 0x19;
	std::memcpy(packet, &request, sizeof request);
	std::memcpy(packet + 4, session.Handle, std::strlen(session.Handle) + 1); // +0x148
	IPXManagerClass & manager = IPXManagerClass::Instance; // 0xA8E9C0
	manager.SetTiming(0x32, -1, 5000, true); // 0x540C60
	Countdown sending{SystemTimer::GetTime(), 0x4B0};
	for (int i = 1; i < NodeNameType::Array.Count; ++i) {
		manager.Send_Named_Message(packet, 0x1C7, 1, NodeNameType::Array.Items[i]->Name); // 0x541260
		Game::CallBack(); // 0x48D080
	}
	while (manager.Global_Num_Send() != 0) { // 0x5422D0
		if (sending.Left() == 0) {
			break;
		}
		Game::CallBack();
	}
	if (sending.Left() == 0) {
		return;
	}

	// Each other player's ready answer (command 0x1A) from its address,
	// counted once.
	IPXAddressClass from; // 0x53ECB0
	// The eight ready flags (esp+0x18) and the answer's length word right
	// after them (esp+0x20), one frame as in the executable: a flag past the
	// eighth reads and writes the length's bytes.
	unsigned char frame[12] = {};
	unsigned char * const ready = frame;
	int count = 0;
	Countdown waiting{SystemTimer::GetTime(), 0x708};
	Debug::Log("Waiting for %d players to signal ready to receive\n", NodeNameType::Array.Count - 1); // 0x831B2C
	if (NodeNameType::Array.Count - 1 > 0) {
		do {
			if (waiting.Left() == 0) {
				break;
			}
			Game::CallBack();
			int reply[0x1C8 / 4] = {}; // 456 bytes (the original's are not cleared)
			int length = 0x1C7;
			unsigned short product = 0;
			int const answered = manager.Get_Global_Message(reply, &length, &from, &product); // 0x541370
			std::memcpy(frame + 8, &length, 4);
			if (answered != 0 && reply[0] == 0x1A) {
				for (int i = 1; i < NodeNameType::Array.Count; ++i) {
					if (from.IsSameNode(Address_Of(NodeNameType::Array.Items[i]))) {
						bool flag = true;
						if constexpr (Fixes::Enabled) {
							// FIX PreviewReadyBound: the executable keeps
							// eight flags; a row past them reads and writes
							// the answer's length word (from the 13th, the
							// frame past it); this never counts such a
							// player.
							flag = i < 8;
						}
						if (flag && ready[i] == 0) {
							ready[i] = 1;
							++count;
						}
						break;
					}
				}
			}
		} while (count < NodeNameType::Array.Count - 1);
	}
	if (count != NodeNameType::Array.Count - 1) {
		return;
	}

	Debug::Log("Creating low-res preview image\n"); // 0x831B0C
	int bytes = 0;
	void * const image = preview->CreatePalettedPreview(0x40, bytes); // 0x642130
	Debug::Log("Preview size is %d bytes\n", bytes); // 0x82CC84
	// The packed picture goes into a block of four times its size (operator
	// new 0x7C8E17) through an LZO pipe of 0x2000-byte blocks.
	void * const block = ::operator new(static_cast<std::size_t>(bytes) * 4);
	BufferPipe sink(block, bytes * 4); // vtable 0x7E6200, in line; Buffer 0x43AD00
	LZOPipe packer(0, 0x2000); // 0x55C2B0
	packer.Put_To(&sink); // 0x631CC0
	int packed = packer.Put(image, bytes); // 0x55C350
	packed += packer.Flush(); // slot 1
	::operator delete(image); // 0x7C8B3D
	Debug::Log("Compressed preview image is %d bytes\n", packed); // 0x82CC5C
	RawFileClass file("Preview.bin"); // 0x82CC50; 0x65CA80
	if (file.Exists(false)) { // 0x65CBF0
		file.DeleteFile(); // 0x65D190
	}
	file.Open(FileAccessMode::Write); // 0x65CB50
	file.WriteBytes(&bytes, 4); // 0x65CDD0
	file.WriteBytes(block, packed);
	file.Close(); // 0x65CCA0
	::operator delete(block);
	Debug::Log("Calling Send_Remote_File to send the preview\n"); // 0x82CC20
	Send_Remote_File("Preview.bin", 3, true, false); // 0x694760, its answer dropped
	manager.SetTiming(0x1E, -1, 600, true);
	// The file (0x65CA00), the packer (0x55C310), the block pipe's buffer
	// (0x43AE50) and the pipe (0x631C80) are destroyed on the way out.
}
