// A network player's lost connection (wave 19a, network pass:
// SessionClass::Destroy_Connection 0x5DA750). Three human houses, "alpha"
// (index 0, the player at this computer), "beta" and "gamma"; three lobby
// nodes (beta's, gamma's, alpha's, with ports 0x1111, 0x2222, 0x3333),
// beta's node in player row 3; the manager's connections to beta (id 1)
// and gamma (id 2). The line for the error ("lost" 1, "left" 0, none
// else) in the colour of the house's country; the connection deleted; an
// error puts the house out at frame 0 and queues a RemovePlayer event
// later; on the internet a tournament puts a leaver out and the route
// server is told; the master's leaving makes a new host (the fallback
// host 2 here: the route server's address and port from its node, the
// master's name and id); the node deleted, its row an open slot, its port
// taken out, the player count lowered. Expected values by hand from the
// disassembly.
// VERIFIES 0x5DA750
#include "w15a_ownedfont.h"

#include "bitfont/bitfont.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "messagelist/messagelistclass.h"
#include "rules/rulesclass.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/netshare.h"
#include "ui/textlabelclass.h"

#include <cstdio>
#include <cstring>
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

HouseClass * Houses[3] = {};
NodeNameType * Nodes[3] = {};

// A font with a glyph for a .. z and the space, as tests/w18m_housedefeat_test.cpp.
std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[2 * 4] = {4, 0, 0, 0, 3, 0, 0, 0};
BitFont::InternalData fontData{};

void Make_Font(BitFont & font)
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = bitmaps;
	for (int i = 0; i < 26; ++i) {
		symbols[static_cast<std::size_t>(u'a' + i)] = 1;
	}
	symbols[u' '] = 2;
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

void Load_Strings()
{
	static char const * const labels[2] = {"TXT_CONNECTION_LOST", "TXT_LEFT_GAME"};
	static char16_t const * const texts[2] = {u"%s lost", u"%s left"};
	StringTable::Labels = new CSFLabel[2]{};
	StringTable::Values = new WideChar *[2];
	StringTable::ExtraValues = new char *[2];
	for (int i = 0; i < 2; ++i) {
		std::strcpy(StringTable::Labels[i].Name, labels[i]);
		StringTable::Labels[i].NumValues = 1;
		StringTable::Labels[i].FirstValueIndex = i;
		StringTable::Values[i] = new WideChar[8];
		for (int c = 0; c < 8; ++c) {
			StringTable::Values[i][c] = texts[i][c];
		}
		StringTable::ExtraValues[i] = nullptr;
	}
	StringTable::LabelCount = 2;
	StringTable::ValueCount = 2;
	StringTable::IsLoaded = true;
}

void Copy(WideChar * out, char16_t const * name)
{
	for (int i = 0;; ++i) {
		out[i] = name[i];
		if (name[i] == 0) {
			break;
		}
	}
}

bool Same(WideChar const * text, char16_t const * expected)
{
	for (int i = 0;; ++i) {
		if (text[i] != expected[i]) {
			return false;
		}
		if (expected[i] == 0) {
			return true;
		}
	}
}

std::vector<TextLabelClass *> Lines()
{
	std::vector<TextLabelClass *> lines;
	for (LinkClass * label = MessageListClass::Instance.MessageList; label != nullptr; label = label->GetNext()) {
		lines.push_back(static_cast<TextLabelClass *>(label));
	}
	return lines;
}

bool OnlyLineIs(char16_t const * text)
{
	std::vector<TextLabelClass *> const lines = Lines();
	return lines.size() == 1 && Same(lines[0]->Text, text) && lines[0]->ColorSchemeIndex == 9;
}

unsigned char const NodeAddresses[3][10] = {
	{1, 1, 1, 1, 10, 0, 0, 2, 0x12, 0x34},
	{2, 2, 2, 2, 10, 0, 0, 3, 0x56, 0x78},
	{3, 3, 3, 3, 10, 0, 0, 1, 0x9A, 0xBC},
};

// Everything as the file comment says; the event queue and the message
// list empty; a LAN game at frame 5.
void Fresh()
{
	SessionClass & session = SessionClass::Instance;
	for (HouseClass * house : Houses) {
		house->IsHumanPlayer = true;
		house->IsGameOver = house->IsWinner = house->IsLoser = false;
	}
	NodeNameType::Array.Clear(); // the nodes a case left are not freed: few bytes
	char16_t const * const names[3] = {u"beta", u"gamma", u"alpha"};
	for (int i = 0; i < 3; ++i) {
		Nodes[i] = new NodeNameType();
		Copy(Nodes[i]->Name, names[i]);
		std::memcpy(Nodes[i]->Address, NodeAddresses[i], 10);
		Nodes[i]->HouseIndex = i == 2 ? 0 : i + 1;
		NodeNameType::Array.AddItem(Nodes[i]);
	}
	for (NodeNameType *& row : session.PlayerRowNodes) {
		row = nullptr;
	}
	session.PlayerRowNodes[3] = Nodes[0];
	for (int i = 0; i < 8; ++i) {
		session.Ports[i] = static_cast<unsigned short>(0x1111 * (i + 1));
	}
	session.MPlayerCount = 3;
	session.GameMode = 3;
	session.ChoosingHost = false;
	session.MasterPlayerID = 0;
	session.unknown_3094 = 2;
	Game::Network::UseRouteServer = false;
	WOL::Tournament = 0;
	Unsorted::CurrentFrame = 5;

	IPXManagerClass & manager = IPXManagerClass::Instance;
	for (int i = 0; i < 2; ++i) {
		auto * const connection = new IPXConnClass;
		connection->ID = i + 1;
		manager.Connection[i] = connection;
	}
	manager.NumConnections = 2;
	manager.IPXStatus = 1;

	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
	MessageListClass::Instance.Init(10, 20, 4, 100, 0, 5, 5, 0, 0, 0, 2000);
}

// The manager's connections left after the case (the rest deleted).
std::vector<int> Connection_IDs()
{
	IPXManagerClass & manager = IPXManagerClass::Instance;
	std::vector<int> ids;
	for (int i = 0; i < manager.NumConnections; ++i) {
		ids.push_back(manager.Connection[i]->ID);
	}
	return ids;
}

void Drop_Connections()
{
	IPXManagerClass & manager = IPXManagerClass::Instance;
	for (int i = 0; i < manager.NumConnections; ++i) {
		delete manager.Connection[i];
	}
	for (auto *& connection : manager.Connection) {
		connection = nullptr;
	}
	manager.NumConnections = 0;
	manager.IPXStatus = 0;
}

bool Beta_Node_Gone()
{
	SessionClass const & session = SessionClass::Instance;
	return NodeNameType::Array.Count == 2 && NodeNameType::Array.Items[0] == Nodes[1]
		&& NodeNameType::Array.Items[1] == Nodes[2] && session.PlayerRowNodes[3] == NetShare::OpenSlot
		&& session.Ports[0] == 0x2222 && session.Ports[1] == 0x3333 && session.Ports[6] == 0x8888
		&& session.Ports[7] == 0x8888;
}

bool Removal_Queued(int id)
{
	EventClass const & event = EventClass::OutList[0];
	return EventClass::OutList.Count == 1 && event.Type == EventType::RemovePlayer && event.HouseIndex == 0
		&& event.RemovePlayer.HouseID == id;
}

void TestLost()
{
	Fresh();
	SessionClass & session = SessionClass::Instance;
	SessionClass::Destroy_Connection(1, 1);
	Check("lost: the line", OnlyLineIs(u"beta lost"));
	Check("lost: the connection deleted", Connection_IDs() == std::vector<int>{2});
	Check("lost: the removal queued, the house not out", Removal_Queued(1) && !Houses[1]->IsGameOver);
	Check("lost: the node, the row, the port", Beta_Node_Gone());
	Check("lost: one player fewer, no host chosen", session.MPlayerCount == 2 && !session.ChoosingHost);
	Drop_Connections();

	// Before the first frame the house is put out at once.
	Fresh();
	Unsorted::CurrentFrame = 0;
	SessionClass::Destroy_Connection(2, 1);
	Check("frame 0: the line", OnlyLineIs(u"gamma lost"));
	Check("frame 0: out, nothing queued", Houses[2]->IsGameOver && EventClass::OutList.Count == 0);
	Check("frame 0: gamma's node gone", NodeNameType::Array.Count == 2 && NodeNameType::Array.Items[0] == Nodes[0]
		&& session.Ports[0] == 0x1111 && session.Ports[1] == 0x3333 && session.PlayerRowNodes[3] == Nodes[0]);
	Check("frame 0: the connection deleted", Connection_IDs() == std::vector<int>{1});
	Drop_Connections();
}

void TestLeft()
{
	Fresh();
	SessionClass & session = SessionClass::Instance;
	SessionClass::Destroy_Connection(1, 0);
	Check("left: the line", OnlyLineIs(u"beta left"));
	Check("left: nothing queued, not out", EventClass::OutList.Count == 0 && !Houses[1]->IsGameOver);
	Check("left: the node", Beta_Node_Gone() && session.MPlayerCount == 2);
	Drop_Connections();

	// Another error: no line, the removal queued.
	Fresh();
	SessionClass::Destroy_Connection(1, 7);
	Check("7: no line", Lines().empty());
	Check("7: the removal queued", Removal_Queued(1));
	Drop_Connections();

	// A computer house: nothing.
	Fresh();
	Houses[1]->IsHumanPlayer = false;
	SessionClass::Destroy_Connection(1, 1);
	Check("a computer: nothing", Lines().empty() && EventClass::OutList.Count == 0 && NodeNameType::Array.Count == 3
		&& Connection_IDs() == (std::vector<int>{1, 2}) && session.MPlayerCount == 3);
	Drop_Connections();
}

void TestInternet()
{
	SessionClass & session = SessionClass::Instance;
	OwnerTalkClass & talk = OwnerTalkClass::Instance;
	using Record = OwnerTalkClass::ConnectionListStruct;
	auto const records = [&talk]() {
		talk.Connections.Clear();
		for (int i = 0; i < 3; ++i) {
			Record * const record = new Record;
			record->ID = static_cast<signed char>(i);
			record->IsActive = true;
			record->IsHost = i == 1;
			talk.Connections.AddItem(record);
		}
	};

	// A tournament: the leaver is out; no route server: nothing more.
	Fresh();
	session.GameMode = 4;
	WOL::Tournament = 1;
	SessionClass::Destroy_Connection(1, 0);
	Check("tournament: out", Houses[1]->IsGameOver && EventClass::OutList.Count == 0);
	Check("tournament: the node", Beta_Node_Gone() && !session.ChoosingHost);
	Drop_Connections();

	// The route server: the master leaves, the fallback host takes over.
	Fresh();
	records();
	session.GameMode = 4;
	session.MasterPlayerID = 1;
	Game::Network::UseRouteServer = true;
	IPXGlobalConnClass second{4, 4, 0x200, 0xBB, 0x4444};
	IPXManagerClass::Instance.IPXGlobalConn2 = &second;
	RouteServer::OwnPort = 0x7FFF5555;
	IPXAddressClass const savedRoute = RouteServer::Address;
	SessionClass::Destroy_Connection(1, 0);
	Check("master left: the line, not out", OnlyLineIs(u"beta left") && !Houses[1]->IsGameOver);
	Check("master left: told to the route server", !talk.Connections.Items[1]->IsActive);
	Check("master left: a host chosen (the flag stays)", session.ChoosingHost);
	Check("master left: the fallback host marked", !talk.Connections.Items[0]->IsHost
		&& !talk.Connections.Items[1]->IsHost && talk.Connections.Items[2]->IsHost);
	Check("master left: the route server's port from the host's node", RouteServer::OwnPort == 0x7FFF2222);
	Check("master left: the route server's address the host node's",
		std::memcmp(RouteServer::Address.NetworkNumber, NodeAddresses[1], 4) == 0
			&& std::memcmp(RouteServer::Address.NodeAddress, NodeAddresses[1] + 4, 6) == 0);
	Check("master left: the second connection's address too",
		std::memcmp(second.Address.NodeAddress, NodeAddresses[1] + 4, 6) == 0);
	Check("master left: the master's name and id", Same(session.MasterPlayerName, u"gamma")
		&& session.MasterPlayerID == 2);
	Check("master left: the node", Beta_Node_Gone() && session.MPlayerCount == 2);
	Drop_Connections();

	// Not the master: the removal queued, no host chosen; the route server
	// told when the node goes.
	Fresh();
	records();
	session.GameMode = 4;
	session.MasterPlayerID = 0;
	Game::Network::UseRouteServer = true;
	RouteServer::OwnPort = 0x7FFF5555;
	SessionClass::Destroy_Connection(1, 1);
	Check("not the master: the removal queued", Removal_Queued(1));
	Check("not the master: no host chosen", !session.ChoosingHost && RouteServer::OwnPort == 0x7FFF5555
		&& session.MasterPlayerID == 0 && talk.Connections.Items[0]->IsActive);
	Check("not the master: told to the route server", !talk.Connections.Items[1]->IsActive);
	Check("not the master: the node", Beta_Node_Gone());
	Drop_Connections();

	IPXManagerClass::Instance.IPXGlobalConn2 = nullptr;
	RouteServer::Address = savedRoute;
	RouteServer::OwnPort = 0;
	Game::Network::UseRouteServer = false;
	WOL::Tournament = 0;
	talk.Reset();
}

} // namespace

int main()
{
	static RulesClass rules;
	rules.MessageDelay = 0.5;
	RulesClass::Instance = &rules;
	static BitFont font;
	Make_Font(font);
	BitFont::Instance = &font;
	Load_Strings();

	auto * const country = new HouseTypeClass; // left alive (see w17n_mainloop_test)
	country->ColorSchemeIndex = 9;
	char16_t const * const names[3] = {u"alpha", u"beta", u"gamma"};
	for (int i = 0; i < 3; ++i) {
		Houses[i] = new HouseClass; // left alive
		Houses[i]->ArrayIndex = i;
		Houses[i]->Type = country;
		Houses[i]->ColorSchemeIndex = 5 + i; // not the colour used
		Copy(Houses[i]->UIName, names[i]);
	}
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = Houses;
	HouseClass::ArrayCount = 3;
	HouseClass::CurrentPlayer = Houses[0];

	TestLost();
	TestLeft();
	TestInternet();

	MessageListClass::Instance.Init(10, 20, 4, 100, 0, 5, 5, 0, 0, 0, 2000);
	NodeNameType::Array.Clear();
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
	SessionClass & session = SessionClass::Instance;
	for (NodeNameType *& row : session.PlayerRowNodes) {
		row = nullptr;
	}
	session.GameMode = 0;
	session.MPlayerCount = 0;
	session.MasterPlayerID = -1;
	session.ChoosingHost = false;
	Unsorted::CurrentFrame = 0;
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = nullptr;
	RulesClass::Instance = nullptr;
	BitFont::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
