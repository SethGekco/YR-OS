// The internet game's firewall helper (winsock/firewallhelperclass.h),
// wave 19a (network pass).

#include "winsock/firewallhelperclass.h"

#include "file/rawfileclass.h"
#include "game/game.h"
#include "ini/cciniclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "runtime/debuglog.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <vector>

FirewallHelperClass FirewallHelperClass::Instance; // 0xABFEC8

// gamemd 0x5D8FC0 FirewallHelperClass::Reset() (?)
void FirewallHelperClass::Reset()
{
	Behavior = 0;
}

// gamemd 0x5D8FD0 FirewallHelperClass::Detect_Once() (?)
void FirewallHelperClass::Detect_Once()
{
	bool changed = false;
	if (Behavior != 0) {
		return;
	}
	Behavior = Detect_Behavior(&changed); // 0x5D9410
	if (!changed) {
		return;
	}
	RawFileClass file("RA2MD.INI"); // 0x65CA80; 0x826444
	CCINIClass & ini = CCINIClass::INI_RA2MD; // 0x8870C0
	ini.WriteInteger("MultiPlayer", "FirewallSettings", static_cast<int>(Behavior), 0); // 0x5275C0; 0x82642C, 0x830CC0
	ini.WriteInteger("MultiPlayer", "FirewallDelta", Delta, 0);                        // 0x830CB0
	ini.WriteCCFile(&file, false); // 0x474430, the answer dropped
} // ~RawFileClass 0x65CA00

// gamemd 0x5D93D0 FirewallHelperClass::Read_Settings() (?)
void FirewallHelperClass::Read_Settings()
{
	CCINIClass & ini = CCINIClass::INI_RA2MD; // 0x8870C0
	SavedBehavior = static_cast<unsigned>(ini.ReadInteger("MultiPlayer", "FirewallSettings", 0)); // 0x5276D0
	SavedDelta = ini.ReadInteger("MultiPlayer", "FirewallDelta", 1);
}

// gamemd 0x5DA040 FirewallHelperClass::Reach_Cost(unsigned char) const (?)
int FirewallHelperClass::Reach_Cost(unsigned char behavior) const
{
	int cost = 0;
	if ((behavior & 0x01) != 0) {
		cost = 1;
	}
	if ((behavior & 0x02) != 0) {
		cost += 2;
	}
	if ((behavior & 0x04) != 0) {
		cost += 3;
	}
	if ((behavior & 0x08) != 0) {
		cost += 10;
	}
	if ((behavior & 0x10) != 0) {
		cost += 1;
	}
	if ((behavior & 0x20) != 0) {
		cost += 2;
	}
	return cost;
}

// gamemd 0x5DA080 FirewallHelperClass::Contact_Retries(unsigned char) const (?)
int FirewallHelperClass::Contact_Retries(unsigned char behavior) const
{
	int retries = 2;
	if ((behavior & 0x01) != 0) {
		retries = 3;
	}
	if ((behavior & 0x02) != 0) {
		++retries;
	}
	if ((behavior & 0x04) != 0) {
		++retries;
	}
	if ((behavior & 0x20) != 0) {
		retries += 5;
	}
	return retries;
}

// gamemd 0x5D90E0 FirewallHelperClass::Send_Mangler_Query(IPXAddressClass const *, unsigned short, int, unsigned char) (?)
bool FirewallHelperClass::Send_Mangler_Query(IPXAddressClass const * mangler, unsigned short port, int id,
	unsigned char flag)
{
	// The query on the stack: only the command, the name and the two
	// fields at +0x35 are written, the other bytes are what the stack
	// held (sent as they are); zero here.
	unsigned char packet[0x38] = {};
	int const command = 0x2B;
	std::memcpy(packet, &command, sizeof command);
	std::memcpy(packet + 0x04, "WW", 3); // strcpy of 0x830CF0

	// Slot 29 on WinsockInterfaceClass::Instance, unchecked in the
	// original (the detection runs in an internet game, whose interface is
	// the UDP one). Deliberate guard: nothing without a UDP interface.
	auto * const udp = dynamic_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance); // 0x887628
	if (udp != nullptr) {
		udp->Select_Spare_Socket(port); // +0x74
	}
	std::memcpy(packet + 0x35, &port, sizeof port);
	packet[0x37] = flag == 1 ? 1 : 0;

	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	int const before = ipx.Global_Num_Send(); // 0x5422D0
	Debug::Log("Sending from port %d to %s\n", port, mangler->AsString(nullptr)); // 0x830CD4; 0x53F0E0; 0x4068E0
	unsigned short manglerPort = 0;
	std::memcpy(&manglerPort, mangler, sizeof manglerPort); // the address's first word
	ipx.Send_Global_Message(packet, 0x38, 0, mangler, manglerPort, id); // 0x5410F0

	// A countdown of 180 ticks on the system clock, in line.
	CDTimerClass wait;
	wait.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	wait.TimeLeft = 0xB4;
	for (;;) {
		WinsockInterfaceClass const * const face = WinsockInterfaceClass::Instance; // read again
		// Deliberate guard: no interface counts as nothing left to write
		// (the original reads +0x30 unchecked).
		if (ipx.Global_Num_Send() <= before && (face == nullptr || face->OutBuffers.Count == 0)) { // +0x30
			break;
		}
		if (wait.GetSystemTimeLeft() == 0) { // in line
			break;
		}
		ipx.Service();    // 0x541820
		Game::CallBack(); // 0x48D080
	}
	// The interface read again.
	if (auto * const after = dynamic_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance)) {
		after->Select_Spare_Socket(0);
	}
	return true;
}

// gamemd 0x5D9220 FirewallHelperClass::Get_Mangler_Answer(int, int) (?)
unsigned short FirewallHelperClass::Get_Mangler_Answer(int id, int timeout)
{
	int index = 0;
	IPXAddressClass from; // 0x53ECB0
	CDTimerClass wait;
	wait.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	wait.TimeLeft = 0x3C;
	if (timeout != 0) {
		wait.StartTime = static_cast<int>(SystemTimer::GetTime()); // asked again
		wait.TimeLeft = timeout;
	}
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	// The original's buffer runs from its stack slot to the frame's end
	// (0x1C8 bytes) and takes the packet unchecked; the global channel's
	// packets are GlobalPacketType-sized (0x1C7). Deliberate: never less
	// than the channel's longest packet (Glb_MaxPacketLen).
	std::vector<unsigned char> packet(std::max<std::size_t>(0x1C8, ipx.Glb_MaxPacketLen), 0);
	for (;; ++index) {
		if (wait.GetSystemTimeLeft() == 0) { // in line
			return 0;
		}
		ipx.Service();    // 0x541820
		Game::CallBack(); // 0x48D080
		if (index >= ipx.Global_Num_Receive()) { // 0x5422F0
			index = 0;
		}
		int length = 0;
		unsigned short product = 0;
		int packetId = 0;
		if (ipx.Get_Global_Message(index, packet.data(), &length, &from, &product, &packetId) == 0) { // 0x5413B0
			continue;
		}
		int command = 0;
		std::memcpy(&command, packet.data(), sizeof command);
		if (product != 0xAA04 || command != 0x2C || packetId != id) {
			continue;
		}
		unsigned short seen = 0;
		unsigned short sent = 0;
		std::memcpy(&seen, packet.data() + 0x2F, sizeof seen);
		std::memcpy(&sent, packet.data() + 0x35, sizeof sent);
		Debug::Log("Mangler is seeing packets from port %d as coming from port %d\n", sent, seen); // 0x830CF4
		ipx.Mark_Global_Read(index); // 0x5413F0
		return seen;
	}
}

// pending 0x5D9410 FirewallHelperClass::Detect_Behavior(bool *) (?)
unsigned FirewallHelperClass::Detect_Behavior(bool * changed)
{
	return Pending::Call<unsigned>(0x5D9410, this, changed);
}
