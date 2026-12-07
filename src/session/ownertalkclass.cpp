#include "runtime/fixes.h"
#include "session/ownertalkclass.h"

#include "event/eventclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/process.h"
#include "platform/stricmp.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "runtime/systemtimer.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "ipx/ipxconnclass.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
#include <cstring>

// gamemd 0x663850 OwnerTalkClass::Instance exit routine (?)
// The initializer is the constructor (0x663800); the exit routine is the
// destructor (0x663960) in line: the records deleted, then the vector.
OwnerTalkClass OwnerTalkClass::Instance; // 0xB052D0

namespace {

// The packets to the route server: 0x152 bytes, the kind first.
int const TalkPacketSize = 0x152;
enum TalkKind : unsigned char
{
	TalkPlayerList = 1,
	TalkRemovePlayer = 2,
	TalkShutdown = 3,
	TalkHello = 4,
	TalkAddressChange = 5,
	TalkPortBlitz = 6,
};

// The wait after a packet to the route server: up to 900 ticks of
// SystemTimer while the second global connection still has packets to
// send, the game's callback run each time round. Inlined in both senders.
void Wait_For_Router_Sends()
{
	int const start = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	int left = 900;
	int queued = IPXManagerClass::Instance.Second_Num_Send(); // 0x542310
	while (queued > 0) {
		left = 900;
		if (start != -1) {
			int const elapsed = static_cast<int>(SystemTimer::GetTime()) - start;
			if (elapsed >= 900) {
				return;
			}
			left = 900 - elapsed;
		}
		if (left == 0) {
			return;
		}
		Game::CallBack(); // 0x48D080
		queued = IPXManagerClass::Instance.Second_Num_Send();
	}
}

// The first record is deleted and the rest moved down, until none is left
// (DynamicVectorClass::RemoveItem(0) in line after the delete).
void Delete_Records(DynamicVectorClass<OwnerTalkClass::ConnectionListStruct *> & list)
{
	while (list.Count != 0) { // +0x10
		delete list.Items[0];  // +0x04; operator delete 0x7C8B3D
		if (list.Count > 0) {
			--list.Count;
			for (int i = 0; i < list.Count; ++i) {
				list.Items[i] = list.Items[i + 1];
			}
		}
	}
}

} // namespace

// (0x6638E0 is the same body out of line, without the atexit
// registration: the vector's fields and vtable 0x7F0C2C, then +0x18 and
// +0x1C cleared. Nothing calls it.)
// gamemd 0x663800 OwnerTalkClass::OwnerTalkClass() (?)
// gamemd 0x6638E0 OwnerTalkClass::OwnerTalkClass() (out of line) (?)
OwnerTalkClass::OwnerTalkClass()
{
	// The vector: no storage (Items 0, Capacity 0), IsInitialized set,
	// IsAllocated clear, Count 0, CapacityIncrement 10, as its default
	// constructor leaves it; then the two fields. The atexit registration
	// of the destructor (0x663850) is the static's own here.
	unknown_18 = false;      // +0x18
	RouterProcess = nullptr; // +0x1C
}

// gamemd 0x663960 OwnerTalkClass::~OwnerTalkClass() (?)
OwnerTalkClass::~OwnerTalkClass()
{
	Delete_Records(Connections);
	// The rest is the vector's destructor (VectorClass's body in line: the
	// storage freed when the vector allocated it, Capacity 0), which the
	// member's own destructor does here.
}

// gamemd 0x663910 OwnerTalkClass::Reset() (?)
void OwnerTalkClass::Reset()
{
	Delete_Records(Connections);
	unknown_18 = false;      // +0x18
	RouterProcess = nullptr; // +0x1C
}

// gamemd 0x6639D0 OwnerTalkClass::Send_Player_List() (?)
int OwnerTalkClass::Send_Player_List()
{
	unsigned char packet[TalkPacketSize] = {};
	SystemTimer::GetTime(); // a countdown started and never read (quirk kept)
	if (!unknown_18) { // +0x18
		return 0;
	}
	// "About to send master player list" (compiled-out log, 0x4068E0)
	packet[0] = TalkPlayerList;
	packet[1] = static_cast<unsigned char>(Connections.Count);
	for (int i = 0; i < Connections.Count; ++i) {
		// The packet has room for eight records; the executable copies on
		// past it (onto its own stack) for more.
		if constexpr (Fixes::Enabled) {
			// FIX TalkPlayerListBound: the executable copies every record
			// into the packet on its stack, past its end for a ninth; this
			// stops at the eight that fit.
			if (i >= (TalkPacketSize - 2) / static_cast<int>(sizeof(ConnectionListStruct))) {
				break;
			}
		}
		ConnectionListStruct const * const record = Connections.Items[i];
		unsigned char * const entry = packet + 2 + i * static_cast<int>(sizeof(ConnectionListStruct));
		std::memcpy(entry, record, sizeof(ConnectionListStruct)); // ten words and a half
		if (IPXManagerClass::Instance.Connection_Index(record->ID) == -1 // 0x541040, the ID sign-extended
			&& HouseClass::CurrentPlayer->ArrayIndex != static_cast<int>(record->ID)) { // +0x30
			// "Marking player %s as inactive"
			entry[0x29] = 0; // IsActive
			entry[0x27] = 0; // IsHost
		}
	}
	IPXManagerClass::Instance.Send_Second_Message(packet, TalkPacketSize, true); // 0x541410
	// "Player list sent to router"
	Wait_For_Router_Sends();
	return 1;
}

// gamemd 0x663B40 OwnerTalkClass::Build_Player_List() (?)
void OwnerTalkClass::Build_Player_List()
{
	Delete_Records(Connections);
	for (int index = 0; index < HouseClass::ArrayCount; ++index) { // 0xA80238
		HouseClass * const house = HouseClass::ArrayItems[index]; // 0xA8022C
		if (!house->IsControlledByHuman() || house->IsGameOver) { // 0x50B730, +0x1F6
			continue;
		}
		// operator new (0x7C8E17), 0x2A bytes. The original leaves the
		// name's bytes past the copy and an unlisted house's address and
		// port as the heap held them; zero here.
		ConnectionListStruct * const record = new ConnectionListStruct;
		record->ID = static_cast<signed char>(index);
		std::strncpy(record->Name, WideToCharRing(house->UIName), 0x14); // +0x1602A; strncpy 0x7C91D0
		for (int node = 0; node < NodeNameType::Array.Count; ++node) { // 0xA8DA84
			if (NodeNameType::Array.Items[node]->HouseIndex == index) { // +0x6F
				unsigned char network[4];
				unsigned char address[8];
				reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[node]->Address) // +0x28
					->Get(network, address); // 0x53EDA0
				std::memcpy(record->Address, address, 4);         // +0x21
				record->Port = SessionClass::Instance.Ports[node]; // +0x25 from 0xA8E2B2
				break;
			}
		}
		record->IsActive = true;                                                 // +0x29
		record->IsHost = SessionClass::Instance.MasterPlayerID == house->ArrayIndex; // +0x27, +0x30
		record->Channel = static_cast<signed char>(1 << (index & 0x1F));          // +0x28 (shl dl, cl)
		// AddItem in line; a record the list cannot take is lost (the
		// original leaks it too).
		Connections.AddItem(record);
	}
}

// gamemd 0x6640E0 OwnerTalkClass::Service() (?)
void OwnerTalkClass::Service()
{
	// The router's packets land in a buffer of the executable (0xB04E9C,
	// 0x400 bytes as Get_Second_Message's length is given).
	static unsigned char buffer[0x400];
	IPXAddressClass from; // 0x53ECB0
	if (Unsorted::CurrentFrame <= 0) { // 0xA8ED84
		return;
	}
	int length = 0;
	unsigned short product = 0;
	while (IPXManagerClass::Instance.Get_Second_Message(buffer, &length, &from, &product) != 0) { // 0x541480
		if (buffer[0] != TalkAddressChange) {
			// "Got spurious message %d from the router"
			continue;
		}
		// "Received change of address notification from router"
		int const player = static_cast<signed char>(buffer[1]); // movsx
		unsigned char node[6] = {};
		std::memcpy(node, buffer + 2, 4);
		// The original passes a stack word it never wrote as the network
		// number (read under protocol 1 only); the event keeps only the
		// node's first four bytes. Zero here.
		unsigned char const network[4] = {};
		IPXAddressClass address; // 0x53ECB0
		address.Set(network, node, 0); // 0x53ED20
		EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, &address, static_cast<char>(player)); // 0x4C6C50
		EventClass::OutList.Add(event); // QueueClass::Add in line: dropped when 128 are queued
	}
}

// gamemd 0x664240 OwnerTalkClass::Set_Address(int, IPXAddressClass const *) (?)
void OwnerTalkClass::Set_Address(int id, IPXAddressClass const * address)
{
	// The network number is written over the argument's own stack slot.
	unsigned char network[4];
	unsigned char node[8];
	address->Get(network, node); // 0x53EDA0
	for (int i = 0; i < Connections.Count; ++i) {
		if (static_cast<int>(Connections.Items[i]->ID) == id) { // movsx
			std::memcpy(Connections.Items[i]->Address, node, 4); // +0x21
			return;
		}
	}
}

// gamemd 0x6642A0 OwnerTalkClass::Address_Of(char const *) (?)
IPXAddressClass const * OwnerTalkClass::Address_Of(char const * name)
{
	// The function-local static at 0xB052C0 (guard bit 1 of 0xB052A8, the
	// broadcast constructor 0x53ECB0, the destructor 0x664380 to atexit).
	// gamemd 0x664380 OwnerTalkClass::Address_Of address exit routine (?)
	// (a bare return: the address has nothing to destroy)
	static IPXAddressClass address;
	unsigned char const zero[6] = {};
	address.SetNode(zero); // 0x53EDE0
	address.SetPort(0);    // 0x53F200
	for (int i = 0; i < Connections.Count; ++i) {
		ConnectionListStruct const * const record = Connections.Items[i];
		if (Platform_Stricmp(record->Name, name) == 0) { // _stricmp 0x7C8D20
			// The node's last two bytes are a stack word the original never
			// wrote; zero here.
			unsigned char node[6] = {};
			std::memcpy(node, record->Address, 4); // +0x21
			address.SetNode(node);
			address.SetPort(record->Port); // +0x25
			break;
		}
	}
	return &address;
}

// gamemd 0x664390 OwnerTalkClass::Port_Of(char const *) const (?)
unsigned short OwnerTalkClass::Port_Of(char const * name) const
{
	for (int i = 0; i < Connections.Count; ++i) {
		if (Platform_Stricmp(Connections.Items[i]->Name, name) == 0) {
			return Connections.Items[i]->Port; // +0x25
		}
	}
	return 0; // the count's low word cleared
}

// gamemd 0x6643E0 OwnerTalkClass::Name_At(int) const (?)
char const * OwnerTalkClass::Name_At(int index) const
{
	// Only the upper bound is checked: a negative index reads before the
	// list.
	if constexpr (Fixes::Enabled) {
		// FIX TalkNameNegativeIndex: the executable reads the record at a
		// negative index (the words before the list, garbage C++ cannot
		// reproduce); this answers null for it.
		if (index < 0) {
			return nullptr;
		}
	}
	if (index < Connections.Count) { // +0x10
		return Connections.Items[index]->Name; // +0x04; +0x01
	}
	return nullptr;
}

// gamemd 0x664400 OwnerTalkClass::Set_Port(int, unsigned short) (?)
void OwnerTalkClass::Set_Port(int id, unsigned short port)
{
	for (int i = 0; i < Connections.Count; ++i) {
		if (static_cast<int>(Connections.Items[i]->ID) == id) {
			Connections.Items[i]->Port = port; // +0x25
			return;
		}
	}
}

// gamemd 0x664530 OwnerTalkClass::Send_Shutdown() (?)
void OwnerTalkClass::Send_Shutdown()
{
	unsigned char packet[TalkPacketSize] = {};
	SystemTimer::GetTime(); // a countdown started and never read (quirk kept)
	if (unknown_18 && RouterProcess != nullptr) { // +0x18, +0x1C
		packet[0] = TalkShutdown;
		IPXManagerClass::Instance.Send_Second_Message(packet, TalkPacketSize, true);
		Wait_For_Router_Sends();
	}
}

// gamemd 0x6646C0 OwnerTalkClass::Remove_Player(int) (?)
void OwnerTalkClass::Remove_Player(int id)
{
	unsigned char packet[TalkPacketSize] = {};
	for (int i = 0; i < Connections.Count; ++i) {
		ConnectionListStruct * const record = Connections.Items[i];
		if (static_cast<int>(record->ID) == id) {
			record->IsActive = false; // +0x29
			record->IsHost = false;   // +0x27
		}
	}
	if (unknown_18) {
		packet[0] = TalkRemovePlayer;
		packet[1] = static_cast<unsigned char>(id);
		// "Sending TALK_REMOVE_PLAYER to router"
		IPXManagerClass::Instance.Send_Second_Message(packet, TalkPacketSize, true);
	}
}

// gamemd 0x663DB0 OwnerTalkClass::Start_Router(unsigned char const *) (?)
bool OwnerTalkClass::Start_Router(unsigned char const * address)
{
	// A countdown and an address the executable makes and never reads
	// (0x6C8C40, 0x53ECB0) and the start-up information (GetStartupInfoA)
	// leave nothing behind.
	if (WinsockInterfaceClass::Instance->Slot_18() == 0) { // 0x887628 slot 18
		return false;
	}
	char command[256] = {};
	if (address == nullptr) {
		if (NodeNameType::Array.Count == 0) { // 0xA8DA84
			unsigned char const * const local = WinsockInterfaceClass::Instance->Slot_19(0); // slot 19
			std::snprintf(command, sizeof(command), "mphmd.exe %d.%d.%d.%d", local[0], local[1], local[2],
				local[3]); // sprintf 0x7C8EF4 with 0x839B84
		} else {
			IPXAddressClass const & first =
				*reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[0]->Address); // +0x28
			unsigned char network[4];
			unsigned char node[6];
			first.Get(network, node); // 0x53EDA0
			std::snprintf(command, sizeof(command), "mphmd.exe %d.%d.%d.%d", node[0], node[1], node[2], node[3]);
			UDPInterfaceClass::LoopbackAddress = first; // 0xA8DBB0, 12 bytes
			RouteServer::OwnPort &= ~0xFFFF;            // the word at 0xA8DBBC
		}
	} else {
		std::snprintf(command, sizeof(command), "mphmd.exe %d.%d.%d.%d", address[0], address[1], address[2],
			address[3]);
		IPXAddressClass const & first =
			*reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[0]->Address); // +0x28
		unsigned char network[4];
		unsigned char node[6];
		first.Get(network, node); // 0x53EDA0
		std::memcpy(node, address, 4);
		UDPInterfaceClass::LoopbackAddress.Set(network, node, 0); // 0x53ED20
		unsigned short port;
		std::memcpy(&port, NodeNameType::Array.Items[0]->Address, 2); // the address's first word
		UDPInterfaceClass::LoopbackAddress.SetPort(port); // 0x53F200
		RouteServer::OwnPort = (RouteServer::OwnPort & ~0xFFFF) | port; // the word at 0xA8DBBC
		RouteServer::Address = first; // 0xA8DBA4, 12 bytes
	}
	// The address's text (AsString) feeds a compiled-out print.
	// CreateProcessA 0x7E10DC, 0x8399EC: flags 0x200, GetStartupInfoA's
	// information (0x7E1264); the thread's handle is never closed.
	void * const process = Platform::Process_Create("mphmd.exe", command, Platform::CreateNewProcessGroup, true,
		nullptr);
	if (process == nullptr) {
		return false; // GetLastError feeds a compiled-out print
	}
	RouterProcess = process; // +0x1C
	Platform::Set_Focus(Game::hWnd); // SetFocus 0x7E13CC; 0xB73550
	// A countdown of 1800 ticks of SystemTimer (CDTimerClass on the system
	// clock, inlined).
	int const start = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	int const duration = 0x708;
	for (;;) {
		int left = duration;
		if (start != -1) {
			int const elapsed = static_cast<int>(SystemTimer::GetTime()) - start;
			if (elapsed >= left) {
				return false;
			}
			left -= elapsed;
		}
		if (left == 0) {
			return false;
		}
		Game::CallBack(); // 0x48D080
		unsigned char packet[0x400];
		int length = 0;
		IPXAddressClass from;
		unsigned short product = 0;
		if (IPXManagerClass::Instance.Get_Second_Message(packet, &length, &from, &product) != 0 // 0x541480
			&& packet[0] == TalkHello) {
			unknown_18 = true; // +0x18
			return true;
		}
	}
}

// gamemd 0x664440 OwnerTalkClass::Choose_Host() (?)
int OwnerTalkClass::Choose_Host()
{
	int host = SessionClass::Instance.unknown_3094; // 0xA8E2CC
	if (host == -1) {
		for (int i = 0; i < Connections.Count; ++i) { // +0x10
			ConnectionListStruct * const record = Connections.Items[i]; // +0x04
			if (record->IsActive && !record->IsHost) { // +0x29, +0x27
				host = record->ID;
				record->IsHost = true;
			}
		}
	} else {
		for (int i = 0; i < Connections.Count; ++i) {
			ConnectionListStruct * const record = Connections.Items[i];
			record->IsHost = record->ID == host;
		}
	}
	if (SessionClass::Instance.Am_I_Master(nullptr) || host == -1 // 0x697E70
		|| host != HouseClass::CurrentPlayer->ArrayIndex || NodeNameType::Array.Count < 3) { // 0xA83D4C +0x30; 0xA8DA84
		return host;
	}
	NodeNameType const * node = nullptr;
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		if (NodeNameType::Array.Items[i]->HouseIndex == host) { // +0x6F
			node = NodeNameType::Array.Items[i];
			break;
		}
	}
	if constexpr (Fixes::Enabled) {
		// FIX RouterHostNoNode: the executable reads the address of a null
		// node when no node has the host's house (the host is this
		// computer's player, whose node the lobby always has: a fault);
		// this starts no router then.
		if (node == nullptr) {
			return host;
		}
	}
	unsigned char network[4];
	unsigned char address[6];
	// The node's address (+0x28), null when no node was found (ECX 0).
	IPXAddressClass const * const where = node != nullptr ? reinterpret_cast<IPXAddressClass const *>(node->Address) : nullptr;
	where->Get(network, address); // 0x53EDA0
	Start_Router(address);
	return host;
}

// gamemd 0x664610 OwnerTalkClass::Wait_For_Router(unsigned, bool) (?)
bool OwnerTalkClass::Wait_For_Router(unsigned milliseconds, bool terminate)
{
	if (RouterProcess == nullptr) { // +0x1C
		return true;
	}
	if (Platform::Process_Wait(RouterProcess, milliseconds) == 0x102) { // WaitForMultipleObjects 0x7E113C; WAIT_TIMEOUT
		if (!terminate) {
			return false;
		}
		if (Platform::Process_Terminate(RouterProcess, 0) == 0) { // TerminateProcess 0x7E11B0
			return false; // GetLastError feeds a compiled-out print
		}
		RouterProcess = nullptr;
		return true;
	}
	RouterProcess = nullptr;
	return true;
}

// gamemd 0x663D60 OwnerTalkClass::GetChannel(int) const (?)
char OwnerTalkClass::GetChannel(int id) const
{
	if (id == -1) {
		return -1; // or al, 0xFF (the rest of EAX as it was)
	}
	for (int i = 0; i < Connections.Count; ++i) { // +0x10
		ConnectionListStruct const * const peer = Connections.Items[i]; // +0x04
		if (static_cast<int>(peer->ID) == id) { // movsx
			// The first record with the ID answers, whether or not its
			// channel is set.
			char const channel = static_cast<char>(peer->Channel); // +0x28
			return channel != 0 ? channel : static_cast<char>(-1);
		}
	}
	return -1;
}

// The list's vector functions: the template's bodies (each compared
// instruction for instruction with the GlobalPacketType * instantiation,
// runtime/lowervectors.cpp).
// gamemd 0x664A70 VectorClass<OwnerTalkClass::ConnectionListStruct *>::~VectorClass() (deleting)
// gamemd 0x664AC0 DynamicVectorClass<OwnerTalkClass::ConnectionListStruct *>::~DynamicVectorClass() (deleting)
template VectorClass<OwnerTalkClass::ConnectionListStruct *>::~VectorClass();
// gamemd 0x664810 VectorClass<OwnerTalkClass::ConnectionListStruct *>::operator==(VectorClass<OwnerTalkClass::ConnectionListStruct *> const &) const
template bool VectorClass<OwnerTalkClass::ConnectionListStruct *>::operator==(
	VectorClass<OwnerTalkClass::ConnectionListStruct *> const &) const;
// gamemd 0x664850 VectorClass<OwnerTalkClass::ConnectionListStruct *>::SetCapacity(int, OwnerTalkClass::ConnectionListStruct * *)
template bool VectorClass<OwnerTalkClass::ConnectionListStruct *>::SetCapacity(int, OwnerTalkClass::ConnectionListStruct * *);
// gamemd 0x664990 DynamicVectorClass<OwnerTalkClass::ConnectionListStruct *>::SetCapacity(int, OwnerTalkClass::ConnectionListStruct * *)
template bool DynamicVectorClass<OwnerTalkClass::ConnectionListStruct *>::SetCapacity(int, OwnerTalkClass::ConnectionListStruct * *);
// gamemd 0x664900 VectorClass<OwnerTalkClass::ConnectionListStruct *>::Clear()
template void VectorClass<OwnerTalkClass::ConnectionListStruct *>::Clear();
// gamemd 0x6647B0 DynamicVectorClass<OwnerTalkClass::ConnectionListStruct *>::Clear()
template void DynamicVectorClass<OwnerTalkClass::ConnectionListStruct *>::Clear();
// gamemd 0x664930 VectorClass<OwnerTalkClass::ConnectionListStruct *>::FindItemIndex(OwnerTalkClass::ConnectionListStruct * const &) const
template int VectorClass<OwnerTalkClass::ConnectionListStruct *>::FindItemIndex(
	OwnerTalkClass::ConnectionListStruct * const &) const;
// gamemd 0x664A40 DynamicVectorClass<OwnerTalkClass::ConnectionListStruct *>::FindItemIndex(OwnerTalkClass::ConnectionListStruct * const &) const
template int DynamicVectorClass<OwnerTalkClass::ConnectionListStruct *>::FindItemIndex(
	OwnerTalkClass::ConnectionListStruct * const &) const;
// gamemd 0x664970 VectorClass<OwnerTalkClass::ConnectionListStruct *>::GetItemIndex(OwnerTalkClass::ConnectionListStruct * const *) const
// gamemd 0x6647E0 VectorClass<OwnerTalkClass::ConnectionListStruct *>::GetItemIndex(OwnerTalkClass::ConnectionListStruct * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<OwnerTalkClass::ConnectionListStruct *>::GetItemIndex(
	OwnerTalkClass::ConnectionListStruct * const *) const;
// gamemd 0x664800 VectorClass<OwnerTalkClass::ConnectionListStruct *>::GetItem(int) const
template OwnerTalkClass::ConnectionListStruct * VectorClass<OwnerTalkClass::ConnectionListStruct *>::GetItem(int) const;

// gamemd 0x663CD0 OwnerTalkClass::GetChannel(IPXAddressClass const *) const (?)
char OwnerTalkClass::GetChannel(IPXAddressClass const * address) const
{
	if (address == nullptr) {
		return -1; // or al, 0xFF
	}
	if (address->IsBroadcast()) { // 0x53EE00
		return -1;
	}
	unsigned char network[4];
	unsigned char node[8]; // the six node bytes in an eight-byte local
	address->Get(network, node); // 0x53EDA0
	unsigned nodeWord = 0;
	std::memcpy(&nodeWord, node, sizeof nodeWord);
	for (int i = 0; i < Connections.Count; ++i) { // +0x10
		ConnectionListStruct const * const peer = Connections.Items[i]; // +0x04
		unsigned peerWord = 0;
		std::memcpy(&peerWord, peer->Address, sizeof peerWord); // +0x21
		if (nodeWord == peerWord) {
			return static_cast<char>(peer->Channel); // +0x28, as it is
		}
	}
	return 0;
}

// gamemd 0x664750 OwnerTalkClass::Send_Port_Blitz(unsigned char) (?)
void OwnerTalkClass::Send_Port_Blitz(unsigned char value)
{
	unsigned char packet[TalkPacketSize] = {};
	if (unknown_18) { // +0x18
		packet[0] = TalkPortBlitz;
		packet[1] = value;
		Debug::Log("Sending TALK_PORT_BLITZ to router\n"); // 0x839CEC; 0x4068E0
		IPXManagerClass::Instance.Send_Second_Message(packet, TalkPacketSize, true); // 0xA8E9C0; 0x541410
	}
}
