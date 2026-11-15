// VERIFIES 0x5E8740 (NetShare::IsNetworkNameNode)
// VERIFIES 0x5E8760 (NetShare::IsHandleNetworkName)
// VERIFIES 0x5E8780 (NetShare::IsHandle)
// VERIFIES 0x5E8B60 (NetShare::ResetRowsAndAI)
// VERIFIES 0x5E8DA0 (NetShare::SetOwnRow)
// VERIFIES 0x5E9510 (NetShare::AreRowsFull)
// VERIFIES 0x5E95E0 (NetShare::IsChannelFull)
// VERIFIES 0x5E9850 (NetShare::ResetOtherMarks)
// VERIFIES 0x5E9B60 (NetShare::SideComboChanged)
// VERIFIES 0x5E9C00 (NetShare::ColorComboChanged)
// VERIFIES 0x5E9CE0 (NetShare::StartComboChanged)
// VERIFIES 0x5E9DB0 (NetShare::TeamComboChanged)
// VERIFIES 0x5E9E00 (NetShare::TeamCombosChanged)
//
// The netshare functions SessionClass's OwnRow (+0x2854) and
// ScenarioMaxPlayers (+0x8D4) unblocked, wave 18a (foundation pass).
// Expected values by hand from the disassembly. The placeholders are local
// nodes; the string table is "loaded" with no labels (the combo fillers the
// colour and start handlers reach read MISSING texts); the dialog calls go
// to a small combo box model keyed by control id (as in w14d_gdlgsupp).
#include "game/globals.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <map>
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

void SetName(NodeNameType & node, char const * name)
{
	int i = 0;
	for (; name[i] != 0; ++i) {
		node.Name[i] = static_cast<WideChar>(name[i]);
	}
	node.Name[i] = 0;
}

void SetWide(WideChar * out, char const * text)
{
	int i = 0;
	for (; text[i] != 0; ++i) {
		out[i] = static_cast<WideChar>(text[i]);
	}
	out[i] = 0;
}

SessionClass & Session = SessionClass::Instance;
NodeNameType *(&Rows)[8] = SessionClass::Instance.PlayerRowNodes;
AISlotsStruct & Slots = SessionClass::Instance.Config.AISlots;

void FillRows(std::initializer_list<NodeNameType *> nodes, NodeNameType * rest)
{
	int i = 0;
	for (NodeNameType * node : nodes) {
		Rows[i++] = node;
	}
	for (; i < 8; ++i) {
		Rows[i] = rest;
	}
}

void SetPlayers(std::vector<NodeNameType *> & nodes)
{
	NodeNameType::Array.Items = nodes.empty() ? nullptr : nodes.data();
	NodeNameType::Array.Count = static_cast<int>(nodes.size());
}

void NoPlayers()
{
	NodeNameType::Array.Items = nullptr;
	NodeNameType::Array.Count = 0;
}

// The seven placeholders (local nodes).
NodeNameType OpenNode{};
NodeNameType ClosedNode{};
NodeNameType EasyNode{};
NodeNameType NormalNode{};
NodeNameType HardNode{};
NodeNameType WaitingNode{};
NodeNameType ObserverNode{};

void SetPlaceholders()
{
	NetShare::OpenSlot = &OpenNode;
	NetShare::ClosedSlot = &ClosedNode;
	NetShare::EasyAISlot = &EasyNode;
	NetShare::NormalAISlot = &NormalNode;
	NetShare::HardAISlot = &HardNode;
	NetShare::WaitingSlot = &WaitingNode;
	NodeNameType::OpenObserverSlot = &ObserverNode;
}

void ClearPlaceholders()
{
	NetShare::OpenSlot = nullptr;
	NetShare::ClosedSlot = nullptr;
	NetShare::EasyAISlot = nullptr;
	NetShare::NormalAISlot = nullptr;
	NetShare::HardAISlot = nullptr;
	NetShare::WaitingSlot = nullptr;
	NodeNameType::OpenObserverSlot = nullptr;
}

// --- a combo box model -----------------------------------------------------

struct Combo
{
	std::vector<std::intptr_t> Data;
	std::intptr_t Selected = -1;
	bool Visible = true;
};

std::map<int, Combo> combos;
void * const Dialog = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xD1A0));

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int IdOf(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x10000);
}

void * ItemHandler(void * dialog, int id)
{
	return dialog == Dialog ? WindowOf(id) : nullptr;
}

int ShowHandler(void * window, int command)
{
	Combo & combo = combos[IdOf(window)];
	bool const was = combo.Visible;
	combo.Visible = command != 0;
	return was ? 1 : 0;
}

std::intptr_t SendHandler(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == nullptr) {
		return -1;
	}
	Combo & combo = combos[IdOf(window)];
	switch (message) {
	case 0x14B: // CB_RESETCONTENT
		combo.Data.clear();
		combo.Selected = -1;
		return 0;
	case 0x4C2: // the game's combo: add a wide string
		combo.Data.push_back(0);
		return static_cast<std::intptr_t>(combo.Data.size() - 1);
	case 0x151: // CB_SETITEMDATA
		combo.Data.at(wParam) = lParam;
		return 0;
	case 0x14E: // CB_SETCURSEL
		combo.Selected = static_cast<std::intptr_t>(wParam);
		return 0;
	case 0x146: // CB_GETCOUNT
		return static_cast<std::intptr_t>(combo.Data.size());
	case 0x147: // CB_GETCURSEL
		return combo.Selected;
	case 0x150: // CB_GETITEMDATA
		return wParam < combo.Data.size() ? combo.Data[wParam] : -1;
	default:
		return 0;
	}
}

// Combo `id` holding `data`, item `selected` selected.
void MakeCombo(int id, std::vector<std::intptr_t> const & data, std::intptr_t selected)
{
	Combo & combo = combos[id];
	combo = Combo{};
	combo.Data = data;
	combo.Selected = selected;
}

std::intptr_t SelectedData(int id)
{
	Combo const & combo = combos[id];
	return combo.Selected >= 0 && static_cast<std::size_t>(combo.Selected) < combo.Data.size()
		? combo.Data[static_cast<std::size_t>(combo.Selected)]
		: -100;
}

void ResetSlots()
{
	Session.Config.AIPlayers = 0;
	Session.Config.AIDifficulty = 0;
	for (int i = 0; i < 8; ++i) {
		Slots.Difficulties[i] = -1;
		Slots.Countries[i] = -1;
		Slots.Colors[i] = -1;
		Slots.Starts[i] = -1;
		Slots.Allies[i] = -1;
	}
}

// ---------------------------------------------------------------------------

void TestNames()
{
	SetWide(Game::NetworkText, "Ada");
	NodeNameType ann{};
	NodeNameType ada{};
	NodeNameType lower{};
	SetName(ann, "Ann");
	SetName(ada, "Ada");
	SetName(lower, "ada");
	std::vector<NodeNameType *> players = {&ann, &ada, &lower};
	SetPlayers(players);
	Check("IsNetworkNameNode: another name", !NetShare::IsNetworkNameNode(0));
	Check("IsNetworkNameNode: the name", NetShare::IsNetworkNameNode(1));
	Check("IsNetworkNameNode: case counts", !NetShare::IsNetworkNameNode(2));
	NoPlayers();

	std::strcpy(Session.Handle, "Ada");
	Check("IsHandleNetworkName: same", NetShare::IsHandleNetworkName());
	std::strcpy(Session.Handle, "ADA");
	Check("IsHandleNetworkName: case counts", !NetShare::IsHandleNetworkName());
	std::strcpy(Session.Handle, "Re");
	Check("IsHandleNetworkName: a prefix", !NetShare::IsHandleNetworkName());

	std::strcpy(Session.Handle, "Ann");
	Check("IsHandle: same", NetShare::IsHandle(u"Ann"));
	Check("IsHandle: case counts", !NetShare::IsHandle(u"ANN"));
	Check("IsHandle: longer", !NetShare::IsHandle(u"Anne"));
	Check("IsHandle: empty", !NetShare::IsHandle(u""));
	std::strcpy(Session.Handle, "");
	Check("IsHandle: both empty", NetShare::IsHandle(u""));
	Game::NetworkText[0] = 0;
}

void TestResetAndOwnRow()
{
	ResetSlots();
	Session.Config.AIPlayers = 3;
	Session.Config.AIDifficulty = 2;
	for (int i = 0; i < 8; ++i) {
		Slots.Difficulties[i] = 1;
		Slots.Countries[i] = 4;
		Slots.Colors[i] = 5;
		Slots.Starts[i] = 6;
		Slots.Allies[i] = 2;
	}
	SetWide(NetShare::RowsText, "ab");
	SetWide(NetShare::LastRowsText, "cd");
	Session.OwnRow = 5;
	FillRows({}, nullptr);
	Session.GameMode = 3;
	NetShare::ResetRowsAndAI();
	bool open = true;
	for (NodeNameType * row : Rows) {
		open = open && row == NetShare::OpenSlot;
	}
	Check("ResetRowsAndAI: a LAN game opens eight", open);
	Check("ResetRowsAndAI: OwnRow -1", Session.OwnRow == -1);
	bool cleared = Session.Config.AIPlayers == 0;
	for (int i = 0; i < 8; ++i) {
		cleared = cleared && Slots.Countries[i] == -1 && Slots.Colors[i] == -1 && Slots.Difficulties[i] == 1
			&& Slots.Starts[i] == 6 && Slots.Allies[i] == 2;
	}
	Check("ResetRowsAndAI: the computer players cleared", cleared && Session.Config.AIDifficulty == 2);
	// Only the first character of each text is cleared.
	Check("ResetRowsAndAI: texts emptied", NetShare::RowsText[0] == 0 && NetShare::RowsText[1] == u'b'
		&& NetShare::LastRowsText[0] == 0 && NetShare::LastRowsText[1] == u'd');
	Session.GameMode = 4;
	NetShare::ResetRowsAndAI();
	Check("ResetRowsAndAI: an internet game opens six", Rows[0] == NetShare::OpenSlot
		&& Rows[5] == NetShare::OpenSlot && Rows[6] == NetShare::ClosedSlot && Rows[7] == NetShare::ClosedSlot);
	Session.GameMode = 3;
	NetShare::RowsText[1] = 0;
	NetShare::LastRowsText[1] = 0;
	ResetSlots();

	// SetOwnRow: the row and the first player's node.
	NodeNameType me{};
	NodeNameType you{};
	std::vector<NodeNameType *> players = {&me, &you};
	SetPlayers(players);
	FillRows({}, NetShare::OpenSlot);
	NetShare::SetOwnRow(3);
	Check("SetOwnRow", Session.OwnRow == 3 && Rows[3] == &me && Rows[2] == NetShare::OpenSlot
		&& Rows[4] == NetShare::OpenSlot);
	NetShare::SetOwnRow(0);
	Check("SetOwnRow: again", Session.OwnRow == 0 && Rows[0] == &me && Rows[3] == &me);
	NoPlayers();
	Session.OwnRow = -1;
	FillRows({}, nullptr);
}

void TestFull()
{
	NodeNameType player{};
	NodeNameType watcher{};
	watcher.SpectatorFlag = 0xFFFFFFFFu;

	// AreRowsFull: the fewer of MPlayerMax and ScenarioMaxPlayers rows.
	Session.MPlayerMax = 8;
	Session.ScenarioMaxPlayers = 4;
	NetShare::ObserverRow = -1;
	FillRows({&player, NetShare::EasyAISlot, NetShare::ClosedSlot, &player}, NetShare::OpenSlot);
	Check("AreRowsFull: four rows taken", NetShare::AreRowsFull());
	Rows[2] = NetShare::OpenSlot;
	Check("AreRowsFull: one open", !NetShare::AreRowsFull());
	Rows[2] = NetShare::WaitingSlot;
	Check("AreRowsFull: waiting is not open", NetShare::AreRowsFull());
	// ObserverRow 0: the row after them counts.
	NetShare::ObserverRow = 0;
	Check("AreRowsFull: the observer's extra row open", !NetShare::AreRowsFull());
	Rows[4] = NodeNameType::OpenObserverSlot;
	Check("AreRowsFull: the extra row not the open placeholder", NetShare::AreRowsFull());
	Rows[4] = NetShare::OpenSlot;
	NetShare::ObserverRow = 2;
	Check("AreRowsFull: another observer row", NetShare::AreRowsFull());
	// MPlayerMax the fewer.
	Session.MPlayerMax = 2;
	Rows[3] = NetShare::OpenSlot;
	Check("AreRowsFull: MPlayerMax 2", NetShare::AreRowsFull());
	NetShare::ObserverRow = 0;
	Rows[2] = NetShare::OpenSlot;
	Check("AreRowsFull: MPlayerMax 2, extra row open", !NetShare::AreRowsFull());
	// Eight rows: nothing past them is read.
	Session.MPlayerMax = 8;
	Session.ScenarioMaxPlayers = 8;
	FillRows({}, &player);
	Check("AreRowsFull: eight rows", NetShare::AreRowsFull());
	// No rows: only the extra row (row 0) with ObserverRow 0.
	Session.ScenarioMaxPlayers = 0;
	FillRows({NetShare::OpenSlot}, NetShare::OpenSlot);
	Check("AreRowsFull: no rows, extra row open", !NetShare::AreRowsFull());
	NetShare::ObserverRow = -1;
	Check("AreRowsFull: no rows", NetShare::AreRowsFull());

	// IsChannelFull: the players, less an observer in the observer row,
	// more than the fewer of the two.
	std::vector<NodeNameType *> players = {&player, &player, &player, &player, &player};
	SetPlayers(players);
	Session.MPlayerMax = 4;
	Session.ScenarioMaxPlayers = 6;
	FillRows({&player, &player, &watcher, &player}, NetShare::OpenSlot);
	NetShare::ObserverRow = -1;
	Check("IsChannelFull: five of four", NetShare::IsChannelFull());
	NetShare::ObserverRow = 2;
	Check("IsChannelFull: the observer not counted", !NetShare::IsChannelFull());
	NetShare::ObserverRow = 1;
	Check("IsChannelFull: the observer row holds a player", NetShare::IsChannelFull());
	// A computer placeholder's flag is 0.
	Rows[1] = NetShare::EasyAISlot;
	Check("IsChannelFull: a computer in the observer row", NetShare::IsChannelFull());
	// An open observer placeholder is not taken, whatever its flag.
	ObserverNode.SpectatorFlag = 0xFFFFFFFFu;
	Rows[1] = NodeNameType::OpenObserverSlot;
	Check("IsChannelFull: the open observer row", NetShare::IsChannelFull());
	ObserverNode.SpectatorFlag = 0;
	// The scenario's count the fewer: 5 of 5 is not full.
	Session.MPlayerMax = 8;
	Session.ScenarioMaxPlayers = 5;
	NetShare::ObserverRow = -1;
	Check("IsChannelFull: five of five", !NetShare::IsChannelFull());
	players.push_back(&player);
	SetPlayers(players);
	Check("IsChannelFull: six of five", NetShare::IsChannelFull());
	NetShare::ObserverRow = 2;
	Check("IsChannelFull: six less the observer", !NetShare::IsChannelFull());
	NoPlayers();
	Check("IsChannelFull: no players, an observer row", !NetShare::IsChannelFull());
	NetShare::ObserverRow = -1;
	Session.MPlayerMax = 0;
	Session.ScenarioMaxPlayers = 0;
	FillRows({}, nullptr);
}

std::vector<std::pair<void *, int>> ItemCalls; // (dialog, id)
std::vector<std::pair<void *, int>> EnableCalls; // (window, enable)

void TestResetOtherMarks()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		ItemCalls.emplace_back(dialog, id);
		return dialog == nullptr ? nullptr : static_cast<unsigned char *>(dialog) + id;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		EnableCalls.emplace_back(window, enable);
		return 0;
	};
	static unsigned char windows[4][0x600];
	int const savedCount = UI::DialogCount;
	int const savedTop = UI::TopDialogValue;
	UI::DialogStackEntry const saved[3] = {UI::DialogStack[0], UI::DialogStack[1], UI::DialogStack[2]};

	SetWide(Game::NetworkText, "Ada");
	NodeNameType ada{};
	NodeNameType ann{};
	NodeNameType bob{};
	SetName(ada, "Ada");
	SetName(ann, "Ann");
	SetName(bob, "ada");
	ada.unknown_int_77 = 5;
	ann.unknown_int_77 = 6;
	bob.unknown_int_77 = 7;
	std::vector<NodeNameType *> players = {&ann, &ada, &bob};
	SetPlayers(players);

	// 0xC9 open (0xC2 not): its control 0x59F enabled.
	UI::DialogStack[0] = UI::DialogStackEntry{windows[0], 0xBD};
	UI::DialogStack[1] = UI::DialogStackEntry{windows[1], 0xC9};
	UI::DialogStack[2] = UI::DialogStackEntry{windows[2], 0xC9};
	UI::DialogCount = 3;
	UI::TopDialogValue = 0xC9;
	ItemCalls.clear();
	EnableCalls.clear();
	NetShare::ResetOtherMarks();
	Check("ResetOtherMarks: the top 0xC9 dialog's control",
		ItemCalls.size() == 1 && ItemCalls[0].first == windows[2] && ItemCalls[0].second == 0x59F
			&& EnableCalls.size() == 1 && EnableCalls[0].first == windows[2] + 0x59F && EnableCalls[0].second == 1);
	Check("ResetOtherMarks: the marks of other names cleared",
		ann.unknown_int_77 == 0 && ada.unknown_int_77 == 5 && bob.unknown_int_77 == 0);

	// 0xC2 first, wherever it is in the stack.
	UI::DialogStack[0] = UI::DialogStackEntry{windows[3], 0xC2};
	ItemCalls.clear();
	EnableCalls.clear();
	NetShare::ResetOtherMarks();
	Check("ResetOtherMarks: 0xC2 before 0xC9", EnableCalls.size() == 1 && EnableCalls[0].first == windows[3] + 0x59F);

	// Only 0xBD: the last asked.
	UI::DialogStack[0] = UI::DialogStackEntry{windows[0], 0xBD};
	UI::DialogCount = 1;
	UI::TopDialogValue = 0x10;
	ItemCalls.clear();
	EnableCalls.clear();
	NetShare::ResetOtherMarks();
	Check("ResetOtherMarks: 0xBD", EnableCalls.size() == 1 && EnableCalls[0].first == windows[0] + 0x59F);

	// None open: GetDlgItem and EnableWindow still called, on null.
	UI::DialogCount = 0;
	ItemCalls.clear();
	EnableCalls.clear();
	NetShare::ResetOtherMarks();
	Check("ResetOtherMarks: no dialog", ItemCalls.size() == 1 && ItemCalls[0].first == nullptr
		&& EnableCalls.size() == 1 && EnableCalls[0].first == nullptr && EnableCalls[0].second == 1);

	// The top dialog 0xBC: no control enabled, the marks still cleared.
	UI::DialogStack[0] = UI::DialogStackEntry{windows[0], 0xBC};
	UI::DialogCount = 1;
	UI::TopDialogValue = 0xBC;
	ann.unknown_int_77 = 9;
	ItemCalls.clear();
	EnableCalls.clear();
	NetShare::ResetOtherMarks();
	Check("ResetOtherMarks: top 0xBC", ItemCalls.empty() && EnableCalls.empty() && ann.unknown_int_77 == 0
		&& ada.unknown_int_77 == 5);
	// 0xBC open but not on top: its control.
	UI::TopDialogValue = 0xBD;
	EnableCalls.clear();
	NetShare::ResetOtherMarks();
	Check("ResetOtherMarks: 0xBC below the top", EnableCalls.size() == 1 && EnableCalls[0].first == windows[0] + 0x59F);

	NoPlayers();
	Game::NetworkText[0] = 0;
	UI::DialogStack[0] = saved[0];
	UI::DialogStack[1] = saved[1];
	UI::DialogStack[2] = saved[2];
	UI::DialogCount = savedCount;
	UI::TopDialogValue = savedTop;
	Platform::DialogItemHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
}

void InstallCombos()
{
	combos.clear();
	Platform::DialogItemHandler = ItemHandler;
	Platform::ShowWindowHandler = ShowHandler;
	Platform::SendMessageHandler = SendHandler;
}

void RemoveCombos()
{
	combos.clear();
	Platform::DialogItemHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
}

void TestSide()
{
	InstallCombos();
	ResetSlots();
	Session.GameMode = 3;
	Session.MPGameMode = nullptr;
	NodeNameType me{};
	NodeNameType ann{};
	std::vector<NodeNameType *> players = {&me};
	SetPlayers(players);
	FillRows({&ann, NetShare::OpenSlot, &me, NetShare::ClosedSlot, NetShare::EasyAISlot, &ann}, NetShare::OpenSlot);
	Session.OwnRow = 2;

	// This computer's row: the session's side and the first node's.
	MakeCombo(GDlgSupp::ControlAId(2), {-2, 0, 5}, 2);
	Session.SetSide(1, false);
	NetShare::SideComboChanged(Dialog, GDlgSupp::ControlAId(2));
	Check("SideComboChanged: own row", Session.GetChosenSide() == 5 && me.GetCountry() == 5 && me.InitialCountry == -1);
	// Random.
	combos[GDlgSupp::ControlAId(2)].Selected = 0;
	NetShare::SideComboChanged(Dialog, GDlgSupp::ControlAId(2));
	Check("SideComboChanged: own row random", Session.GetChosenSide() == -2 && me.GetCountry() == -2
		&& me.Country == 0);
	// Without players only the session.
	NoPlayers();
	combos[GDlgSupp::ControlAId(2)].Selected = 1;
	NetShare::SideComboChanged(Dialog, GDlgSupp::ControlAId(2));
	Check("SideComboChanged: own row, no players", Session.GetChosenSide() == 0 && me.GetCountry() == -2);
	SetPlayers(players);

	// A computer's row: its slot's country.
	Slots.Difficulties[4] = 2;
	Slots.Colors[4] = 3;
	MakeCombo(GDlgSupp::ControlAId(4), {-2, 7}, 1);
	NetShare::SideComboChanged(Dialog, GDlgSupp::ControlAId(4));
	Check("SideComboChanged: a computer's row", Slots.Countries[4] == 7 && Slots.Difficulties[4] == 2
		&& Slots.Colors[4] == 3 && Session.GetChosenSide() == 0);
	// Another player's or a placeholder's row: the slot emptied.
	for (int row : {0, 1, 3}) {
		Slots.Countries[row] = 4;
		Slots.Difficulties[row] = 2;
		Slots.Colors[row] = 3;
		Slots.Starts[row] = 1;
		MakeCombo(GDlgSupp::ControlAId(row), {6}, 0);
		NetShare::SideComboChanged(Dialog, GDlgSupp::ControlAId(row));
		Check("SideComboChanged: no computer, the slot emptied", Slots.Countries[row] == -1
			&& Slots.Difficulties[row] == -1 && Slots.Colors[row] == -1 && Slots.Starts[row] == 1);
	}
	Check("SideComboChanged: the own side kept", Session.GetChosenSide() == 0 && me.GetCountry() == -2);

	// An id of no row while OwnRow is 2: the words before the arrays.
	Slots.Difficulties[7] = 2;
	Slots.Countries[7] = 3;
	Session.Config.AIDifficulty = 1;
	MakeCombo(0x9999, {5}, 0);
	NetShare::SideComboChanged(Dialog, 0x9999);
	Check("SideComboChanged: row -1", Slots.Difficulties[7] == -1 && Session.Config.AIDifficulty == -1
		&& Slots.Countries[7] == -1 && Session.GetChosenSide() == 0);
	// With OwnRow -1 the same id is this computer's.
	Session.OwnRow = -1;
	NetShare::SideComboChanged(Dialog, 0x9999);
	Check("SideComboChanged: row -1 is OwnRow -1", Session.GetChosenSide() == 5 && me.GetCountry() == 5);

	Session.Config.AIDifficulty = 0;
	Session.OwnRow = -1;
	Session.SetSide(0, false);
	NoPlayers();
	FillRows({}, nullptr);
	ResetSlots();
	RemoveCombos();
}

void TestColor()
{
	InstallCombos();
	ResetSlots();
	GDlgSupp::InitColorChoices();
	Session.GameMode = 3;
	NodeNameType me{};
	NodeNameType ann{};
	ann.Color = 3;
	ann.InitialColor = -1;
	me.Color = 0;
	me.InitialColor = -1;
	std::vector<NodeNameType *> players = {&me};
	SetPlayers(players);
	FillRows({&ann, &me, NetShare::EasyAISlot, NetShare::OpenSlot}, NetShare::ClosedSlot);
	Session.OwnRow = 1;
	Slots.Colors[2] = 6;
	int const own = GDlgSupp::ControlBId(1);

	// A free colour: the session's, the node's, the row holds the choice.
	MakeCombo(own, {-2, 5}, 1);
	NetShare::ColorComboChanged(Dialog, own);
	Check("ColorComboChanged: a free colour", Session.GetChosenColor() == 5 && me.GetColor() == 5
		&& GDlgSupp::ColorChoices[5].Owner == 1);
	// The combos were filled again (FillColorCombos): this row's own colour
	// selected.
	Check("ColorComboChanged: combos refilled", SelectedData(own) == 5);
	// Another player's colour: random, but the row holds the choice (taken
	// before the check; the old one freed).
	MakeCombo(own, {3}, 0);
	NetShare::ColorComboChanged(Dialog, own);
	Check("ColorComboChanged: a player's colour", Session.GetChosenColor() == -2 && me.GetColor() == -2
		&& me.Color == -1 && GDlgSupp::ColorChoices[3].Owner == 1 && GDlgSupp::ColorChoices[5].Owner == -1);
	// A computer slot's colour: random.
	me.SetColor(4);
	MakeCombo(own, {6}, 0);
	NetShare::ColorComboChanged(Dialog, own);
	Check("ColorComboChanged: a computer's colour", Session.GetChosenColor() == -2 && me.GetColor() == -2
		&& GDlgSupp::ColorChoices[6].Owner == 1);
	// The node's own colour counts as taken (this computer's row is a
	// player's): random.
	me.SetColor(4);
	MakeCombo(own, {4}, 0);
	NetShare::ColorComboChanged(Dialog, own);
	Check("ColorComboChanged: its own colour", Session.GetChosenColor() == -2 && me.GetColor() == -2);
	// Random chosen.
	MakeCombo(own, {-2}, 0);
	NetShare::ColorComboChanged(Dialog, own);
	bool held = false;
	for (GDlgSupp::Choice const & choice : GDlgSupp::ColorChoices) {
		held = held || choice.Owner == 1;
	}
	Check("ColorComboChanged: random", Session.GetChosenColor() == -2 && me.GetColor() == -2
		&& GDlgSupp::ColorChoices[4].Owner == -1 && !held);
	// A placeholder's colour is not looked at.
	EasyNode.Color = 7;
	EasyNode.InitialColor = -1;
	MakeCombo(own, {7}, 0);
	NetShare::ColorComboChanged(Dialog, own);
	Check("ColorComboChanged: placeholders skipped", Session.GetChosenColor() == 7 && me.GetColor() == 7);
	EasyNode.Color = 0;
	EasyNode.InitialColor = 0;
	// No players: the session alone.
	NoPlayers();
	MakeCombo(own, {1}, 0);
	NetShare::ColorComboChanged(Dialog, own);
	Check("ColorComboChanged: no players", Session.GetChosenColor() == 1 && me.GetColor() == 7);
	SetPlayers(players);

	// Another row: the computer slot's colour, nothing else.
	MakeCombo(GDlgSupp::ControlBId(2), {-2, 0, 2}, 2);
	NetShare::ColorComboChanged(Dialog, GDlgSupp::ControlBId(2));
	Check("ColorComboChanged: another row", Slots.Colors[2] == 2 && Session.GetChosenColor() == 1);
	MakeCombo(GDlgSupp::ControlBId(0), {3}, 0);
	NetShare::ColorComboChanged(Dialog, GDlgSupp::ControlBId(0));
	Check("ColorComboChanged: a player's row", Slots.Colors[0] == 3 && me.GetColor() == 7);
	// An id of no row: the word before Colors, Countries[7].
	Slots.Countries[7] = 9;
	MakeCombo(0x9999, {4}, 0);
	NetShare::ColorComboChanged(Dialog, 0x9999);
	Check("ColorComboChanged: row -1", Slots.Countries[7] == 4 && Slots.Colors[7] == -1);

	for (GDlgSupp::Choice & choice : GDlgSupp::ColorChoices) {
		choice.Owner = -1;
	}
	Session.SetColor(0, false);
	Session.OwnRow = -1;
	NoPlayers();
	FillRows({}, nullptr);
	ResetSlots();
	RemoveCombos();
}

void TestStart()
{
	InstallCombos();
	ResetSlots();
	GDlgSupp::InitStartChoices();
	GDlgSupp::ResetStartChoices(8);
	Session.GameMode = 3;
	Session.SetColor(3, false);
	NodeNameType me{};
	NodeNameType ann{};
	ann.StartPoint = 2;
	ann.InitialStartPoint = -1;
	me.StartPoint = 0;
	me.InitialStartPoint = -1;
	std::vector<NodeNameType *> players = {&me};
	SetPlayers(players);
	FillRows({NetShare::HardAISlot, &ann, NetShare::OpenSlot, &me}, NetShare::ClosedSlot);
	Session.OwnRow = 3;
	Slots.Starts[0] = 6;
	int const own = GDlgSupp::ControlCId(3);

	MakeCombo(own, {-2, 4}, 1);
	NetShare::StartComboChanged(Dialog, own);
	Check("StartComboChanged: a free position", me.GetStartPoint() == 4 && GDlgSupp::StartChoices[4].Owner == 3
		&& Session.GetChosenColor() == 3);
	Check("StartComboChanged: combos refilled", SelectedData(own) == 4);
	MakeCombo(own, {2}, 0);
	NetShare::StartComboChanged(Dialog, own);
	Check("StartComboChanged: a player's position", me.GetStartPoint() == -2 && me.StartPoint == -1
		&& GDlgSupp::StartChoices[2].Owner == 3 && GDlgSupp::StartChoices[4].Owner == -1);
	me.SetStartPoint(1);
	MakeCombo(own, {6}, 0);
	NetShare::StartComboChanged(Dialog, own);
	Check("StartComboChanged: a computer's position", me.GetStartPoint() == -2);
	me.SetStartPoint(5);
	MakeCombo(own, {5}, 0);
	NetShare::StartComboChanged(Dialog, own);
	Check("StartComboChanged: its own position", me.GetStartPoint() == -2);
	MakeCombo(own, {7}, 0);
	NetShare::StartComboChanged(Dialog, own);
	Check("StartComboChanged: another free one", me.GetStartPoint() == 7 && GDlgSupp::StartChoices[7].Owner == 3);
	// No players: nothing but the choice.
	NoPlayers();
	MakeCombo(own, {1}, 0);
	NetShare::StartComboChanged(Dialog, own);
	Check("StartComboChanged: no players", me.GetStartPoint() == 7 && GDlgSupp::StartChoices[1].Owner == 3
		&& GDlgSupp::StartChoices[7].Owner == -1);
	SetPlayers(players);

	MakeCombo(GDlgSupp::ControlCId(0), {-2, 3}, 1);
	NetShare::StartComboChanged(Dialog, GDlgSupp::ControlCId(0));
	Check("StartComboChanged: another row", Slots.Starts[0] == 3 && me.GetStartPoint() == 7);
	Slots.Colors[7] = 5;
	MakeCombo(0x9999, {2}, 0);
	NetShare::StartComboChanged(Dialog, 0x9999);
	Check("StartComboChanged: row -1", Slots.Colors[7] == 2 && Slots.Starts[7] == -1);

	for (GDlgSupp::Choice & choice : GDlgSupp::StartChoices) {
		choice.Owner = -1;
	}
	Session.SetColor(0, false);
	Session.OwnRow = -1;
	NoPlayers();
	FillRows({}, nullptr);
	ResetSlots();
	RemoveCombos();
}

void TestTeam()
{
	InstallCombos();
	ResetSlots();
	Session.GameMode = 3;
	NodeNameType me{};
	me.Team = 0;
	me.InitialTeam = -1;
	std::vector<NodeNameType *> players = {&me};
	SetPlayers(players);
	FillRows({&me}, NetShare::EasyAISlot);
	Session.OwnRow = 0;
	for (GDlgSupp::Choice & choice : GDlgSupp::TeamChoices) {
		choice.Owner = -1;
	}
	int const own = GDlgSupp::ControlDId(0);

	// This computer's row: the combo selects the team, the row marks it,
	// the node takes it.
	MakeCombo(own, {-2, 0, 1, 2, 3}, 0);
	combos[own].Visible = true;
	// The selection is item 3 (team 2); SelectTeam selects the first item
	// with that data (here the same).
	combos[own].Selected = 3;
	NetShare::TeamComboChanged(Dialog, own);
	Check("TeamComboChanged: own row", me.GetTeam() == 2 && GDlgSupp::TeamChoices[2].Owner == 0
		&& combos[own].Selected == 3 && combos[own].Visible);
	// A second team: the old mark is not freed.
	combos[own].Selected = 1;
	NetShare::TeamComboChanged(Dialog, own);
	Check("TeamComboChanged: old mark kept", me.GetTeam() == 0 && GDlgSupp::TeamChoices[0].Owner == 0
		&& GDlgSupp::TeamChoices[2].Owner == 0);
	// None.
	combos[own].Selected = 0;
	NetShare::TeamComboChanged(Dialog, own);
	Check("TeamComboChanged: no team", me.GetTeam() == -2 && me.Team == -1);
	// No players: the combo alone.
	NoPlayers();
	combos[own].Selected = 4;
	NetShare::TeamComboChanged(Dialog, own);
	Check("TeamComboChanged: no players", me.GetTeam() == -2 && GDlgSupp::TeamChoices[3].Owner == 0);
	SetPlayers(players);

	// Another row: the computer slot's allies word.
	MakeCombo(GDlgSupp::ControlDId(5), {-2, 0, 1}, 2);
	NetShare::TeamComboChanged(Dialog, GDlgSupp::ControlDId(5));
	Check("TeamComboChanged: another row", Slots.Allies[5] == 1 && GDlgSupp::TeamChoices[1].Owner == -1
		&& me.GetTeam() == -2);
	// An id of no row: Starts[7].
	Slots.Starts[7] = 4;
	MakeCombo(0x9999, {3}, 0);
	NetShare::TeamComboChanged(Dialog, 0x9999);
	Check("TeamComboChanged: row -1", Slots.Starts[7] == 3 && Slots.Allies[7] == -1);

	// TeamCombosChanged: each row's team combo.
	ResetSlots();
	for (GDlgSupp::Choice & choice : GDlgSupp::TeamChoices) {
		choice.Owner = -1;
	}
	Session.OwnRow = 3;
	FillRows({}, NetShare::EasyAISlot);
	Rows[3] = &me;
	for (int row = 0; row < 8; ++row) {
		MakeCombo(GDlgSupp::ControlDId(row), {-2, 0, 1, 2, 3}, row % 5);
	}
	NetShare::TeamCombosChanged(Dialog);
	bool allies = true;
	for (int row = 0; row < 8; ++row) {
		if (row != 3) {
			// Item 0 holds -2, item i the team i - 1.
			allies = allies && Slots.Allies[row] == (row % 5 == 0 ? -2 : row % 5 - 1);
		}
	}
	Check("TeamCombosChanged: the computers' allies", allies);
	Check("TeamCombosChanged: own row", Slots.Allies[3] == -1 && me.GetTeam() == 2
		&& GDlgSupp::TeamChoices[2].Owner == 3);

	for (GDlgSupp::Choice & choice : GDlgSupp::TeamChoices) {
		choice.Owner = -1;
	}
	Session.OwnRow = -1;
	NoPlayers();
	FillRows({}, nullptr);
	ResetSlots();
	RemoveCombos();
}

} // namespace

int main()
{
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	SetPlaceholders();
	int const savedObserverRow = NetShare::ObserverRow;

	TestNames();
	TestResetAndOwnRow();
	TestFull();
	TestResetOtherMarks();
	TestSide();
	TestColor();
	TestStart();
	TestTeam();

	NetShare::ObserverRow = savedObserverRow;
	ClearPlaceholders();
	Session.GameMode = 0;
	StringTable::Unload();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18a_netshare: all passed\n");
	return 0;
}
