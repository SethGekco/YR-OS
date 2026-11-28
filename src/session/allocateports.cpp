// The internet game's port allocation (wave 22u, upper range;
// sessionclass.h).

#include "session/sessionclass.h"

#include "game/initialvalues.h"
#include "ipx/ipxaddressclass.h"
#include "platform/stricmp.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/vectorclass.h"
#include "session/nodenametype.h"
#include "text/convert.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace {

IPXAddressClass & Address_Of(NodeNameType * node)
{
	return *reinterpret_cast<IPXAddressClass *>(node->Address); // +0x28
}

// The word at the start of a node's address: its port under the port
// protocol (IPXAddressClass::SetPort writes it there).
unsigned short Port_Word(NodeNameType const * node)
{
	unsigned short port = 0;
	std::memcpy(&port, node->Address, sizeof(port)); // +0x28, a word
	return port;
}

// Whether the row's node has `name` (narrowed through the text ring,
// compared without regard to case). The node's Name is at +0, so an empty
// row hands the ring a null text, which answers null, and _stricmp reads
// through it (a fault), as in SessionClass::Row_Of_Node (FIX
// AllocatePortsEmptyRow in Allocate_Ports matches nothing instead).
bool Row_Has(SessionClass const & session, int row, char const * name)
{
	NodeNameType const * const entry = session.PlayerRowNodes[row]; // +0x2858, 0xA8DA90
	WideChar const * const text = entry != nullptr ? entry->Name : nullptr; // +0: the node pointer itself
	char const * const rowName = WideToCharRing(text); // 0x7350C0
	if constexpr (Fixes::Enabled) {
		if (rowName == nullptr) {
			return false; // FIX AllocatePortsEmptyRow (see Allocate_Ports)
		}
	}
	return Platform_Stricmp(name, rowName) == 0; // 0x7C8D20
}

// The player row showing `node`'s name: Row_Of_Node's search (0x69BC60,
// inline in the executable each time) for a node in hand; 0 when no row
// does. The node's name is narrowed anew for each row, as there.
int Row_Of(SessionClass const & session, NodeNameType const * node)
{
	for (int row = 0; row < 8; ++row) { // 0xA8DA90 .. 0xA8DAB0
		if (Row_Has(session, row, WideToCharRing(node->Name))) { // 0x7350C0
			return row;
		}
	}
	return 0;
}

// Whether `node` is this player's: its name is the WOL nickname.
bool Is_Me(NodeNameType const * node)
{
	return Platform_Stricmp(WideToCharRing(node->Name), // 0x7350C0
		InitialValues::g_b73e40.PeekBuffer()) == 0; // 0xB73E40, 0x7B5400; 0x7C8D20
}

} // namespace

// gamemd 0x69BD60 SessionClass::Allocate_Ports() (?)
void SessionClass::Allocate_Ports()
{
	// FIX AllocatePortsEmptyRow: the executable narrows an empty player
	// row's node (null) to a null text and _stricmp reads through it (a
	// fault) whenever a row search reaches an empty row; this lets the
	// empty row match nothing (Row_Has).
	int step = 1; // what the next moved player's port base is raised by
	DynamicVectorClass<NodeNameType *> order; // 0x5C5A30 (0, null), growth 10 (vtable 0x7EE370)
	Debug::Log("Allocating port numbers and local addresses\n"); // 0x83F840
	DynamicVectorClass<NodeNameType *> & nodes = NodeNameType::Array; // +0x283C, 0xA8DA74
	if (nodes.Count < 2) { // +0x284C
		return;
	}
	int names = 0;
	std::memset(SameNatNames, 0, sizeof(SameNatNames)); // +0x2E28, 0x48 words
	unknown_3018 = true; // +0x3018

	// Each node's port: the base of the row showing its name (row 0 when
	// none does, quirk kept).
	for (int i = 0; i < nodes.Count; ++i) {
		NodeNameType * const node = nodes.Items[i]; // +0x2840
		int const row = Row_Of(*this, node);
		Address_Of(node).SetPort(static_cast<unsigned short>(unknown_2FF8[row])); // +0x2FF8, the low word; 0x53F200
		Debug::Log("Allocated port for player %s - %s\n", WideToCharRing(node->Name), // 0x83F81C
			Address_Of(node).AsString(nullptr)); // 0x53F0E0
	}

	// The nodes ordered by Color, smallest first (the first of equals).
	// The flags are eight bytes on the executable's stack (0x38 below the
	// frame), by node and then by place in the order, indexed unchecked:
	// with more than eight nodes the executable writes on into its other
	// locals.
	char flags[8] = {};
	char * used = flags;
	std::vector<char> fixedFlags;
	if constexpr (Fixes::Enabled) {
		// FIX AllocatePortsFlagBound: the executable keeps eight flags on
		// its stack and writes past them (into the address copies and the
		// vector after them) with more than eight nodes; this keeps one
		// flag for each node.
		fixedFlags.assign(static_cast<std::size_t>(std::max(nodes.Count, 8)), 0);
		used = fixedFlags.data();
	}
	for (int round = 0; round < nodes.Count; ++round) {
		int best = 0x7FFFFFFF;
		int smallest = 0x7FFFFFFF;
		for (int i = 0; i < nodes.Count; ++i) {
			if (used[i] == 0 && nodes.Items[i]->Color < smallest) { // +0x53
				best = i;
				smallest = nodes.Items[i]->Color;
			}
		}
		if (best == 0x7FFFFFFF) {
			break;
		}
		used[best] = 1;
		order.AddItem(nodes.Items[best]); // inline in the executable (slot 2 to grow)
		if (order.Count == nodes.Count) {
			break;
		}
	}

	// Each pair on one computer, in that order; the later of a pair with
	// one port base is moved (its flag set) and passed over afterwards.
	std::fill(used, used + 8, 0); // the eight bytes cleared again
	if constexpr (Fixes::Enabled) {
		std::fill(fixedFlags.begin(), fixedFlags.end(), 0); // FIX AllocatePortsFlagBound (as above)
	}
	for (int s = 0; s < order.Count; ++s) {
		if (used[s] != 0) {
			continue;
		}
		IPXAddressClass const first = Address_Of(order.Items[s]); // copied (three words)
		for (int t = 0; t < order.Count; ++t) {
			if (t == s || used[t] != 0 || !first.IsSameNode(Address_Of(order.Items[t]))) { // 0x53EF30
				continue;
			}
			int const otherRow = Row_Of(*this, order.Items[t]);
			int const firstRow = Row_Of(*this, order.Items[s]);
			if (unknown_2FF8[otherRow] == unknown_2FF8[firstRow]) { // the whole words compared
				// The port: the base's low word plus the step's (a word sum).
				Address_Of(order.Items[t]).SetPort(static_cast<unsigned short>(
					static_cast<unsigned short>(unknown_2FF8[otherRow]) + static_cast<unsigned short>(step))); // 0x53F200
				++step;
				used[t] = 1;
				Debug::Log("Adjusted port number to %d for player %s\n", (step & 0xFFFF) - 1, // 0x83F7F0
					WideToCharRing(order.Items[t]->Name));
			} else {
				Debug::Log("Two player behand the same NAT but they are using different port bases anyway\n"); // 0x83F7A0
			}
			// This player's partner's name kept, whichever side this player
			// is on (a partner met from both sides is kept twice, quirk
			// kept). The executable copies with an unbounded strcpy (inline)
			// into the next 0x24-byte slot, with no bound on the slots: a
			// ninth name runs on past SameNatNames.
			for (int side = 0; side < 2; ++side) {
				NodeNameType * const mine = order.Items[side == 0 ? s : t];
				NodeNameType * const partner = order.Items[side == 0 ? t : s];
				if (!Is_Me(mine)) {
					continue;
				}
				char * const slot = SameNatNames[0] + names * sizeof(SameNatNames[0]); // +0x2E28 + names * 0x24
				++names;
				char const * const partnerName = WideToCharRing(partner->Name); // 0x7350C0
				if constexpr (Fixes::Enabled) {
					// FIX AllocatePortsNameBound: the executable strcpy's the
					// name into the next slot with no bound on the slots (a
					// ninth name runs past SameNatNames into the fields
					// after it); this drops a name past the eighth slot and
					// cuts one to its 0x24 bytes.
					if (names - 1 < 8) {
						std::strncpy(slot, partnerName, sizeof(SameNatNames[0]) - 1);
					}
					continue;
				}
				std::strcpy(slot, partnerName);
			}
		}
	}

	// A local port asked for: the first node's, and that of the row showing
	// its name (row 0 when none does).
	if (unknown_301C != 0) { // +0x301C
		Debug::Log("Using %d for local port\n", unknown_301C); // 0x83F784
		unsigned short const port = static_cast<unsigned short>(unknown_301C); // the low word
		Address_Of(nodes.Items[0]).SetPort(port); // 0x53F200
		NodeNameType * const shown = PlayerRowNodes[Row_Of(*this, nodes.Items[0])]; // +0x2858
		bool skip = false;
		if constexpr (Fixes::Enabled) {
			// FIX AllocatePortsEmptyRowPort: the executable sets the port of
			// the row's node unchecked (through null + 0x28 for an empty row
			// 0, a fault); this passes an empty row over.
			skip = shown == nullptr;
		}
		if (!skip) {
			Address_Of(shown).SetPort(port);
		}
	}

	// Each node's port word into Ports, 1234 for none. Ports holds eight;
	// the executable writes on past them for a ninth node.
	for (int i = 0; i < nodes.Count; ++i) {
		if constexpr (Fixes::Enabled) {
			// FIX AllocatePortsPortsBound: the executable writes a port word
			// for every node, past the eight of Ports (into the fields
			// after it) for a ninth; this stops at eight.
			if (i >= 8) {
				break;
			}
		}
		unsigned short const port = Port_Word(nodes.Items[i]);
		unsigned short * const word = Ports + i; // +0x307A, unchecked
		*word = port != 0 ? port : 0x4D2;
	}

	// The players on this computer's IP (the first node's) are reached at
	// their local address: for each row showing a player's name, that
	// row's address (unknown_2994) gives the node, the port kept. (The
	// executable also copies the first node's node bytes into a local
	// nobody reads; dropped.)
	IPXAddressClass const own = Address_Of(nodes.Items[0]); // copied (three words)
	for (int i = 1; i < nodes.Count; ++i) {
		NodeNameType * const node = nodes.Items[i];
		if (!own.IsSameNode(Address_Of(node))) { // 0x53EF30
			continue;
		}
		Debug::Log("%s has the same IP address as me\n", WideToCharRing(node->Name)); // 0x83F760
		for (int row = 0; row < 8; ++row) {
			if (!Row_Has(*this, row, WideToCharRing(node->Name))) {
				continue;
			}
			unsigned char local[6];
			unknown_2994[row].GetNode(local); // +0x2994, 0xC apart; 0x53EDC0
			IPXAddressClass & address = Address_Of(node);
			// The executable passes a null network number, which Set reads
			// only under the network protocol (1): a fault there.
			unsigned char network[4];
			unsigned char const * networkArgument = nullptr;
			if constexpr (Fixes::Enabled) {
				// FIX AllocatePortsNullNetwork: the executable hands Set a
				// null network number, read through under the network
				// protocol (a fault); this passes the address's own number
				// (kept as it is).
				std::memcpy(network, address.NetworkNumber, sizeof(network));
				networkArgument = network;
			}
			address.Set(networkArgument, local, Port_Word(node)); // 0x53ED20
			Debug::Log("Talking to NAT player %s on IP address %s\n", WideToCharRing(node->Name), // 0x83F734
				address.AsString(nullptr)); // 0x53F0E0
		}
	}

	// The interface's sockets made again on the first port. Slots 28 and
	// 23 are UDPInterfaceClass's; the executable calls them on whatever
	// interface there is (IPXInterfaceClass's vtable has 23 slots: past
	// it for another one).
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628, read again for each call
		bool udpSlots = true;
		if constexpr (Fixes::Enabled) {
			// FIX AllocatePortsUdpSlots: the executable calls slots 28 and
			// 23 on any interface (past the end of IPXInterfaceClass's
			// vtable, a call through whatever follows it, which C++ cannot
			// reproduce); this calls them only on a UDP interface.
			udpSlots = dynamic_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance) != nullptr;
		}
		if (udpSlots) {
			auto * const udp = static_cast<UDPInterfaceClass *>(WinsockInterfaceClass::Instance);
			udp->Close_Spare_Sockets(); // slot 28 (+0x70)
			// The executable's argument has a left-over high word; OpenSocket
			// reads the low word only.
			udp->OpenSocket(Ports[0]); // slot 23 (+0x5C)
		}
		WinsockInterfaceClass::Instance->StartListening(); // slot 7 (+0x1C)
	}
}
