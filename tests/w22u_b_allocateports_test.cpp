// VERIFIES 0x69BD60
// SessionClass::Allocate_Ports (wave 22u, upper range): nothing below two
// lobby nodes; otherwise SameNatNames emptied, unknown_3018 set, each
// node's port the base (unknown_2FF8) of the row showing its name (row 0
// when none does), the nodes ordered by Color and each pair on one IP with
// one port base moved (base + 1, 2, ...), this player's partners' names
// kept (twice when met from both sides; not at all once this player has
// been moved), the local port given to the first node and its row's node,
// Ports from the port words (1234 for 0), the players on this computer's
// IP given their rows' local addresses, and a UDP interface's sockets
// made again on the first port. Expected values by hand from the
// disassembly (the pairs walked by hand in the comments).

#include "game/initialvalues.h"
#include "ipx/ipxaddressclass.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The interface's three calls noted, nothing opened.
struct RecordingUdp : UDPInterfaceClass
{
	void Close_Spare_Sockets() override { Calls.push_back("close spares"); }
	bool OpenSocket(int port) override
	{
		Calls.push_back("open " + std::to_string(port));
		return true;
	}
	bool StartListening() override
	{
		Calls.push_back("listen");
		return true;
	}

	std::vector<std::string> Calls;
};

IPXAddressClass & Address(NodeNameType & node)
{
	return *reinterpret_cast<IPXAddressClass *>(node.Address);
}

unsigned short Port(NodeNameType const & node)
{
	return static_cast<unsigned short>(node.Address[0] | (node.Address[1] << 8));
}

bool Node_Is(NodeNameType const & node, int a, int b, int c, int d, int e, int f)
{
	unsigned char const want[6] = {static_cast<unsigned char>(a), static_cast<unsigned char>(b),
		static_cast<unsigned char>(c), static_cast<unsigned char>(d), static_cast<unsigned char>(e),
		static_cast<unsigned char>(f)};
	return std::memcmp(node.Address + 4, want, 6) == 0;
}

// A node named `name` on internet address a.b.c.d (node bytes 4 and 5
// `tail`), port 1, of colour `color`.
void Make(NodeNameType & node, char16_t const * name, int a, int b, int c, int d, int tail, int color)
{
	node = NodeNameType{};
	for (int i = 0; name[i] != 0; ++i) {
		node.Name[i] = name[i];
	}
	unsigned char const ip[6] = {static_cast<unsigned char>(a), static_cast<unsigned char>(b),
		static_cast<unsigned char>(c), static_cast<unsigned char>(d), static_cast<unsigned char>(tail),
		static_cast<unsigned char>(tail)};
	unsigned char const network[4] = {};
	Address(node).Set(network, ip, 1);
	node.Color = color;
}

NodeNameType Me, Bob, Cat, Dan, Eve, Zed, Open, MeCopy;

void Reset()
{
	SessionClass & session = SessionClass::Instance;
	NodeNameType::Array.Clear();
	for (int row = 0; row < 8; ++row) {
		session.PlayerRowNodes[row] = &Open;
		session.unknown_2FF8[row] = 9000;
		session.Ports[row] = static_cast<unsigned short>(70 + row);
		unsigned char const local[6] = {192, 168, 0, static_cast<unsigned char>(row), 7, 7};
		unsigned char const network[4] = {};
		session.unknown_2994[row].Set(network, local, 0);
	}
	std::memset(session.SameNatNames, 'x', sizeof(session.SameNatNames));
	session.unknown_3018 = false;
	session.unknown_301C = 0;
	Make(Open, u"Open", 1, 1, 1, 1, 1, 9);
	InitialValues::g_b73e40 = "me";
}

bool Names(std::vector<std::string> const & want)
{
	SessionClass const & session = SessionClass::Instance;
	for (int slot = 0; slot < 8; ++slot) {
		char const * const name = session.SameNatNames[slot];
		if (slot < static_cast<int>(want.size())) {
			if (std::strncmp(name, want[slot].c_str(), 0x24) != 0) {
				return false;
			}
			continue;
		}
		for (int i = 0; i < 0x24; ++i) {
			if (name[i] != 0) {
				return false;
			}
		}
	}
	return true;
}

void TestOneNode()
{
	Reset();
	SessionClass & session = SessionClass::Instance;
	Make(Me, u"Me", 10, 0, 0, 1, 1, 0);
	NodeNameType::Array.AddItem(&Me);
	session.PlayerRowNodes[1] = &Me;
	session.Allocate_Ports();
	Check("one node: nothing", !session.unknown_3018 && session.SameNatNames[7][0x23] == 'x'
		&& session.Ports[0] == 70 && Port(Me) == 1);
}

// Me first in the order. Rows: 0 Cat (5000), 1 Me (6000), 2 Bob (6000),
// 3 Dan (0), 4 Eve (6500), 5-7 Open; Zed has no row (row 0's base).
// Order by Color: Me, Dan, Bob, Cat, Eve, Zed. Pairs: Me-Bob one base, Bob
// moved to 6001 ("Bob" kept); Me-Eve two bases ("Eve" kept); Dan-Cat and
// Cat-Dan two bases; Eve-Me two bases ("Eve" kept again).
void TestMeFirst()
{
	Reset();
	SessionClass & session = SessionClass::Instance;
	Make(Me, u"Me", 10, 0, 0, 1, 1, 0);
	Make(Bob, u"Bob", 10, 0, 0, 1, 2, 2);
	Make(Cat, u"Cat", 20, 0, 0, 2, 3, 3);
	Make(Dan, u"Dan", 20, 0, 0, 2, 4, 1);
	Make(Eve, u"Eve", 10, 0, 0, 1, 5, 4);
	Make(Zed, u"Zed", 30, 0, 0, 3, 6, 5);
	for (NodeNameType * node : {&Me, &Bob, &Cat, &Dan, &Eve, &Zed}) {
		NodeNameType::Array.AddItem(node);
	}
	NodeNameType * const rows[5] = {&Cat, &Me, &Bob, &Dan, &Eve};
	int const bases[5] = {5000, 6000, 6000, 0, 6500};
	for (int row = 0; row < 5; ++row) {
		session.PlayerRowNodes[row] = rows[row];
		session.unknown_2FF8[row] = bases[row];
	}
	RecordingUdp * const udp = new RecordingUdp;
	WinsockInterfaceClass::Instance = udp;
	session.Allocate_Ports();
	Check("me first: marked", session.unknown_3018);
	Check("me first: ports by row (Zed's row 0), Bob moved", Port(Me) == 6000 && Port(Bob) == 6001
		&& Port(Cat) == 5000 && Port(Dan) == 0 && Port(Eve) == 6500 && Port(Zed) == 5000);
	Check("me first: the partners' names (Eve twice), the rest emptied", Names({"Bob", "Eve", "Eve"}));
	Check("me first: Ports (1234 for Dan's 0), the last two kept", session.Ports[0] == 6000
		&& session.Ports[1] == 6001 && session.Ports[2] == 5000 && session.Ports[3] == 0x4D2
		&& session.Ports[4] == 6500 && session.Ports[5] == 5000 && session.Ports[6] == 76 && session.Ports[7] == 77);
	Check("me first: Bob and Eve at their rows' local addresses, ports kept",
		Node_Is(Bob, 192, 168, 0, 2, 7, 7) && Node_Is(Eve, 192, 168, 0, 4, 7, 7) && Port(Bob) == 6001
		&& Port(Eve) == 6500 && Bob.Address[2] == 0 && Bob.Address[3] == 0);
	Check("me first: the others' addresses kept", Node_Is(Me, 10, 0, 0, 1, 1, 1) && Node_Is(Cat, 20, 0, 0, 2, 3, 3)
		&& Node_Is(Dan, 20, 0, 0, 2, 4, 4) && Node_Is(Zed, 30, 0, 0, 3, 6, 6));
	Check("me first: the interface's sockets again on 6000",
		udp->Calls == std::vector<std::string>{"close spares", "open 6000", "listen"});
	WinsockInterfaceClass::Instance = nullptr;
	delete udp;
}

// Me second in the order (Bob 0, Me 1, Eve 2; one IP, one base 6000): Me
// moved to 6001 ("Bob" kept), Eve to 6002, and Eve's name not kept (Me is
// passed over once moved). Me's row shows a copy named "ME"; the local
// port 4321 goes to Me and that copy. No interface.
void TestMeSecond()
{
	Reset();
	SessionClass & session = SessionClass::Instance;
	Make(Me, u"Me", 10, 0, 0, 1, 1, 1);
	Make(Bob, u"Bob", 10, 0, 0, 1, 2, 0);
	Make(Eve, u"Eve", 10, 0, 0, 1, 5, 2);
	Make(MeCopy, u"ME", 10, 0, 0, 1, 9, 7);
	for (NodeNameType * node : {&Me, &Bob, &Eve}) {
		NodeNameType::Array.AddItem(node);
	}
	session.PlayerRowNodes[0] = &Bob;
	session.PlayerRowNodes[1] = &MeCopy;
	session.PlayerRowNodes[2] = &Eve;
	for (int row = 0; row < 3; ++row) {
		session.unknown_2FF8[row] = 6000;
	}
	session.unknown_301C = 4321;
	session.Allocate_Ports();
	Check("me second: Me's partner only", Names({"Bob"}));
	Check("me second: the local port to Me and its row's node, Eve moved", Port(Me) == 4321
		&& Port(MeCopy) == 4321 && Port(Bob) == 6000 && Port(Eve) == 6002);
	Check("me second: Ports", session.Ports[0] == 4321 && session.Ports[1] == 6000 && session.Ports[2] == 6002
		&& session.Ports[3] == 73);
	Check("me second: Bob and Eve local", Node_Is(Bob, 192, 168, 0, 0, 7, 7) && Node_Is(Eve, 192, 168, 0, 2, 7, 7)
		&& Node_Is(Me, 10, 0, 0, 1, 1, 1));
}

} // namespace

int main()
{
	int const protocol = IPXAddressClass::Protocol;
	IPXAddressClass::Protocol = IPXAddressClass::ProtocolPort;
	TestOneNode();
	TestMeFirst();
	TestMeSecond();

	SessionClass & session = SessionClass::Instance;
	NodeNameType::Array.Clear();
	for (int row = 0; row < 8; ++row) {
		session.PlayerRowNodes[row] = nullptr;
		session.unknown_2FF8[row] = 0;
		session.Ports[row] = 0;
		session.unknown_2994[row] = IPXAddressClass();
	}
	std::memset(session.SameNatNames, 0, sizeof(session.SameNatNames));
	session.unknown_301C = 0;
	InitialValues::g_b73e40 = Wstring();
	IPXAddressClass::Protocol = protocol;
	if (failures == 0) {
		std::printf("w22u_b_allocateports: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
