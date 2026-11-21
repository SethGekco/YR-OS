#include "game/game.h"

#include "winsock/winsockinterfaceclass.h"

#include "file/ramfileclass.h"
#include "game/globals.h"
#include "ipx/ipxmanagerclass.h"
#include "session/sessionclass.h"
#include "ini/iniclass.h"
#include "mix/mixfileclass.h"
#include "platform/com.h"
#include "platform/stricmp.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/pkey.h"
#include "ipx/nullmodemclass.h"
#include "movie/movie.h"
#include "movie/moviehandle.h"
#include "pending/seams_net.h"
#include "scenario/scenarioclass.h"
#include "session/wol.h"
#include "ui/progressscreenclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "beacon/beaconmanagerclass.h"
#include "color/colorscheme.h"
#include "event/netqueue.h"
#include "ipx/ipxaddressclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "runtime/fpu.h"
#include "runtime/systemtimer.h"
#include "session/framecrc.h"
#include "session/globalpackettype.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "text/convert.h"
#include "ui/netshare.h"
#include "winsock/udpinterfaceclass.h"

#include <cstdlib>
#include <cstring>
#include <ctime>

namespace Game {

// gamemd 0x48ACF0 Game::GetFloaterGravity()
double GetFloaterGravity()
{
	return static_cast<double>(RulesClass::Instance->Gravity) * 0.5;
}

// gamemd 0x48ACE0 Game::GetExplosionZAdjust(CoordStruct) (?)
int GetExplosionZAdjust(CoordStruct coords)
{
	(void)coords; // mov eax, -15; ret
	return -15;
}

// gamemd 0x544FF0 Game::AlwaysFalse() (?)
bool AlwaysFalse()
{
	return false;
}

// gamemd 0x532130 Game::PauseStub() (?)
void PauseStub()
{
}

// gamemd 0x6BEC50 Game::Exit(int) (?)
void Exit(int code)
{
	std::exit(code); // 0x7CBDDC
}

// gamemd 0x6BEC60 Game::ShutDown() (?)
void ShutDown()
{
	ShutdownState = 1; // 0xA8EDD8
	Platform_PostMessage(hWnd, 2, 0, 0); // PostMessageA 0x7E14AC: WM_DESTROY
	while (hWnd != nullptr) { // 0xB73550
		Message_Pump(); // 0x5D4D50
		if (ShutdownState != 1) {
			break;
		}
	}
	if (ActiveObjectRegistration != 0xFFFFFFFFul) { // 0x840A74
		Platform_RevokeActiveObject(ActiveObjectRegistration, nullptr); // OLEAUT32 ordinal 34
		ActiveObjectRegistration = 0xFFFFFFFFul;
	}
	Platform_CoDisconnectObject(&Application, 0); // 0x89A29C
	Platform_OleUninitialize();
	if (WWMouseClass::Instance != nullptr) { // 0x887640
		WWMouseClass::Instance->ReleaseMouse(); // slot 5
		if (WWMouseClass::Instance != nullptr) { // read again
			delete WWMouseClass::Instance; // slot 0, scalar deleting (1)
		}
	}
	WWMouseClass::Instance = nullptr;
	if (MouseShapeAllocated) { // 0xB0BCF4
		if (MouseShape != nullptr) { // 0xB0BCF0
			// The original deletes the shape as an array (delete[]) of
			// 0x24-byte objects: the dword before the block is taken for
			// their count, 0x69E500 runs on each from the last, and the
			// block four bytes early is freed. LoadWholeFileEx made it with
			// a plain operator new (no count before it), so that reads the
			// heap's own header and frees a pointer the heap never gave
			// out. Replaced by its observable intent: the block is freed.
			// The pointer is left as it is, as in the original.
			::operator delete(MouseShape);
		}
		MouseShapeAllocated = false;
	}
	Platform_PostQuitMessage(0); // 0x7E1444
	FreeNetworkInterface(); // 0x5DA720
	FreeGameData(); // 0x6BE1C0
}

// gamemd 0x5DA720 Game::FreeNetworkInterface() (?)
void FreeNetworkInterface()
{
	NetworkText[0] = 0; // 0xA8D610, a 16-bit store
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
		delete WinsockInterfaceClass::Instance; // slot 0 with 1
	}
	WinsockInterfaceClass::Instance = nullptr;
}

// gamemd 0x5DB6F0 Game::FreeNetworkAndPlaceholders() (?)
void FreeNetworkAndPlaceholders()
{
	NetShare::DeletePlaceholders(); // 0x5E8A20
	NetworkText[0] = 0; // 0xA8D610, a 16-bit store
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
		delete WinsockInterfaceClass::Instance; // slot 0 with 1
	}
	WinsockInterfaceClass::Instance = nullptr;
}

// gamemd 0x5DA6C0 Game::Network::Init()
bool Network::Init()
{
	if (IPXManagerClass::Instance.Init() == 0) { // 0xA8E9C0, 0x540A80
		return false;
	}
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode != 4 && session.HasDestNet != 0) { // +0x00, +0x23C4
		unsigned char network[4] = {};
		unsigned char node[6] = {}; // an 8-byte stack slot in the executable
		session.DestNet.Get(network, node); // +0x23C8; 0x53EDA0
		// The executable pushes the address of `network`; the callee does
		// not read its argument, so the number goes as an int here.
		int number = 0;
		std::memcpy(&number, network, sizeof number);
		IPXManagerClass::Instance.Clear_Global_Translation(number); // 0x542FC0
	}
	return true;
}

// pending 0x6BE1C0 Game::FreeGameData() (?)
void FreeGameData()
{
	Pending::Call<void>(0x6BE1C0);
}

namespace {

// The scenario's byte +0x3598 (YRpp ScenarioClass::unknown_3598, a DWORD
// whose low byte the callers test): set while a modem game's loading
// screen is up. MERGE: ScenarioClass +0x3598 is not declared yet (NEEDS);
// until it is, this answers false and the progress messages stay unread.
template<class Scenario>
bool ScenarioShowsProgress(Scenario const * scenario)
{
	if constexpr (requires { scenario->unknown_3598; }) {
		return static_cast<unsigned char>(scenario->unknown_3598) != 0;
	} else {
		(void)scenario;
		return false;
	}
}

// The modem part of CallBack and Service_Modem_Progress: the null-modem
// connection serviced and, while the loading screen is up, its waiting
// messages read (0x48D0E0 .. 0x48D15F and 0x48CFF5 .. 0x48D070, the same
// code twice).
void Read_Modem_Progress()
{
	NullModemClass::Instance.Service(); // 0xA8EA70; 0x5F1C60
	if (!ScenarioShowsProgress(ScenarioClass::Instance)) { // 0xA8B230
		return;
	}
	// The message buffer at esp+4 (0xFC bytes up to the frame's end) and
	// its length at esp+0.
	unsigned char message[0xFC] = {};
	int length = 0;
	while (NullModemClass::Instance.Get_Message(message, &length) > 0) { // 0x5F1C30
		int kind = 0;
		std::memcpy(&kind, message, sizeof kind);
		if (kind == 0x6C && message[0x18] != SessionClass::Instance.unknown_28F8) { // +0x28F8, an int compared
			int percent = 0;
			std::memcpy(&percent, message + 0x19, sizeof percent); // fild of the unaligned int at +0x19
			ProgressScreenClass::Instance.SetPlayerProgress(1, static_cast<double>(percent), -1, -1); // 0xAC4F58; 0x643C50
		}
	}
}

} // namespace

// gamemd 0x48D080 Game::CallBack()
void CallBack()
{
	Audio::Service(); // 0x406F70
	if (InGameMovies.Count > 0 && InGameMovies.Items[0] != nullptr) { // 0xB45B68, 0xB45B5C
		InGameMovies.Items[0]->Waiting(); // slot 2; the answer dropped
	}
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode == 3 || session.GameMode == 4) {
		Service_Global_Channel(); // 0x48D1E0
	}
	if (session.GameMode == 1) { // read again
		if ((session.ModemFlags & 1) == 0) { // +0x2880, 0xA8DAB8
			return;
		}
		Read_Modem_Progress();
	} else if (session.GameMode == 2) {
		Read_Modem_Progress();
	}
	if (session.GameMode == 4 && !WOL::PumpHeld) { // 0xB77DC2
		// The C runtime's time (0x7CA67F): seconds since 1970, a 32-bit
		// value in the executable.
		if (static_cast<int>(std::time(nullptr)) != WOL::LastPumpTime) { // 0x89E9B0
			if (WOL::Chat != nullptr && WOL::ChatHeld == 0) { // 0xAC116C, 0xB77DCC
				WOL::Chat->PumpMessages(); // slot 3
			}
			if (WOL::NetUtil != nullptr) { // 0xAC1170
				WOL::NetUtil->PumpMessages(); // slot 7
			}
			WOL::LastPumpTime = static_cast<int>(std::time(nullptr)); // asked again
		}
	}
}

// gamemd 0x48D1D0 Game::CallBack_False() (?)
bool CallBack_False()
{
	CallBack();
	return false;
}

// gamemd 0x48CFD0 Game::Service_Modem_Progress() (?)
void Service_Modem_Progress()
{
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode == 2 || (session.ModemFlags & 1) != 0) { // +0x2880
		Read_Modem_Progress();
	}
}

CDTimerClass PortProbeTimer;     // 0x89E920
bool PortProbeTimerMade = false; // bit 0 of 0x89E950

namespace {

// The probe period (the word at 0x81D4E4): 1,200 system clock ticks.
int const PortProbePeriod = 1200;

// A node's address as the IPX code takes it (its sockaddr bytes, +0x28).
IPXAddressClass & Node_Address(NodeNameType * node)
{
	return *reinterpret_cast<IPXAddressClass *>(node->Address);
}

// The player row whose node has the name of `node`: the two names
// narrowed (WideToCharRing 0x7350C0, the row's first) and compared without
// case (_stricmp 0x7C8D20), the rows from the first; -1 for none.
// Deliberate guard: an empty row (null) matches nothing (the original
// narrows it to null and compares that).
int Row_Of_Node(NodeNameType const * node)
{
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const held = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
		if (held == nullptr) {
			continue;
		}
		char const * const heldName = WideToCharRing(held->Name);
		if (Platform_Stricmp(heldName, WideToCharRing(node->Name)) == 0) {
			return row;
		}
	}
	return -1;
}

// Whether the node is the sender's: the same computer as the packet's
// sender (IPXAddressClass::IsSameNode 0x53EF30) and the same name without
// case (the node's narrowed).
bool Is_Sender(NodeNameType * node)
{
	SessionClass & session = SessionClass::Instance;
	return Node_Address(node).IsSameNode(session.GlobalReceiveAddress) // 0xA8D804
		&& Platform_Stricmp(WideToCharRing(node->Name), session.GlobalReceivePacket.Name) == 0; // 0xA8D63C
}

// A chat's or a taunt's checks: with the session's unknown_23D5 set the
// packet's CRC (`crc`) must be Game::NetworkText's (Name_CRC 0x5DAC00);
// through the route server its channels (the byte at +0x2F) must include
// the first node's house's (OwnerTalkClass::GetChannel 0x663D60).
bool Takes_Chat(unsigned crc)
{
	SessionClass & session = SessionClass::Instance;
	if (session.unknown_23D5 && crc != Name_CRC(NetworkText)) { // 0xA8D60D; 0xA8D610
		return false;
	}
	if (Network::UseRouteServer) { // 0xA8DBA0
		char const channel = OwnerTalkClass::Instance.GetChannel(NodeNameType::Array.Items[0]->HouseIndex); // 0xB052D0; +0x6F
		if ((session.GlobalReceivePacket.ChatMask & static_cast<unsigned char>(channel)) == 0) { // 0xA8D667
			return false;
		}
	}
	return true;
}

// The bytes of the received packet at `offset`.
unsigned char const * Packet_Bytes(int offset)
{
	return reinterpret_cast<unsigned char const *>(&SessionClass::Instance.GlobalReceivePacket) + offset;
}

int Packet_Int(int offset)
{
	int value = 0;
	std::memcpy(&value, Packet_Bytes(offset), sizeof value);
	return value;
}

int Packet_Signed_Byte(int offset)
{
	return static_cast<signed char>(*Packet_Bytes(offset)); // movsx
}

// The port probes (NET_PORT_PROBE) of an internet game: see
// Service_Global_Channel in game.h. The debug prints ("Sending
// NET_PORT_PROBE packets in Call_Back", "Sending to %s", "No PORT_PROBE
// from %s in the last 40 seconds", "Sending to %s on mangled port from
// pserver") are compiled out.
void Send_Port_Probes()
{
	SessionClass & session = SessionClass::Instance;
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	// The packet: 0x5B bytes on the stack, zeroed (rep stosd 0x16, a word
	// and a byte).
	unsigned char packet[0x5B] = {};
	int const command = 0x29;
	std::memcpy(packet, &command, sizeof command);
	// WideToCharString (0x735090) with no limit (-1) in the original; at
	// most 86 characters here, the room the packet has (a node's name is
	// twenty).
	WideToCharString(reinterpret_cast<char *>(packet + 4), NodeNameType::Array.Items[0]->Name, 0x5B - 4 - 1);
	NetQueue::Route_Off_Online(); // 0x646D70
	// The count is read again each round. Deliberate guard: nodes past the
	// eighth have no Ports entry (the original reads on) and are passed
	// over.
	for (int i = 1; i < NodeNameType::Array.Count && i < 8; ++i) { // 0xA8DA84
		unsigned short const port = session.Ports[i]; // 0xA8E2B2
		if (port == 0) {
			continue;
		}
		ipx.Send_Global_Message(packet, 0x5B, 0, &Node_Address(NodeNameType::Array.Items[i]), port, 0); // 0x5410F0
		Message_Pump(); // 0x5D4D50
		ipx.Service(); // 0x541820
		NodeNameType * const node = NodeNameType::Array.Items[i]; // read again
		int const row = Row_Of_Node(node);
		if (row < 0) {
			continue;
		}
		if (TickStopwatch::Instance.Value() - session.PortProbeTimes[row] <= 0x960) { // 0x887338; 0xA8E284
			continue;
		}
		unsigned short mangled = 0;
		std::memcpy(&mangled, &node->unknown_byte_83, sizeof mangled); // +0x83, a word
		if (mangled != port && mangled >= 0x400) {
			ipx.Send_Global_Message(packet, 0x5B, 0, &Node_Address(node), mangled, 0);
		}
	}
	// Up to 120 ticks while the global channel has packets to send.
	CDTimerClass wait;
	wait.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	wait.TimeLeft = 0x78;
	while (ipx.Global_Num_Send() > 0) { // 0x5422D0
		if (wait.GetSystemTimeLeft() <= 0) { // in line
			break;
		}
		Message_Pump();
		ipx.Service();
	}
	PortProbeTimer.StartTime = static_cast<int>(SystemTimer::GetTime());
	PortProbeTimer.TimeLeft = PortProbePeriod;
	session.unknown_306C = false; // 0xA8E2A4
	ipx.Global_Route_On(); // 0x543090
}

// A NET_PORT_PROBE come in (command 0x29): see Service_Global_Channel in
// game.h. The prints ("Got NET_PORT_PROBE packet from %s - port = %d",
// "Strange port number in PORT_PROBE packet", "Adjusting port number for
// player %s from %d to %d") are compiled out.
void Take_Port_Probe()
{
	SessionClass & session = SessionClass::Instance;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // read again each round
		NodeNameType * const node = NodeNameType::Array.Items[i];
		if (!Is_Sender(node)) {
			continue;
		}
		int const row = Row_Of_Node(node);
		if (row >= 0) {
			session.PortProbeTimes[row] = TickStopwatch::Instance.Value(); // 0xA8E284; 0x887338
		}
		// The sender's port: the first word of its address.
		unsigned short port = 0;
		std::memcpy(&port, &session.GlobalReceiveAddress, sizeof port); // 0xA8D804
		unsigned short nodePort = 0;
		std::memcpy(&nodePort, &Node_Address(node), sizeof nodePort); // +0x28
		// Deliberate guard: a node past the eighth has no Ports entry (the
		// original reads and writes on) and is left as it is.
		if (i >= 8 || (port == nodePort && port == session.Ports[i])) { // 0xA8E2B2
			continue;
		}
		if (port == 0) {
			port = 1234; // 0x4D2
		}
		session.Ports[i] = port;
		Node_Address(node).SetPort(port); // 0x53F200
	}
}

// A NET_PORT_UNREACHABLE come in (command 0x2F; its print "Got
// NET_PORT_UNREACHABLE message from %s" is compiled out): in an internet
// game with a network interface, the sender's address by its name
// (OwnerTalkClass::Address_Of 0x6642A0, then IPXAddressClass::Get
// 0x53ED60) marked unreachable (the interface's slot 30 with the node's
// first four bytes and the port). Deliberate guard: an interface that is
// not the UDP one (which has no slot 30) is left alone.
void Take_Port_Unreachable()
{
	if (SessionClass::Instance.GameMode != 4 || WinsockInterfaceClass::Instance == nullptr) { // 0x887628
		return;
	}
	IPXAddressClass const * const address
		= OwnerTalkClass::Instance.Address_Of(SessionClass::Instance.GlobalReceivePacket.Name); // 0xB052D0
	unsigned char network[4] = {};
	unsigned char node[8] = {}; // six written, eight on the stack
	unsigned short port = 0;
	address->Get(network, node, &port);
	auto * const udp = dynamic_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance);
	if (udp == nullptr) {
		return;
	}
	unsigned internet = 0;
	std::memcpy(&internet, node, sizeof internet);
	udp->Mark_Unreachable(&internet, port); // slot 30 (+0x78)
}

// A chat come in (command 0xC): see Service_Global_Channel in game.h.
void Take_Chat()
{
	SessionClass & session = SessionClass::Instance;
	GlobalPacketType const & packet = session.GlobalReceivePacket;
	if (!Takes_Chat(packet.NameCRC)) { // 0xA8D74C
		return;
	}
	WideChar const * const name = CharToWideRing(packet.Name); // 0x735120
	// MessageDelay x 900 (0x7E27F8), chopped (_ftol 0x7C5F00).
	int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // +0x14C0
	MessageListClass::Instance.AddMessage(name, packet.Color, packet.Message, PlayerColorToColorScheme(packet.Color),
		0x4046, timeout, false); // 0xA8BC60; 0x5D3BA0; 0x69A310
	VocClass::PlayGlobal(RulesClass::Instance->IncomingMessage, 0x2000, 1.0f, nullptr); // +0x6AC; 0x750920
	MapClass::Instance.RedrawSidebar(2); // 0x87F7E8; 0x4F42F0
	// wcscpy (0x7CA489) of the text; bounded by both buffers here.
	std::size_t n = 0;
	std::size_t const room = sizeof(session.LastMessage) / sizeof(WideChar);
	std::size_t const length = sizeof(packet.Message) / sizeof(WideChar);
	while (n + 1 < room && n < length && packet.Message[n] != 0) {
		session.LastMessage[n] = packet.Message[n];
		++n;
	}
	session.LastMessage[n] = 0; // 0xA8D112
}

// A beacon's text (command 0x22): the text at +0x31 (unaligned; up to
// its terminator within the packet, copied out here), the house the byte
// at +0x30, the slot the byte at +0x2F; not sent on.
void Take_Beacon_Text()
{
	int const room = (static_cast<int>(sizeof(GlobalPacketType)) - 0x31) / 2;
	WideChar text[(sizeof(GlobalPacketType) - 0x31) / 2 + 1] = {};
	for (int i = 0; i < room; ++i) {
		std::memcpy(&text[i], Packet_Bytes(0x31 + i * 2), sizeof(WideChar));
		if (text[i] == 0) {
			break;
		}
	}
	BeaconManagerClass::Instance.SetBeaconText(text, Packet_Signed_Byte(0x30), Packet_Signed_Byte(0x2F), false); // 0x89C3B0; 0x431450
}

} // namespace

// gamemd 0x48D1E0 Game::Service_Global_Channel() (?)
void Service_Global_Channel()
{
	if (!PortProbeTimerMade) { // bit 0 of 0x89E950
		PortProbeTimerMade = true;
		PortProbeTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
		PortProbeTimer.TimeLeft = PortProbePeriod; // 0x81D4E4
		// atexit (0x7C978A) of the destructor 0x48DB70: nothing to undo.
	}
	Message_Pump(); // 0x5D4D50
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	ipx.Service(); // 0x541820
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode == 4) {
		if (session.InLobby) { // 0xA8D60E
			return;
		}
		if ((PortProbeTimer.GetSystemTimeLeft() == 0 || session.unknown_306C) // in line; 0xA8E2A4
			&& NodeNameType::Array.Count != 0) { // 0xA8DA84
			Message_Pump();
			ipx.Service();
			if (ipx.Global_Num_Send() == 0) { // 0x5422D0
				Send_Port_Probes();
			}
		}
	}
	if (session.InLobby) {
		return;
	}
	GlobalPacketType & packet = session.GlobalReceivePacket; // 0xA8D638
	while (ipx.Get_Global_Message(&packet, &session.GlobalReceiveLength, &session.GlobalReceiveAddress,
			   &session.GlobalReceiveProductID) != 0) { // 0x541370; 0xA8D800, 0xA8D804, 0xA8D810
		if (session.GlobalReceiveProductID == 0xAA04) {
			switch (packet.Command) { // a jump table over 10 .. 0x2F
			case 10:
				// The count is read again each round.
				for (int i = 0; i < ipx.Num_Connections(); ++i) { // 0x540F90
					int const id = ipx.Connection_ID(i); // 0x540FA0
					if (session.GlobalReceiveAddress == *ipx.Connection_Address(id)) { // 0x541000; 0x53EE70
						SessionClass::Destroy_Connection(id, 0); // 0x5DA750
					}
				}
				break;
			case 0xC:
				Take_Chat();
				break;
			case 0xF:
				// "Processing NET_PROGRESS_REPORT" is compiled out.
				for (int i = 0; i < NodeNameType::Array.Count; ++i) {
					if (Is_Sender(NodeNameType::Array.Items[i])) {
						ProgressScreenClass::Instance.SetPlayerProgress(i, static_cast<double>(Packet_Int(0x2F)), -1,
							-1); // 0xAC4F58; 0x643C50
						break;
					}
				}
				break;
			case 0x10:
			case 0x13:
				break;
			case 0x1C:
				NetQueue::Keep_Packet(&packet); // 0x64AC90
				break;
			case 0x1D: {
				unsigned crc = 0;
				std::memcpy(&crc, Packet_Bytes(0x35), sizeof crc); // 0xA8D66D
				if (Takes_Chat(crc)
					&& ((session.LANTaunts && session.GameMode == 3) || (session.WOLTaunts && session.GameMode == 4))) { // 0xA8D110, 0xA8D111
					VoxClass::PlayTaunt(*Packet_Bytes(0x30)); // 0x752B70, the byte in CL
				}
				break;
			}
			case 0x20: {
				CoordStruct coords;
				coords.X = Packet_Int(0x2F);
				coords.Y = Packet_Int(0x33);
				coords.Z = Packet_Int(0x37);
				BeaconManagerClass::Instance.PlaceBeacon(Packet_Signed_Byte(0x3C), coords, Packet_Signed_Byte(0x3B)); // 0x430BA0
				break;
			}
			case 0x21:
				BeaconManagerClass::Instance.DeleteBeacon(Packet_Signed_Byte(0x3C), Packet_Signed_Byte(0x3B)); // 0x4311C0
				break;
			case 0x22:
				Take_Beacon_Text();
				break;
			case 0x27:
				// NET_IM_STILL_HERE (its print, with the connection's name
				// 0x540FC0, is compiled out).
				if (session.GameMode == 4 && Network::UseRouteServer) { // 0xA8DBA0
					for (int i = 0; i < ipx.Num_Connections(); ++i) {
						if (ipx.Connection_ID(i) == Packet_Int(0x2F)) { // 0xA8D667
							// Deliberate guard: an index past the seven
							// records marks nothing.
							if (i < 7) {
								NetQueue::Mark_Heard(i); // 0x646DF0
							}
							break;
						}
					}
				}
				break;
			case 0x29:
				Take_Port_Probe();
				break;
			case 0x2F:
				Take_Port_Unreachable();
				break;
			default:
				Seam::NetShare_Answer_Query(&packet, &session.GlobalReceiveAddress); // 0x5DFE00
				break;
			}
		}
		Message_Pump();
		ipx.Service();
	}
}

// No marker: a stretch of WinMain (see game.h).
void InitEncryptionKeys()
{
	// The key text at 0x7E1A80; the RAMFileClass is given its strlen.
	static char text[] = "[PublicKey]\n1=AihRvNoIbTn85FZRYNZRcT+i6KpU+maCsEqr3Q5q+LDB5tH7Tz2qQ38V\n\n";
	RAMFileClass file(text, static_cast<int>(std::strlen(text)));
	INIClass ini;
	ini.Load(file, false);
	MixFileClass::ArchiveKey = ini.GetPKey(true); // 0x81 dwords copied
	// The INIClass, then the RAMFileClass, die here.
}

} // namespace Game

// gamemd 0x4093B0 Game::AudioGetTime()
unsigned long long Game::AudioGetTime()
{
	// A 64-bit result (edx:eax) from the installed clock; nothing installed
	// answers 0.
	if (AudioGetTimeCallback != nullptr) {
		return AudioGetTimeCallback();
	}
	return 0;
}

#include "platform/cpu.h"

#include <cstring>

// gamemd 0x4E6150 Game::IdentifyProcessor(int *, bool *, char *, int) (?)
void Game::IdentifyProcessor(int * family, bool * hasMMX, char * vendor, int size)
{
	*hasMMX = CPU::DetectMMX();
	CPU::DetectCMOV();
	*family = static_cast<signed char>(CPU::Family); // movsx
	if (vendor != nullptr) {
		std::strncpy(vendor, CPU::Vendor, static_cast<std::size_t>(size));
	}
}

// gamemd 0x4E6190 Game::Processor_Kind() (?)
int Game::Processor_Kind()
{
	CPU::DetectMMX();  // 0x7C5F3D
	CPU::DetectCMOV(); // 0x7C5FFF
	int const family = static_cast<signed char>(CPU::Family); // 0x84E863, movsx
	char vendor[0x40];
	std::strncpy(vendor, CPU::Vendor, sizeof(vendor)); // 0x7C91D0; 0x84E865
	if (family == 0 || CPU::Model == 0) { // 0x84E864
		return -1;
	}
	if (Platform_Stricmp(vendor, "AuthenticAMD") == 0) { // 0x7C8D20; 0x822CD8
		return 7;
	}
	if (Platform_Stricmp(vendor, "CyrixInstead") == 0) { // 0x822CC8
		return 8;
	}
	switch (family) {
	case 4:
		return 0;
	case 5:
		return 1;
	case 6:
		break;
	default:
		return 6;
	}
	switch (static_cast<signed char>(CPU::Model)) { // movsx; the table at 0x4E6284
	case 3:
	case 5:
		return 3;
	case 6:
		return 5;
	case 7:
	case 8:
	case 10:
		return 4;
	default:
		return 2;
	}
}

// gamemd 0x4E62B0 Game::Processor_Name() (?)
char const * Game::Processor_Name()
{
	static char const * const names[9] = {"486", "Pentium", "Pentium Pro", "Pentium II", "Pentium III", "Celeron",
		"Pentium 4", "AMD", "Cyrix"}; // 0x822C54
	int const kind = Processor_Kind();
	if (kind > -1 && kind < 9) {
		return names[kind];
	}
	return "Unknown"; // 0x822CE8
}
