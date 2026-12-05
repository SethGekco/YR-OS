// The internet game's firewall helper (winsock/firewallhelperclass.h),
// wave 19a (network pass).

#include "winsock/firewallhelperclass.h"

#include "file/rawfileclass.h"
#include "game/game.h"
#include "ini/cciniclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "platform/winsock.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <algorithm>
#include <utility>
#include <cstddef>
#include <cstring>
#include <memory>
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

// gamemd 0x5D9360 FirewallHelperClass::Save_Settings() (?)
// gamemd 0x5D9380 FirewallHelperClass::Save_Settings() (no function starts there: part of 0x5D9360)
void FirewallHelperClass::Save_Settings()
{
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

	// Slot 29 on WinsockInterfaceClass::Instance, unchecked (the detection
	// runs in an internet game, whose interface is the UDP one).
	if constexpr (Fixes::Enabled) {
		// FIX FirewallNoInterface: the executable calls the interface's
		// spare-socket slots and reads its OutBuffers unchecked (null
		// without one, another class's slots for an interface not UDP);
		// this does nothing without a UDP interface.
		auto * const udp = dynamic_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance); // 0x887628
		if (udp != nullptr) {
			udp->Select_Spare_Socket(port); // +0x74
		}
	} else {
		static_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance)->Select_Spare_Socket(port); // 0x887628; +0x74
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
		// +0x30 read unchecked (FIX FirewallNoInterface: no interface
		// counts as nothing left to write).
		if (ipx.Global_Num_Send() <= before
			&& ((Fixes::Enabled && face == nullptr) || face->OutBuffers.Count == 0)) { // +0x30
			break;
		}
		if (wait.GetSystemTimeLeft() == 0) { // in line
			break;
		}
		ipx.Service();    // 0x541820
		Game::CallBack(); // 0x48D080
	}
	// The interface read again (FIX FirewallNoInterface: called only on a
	// UDP one).
	if constexpr (Fixes::Enabled) {
		if (auto * const after = dynamic_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance)) {
			after->Select_Spare_Socket(0);
		}
	} else {
		static_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance)->Select_Spare_Socket(0);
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
	// The executable's buffer runs from its stack slot to the frame's end
	// (0x1C8 bytes, as the stack held them) and takes the packet unchecked;
	// the global channel's packets are GlobalPacketType-sized (0x1C7).
	std::size_t room = 0x1C8;
	if constexpr (Fixes::Enabled) {
		// FIX FirewallAnswerBuffer: the executable takes a packet into its
		// 0x1C8-byte stack buffer unchecked (a longer one overruns the
		// frame) and reads the fields of a short one from what the stack
		// held; this makes the buffer the channel's longest packet
		// (Glb_MaxPacketLen) at least, zeroed.
		room = std::max<std::size_t>(0x1C8, ipx.Glb_MaxPacketLen);
	}
	std::unique_ptr<unsigned char[]> const buffer(Fixes::Enabled ? new unsigned char[room]() : new unsigned char[room]);
	unsigned char * const packet = buffer.get();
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
		if (ipx.Get_Global_Message(index, packet, &length, &from, &product, &packetId) == 0) { // 0x5413B0
			continue;
		}
		int command = 0;
		std::memcpy(&command, packet, sizeof command);
		if (product != 0xAA04 || command != 0x2C || packetId != id) {
			continue;
		}
		unsigned short seen = 0;
		unsigned short sent = 0;
		std::memcpy(&seen, packet + 0x2F, sizeof seen);
		std::memcpy(&sent, packet + 0x35, sizeof sent);
		Debug::Log("Mangler is seeing packets from port %d as coming from port %d\n", sent, seen); // 0x830CF4
		ipx.Mark_Global_Read(index); // 0x5413F0
		return seen;
	}
}

namespace {

// The interface's spare-socket slots are UDPInterfaceClass's. The
// executable calls them on WinsockInterfaceClass::Instance (0x887628)
// unchecked; an internet game's interface is the UDP one (FIX
// FirewallNoInterface, see Send_Mangler_Query: without a UDP interface a
// port never opens and nothing is closed).
UDPInterfaceClass * Udp()
{
	if constexpr (Fixes::Enabled) {
		return dynamic_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance); // 0x887628, read again each time
	}
	return static_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance);
}

bool Open_Spare(unsigned short port)
{
	UDPInterfaceClass * const udp = Udp();
	return (!Fixes::Enabled || udp != nullptr) && udp->Open_Spare_Socket(port); // slot 26 (+0x68)
}

void Close_Spare(unsigned short port)
{
	UDPInterfaceClass * const udp = Udp();
	if (!Fixes::Enabled || udp != nullptr) {
		udp->Close_Spare_Socket(port); // slot 27 (+0x6C)
	}
}

void Start_Listening()
{
	if (WinsockInterfaceClass * const face = WinsockInterfaceClass::Instance) {
		face->StartListening(); // slot 7 (+0x1C); the answer dropped
	}
}

// The search for a free port the detection inlines (four times, and once
// in Next_Mangled_Port): PortPool `step` on (back to 0x800 past 0xFFFF; the
// port is the new value as a word, taken before that), and while the
// interface is there and the game is an internet one (SessionClass
// GameMode 4) a spare socket opened on it: opened, it is closed again and
// the search ends; else up to 256 tries. Answers the last port tried.
unsigned short Free_Port(int & pool, int step)
{
	unsigned short port = 0;
	int tries = 0xFF;
	for (;;) {
		pool += step; // +0x10
		port = static_cast<unsigned short>(pool);
		if (pool > 0xFFFF) {
			pool = 0x800;
		}
		if (Udp() == nullptr || SessionClass::Instance.GameMode != 4) { // 0x887628, 0xA8B238
			break;
		}
		if (Open_Spare(port)) {
			Close_Spare(port);
			break;
		}
		if (tries-- == 0) {
			break;
		}
	}
	return port;
}

// The answer to queries `id` sent to `mangler` from `port`, one query and
// one wait (`answerTicks` each) a round, for up to `ticks` system clock
// ticks (a countdown inlined) or until an answer comes; 0 for none. `log`,
// when given, is written with each answer.
unsigned short Ask_Mangler(FirewallHelperClass & self, IPXAddressClass const * mangler, unsigned short port, int id,
	int ticks, int answerTicks, char const * log)
{
	CDTimerClass wait;
	wait.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	wait.TimeLeft = ticks;
	unsigned short answer = 0;
	while (wait.GetSystemTimeLeft() != 0 && answer == 0) { // in line
		self.Send_Mangler_Query(mangler, port, id, 0);       // 0x5D90E0
		answer = self.Get_Mangler_Answer(id, answerTicks); // 0x5D9220
		if (log != nullptr) {
			Debug::Log(log, answer);
		}
	}
	return answer;
}

// The first four bytes of a host's first address as the six node bytes
// of an IPX address. The original hands SetNode a stack copy of the four
// bytes and the two stack bytes after it; zero here.
void Set_Mangler(IPXAddressClass & address, unsigned ip, unsigned short port)
{
	unsigned char node[6] = {};
	std::memcpy(node, &ip, sizeof ip);
	address.SetNode(node);  // 0x53EDE0
	address.SetPort(port); // 0x53F200
}

// The built-in mangler names (0x830C08, 0x20 bytes each; the fifth is
// empty).
char const DefaultManglers[5][0x20] = {"mangler1.westwood.com", "mangler2.westwood.com", "mangler3.westwood.com",
	"mangler.westwood.com", ""};

} // namespace

// gamemd 0x5D9060 FirewallHelperClass::Next_Free_Port(int) (?)
unsigned short FirewallHelperClass::Next_Free_Port(int step)
{
	return Free_Port(PortPool, step == 0 ? 1 : step); // +0x10
}

int WOL::RouterKind = 0;     // 0xB77E18
int WOL::ManglerCount = 0;   // 0xB77E1C
int WOL::CurrentMangler = 0; // 0xB77E20

int FirewallHelperClass::NextQueryId = 0x7F100000; // 0x830CA8

// gamemd 0x5D9410 FirewallHelperClass::Detect_Behavior(bool *) (?)
unsigned FirewallHelperClass::Detect_Behavior(bool * changed)
{
	*changed = false;
	IPXAddressClass manglers[4]; // 0x53ECB0 each: the broadcast address
	// A countdown is started here with no time left (SystemTimer::GetTime
	// read, nothing else) and started again below.
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	if (session.unknown_301C != 0) { // +0x301C, 0xA8E254
		Debug::Log("Source port %d specified by user\n", session.unknown_301C); // 0x830F0C
		unsigned behavior = 1;
		if (session.unknown_2F48) { // +0x2F48, 0xA8E180
			behavior = 9;
			Debug::Log("Netgear bug specified by command line or SendDelay flag\n"); // 0x830ED0
		}
		return behavior;
	}

	// The manglers' addresses, for up to 300 ticks.
	CDTimerClass wait;
	wait.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	wait.TimeLeft = 300;
	Debug::Log("About to call gethostbyname for the mangler address\n"); // 0x830E98
	unsigned short manglerPort = 0x10E1;
	unsigned addresses[4] = {};
	int found = 0;
	for (int k = 0;;) {
		// Past the built-in table's fifth (empty) name the executable reads
		// the data after it (NextQueryId's bytes, then other strings) as a
		// name, here whatever follows the table.
		char const * name = reinterpret_cast<char const *>(DefaultManglers) + k * 0x20;
		if constexpr (Fixes::Enabled) {
			// FIX FirewallManglerTableBound: the executable reads the bytes
			// after its five built-in manglers' names as a sixth and on
			// (garbage C++ cannot reproduce); this takes an empty name.
			name = k < 5 ? DefaultManglers[k] : "";
		}
		if (k < WOL::ManglerCount) { // 0xB77E1C
			// The list's 64 hosts and ports read on unchecked.
			if constexpr (Fixes::Enabled) {
				// FIX FirewallManglerListBound: the executable reads past
				// the 64 hosts and ports of the list for a count past 64;
				// this takes an empty name there.
				name = k < 64 ? WOL::ManglerHosts[k] : ""; // 0xB73E44
				manglerPort = static_cast<unsigned short>(k < 64 ? WOL::ManglerPorts[k] : 0); // 0xB76338, its low word
			} else {
				name = WOL::ManglerHosts[k];                                   // 0xB73E44
				manglerPort = static_cast<unsigned short>(WOL::ManglerPorts[k]); // 0xB76338, its low word
			}
			Debug::Log("Using mangler from servserv\n"); // 0x830E78
		}
		++k;
		if (name[0] == 0) {
			break;
		}
		char host[0x100];
		std::strncpy(host, name, sizeof host - 1); // strcpy in the original; a host name is under 128 bytes
		host[sizeof host - 1] = 0;
		Platform::WinsockHost const * const entry = Platform::Winsock_GetHostByName(host); // 0x7C8980
		if (entry == nullptr) {
			Debug::Log("gethostbyname failed! Error code %d\n", Platform::Winsock_GetLastError()); // 0x830E28; 0x7C897A
			break;
		}
		unsigned ip = 0;
		std::memcpy(&ip, entry->Addresses[0], sizeof ip); // +0x0C, the first address
		bool known = false;
		for (int i = 0; i < found; ++i) {
			if (addresses[i] == ip) {
				known = true;
				break;
			}
		}
		if (!known) {
			addresses[found] = ip;
			++found;
			unsigned char const * const bytes = reinterpret_cast<unsigned char const *>(&ip);
			Debug::Log("Found mangler address at %d.%d.%d.%d\n", bytes[0], bytes[1], bytes[2], bytes[3]); // 0x830E50
		}
		if (found >= 4) {
			break;
		}
		if (wait.GetSystemTimeLeft() == 0) { // in line
			break;
		}
	}
	if (found < 3) {
		return 1;
	}
	for (int i = 0; i < found; ++i) {
		Set_Mangler(manglers[i], addresses[i], manglerPort); // the last port given for all
	}

	// Mangled at all, and the same way for two manglers?
	unsigned short const local = Free_Port(PortPool, 1);
	if (!Open_Spare(local)) {
		return 1;
	}
	Start_Listening();
	unsigned short const first = Ask_Mangler(*this, &manglers[0], local, 0x7F000000, 0x168, 0, nullptr);
	if (first == 0 || first == local) {
		Close_Spare(local);
		if (first == local) {
			Delta = 0; // +0x08
			*changed = true;
		}
		return 1;
	}
	unsigned short const second = Ask_Mangler(*this, &manglers[1], local, 0x7F000001, 0x168, 0, nullptr);
	Close_Spare(local);
	if (second == 0 || second == local) {
		return 1;
	}
	unsigned behavior = first != second ? 4 : 2;

	// The allocation pattern: four ports at a time, up to three rounds.
	int id = 0x7F000000;
	auto const restoreSaved = [this]() {
		if (SavedDelta != 0 && static_cast<int>(SavedBehavior) > 1) { // +0x0C, +0x04 (signed)
			Delta = SavedDelta;
		}
	};
	for (int round = 0;;) {
		unsigned short ports[4] = {};
		unsigned short seen[4] = {};
		for (int i = 0; i < 4; ++i) {
			ports[i] = Free_Port(PortPool, i == 0 ? 1 : i);
			if (!Open_Spare(ports[i])) {
				for (int j = 0; j < i; ++j) {
					if (ports[j] != 0) {
						Close_Spare(ports[j]);
					}
				}
				return behavior;
			}
		}
		Start_Listening();
		id += 10;
		int answers = 0;
		CDTimerClass rounds;
		rounds.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
		rounds.TimeLeft = 0x2D0;
		while (rounds.GetSystemTimeLeft() != 0 && answers < 4) { // in line
			for (int i = 0; i < 4; ++i) {
				if (seen[i] == 0) {
					Send_Mangler_Query(&manglers[0], ports[i], id + i, 0); // 0x5D90E0
					seen[i] = Get_Mangler_Answer(id + i, 0);               // 0x5D9220
					if (seen[i] != 0) {
						++answers;
					}
				}
			}
		}
		for (unsigned short const port : ports) {
			if (port != 0) {
				Close_Spare(port);
			}
		}
		if (answers < 4) {
			restoreSaved();
			return behavior;
		}
		bool relative = false;
		bool good = false;
		int const delta = Port_Allocation_Delta(answers, ports, seen, &relative, &good); // 0x5D9DB0
		if (delta != 0) {
			Delta = delta;
			behavior |= relative ? 0x20 : 0x10;
			if (good) {
				*changed = true;
			}
			break;
		}
		restoreSaved();
		if (++round >= 3) {
			break;
		}
	}

	if ((behavior & 4) != 0) {
		if ((behavior & 0x10) == 0) {
			behavior |= 0x40;
		} else {
			Debug::Log("Testing to see if the NAT mangles differently per destination port at the same IP\n"); // 0x830DD4
			unsigned short const one = Free_Port(PortPool, 1);
			if (!Open_Spare(one)) {
				return behavior;
			}
			unsigned short const two = Free_Port(PortPool, 1);
			if (!Open_Spare(two)) {
				return behavior; // `one` is left open (quirk kept)
			}
			Start_Listening();
			id += 10;
			unsigned short const seenOne = Ask_Mangler(*this, &manglers[0], one, id, 0xF0, 0, nullptr);
			if (seenOne == 0) {
				Close_Spare(one);
				Close_Spare(two);
				return behavior;
			}
			// Three queries from the first socket to the mangler's next
			// port (a copy of its address, the port in the first word one
			// on).
			IPXAddressClass next = manglers[0];
			unsigned short word = 0;
			std::memcpy(&word, &manglers[0], sizeof word);
			next.SetPort(static_cast<unsigned short>(word + 1)); // 0x53F200
			Send_Mangler_Query(&next, one, id, 0);
			Send_Mangler_Query(&next, one, id, 0);
			Send_Mangler_Query(&next, one, id, 0);
			++id;
			unsigned short const seenTwo = Ask_Mangler(*this, &manglers[0], two, id, 0xF0, 0, nullptr);
			// Both sockets are left open from here on (quirk kept).
			if (seenTwo != 0) {
				if (seenTwo == Delta + seenOne) { // +0x08; the words widened
					Debug::Log("NAT uses the same source port for different destination ports\n"); // 0x830D34
				} else {
					Debug::Log("NAT uses different source ports for different destination ports\n"); // 0x830D90
					behavior |= 0x40;
				}
			}
		}
	}

	Debug::Log("Testing for Netgear bug\n"); // 0x830D74
	if (WOL::RouterKind == 2 || session.unknown_2F48) { // 0xB77E18; +0x2F48
		behavior |= 8;
		Debug::Log("Netgear bug specified by command line or SendDelay flag\n"); // 0x830ED0
	}
	return behavior;
}

// gamemd 0x5D9DB0 FirewallHelperClass::Port_Allocation_Delta(int, unsigned short *, unsigned short *, bool *, bool *) const (?)
int FirewallHelperClass::Port_Allocation_Delta(int count, unsigned short * original, unsigned short * seen,
	bool * relative, bool * good) const
{
	Debug::Log("Looking for port allocation pattern in original_ports %d, %d, %d, %d\n", original[0], original[1],
		original[2], original[3]); // 0x831064
	for (int pass = count; pass > 0; --pass) {
		for (int j = 0; j < count - 1; ++j) {
			if (seen[j] > seen[j + 1]) {
				std::swap(seen[j], seen[j + 1]);
				std::swap(original[j], original[j + 1]);
			}
		}
	}
	int const d1 = seen[1] - seen[0];
	int const d2 = seen[2] - seen[1];
	int const d3 = seen[3] - seen[2];
	if (d1 == 1 && d2 == 1 && d3 == 1) {
		Debug::Log("Incremental port allocation detected\n"); // 0x83103C
		*relative = false;
		*good = true;
		return 1;
	}
	if (d1 == 2 && d2 == 2 && d3 == 2) {
		Debug::Log("Semi-incremental port allocation detected\n"); // 0x831010
		*relative = false;
		*good = true;
		return 2;
	}
	if (d1 == d2) {
		if (d2 == d3) {
			Debug::Log("Looks good for absolute allocation sequence delta of %d\n", d1); // 0x830FD4
			*relative = false;
			*good = true;
		} else {
			Debug::Log("Probable absolute allocation sequence delta of %d\n", d1); // 0x830FA0
			*relative = false;
			*good = false;
		}
		return d1;
	}
	if (d2 == d3) {
		Debug::Log("Probable absolute allocation sequence delta of %d\n", d2);
		*relative = false;
		*good = false;
		return d2;
	}
	for (int i = 0; i < count; ++i) {
		seen[i] = static_cast<unsigned short>(seen[i] - original[i]);
	}
	int const e1 = seen[1] - seen[0];
	int const e2 = seen[2] - seen[1];
	int const e3 = seen[3] - seen[2];
	if (e1 == e2 && e2 == e3) {
		Debug::Log("Looks good for a relative port range delta of %d\n", e1); // 0x830F6C
		*relative = true;
		*good = true;
		return e1;
	}
	int delta = 0;
	if (e1 == e2 || e1 == e3) {
		delta = e1;
	} else if (e2 == e3) {
		delta = e2;
	} else {
		*good = false;
		*relative = false;
		return 0;
	}
	Debug::Log("Detected probable broken relative port range delta of %d\n", delta); // 0x830F30
	*relative = true;
	*good = false;
	return delta;
}

// gamemd 0x5DA0B0 FirewallHelperClass::Next_Mangled_Port(unsigned short) (?)
unsigned short FirewallHelperClass::Next_Mangled_Port(unsigned short port)
{
	// A countdown is started here with no time left (SystemTimer::GetTime
	// read, nothing else) and started again below.
	unsigned const behavior = Behavior; // +0x00
	if (behavior == 0 || (behavior & 1) != 0) {
		return port;
	}
	char host[0x100];
	std::strcpy(host, "mangler1.westwood.com"); // 0x8311EC
	unsigned short manglerPort = 0x10E1;
	if (WOL::ManglerCount > 0) { // 0xB77E1C
		// The current mangler (0xB77E20) indexes the list unchecked.
		int index = WOL::CurrentMangler;
		if constexpr (Fixes::Enabled) {
			// FIX FirewallManglerIndexBound: the executable indexes the
			// list's 64 hosts and ports with the current mangler unchecked;
			// this takes the first for an index outside them.
			if (index < 0 || index >= 64) {
				index = 0;
			}
		}
		std::strncpy(host, WOL::ManglerHosts[index], sizeof host - 1); // 0xB73E44
		host[sizeof host - 1] = 0;
		manglerPort = static_cast<unsigned short>(WOL::ManglerPorts[index]); // 0xB76338, its low word
		Debug::Log("Using mangler from servserv\n"); // 0x830E78
	}
	Debug::Log("Firewall helper - About to call gethostbyname for %s\n", host); // 0x8311B4
	Platform::WinsockHost const * const entry = Platform::Winsock_GetHostByName(host); // 0x7C8980
	if (entry == nullptr) {
		Debug::Log("gethostbyname failed! Error code %d\n", Platform::Winsock_GetLastError()); // 0x830E28; 0x7C897A
		return port;
	}
	unsigned ip = 0;
	std::memcpy(&ip, entry->Addresses[0], sizeof ip); // +0x0C, the first address
	unsigned char const * const bytes = reinterpret_cast<unsigned char const *>(&ip);
	Debug::Log("Mangler address is %d.%d.%d.%d ; %d\n", bytes[0], bytes[1], bytes[2], bytes[3], manglerPort); // 0x83118C
	IPXAddressClass mangler; // 0x53ECB0
	Set_Mangler(mangler, ip, manglerPort);
	Debug::Log("Mangler address is %s\n", mangler.AsString(nullptr)); // 0x831174; 0x53F0E0
	Debug::Log("fw = %08x\n", behavior); // 0x831168

	unsigned short local = 0;
	unsigned short opened = 0;
	bool const perDestination = (behavior & 4) != 0;
	if (perDestination) {
		// (FIX FirewallNoInterface, see Send_Mangler_Query) the spare
		// socket's slots only on a UDP interface (Open_Spare, Close_Spare).
		local = Free_Port(PortPool, 1);
		opened = local;
		if (!Open_Spare(local)) {
			return port;
		}
		Start_Listening();
	}
	Debug::Log("FirewallHelper - Getting mangling for port %d\n", local); // 0x831138
	unsigned short const seen = Ask_Mangler(*this, &mangler, local, NextQueryId, 0xB4, 0x1E,
		"FirewallHelper - Mangled port = %d\n"); // 0x830CA8; 0x831114
	++NextQueryId;
	if (opened != 0) {
		Close_Spare(opened);
	}
	if (seen == 0) {
		Debug::Log("Couldn't find mangled port, returning source port\n"); // 0x8310E0
		return port;
	}
	if (!perDestination) {
		Debug::Log("FirewallHelper - Returning next mangled port as %d\n", seen); // 0x8310AC
		return seen;
	}
	int next = 0;
	if ((behavior & 0x10) != 0) {
		next = Delta + seen; // +0x08
	} else if (Delta == 100) {
		next = (seen - local) + 100 + port;
	} else if (Delta != 0) {
		next = (seen / Delta + 1) * Delta + port % Delta; // signed (idiv)
	} else if constexpr (Fixes::Enabled) {
		// FIX FirewallZeroDelta: the executable divides by Delta, 0 here
		// (a detection that found no pattern), and faults; this answers the
		// seen port as it is without bit 2.
		Debug::Log("FirewallHelper - Returning next mangled port as %d\n", seen);
		return seen;
	} else {
		next = (seen / Delta + 1) * Delta + port % Delta; // idiv by 0: the fault
	}
	if (next > 0xFFFF) {
		next -= 0xFFFF;
	}
	if (next < 0x400) {
		next += 0x400;
	}
	Debug::Log("FirewallHelper - Returning next mangled port as %d\n", next);
	return static_cast<unsigned short>(next);
}
