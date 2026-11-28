// VERIFIES 0x5E87A0 (NetShare::MakePlaceholders)
// VERIFIES 0x5E93F0 (NetShare::IsPlayerNode)
// VERIFIES 0x5E9440 (NetShare::IsAINode)
// VERIFIES 0x5E9470 (NetShare::IsTakenNode)
// VERIFIES 0x5E94D0 (NetShare::CountAIRows)
// VERIFIES 0x5E9560 (NetShare::NoOpenObserverRow)
// VERIFIES 0x5EDDE0 (NetShare::EnableOwnRow)
// VERIFIES 0x5E9580 (NetShare::ObserverRowTaken)
// VERIFIES 0x5E9240 (NetShare::PlaceNode)
// VERIFIES 0x5E9290 (NetShare::FreeRowOfAddress)
// VERIFIES 0x5E9340 (NetShare::FreeRowOfName)
// VERIFIES 0x5E8AE0 (NetShare::ResetRows)
// VERIFIES 0x5E8D90 (NetShare::SetRowNode)
// VERIFIES 0x5E8D00 (NetShare::RowOfName)
// VERIFIES 0x5E8D40 (NetShare::RowOfFirstNode)
// VERIFIES 0x5E96A0 (NetShare::ColorTaken)
// VERIFIES 0x5E9720 (NetShare::StartTaken)
// VERIFIES 0x5E98F0 (NetShare::RowControlId)
// VERIFIES 0x5E9950 (NetShare::ControlRow)
// VERIFIES 0x5E99C0 (NetShare::RowText)
// VERIFIES 0x5E8BF0 (NetShare::FindNode)
// VERIFIES 0x5C6120 (NetShare::DeleteNodes)
// VERIFIES 0x5E8A20 (NetShare::DeletePlaceholders)
//
// The player rows of the multiplayer setup, wave 17b (middle range).
// Expected values by hand from the pseudocode: the placeholders' names are
// the string table's texts (a table holding the seven GUI labels; the row
// texts' STT labels are missing, so they read "MISSING:'label'"), the
// rows' counts follow the game mode and the WOL tournament flags.
#include "ipx/ipxaddressclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <new>
#include <string>
#include <utility>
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

bool WideIs(WideChar const * text, char const * expected)
{
	if (text == nullptr) {
		return false;
	}
	for (;; ++text, ++expected) {
		if (*text != static_cast<WideChar>(static_cast<unsigned char>(*expected))) {
			return false;
		}
		if (*expected == 0) {
			return true;
		}
	}
}

void SetName(NodeNameType & node, char const * name)
{
	int i = 0;
	for (; name[i] != 0; ++i) {
		node.Name[i] = static_cast<WideChar>(name[i]);
	}
	node.Name[i] = 0;
}

NodeNameType *(&Rows)[8] = SessionClass::Instance.PlayerRowNodes;

// Fills the rows with a pattern: `nodes` in order.
void FillRows(std::initializer_list<NodeNameType *> nodes)
{
	int i = 0;
	for (NodeNameType * node : nodes) {
		Rows[i++] = node;
	}
	for (; i < 8; ++i) {
		Rows[i] = nullptr;
	}
}

void TestPlaceholders()
{
	NetShare::MakePlaceholders();
	char const * const texts[7] = {"Open", "Closed", "Easy", "Normal", "Hard", "Waiting", "Observer"};
	NodeNameType * const nodes[7] = {NetShare::OpenSlot, NetShare::ClosedSlot, NetShare::EasyAISlot,
		NetShare::NormalAISlot, NetShare::HardAISlot, NetShare::WaitingSlot, NodeNameType::OpenObserverSlot};
	for (int i = 0; i < 7; ++i) {
		Check(("placeholder name " + std::string(texts[i])).c_str(),
			WideIs(NetShare::PlaceholderNames[i], texts[i]) && nodes[i] != nullptr
				&& WideIs(nodes[i]->Name, texts[i]));
		// The broadcast address (protocol 1: all ten bytes 0xFF).
		IPXAddressClass const & address = reinterpret_cast<IPXAddressClass const &>(nodes[i]->Address);
		Check("placeholder address", address.IsBroadcast() && address.NetworkNumber[0] == 0xFF
			&& address.NodeAddress[5] == 0xFF);
	}
	// A second call makes nothing new; a missing one is made again from
	// the names already looked up.
	WideChar const * const firstName = NetShare::PlaceholderNames[0];
	NodeNameType * const closed = NetShare::ClosedSlot;
	NetShare::MakePlaceholders();
	Check("second call keeps the nodes", NetShare::ClosedSlot == closed && NetShare::PlaceholderNames[0] == firstName);
	NodeNameType * const hard = NetShare::HardAISlot;
	NetShare::HardAISlot = nullptr;
	NetShare::MakePlaceholders();
	Check("a missing one is made again", NetShare::HardAISlot != nullptr
		&& WideIs(NetShare::HardAISlot->Name, "Hard") && NetShare::PlaceholderNames[0] == firstName);
	delete hard;
	// The executable leaves a placeholder's other bytes as the heap gave
	// them; zeroed with the fix.
	if constexpr (Fixes::Enabled) {
		Check("placeholder bytes zeroed (fix)", NetShare::HardAISlot->SpectatorFlag == 0
			&& NetShare::HardAISlot->unknown_int_77 == 0 && NetShare::HardAISlot->Color == 0);
	}
}

void TestKinds()
{
	NodeNameType player{};
	Check("IsPlayerNode: a player", NetShare::IsPlayerNode(&player));
	Check("IsPlayerNode: null", !NetShare::IsPlayerNode(nullptr));
	NodeNameType * const all[7] = {NetShare::OpenSlot, NetShare::ClosedSlot, NetShare::EasyAISlot,
		NetShare::NormalAISlot, NetShare::HardAISlot, NetShare::WaitingSlot, NodeNameType::OpenObserverSlot};
	bool none = true;
	for (NodeNameType * node : all) {
		none = none && !NetShare::IsPlayerNode(node);
	}
	Check("IsPlayerNode: no placeholder", none);

	Check("IsAINode", NetShare::IsAINode(NetShare::EasyAISlot) && NetShare::IsAINode(NetShare::NormalAISlot)
		&& NetShare::IsAINode(NetShare::HardAISlot) && !NetShare::IsAINode(NetShare::OpenSlot)
		&& !NetShare::IsAINode(&player) && !NetShare::IsAINode(nullptr));

	Check("IsTakenNode: players and computers", NetShare::IsTakenNode(&player)
		&& NetShare::IsTakenNode(NetShare::EasyAISlot) && NetShare::IsTakenNode(NetShare::HardAISlot));
	Check("IsTakenNode: the rest", !NetShare::IsTakenNode(nullptr) && !NetShare::IsTakenNode(NetShare::OpenSlot)
		&& !NetShare::IsTakenNode(NetShare::ClosedSlot) && !NetShare::IsTakenNode(NetShare::WaitingSlot)
		&& !NetShare::IsTakenNode(NodeNameType::OpenObserverSlot));

	FillRows({NetShare::EasyAISlot, &player, NetShare::HardAISlot, NetShare::OpenSlot, NetShare::HardAISlot});
	Check("CountAIRows", NetShare::CountAIRows() == 3);
	FillRows({});
	Check("CountAIRows: none", NetShare::CountAIRows() == 0);

	FillRows({NetShare::OpenSlot, NetShare::OpenSlot, NetShare::OpenSlot, NetShare::OpenSlot, NetShare::OpenSlot,
		NetShare::OpenSlot, NetShare::OpenSlot, NetShare::ClosedSlot});
	Check("NoOpenObserverRow: none open", NetShare::NoOpenObserverRow());
	Rows[6] = NodeNameType::OpenObserverSlot;
	Check("NoOpenObserverRow: one open", !NetShare::NoOpenObserverRow());

	NodeNameType watcher{};
	watcher.SpectatorFlag = 0xFFFFFFFFu;
	FillRows({&player, &watcher, NetShare::OpenSlot});
	NetShare::ObserverRow = 1;
	Check("ObserverRowTaken: the observer in its row", NetShare::ObserverRowTaken());
	NetShare::ObserverRow = 0;
	Check("ObserverRowTaken: the row holds a player", !NetShare::ObserverRowTaken());
	NetShare::ObserverRow = -1;
	Check("ObserverRowTaken: no row", !NetShare::ObserverRowTaken());
	Rows[1] = NetShare::EasyAISlot;
	NetShare::ObserverRow = 1;
	Check("ObserverRowTaken: a computer's flag is 0", !NetShare::ObserverRowTaken());
	NetShare::ObserverRow = -1;
}

void TestRows()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 3;
	NetShare::ResetRows();
	bool open = true;
	for (NodeNameType * row : Rows) {
		open = open && row == NetShare::OpenSlot;
	}
	Check("ResetRows: a LAN game opens all eight", open);
	session.GameMode = 4;
	NetShare::ResetRows();
	Check("ResetRows: an internet game opens six", Rows[5] == NetShare::OpenSlot && Rows[6] == NetShare::ClosedSlot
		&& Rows[7] == NetShare::ClosedSlot);
	WOL::GameTournament = 1;
	NetShare::ResetRows();
	Check("ResetRows: a tournament opens two", Rows[1] == NetShare::OpenSlot && Rows[2] == NetShare::ClosedSlot);
	WOL::GameFlags = 0x100;
	NetShare::ResetRows();
	Check("ResetRows: a team-locked tournament opens six", Rows[5] == NetShare::OpenSlot
		&& Rows[6] == NetShare::ClosedSlot);
	WOL::GameTournament = 0;
	WOL::GameFlags = 0;
	session.GameMode = 3;

	// PlaceNode: a player takes the first open row, an observer the open
	// observer row.
	NodeNameType player{};
	NodeNameType watcher{};
	watcher.SpectatorFlag = 0xFFFFFFFFu;
	FillRows({NetShare::ClosedSlot, NodeNameType::OpenObserverSlot, NetShare::OpenSlot, NetShare::OpenSlot});
	Check("PlaceNode: a player", NetShare::PlaceNode(&player) == 2 && Rows[2] == &player);
	Check("PlaceNode: an observer", NetShare::PlaceNode(&watcher) == 1 && Rows[1] == &watcher);
	NodeNameType late{};
	Rows[3] = NetShare::ClosedSlot;
	Check("PlaceNode: no row left", NetShare::PlaceNode(&late) == -1 && Rows[3] == NetShare::ClosedSlot);

	// SetRowNode.
	NetShare::SetRowNode(5, &late);
	Check("SetRowNode", Rows[5] == &late);

	// FreeRowOfAddress: by the node's address; an observer's row becomes
	// the open observer row, a player's open below the open count (8 in a
	// LAN game) .
	unsigned char const net[4] = {1, 2, 3, 4};
	unsigned char const nodeA[6] = {10, 11, 12, 13, 14, 15};
	unsigned char const nodeB[6] = {20, 21, 22, 23, 24, 25};
	new (player.Address) IPXAddressClass(net, nodeA, 0);
	new (watcher.Address) IPXAddressClass(net, nodeB, 0);
	new (late.Address) IPXAddressClass(net, nodeB, 0);
	// The executable compares the address of every row's node, an empty
	// (null) row's too (a fault): the rows a search passes hold a node of
	// another address.
	NodeNameType blank{};
	FillRows({NetShare::ClosedSlot, &watcher, &player, &blank, &blank, &late, &blank, &blank});
	NetShare::FreeRowOfAddress(IPXAddressClass(net, nodeA, 0));
	Check("FreeRowOfAddress: a player's row opens", Rows[2] == NetShare::OpenSlot && Rows[1] == &watcher);
	NetShare::FreeRowOfAddress(IPXAddressClass(net, nodeB, 0));
	Check("FreeRowOfAddress: the first match, an observer's", Rows[1] == NodeNameType::OpenObserverSlot
		&& Rows[5] == &late);
	unsigned char const nodeC[6] = {30, 31, 32, 33, 34, 35};
	NetShare::FreeRowOfAddress(IPXAddressClass(net, nodeC, 0));
	Check("FreeRowOfAddress: no match", Rows[5] == &late && Rows[0] == NetShare::ClosedSlot);
	// In an internet game six rows are open; ObserverRow 0 makes it seven.
	session.GameMode = 4;
	FillRows({&blank, &blank, &blank, &blank, &blank, &blank, &late, &blank});
	NetShare::FreeRowOfAddress(IPXAddressClass(net, nodeB, 0));
	Check("FreeRowOfAddress: past the open rows", Rows[6] == NetShare::ClosedSlot);
	Rows[6] = &late;
	NetShare::ObserverRow = 0;
	NetShare::FreeRowOfAddress(IPXAddressClass(net, nodeB, 0));
	Check("FreeRowOfAddress: one more open row", Rows[6] == NetShare::OpenSlot);
	NetShare::ObserverRow = -1;
	session.GameMode = 3;
	if constexpr (Fixes::Enabled) {
		FillRows({nullptr, nullptr, &late});
		NetShare::FreeRowOfAddress(IPXAddressClass(net, nodeB, 0));
		Check("FreeRowOfAddress: empty rows match nothing (fix)", Rows[2] == NetShare::OpenSlot && Rows[0] == nullptr);
	}

	// FreeRowOfName: the narrow name, ignoring case.
	SetName(player, "Ada");
	SetName(watcher, "Eve");
	FillRows({nullptr, &watcher, &player});
	NetShare::FreeRowOfName("ADA");
	Check("FreeRowOfName: a player", Rows[2] == NetShare::OpenSlot && Rows[1] == &watcher);
	NetShare::FreeRowOfName("eve");
	Check("FreeRowOfName: an observer", Rows[1] == NodeNameType::OpenObserverSlot);
	Rows[1] = &watcher;
	NetShare::FreeRowOfName("Nobody");
	Check("FreeRowOfName: no match", Rows[1] == &watcher);

	// RowOfName and RowOfFirstNode (wide, ignoring case).
	FillRows({nullptr, &watcher, &player});
	Check("RowOfName", NetShare::RowOfName(u"ADA") == 2 && NetShare::RowOfName(u"eve") == 1
		&& NetShare::RowOfName(u"Bob") == -1);
	Check("RowOfFirstNode: no players", NetShare::RowOfFirstNode() == -1);
	NodeNameType me{};
	SetName(me, "aDA");
	NodeNameType * items[1] = {&me};
	NodeNameType::Array.Items = items;
	NodeNameType::Array.Count = 1;
	Check("RowOfFirstNode: by name", NetShare::RowOfFirstNode() == 2);
	SetName(me, "Zed");
	Check("RowOfFirstNode: not in a row", NetShare::RowOfFirstNode() == -1);
	NodeNameType::Array.Items = nullptr;
	NodeNameType::Array.Count = 0;
}

void TestTaken()
{
	SessionClass & session = SessionClass::Instance;
	NodeNameType player{};
	player.Color = 3;
	player.InitialColor = -1;
	player.StartPoint = 5;
	player.InitialStartPoint = -1;
	NodeNameType random{};
	random.Color = -1;
	random.InitialColor = -2;
	random.StartPoint = -1;
	random.InitialStartPoint = -2;
	for (int i = 0; i < 8; ++i) {
		session.Config.AISlots.Colors[i] = -1;
		session.Config.AISlots.Starts[i] = -1;
	}
	session.Config.AISlots.Colors[7] = 6;
	session.Config.AISlots.Starts[4] = 2;
	FillRows({&player, &random, NetShare::EasyAISlot});
	Check("ColorTaken: a player's", NetShare::ColorTaken(3));
	Check("ColorTaken: a computer slot's", NetShare::ColorTaken(6));
	Check("ColorTaken: free", !NetShare::ColorTaken(4));
	Check("ColorTaken: random never", !NetShare::ColorTaken(-2));
	// The computer slots' -1 entries count: -1 is taken.
	Check("ColorTaken: -1 by the slots", NetShare::ColorTaken(-1));
	Check("StartTaken: a player's", NetShare::StartTaken(5));
	Check("StartTaken: a computer slot's", NetShare::StartTaken(2));
	Check("StartTaken: free", !NetShare::StartTaken(1));
	Check("StartTaken: random never", !NetShare::StartTaken(-2));
	// A placeholder's colour is not looked at.
	NetShare::EasyAISlot->Color = 4;
	NetShare::EasyAISlot->InitialColor = -1;
	Check("ColorTaken: placeholders skipped", !NetShare::ColorTaken(4));
	NetShare::EasyAISlot->Color = 0;
	NetShare::EasyAISlot->InitialColor = 0;
	for (int i = 0; i < 8; ++i) {
		session.Config.AISlots.Colors[i] = 0;
		session.Config.AISlots.Starts[i] = 0;
	}
	FillRows({});
}

void TestIdsAndTexts()
{
	bool ids = true;
	for (int row = 0; row < 8; ++row) {
		ids = ids && NetShare::RowControlId(row) == 0x411 + row && NetShare::ControlRow(0x411 + row) == row;
	}
	Check("RowControlId and ControlRow", ids);
	Check("RowControlId: outside", NetShare::RowControlId(8) == -1 && NetShare::RowControlId(-1) == -1);
	Check("ControlRow: outside", NetShare::ControlRow(0x410) == -1 && NetShare::ControlRow(0x419) == -1);

	NodeNameType player{};
	Check("RowText: open", WideIs(NetShare::RowText(NetShare::OpenSlot), "MISSING:'STT:PlayerOpen'"));
	Check("RowText: closed", WideIs(NetShare::RowText(NetShare::ClosedSlot), "MISSING:'STT:PlayerClosed'"));
	Check("RowText: easy", WideIs(NetShare::RowText(NetShare::EasyAISlot), "MISSING:'STT:PlayerDumbAI'"));
	Check("RowText: normal", WideIs(NetShare::RowText(NetShare::NormalAISlot), "MISSING:'STT:PlayerSmartAI'"));
	Check("RowText: hard", WideIs(NetShare::RowText(NetShare::HardAISlot), "MISSING:'STT:PlayerGeniusAI'"));
	Check("RowText: observer",
		WideIs(NetShare::RowText(NodeNameType::OpenObserverSlot), "MISSING:'STT:PlayerOpenObserver'"));
	Check("RowText: waiting is human", WideIs(NetShare::RowText(NetShare::WaitingSlot), "MISSING:'STT:PlayerHuman'"));
	Check("RowText: a player", WideIs(NetShare::RowText(&player), "MISSING:'STT:PlayerHuman'"));

	// FindNode: exact names, placeholders first.
	Check("FindNode: a placeholder", NetShare::FindNode(u"Waiting") == NetShare::WaitingSlot
		&& NetShare::FindNode(u"Observer") == NodeNameType::OpenObserverSlot);
	NodeNameType me{};
	SetName(me, "Ada");
	NodeNameType you{};
	SetName(you, "Open");
	NodeNameType * items[2] = {&me, &you};
	NodeNameType::Array.Items = items;
	NodeNameType::Array.Count = 2;
	Check("FindNode: a player", NetShare::FindNode(u"Ada") == &me);
	Check("FindNode: case counts", NetShare::FindNode(u"ada") == nullptr);
	Check("FindNode: the placeholder before a player", NetShare::FindNode(u"Open") == NetShare::OpenSlot);
	Check("FindNode: none", NetShare::FindNode(u"open") == nullptr);
	if constexpr (Fixes::Enabled) {
		NodeNameType * const waiting = NetShare::WaitingSlot;
		NetShare::WaitingSlot = nullptr;
		Check("FindNode: a placeholder not made matches nothing (fix)", NetShare::FindNode(u"Ada") == &me);
		NetShare::WaitingSlot = waiting;
	}
	NodeNameType::Array.Items = nullptr;
	NodeNameType::Array.Count = 0;
}

void TestDeletes()
{
	// DeleteNodes: every node deleted, the list emptied (its storage
	// freed by Clear).
	DynamicVectorClass<NodeNameType *> nodes;
	nodes.AddItem(new NodeNameType());
	nodes.AddItem(new NodeNameType());
	nodes.AddItem(new NodeNameType());
	NetShare::DeleteNodes(nodes);
	Check("DeleteNodes: emptied", nodes.Count == 0 && nodes.Items == nullptr);
	NetShare::DeleteNodes(nodes);
	Check("DeleteNodes: empty again", nodes.Count == 0);

	// DeletePlaceholders: the seven nulled, then NodeNameType::Array's nodes.
	// A missing one is skipped.
	delete NetShare::WaitingSlot;
	NetShare::WaitingSlot = nullptr;
	NodeNameType::Array.AddItem(new NodeNameType());
	NodeNameType::Array.AddItem(new NodeNameType());
	NetShare::DeletePlaceholders();
	Check("DeletePlaceholders: all nulled", NetShare::OpenSlot == nullptr && NetShare::ClosedSlot == nullptr
		&& NetShare::EasyAISlot == nullptr && NetShare::NormalAISlot == nullptr && NetShare::HardAISlot == nullptr
		&& NetShare::WaitingSlot == nullptr && NodeNameType::OpenObserverSlot == nullptr);
	Check("DeletePlaceholders: the players' list emptied", NodeNameType::Array.Count == 0);
}

// The seven GUI labels in _stricmp order, each with a short text.
void LoadTable()
{
	char const * const names[7] = {"GUI:AIEasy", "GUI:AIHard", "GUI:AINormal", "GUI:Closed", "GUI:Open",
		"GUI:OpenObserver", "GUI:Waiting"};
	char16_t const * const texts[7] = {u"Easy", u"Hard", u"Normal", u"Closed", u"Open", u"Observer", u"Waiting"};
	CSFLabel * const labels = new CSFLabel[7]{};
	WideChar ** const values = new WideChar *[7];
	char ** const extras = new char *[7];
	for (int i = 0; i < 7; ++i) {
		std::strcpy(labels[i].Name, names[i]);
		labels[i].NumValues = 1;
		labels[i].FirstValueIndex = i;
		std::size_t n = 0;
		while (texts[i][n] != 0) {
			++n;
		}
		values[i] = new WideChar[n + 1];
		for (std::size_t k = 0; k <= n; ++k) {
			values[i][k] = texts[i][k];
		}
		extras[i] = nullptr;
	}
	StringTable::Labels = labels;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::LabelCount = 7;
	StringTable::ValueCount = 7;
	StringTable::MaxLabelLen = 16;
	StringTable::IsLoaded = true;
}

// The dialog's controls: control `id` is the address of Controls[id % 64]
// (every id the four columns give is below 0x700); a missing id gives null.
int MissingId = -2;
unsigned char Controls[64];
std::vector<std::pair<int, int>> Enabled; // (control index, state)

void TestEnableOwnRow()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		if (dialog != Controls || id == MissingId || id < 0) {
			return nullptr;
		}
		return &Controls[id % 64];
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Enabled.emplace_back(static_cast<int>(static_cast<unsigned char *>(window) - Controls), enable);
		return 0;
	};
	auto expect = [](int row, int a, int b, int c, int d) {
		std::vector<std::pair<int, int>> list;
		int const ids[4] = {GDlgSupp::ControlAId(row), GDlgSupp::ControlBId(row), GDlgSupp::ControlCId(row),
			GDlgSupp::ControlDId(row)};
		int const states[4] = {a, b, c, d};
		for (int i = 0; i < 4; ++i) {
			if (states[i] >= 0) {
				list.emplace_back(ids[i] % 64, states[i]);
			}
		}
		return list;
	};

	NodeNameType player{};
	NodeNameType me{};
	SetName(player, "Ann");
	SetName(me, "Ada");
	FillRows({&player, nullptr, nullptr, &me});
	NodeNameType * items[1] = {&me};
	NodeNameType::Array.Items = items;
	NodeNameType::Array.Count = 1;
	NetShare::ObserverRow = -1;
	MPGameModeClass * const savedMode = SessionClass::Instance.MPGameMode;
	SessionClass::Instance.MPGameMode = nullptr;

	// Row 3: the four columns, disabled.
	Enabled.clear();
	NetShare::EnableOwnRow(Controls, false);
	Check("EnableOwnRow: disabled", Enabled == expect(3, 0, 0, 0, 0));
	// Enabled, no game mode: all four.
	Enabled.clear();
	NetShare::EnableOwnRow(Controls, true);
	Check("EnableOwnRow: enabled", Enabled == expect(3, 1, 1, 1, 1));
	// A mode without allies keeps column D disabled when enabling.
	alignas(MPGameModeClass) static unsigned char modeBytes[sizeof(MPGameModeClass)] = {};
	MPGameModeClass * const mode = reinterpret_cast<MPGameModeClass *>(modeBytes);
	mode->AlliesAllowed = false;
	SessionClass::Instance.MPGameMode = mode;
	Enabled.clear();
	NetShare::EnableOwnRow(Controls, true);
	Check("EnableOwnRow: no allies", Enabled == expect(3, 1, 1, 1, 0));
	Enabled.clear();
	NetShare::EnableOwnRow(Controls, false);
	Check("EnableOwnRow: no allies, disabling", Enabled == expect(3, 0, 0, 0, 0));
	mode->AlliesAllowed = true;
	Enabled.clear();
	NetShare::EnableOwnRow(Controls, true);
	Check("EnableOwnRow: allies", Enabled == expect(3, 1, 1, 1, 1));
	// A missing control is passed over (column B here).
	MissingId = GDlgSupp::ControlBId(3);
	Enabled.clear();
	NetShare::EnableOwnRow(Controls, true);
	Check("EnableOwnRow: a missing control", Enabled == expect(3, 1, -1, 1, 1));
	MissingId = -2;
	// The observer's row: nothing.
	NetShare::ObserverRow = 3;
	Enabled.clear();
	NetShare::EnableOwnRow(Controls, true);
	Check("EnableOwnRow: the observer row", Enabled.empty());
	// Not in a row (-1) with no observer row (-1): nothing either.
	NetShare::ObserverRow = -1;
	NodeNameType stranger{};
	SetName(stranger, "Zed");
	items[0] = &stranger;
	Enabled.clear();
	NetShare::EnableOwnRow(Controls, true);
	Check("EnableOwnRow: not in a row", Enabled.empty());
	// Not in a row with an observer row: the ids of row -1 (-1: no
	// controls).
	NetShare::ObserverRow = 2;
	Enabled.clear();
	NetShare::EnableOwnRow(Controls, true);
	Check("EnableOwnRow: row -1", Enabled.empty());
	NetShare::ObserverRow = -1;
	// No dialog: nothing.
	items[0] = &me;
	Enabled.clear();
	NetShare::EnableOwnRow(nullptr, true);
	Check("EnableOwnRow: no dialog", Enabled.empty());

	SessionClass::Instance.MPGameMode = savedMode;
	NodeNameType::Array.Items = nullptr;
	NodeNameType::Array.Count = 0;
	FillRows({});
	Platform::DialogItemHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
}

} // namespace

int main()
{
	LoadTable();

	TestPlaceholders();
	TestKinds();
	TestRows();
	TestTaken();
	TestIdsAndTexts();
	TestEnableOwnRow();

	TestDeletes();

	FillRows({});
	for (WideChar const *& name : NetShare::PlaceholderNames) {
		name = nullptr;
	}
	StringTable::Unload();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17m_netshare: all passed\n");
	return 0;
}
