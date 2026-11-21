#include "ui/netshare.h"

#include "file/ccfileclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "ipx/ipxaddressclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/stricmp.h"
#include "platform/wcsicmp.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "session/nodenametype.h"
#include "session/multimission.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

#include <cstdio>
#include <cstring>
#include <new>

// gamemd 0x5E9B20 NetShare::ComboItemData(HWND, int, int) (?)
std::intptr_t NetShare::ComboItemData(void * dialog, int id, std::intptr_t index)
{
	if (index == -1) {
		index = Platform::Send_Dialog_Item_Message(dialog, id, 0x147, 0, 0); // CB_GETCURSEL
	}
	std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150, // CB_GETITEMDATA
		static_cast<std::uintptr_t>(index), 0);
	return data != -1 ? data : 0; // inc, neg, sbb, and: CB_ERR gives 0
}

// gamemd 0x5E2F80 NetShare::ChosenMode() (?)
MPGameModeClass * NetShare::ChosenMode()
{
	MPGameModeClass * const mode = MPGameModeClass::Get(SessionClass::Instance.Config.MPModeIndex); // 0xA8B250
	if (mode != nullptr) {
		return mode;
	}
	return MPGameModeClass::FirstMode(); // a tail jump
}

NodeNameType * NetShare::OpenSlot = nullptr;     // 0xAC119C
NodeNameType * NetShare::ClosedSlot = nullptr;   // 0xAC11A0
NodeNameType * NetShare::EasyAISlot = nullptr;   // 0xAC11A4
NodeNameType * NetShare::NormalAISlot = nullptr; // 0xAC11A8
NodeNameType * NetShare::HardAISlot = nullptr;   // 0xAC11AC
NodeNameType * NetShare::WaitingSlot = nullptr;  // 0xAC11B0
WideChar const * NetShare::PlaceholderNames[7] = {}; // 0xAC117C
int NetShare::ObserverRow = -1; // 0x8316A4

namespace {

char const NetShareFile[] = "D:\\ra2mdpost\\netshare.cpp"; // 0x8317D8

// The C runtime's wcscmp (0x7CA5D3, ledger/library.tsv) on the game's
// 16-bit characters: only whether the two are equal is looked at here.
bool SameName(WideChar const * left, WideChar const * right)
{
	for (;; ++left, ++right) {
		if (*left != *right) {
			return false;
		}
		if (*left == 0) {
			return true;
		}
	}
}

// One placeholder: operator new (0x7C8E17) of 0x85 bytes, the address's
// default constructor (0x53ECB0) on +0x28, then wcscpy (0x7CA489) of the
// name. The other bytes are left as the allocator gave them in the
// original; deliberate: zero here (value-initialized). A failed allocation
// stores null and copies the name to null (a crash); not reproduced: new
// throws instead.
NodeNameType * MakePlaceholder(WideChar const * name)
{
	NodeNameType * const node = new NodeNameType();
	new (node->Address) IPXAddressClass(); // +0x28
	WideChar * to = node->Name; // +0x00, no bound (wcscpy)
	while ((*to++ = *name++) != 0) {
	}
	return node;
}

// The count of open rows, inlined in each user: 8, in an internet game 6,
// 2 when the game is a tournament (WOL::IsTournamentGame) that does not
// lock the teams (WOL::IsTeamLockedGame).
int OpenRowCount()
{
	if (SessionClass::Instance.GameMode != 4) { // 0xA8B238
		return 8;
	}
	if (WOL::IsTournamentGame() && !WOL::IsTeamLockedGame()) { // 0x77D940, 0x77D970
		return 2;
	}
	return 6;
}

// The row is given back: the open observer row for an observer, else open
// below `open` rows and closed from there on.
void FreeRow(int row, int open)
{
	NodeNameType *& slot = SessionClass::Instance.PlayerRowNodes[row]; // +0x2858, 0xA8DA90
	if (slot->SpectatorFlag == 0xFFFFFFFFu) { // +0x6B
		slot = NodeNameType::OpenObserverSlot; // 0xAC11B4
		return;
	}
	slot = row < open ? NetShare::OpenSlot : NetShare::ClosedSlot;
}

} // namespace

// gamemd 0x5E87A0 NetShare::MakePlaceholders() (?)
void NetShare::MakePlaceholders()
{
	if (PlaceholderNames[0] == nullptr) {
		PlaceholderNames[0] = StringTable::LoadString("GUI:Open", nullptr, NetShareFile, 0xFEE);
		PlaceholderNames[1] = StringTable::LoadString("GUI:Closed", nullptr, NetShareFile, 0xFEF);
		PlaceholderNames[2] = StringTable::LoadString("GUI:AIEasy", nullptr, NetShareFile, 0xFF0);
		PlaceholderNames[3] = StringTable::LoadString("GUI:AINormal", nullptr, NetShareFile, 0xFF1);
		PlaceholderNames[4] = StringTable::LoadString("GUI:AIHard", nullptr, NetShareFile, 0xFF2);
		PlaceholderNames[5] = StringTable::LoadString("GUI:Waiting", nullptr, NetShareFile, 0xFF3);
		PlaceholderNames[6] = StringTable::LoadString("GUI:OpenObserver", nullptr, NetShareFile, 0xFF4);
	}
	NodeNameType ** const slots[7] = {&OpenSlot, &ClosedSlot, &EasyAISlot, &NormalAISlot, &HardAISlot,
		&WaitingSlot, &NodeNameType::OpenObserverSlot};
	for (int i = 0; i < 7; ++i) {
		if (*slots[i] == nullptr) {
			*slots[i] = MakePlaceholder(PlaceholderNames[i]);
		}
	}
}

// gamemd 0x5C6120 NetShare::DeleteNodes(DynamicVectorClass<NodeNameType *> &) (?)
void NetShare::DeleteNodes(DynamicVectorClass<NodeNameType *> & nodes)
{
	for (int i = 0; i < nodes.Count; ++i) { // +0x10
		delete nodes.Items[i]; // +0x04; 0x7C8B3D
	}
	nodes.Clear(); // slot 3 (+0x0C)
}

// gamemd 0x5E8A20 NetShare::DeletePlaceholders() (?)
void NetShare::DeletePlaceholders()
{
	NodeNameType ** const slots[7] = {&OpenSlot, &ClosedSlot, &EasyAISlot, &NormalAISlot, &HardAISlot,
		&WaitingSlot, &NodeNameType::OpenObserverSlot};
	for (NodeNameType ** slot : slots) {
		if (*slot != nullptr) {
			delete *slot; // 0x7C8B3D
			*slot = nullptr;
		}
	}
	DeleteNodes(NodeNameType::Array); // 0xA8DA74, a tail jump
}

// gamemd 0x5E93F0 NetShare::IsPlayerNode(NodeNameType const *) (?)
bool NetShare::IsPlayerNode(NodeNameType const * node)
{
	return node != nullptr && node != OpenSlot && node != ClosedSlot && node != WaitingSlot
		&& node != NodeNameType::OpenObserverSlot && node != EasyAISlot && node != NormalAISlot
		&& node != HardAISlot;
}

// gamemd 0x5E9440 NetShare::IsAINode(NodeNameType const *) (?)
bool NetShare::IsAINode(NodeNameType const * node)
{
	return node != nullptr && (node == EasyAISlot || node == NormalAISlot || node == HardAISlot);
}

// gamemd 0x5E9470 NetShare::IsTakenNode(NodeNameType const *) (?)
bool NetShare::IsTakenNode(NodeNameType const * node)
{
	return node != nullptr && node != OpenSlot && node != ClosedSlot && node != NodeNameType::OpenObserverSlot
		&& node != WaitingSlot;
}

// gamemd 0x5E94D0 NetShare::CountAIRows() (?)
int NetShare::CountAIRows()
{
	int count = 0;
	for (NodeNameType const * node : SessionClass::Instance.PlayerRowNodes) { // 0xA8DA90
		if (IsAINode(node)) {
			++count;
		}
	}
	return count;
}

// gamemd 0x5E9560 NetShare::NoOpenObserverRow() (?)
bool NetShare::NoOpenObserverRow()
{
	for (NodeNameType const * node : SessionClass::Instance.PlayerRowNodes) { // 0xA8DA90
		if (node == NodeNameType::OpenObserverSlot) { // 0xAC11B4
			return false;
		}
	}
	return true;
}

// gamemd 0x5E9580 NetShare::ObserverRowTaken() (?)
bool NetShare::ObserverRowTaken()
{
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
		if (IsTakenNode(node) && row == ObserverRow && node->SpectatorFlag == 0xFFFFFFFFu) { // 0x8316A4; +0x6B
			return true;
		}
	}
	return false;
}

// gamemd 0x5E9240 NetShare::PlaceNode(NodeNameType *) (?)
int NetShare::PlaceNode(NodeNameType * node)
{
	bool const observer = node->SpectatorFlag == 0xFFFFFFFFu; // +0x6B
	for (int row = 0; row < 8; ++row) {
		NodeNameType *& slot = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
		if ((slot == OpenSlot && !observer) || (slot == NodeNameType::OpenObserverSlot && observer)) {
			slot = node;
			return row;
		}
	}
	return -1;
}

// gamemd 0x5E9290 NetShare::FreeRowOfAddress(IPXAddressClass const &) (?)
void NetShare::FreeRowOfAddress(IPXAddressClass const & address)
{
	int open = OpenRowCount();
	if (ObserverRow == 0 && open < 7) { // 0x8316A4
		++open;
	}
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
		// The original reads the address of a null row's node (+0x28 of
		// null); deliberate: a null row matches nothing.
		if (node == nullptr) {
			continue;
		}
		if (reinterpret_cast<IPXAddressClass const &>(node->Address) == address) { // +0x28; 0x53EE70
			FreeRow(row, open);
			return;
		}
	}
}

// gamemd 0x5E9340 NetShare::FreeRowOfName(char const *) (?)
void NetShare::FreeRowOfName(char const * name)
{
	int open = OpenRowCount();
	if (ObserverRow == 0 && open < 7) { // 0x8316A4
		++open;
	}
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
		if (node != nullptr && Platform_Stricmp(name, WideToCharRing(node->Name)) == 0) { // 0x7350C0; 0x7C8D20
			FreeRow(row, open);
			return;
		}
	}
}

// gamemd 0x5E8AE0 NetShare::ResetRows() (?)
void NetShare::ResetRows()
{
	int const open = OpenRowCount();
	for (int row = 0; row < 8; ++row) {
		SessionClass::Instance.PlayerRowNodes[row] = row < open ? OpenSlot : ClosedSlot; // 0xA8DA90
	}
}

// gamemd 0x5E8D90 NetShare::SetRowNode(int, NodeNameType *) (?)
void NetShare::SetRowNode(int row, NodeNameType * node)
{
	SessionClass::Instance.PlayerRowNodes[row] = node; // 0xA8DA90
}

// gamemd 0x5E8D00 NetShare::RowOfName(WideChar const *) (?)
int NetShare::RowOfName(WideChar const * name)
{
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
		if (node != nullptr && Platform_Wcsicmp(name, node->Name) == 0) { // 0x7DD0F8
			return row;
		}
	}
	return -1;
}

// gamemd 0x5E8D40 NetShare::RowOfFirstNode() (?)
int NetShare::RowOfFirstNode()
{
	if (NodeNameType::Array.Count == 0) { // 0xA8DA84
		return -1;
	}
	WideChar const * const name = NodeNameType::Array.Items[0]->Name; // 0xA8DA78
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
		if (node != nullptr && Platform_Wcsicmp(name, node->Name) == 0) { // 0x7DD0F8
			return row;
		}
	}
	return -1;
}

// gamemd 0x5EDDE0 NetShare::EnableOwnRow(HWND, bool) (?)
void NetShare::EnableOwnRow(void * dialog, bool enable)
{
	if (dialog == nullptr) {
		return;
	}
	int const row = RowOfFirstNode(); // inline
	if (row == ObserverRow) { // 0x8316A4
		return;
	}
	// Columns A, B and C in turn: the id, the control, its state.
	int (*const columns[3])(int) = {GDlgSupp::ControlAId, GDlgSupp::ControlBId, GDlgSupp::ControlCId}; // 0x4E37D0, 0x4E41D0, 0x4E4E60
	for (int (*column)(int) : columns) {
		void * const control = Platform::Get_Dialog_Item(dialog, column(row)); // GetDlgItem
		if (control != nullptr) {
			Platform::Enable_Window(control, enable ? 1 : 0); // EnableWindow
		}
	}
	void * const control = Platform::Get_Dialog_Item(dialog, GDlgSupp::ControlDId(row)); // 0x4E5940
	if (control == nullptr) {
		return;
	}
	MPGameModeClass const * const mode = SessionClass::Instance.MPGameMode; // 0xA8B23C (+0x04)
	if (enable && mode != nullptr && !mode->AlliesAllowed) { // +0x3C
		Platform::Enable_Window(control, 0);
		return;
	}
	Platform::Enable_Window(control, enable ? 1 : 0);
}

// gamemd 0x5E96A0 NetShare::ColorTaken(int) (?)
bool NetShare::ColorTaken(int color)
{
	if (color == -2) {
		return false;
	}
	for (NodeNameType const * node : SessionClass::Instance.PlayerRowNodes) { // 0xA8DA90
		if (IsPlayerNode(node) && node->GetColor() == color) { // 0x696F20
			return true;
		}
	}
	for (int color2 : SessionClass::Instance.Config.AISlots.Colors) { // 0xA8B2BC
		if (color2 == color) {
			return true;
		}
	}
	return false;
}

// gamemd 0x5E9720 NetShare::StartTaken(int) (?)
bool NetShare::StartTaken(int start)
{
	if (start == -2) {
		return false;
	}
	for (NodeNameType const * node : SessionClass::Instance.PlayerRowNodes) { // 0xA8DA90
		if (IsPlayerNode(node) && node->GetStartPoint() == start) { // 0x696F50
			return true;
		}
	}
	for (int start2 : SessionClass::Instance.Config.AISlots.Starts) { // 0xA8B2DC
		if (start2 == start) {
			return true;
		}
	}
	return false;
}

// gamemd 0x5E98F0 NetShare::RowControlId(int) (?)
int NetShare::RowControlId(int row)
{
	if (row >= 0 && row <= 7) {
		return 0x411 + row;
	}
	return -1;
}

// gamemd 0x5E9950 NetShare::ControlRow(int) (?)
int NetShare::ControlRow(int id)
{
	if (id >= 0x411 && id <= 0x418) {
		return id - 0x411;
	}
	return -1;
}

// gamemd 0x5E99C0 NetShare::RowText(NodeNameType const *) (?)
WideChar const * NetShare::RowText(NodeNameType const * node)
{
	// The waiting placeholder is not among the tests (STT:PlayerHuman).
	if (node == OpenSlot) {
		return StringTable::LoadString("STT:PlayerOpen", nullptr, NetShareFile, 0x1354);
	}
	if (node == ClosedSlot) {
		return StringTable::LoadString("STT:PlayerClosed", nullptr, NetShareFile, 0x1356);
	}
	if (node == EasyAISlot) {
		return StringTable::LoadString("STT:PlayerDumbAI", nullptr, NetShareFile, 0x1358);
	}
	if (node == NormalAISlot) {
		return StringTable::LoadString("STT:PlayerSmartAI", nullptr, NetShareFile, 0x135A);
	}
	if (node == HardAISlot) {
		return StringTable::LoadString("STT:PlayerGeniusAI", nullptr, NetShareFile, 0x135C);
	}
	if (node == NodeNameType::OpenObserverSlot) {
		return StringTable::LoadString("STT:PlayerOpenObserver", nullptr, NetShareFile, 0x135E);
	}
	return StringTable::LoadString("STT:PlayerHuman", nullptr, NetShareFile, 0x1360);
}

// gamemd 0x5E8BF0 NetShare::FindNode(WideChar const *) (?)
NodeNameType * NetShare::FindNode(WideChar const * name)
{
	// The placeholders are compared without a null check (the original
	// reads the name of a null one); deliberate: a null one matches
	// nothing.
	NodeNameType * const placeholders[7] = {OpenSlot, ClosedSlot, EasyAISlot, NormalAISlot, HardAISlot,
		WaitingSlot, NodeNameType::OpenObserverSlot};
	for (NodeNameType * node : placeholders) {
		if (node != nullptr && SameName(node->Name, name)) { // 0x7CA5D3
			return node;
		}
	}
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		if (SameName(node->Name, name)) {
			return node;
		}
	}
	return nullptr;
}

// ---- Wave 18a (foundation pass) ---------------------------------------------

WideChar NetShare::RowsText[0xD8] = {};     // 0xAC0B94
WideChar NetShare::LastRowsText[0xB0] = {}; // 0xAC0D44

namespace {

// The word of computer slot `row` in `array` of Config.AISlots. The
// handlers index the arrays with a combo's row unchecked; for row -1 (an
// id of no row) that is the word before the array: the previous array's
// last, AIDifficulty before Difficulties (the session's layout).
int & SlotWord(int (&array)[8], int row)
{
	GameOptionsType & config = SessionClass::Instance.Config;
	AISlotsStruct & slots = config.AISlots;
	if (row >= 0) {
		return array[row];
	}
	if (&array == &slots.Difficulties) {
		return config.AIDifficulty; // +0x28
	}
	if (&array == &slots.Countries) {
		return slots.Difficulties[7];
	}
	if (&array == &slots.Colors) {
		return slots.Countries[7];
	}
	if (&array == &slots.Starts) {
		return slots.Colors[7];
	}
	return slots.Starts[7]; // before Allies
}

// The player's node: the first of NodeNameType::Array (Items[0]).
NodeNameType * FirstNode()
{
	return NodeNameType::Array.Items[0]; // 0xA8DA78
}

} // namespace

// gamemd 0x5E8740 NetShare::IsNetworkNameNode(int) (?)
bool NetShare::IsNetworkNameNode(int index)
{
	return SameName(NodeNameType::Array.Items[index]->Name, Game::NetworkText); // 0xA8DA78; 0xA8D610; 0x7CA5D3
}

// gamemd 0x5E8760 NetShare::IsHandleNetworkName() (?)
bool NetShare::IsHandleNetworkName()
{
	return SameName(CharToWideRing(SessionClass::Instance.Handle), Game::NetworkText); // 0xA8B380 (+0x148); 0x735120
}

// gamemd 0x5E8780 NetShare::IsHandle(WideChar const *) (?)
bool NetShare::IsHandle(WideChar const * name)
{
	return SameName(name, CharToWideRing(SessionClass::Instance.Handle)); // 0x735120; 0x7CA5D3
}

// gamemd 0x5E8B60 NetShare::ResetRowsAndAI() (?)
void NetShare::ResetRowsAndAI()
{
	int const open = OpenRowCount(); // inline: 8, 6 or 2
	for (int row = 0; row < 8; ++row) { // rep stos twice
		SessionClass::Instance.PlayerRowNodes[row] = row < open ? OpenSlot : ClosedSlot; // 0xA8DA90
	}
	SessionClass::Instance.OwnRow = -1; // 0xA8DA8C
	SessionClass::Instance.Config.Clear_AI_Players(); // 0x69B540 on 0xA8B250
	LastRowsText[0] = 0; // 0xAC0D44, a 16-bit store
	RowsText[0] = 0;     // 0xAC0B94
}

// gamemd 0x5E8DA0 NetShare::SetOwnRow(int) (?)
void NetShare::SetOwnRow(int row)
{
	SessionClass::Instance.OwnRow = row; // 0xA8DA8C
	SessionClass::Instance.PlayerRowNodes[row] = FirstNode(); // 0xA8DA90
}

// gamemd 0x5E9510 NetShare::AreRowsFull() (?)
bool NetShare::AreRowsFull()
{
	SessionClass const & session = SessionClass::Instance;
	int rows = session.ScenarioMaxPlayers; // 0xA8BB0C
	if (session.MPlayerMax < rows) {       // 0xA8B548
		rows = session.MPlayerMax;
	}
	for (int row = 0; row < rows; ++row) {
		if (session.PlayerRowNodes[row] == OpenSlot) { // 0xAC119C
			return false;
		}
	}
	if (ObserverRow == 0 && rows < 8 && session.PlayerRowNodes[rows] == OpenSlot) { // 0x8316A4
		return false;
	}
	return true;
}

// gamemd 0x5E95E0 NetShare::IsChannelFull() (?)
bool NetShare::IsChannelFull()
{
	SessionClass const & session = SessionClass::Instance;
	int most = session.MPlayerMax; // 0xA8B548
	if (session.ScenarioMaxPlayers <= most) { // 0xA8BB0C
		most = session.ScenarioMaxPlayers;
	}
	int const players = NodeNameType::Array.Count; // 0xA8DA84
	int observer = 0;
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		if (IsTakenNode(node) && row == ObserverRow && node->SpectatorFlag == 0xFFFFFFFFu) { // inline; +0x6B
			observer = 1;
			break;
		}
	}
	// Debug::Log("Channel full - Session.ScenarioMaxPlayers = %d\n") is
	// compiled out (0x4068E0).
	return players - observer > most;
}

// gamemd 0x5E9850 NetShare::ResetOtherMarks() (?)
void NetShare::ResetOtherMarks()
{
	if (UI::GetTopDialogValue() != 0xBC) { // 0x775B20
		void * dialog = UI::FindDialog(0xC2); // 0x775940
		if (dialog == nullptr) {
			dialog = UI::FindDialog(0xC9);
		}
		if (dialog == nullptr) {
			dialog = UI::FindDialog(0xBC);
		}
		if (dialog == nullptr) {
			dialog = UI::FindDialog(0xBD);
		}
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x59F), 1); // GetDlgItem, EnableWindow
	}
	int const count = NodeNameType::Array.Count; // 0xA8DA84, read once
	for (int i = 0; i < count; ++i) {
		NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		if (!SameName(node->Name, Game::NetworkText) && node->unknown_int_77 != 0) { // 0x7CA5D3; +0x77
			node->unknown_int_77 = 0;
		}
	}
}

// gamemd 0x5E9B60 NetShare::SideComboChanged(HWND, int) (?)
void NetShare::SideComboChanged(void * dialog, int id)
{
	int const side = GDlgSupp::SelectedSide(dialog, id, -1); // 0x4E4170
	int const row = GDlgSupp::RowOfControlA(id);             // 0x4E3830
	SessionClass & session = SessionClass::Instance;
	if (row == session.OwnRow) { // 0xA8DA8C
		session.SetSide(side, false); // 0x69B760
		if (NodeNameType::Array.Count != 0) {
			FirstNode()->SetCountry(side); // 0x696F90
		}
		return;
	}
	// Row -1 reads OwnRow's word as the node: never a placeholder.
	NodeNameType const * const node = row >= 0 ? session.PlayerRowNodes[row] : nullptr; // 0xA8DA90
	AISlotsStruct & slots = session.Config.AISlots;
	if (IsAINode(node)) { // inline
		SlotWord(slots.Countries, row) = side; // 0xA8B29C
		return;
	}
	SlotWord(slots.Countries, row) = -1;    // 0xA8B29C
	SlotWord(slots.Difficulties, row) = -1; // 0xA8B27C
	SlotWord(slots.Colors, row) = -1;       // 0xA8B2BC
}

// gamemd 0x5E9C00 NetShare::ColorComboChanged(HWND, int) (?)
void NetShare::ColorComboChanged(void * dialog, int id)
{
	int color = GDlgSupp::SelectedColor(dialog, id, -1); // 0x4E4E20
	int const row = GDlgSupp::RowOfControlB(id);         // 0x4E4230
	SessionClass & session = SessionClass::Instance;
	AISlotsStruct & slots = session.Config.AISlots;
	if (row != session.OwnRow) { // 0xA8DA8C
		SlotWord(slots.Colors, row) = color; // 0xA8B2BC
		return;
	}
	GDlgSupp::TakeSelectedColor(dialog, id); // 0x4E4C20
	if (color != -2) {
		// Taken by a player's row (this computer's too) or a computer slot:
		// random instead.
		bool taken = false;
		for (NodeNameType const * node : session.PlayerRowNodes) { // 0xA8DA90..0xA8DAB0
			if (IsPlayerNode(node) && node->GetColor() == color) { // inline; 0x696F20
				taken = true;
				break;
			}
		}
		for (int i = 0; !taken && i < 8; ++i) {
			taken = slots.Colors[i] == color; // 0xA8B2BC..0xA8B2DC
		}
		if (taken) {
			color = -2;
		}
	}
	session.SetColor(color, false); // 0x69B7E0
	if (NodeNameType::Array.Count != 0) {
		FirstNode()->SetColor(color); // 0x696FC0
	}
}

// gamemd 0x5E9CE0 NetShare::StartComboChanged(HWND, int) (?)
void NetShare::StartComboChanged(void * dialog, int id)
{
	int start = GDlgSupp::SelectedStart(dialog, id, -1); // 0x4E5900
	int const row = GDlgSupp::RowOfControlC(id);         // 0x4E4EC0
	SessionClass & session = SessionClass::Instance;
	AISlotsStruct & slots = session.Config.AISlots;
	if (row != session.OwnRow) { // 0xA8DA8C
		SlotWord(slots.Starts, row) = start; // 0xA8B2DC
		return;
	}
	GDlgSupp::TakeSelectedStart(dialog, id); // 0x4E5700
	if (start != -2) {
		bool taken = false;
		for (NodeNameType const * node : session.PlayerRowNodes) { // 0xA8DA90..0xA8DAB0
			if (IsPlayerNode(node) && node->GetStartPoint() == start) { // inline; 0x696F50
				taken = true;
				break;
			}
		}
		for (int i = 0; !taken && i < 8; ++i) {
			taken = slots.Starts[i] == start; // 0xA8B2DC..0xA8B2FC
		}
		if (taken) {
			start = -2;
		}
	}
	// The session keeps no start position: only the node takes it.
	if (NodeNameType::Array.Count != 0) {
		FirstNode()->SetStartPoint(start); // 0x696FF0
	}
}

// gamemd 0x5E9DB0 NetShare::TeamComboChanged(HWND, int) (?)
void NetShare::TeamComboChanged(void * dialog, int id)
{
	int const team = GDlgSupp::SelectedTeam(dialog, id, -1); // 0x4E6030
	int const row = GDlgSupp::RowOfControlD(id);             // 0x4E59A0
	SessionClass & session = SessionClass::Instance;
	if (row != session.OwnRow) { // 0xA8DA8C
		SlotWord(session.Config.AISlots.Allies, row) = team; // 0xA8B2FC
		return;
	}
	GDlgSupp::SelectTeam(dialog, id, team); // 0x4E5ED0
	if (NodeNameType::Array.Count != 0) {
		FirstNode()->SetTeam(team); // 0x697020
	}
}

// gamemd 0x5E9E00 NetShare::TeamCombosChanged(HWND) (?)
void NetShare::TeamCombosChanged(void * dialog)
{
	for (int row = 0; row < 8; ++row) {
		TeamComboChanged(dialog, GDlgSupp::ControlDId(row)); // inline; 0x4E5940
	}
}

// gamemd 0x5E6520 NetShare::MapPlayerCount(int) (?)
int NetShare::MapPlayerCount(int index)
{
	DynamicVectorClass<MultiMission *> const & maps = SessionClass::Instance.MultiMission; // 0xA8B8C8
	if (index < 0 || index >= maps.Count) { // 0xA8B8D8
		return 0;
	}
	// The executable copies the name (strcpy) into a 0x84-byte stack buffer
	// first; a name of 0x84 characters or more overruns it. The file is
	// opened by the whole name here.
	char name[sizeof(MultiMission::FileName)];
	std::strcpy(name, maps.Items[index]->FileName); // 0xA8B8CC; +0x58
	CCFileClass file(name);                          // 0x4739F0
	INIClass ini;                                    // inline
	if (!ini.Load(file, false)) { // 0x525A10
		return 0;
	}
	int count = 0;
	for (int i = 0; i < 8; ++i) {
		char key[32];
		std::sprintf(key, "%d", i); // 0x7C8EF4, 0x817F6C
		if (ini.ReadInteger("Waypoints", key, -1) != -1) { // 0x5276D0, 0x82DB0C
			++count;
		}
	}
	if (count == 0) {
		count = ini.ReadInteger("RandomMap", "NumPlayers", 0); // 0x82BB24, 0x82BBD8
		if (count == 0) {
			count = 8;
		}
	}
	return count; // ~INIClass 0x5256F0, then the file's destructor
}

// ---- the rows for the online game's options (wave 20a, WOL pass) ---------

namespace {

NodeNameType * RowNode(int row)
{
	return SessionClass::Instance.PlayerRowNodes[row]; // +0x2858, 0xA8DA90
}

// A computer row's node (inline in each caller).
bool IsComputerRowNode(NodeNameType const * node)
{
	return node != nullptr
		&& (node == NetShare::EasyAISlot || node == NetShare::NormalAISlot || node == NetShare::HardAISlot); // 0xAC11A4 ..
}

// The open, closed and waiting placeholders (0xAC119C, 0xAC11A0, 0xAC11B0).
bool IsEmptyRowNode(NodeNameType const * node)
{
	return node == NetShare::OpenSlot || node == NetShare::ClosedSlot || node == NetShare::WaitingSlot;
}

// The value of a row for RowColor, RowStart and RowTeam: `slots` for a
// computer row, -2 for the placeholders, else `own` of the node.
int RowValue(int row, int const * slots, int (NodeNameType::*own)() const)
{
	NodeNameType const * const node = RowNode(row);
	if (IsComputerRowNode(node)) {
		return slots[row];
	}
	if (IsEmptyRowNode(node) || node == NodeNameType::OpenObserverSlot) { // 0xAC11B4
		return -2;
	}
	// Deliberate change: an empty row (null) gives -2 (the executable
	// calls through null).
	return node != nullptr ? (node->*own)() : -2;
}

// The rows' values as "%d," each, appended (sprintf 0x7C8EF4 with
// 0x831D44; strcat inline). The executable formats each into a 4-byte
// local (its push ecx), enough for the values the rows hold (-3 to 99);
// a longer one overruns its stack. Memory-unsafe: here a 16-byte local
// gives the text that overrun would have appended.
void RowValuesText(char * out, int (*value)(int))
{
	out[0] = '\0';
	for (int row = 0; row < 8; ++row) {
		char text[16];
		std::snprintf(text, sizeof(text), "%d,", value(row));
		std::strcat(out, text);
	}
}

} // namespace

// gamemd 0x5EA8E0 NetShare::RowIsSettled(int) (?)
bool NetShare::RowIsSettled(int row)
{
	NodeNameType const * const node = RowNode(row);
	if (IsComputerRowNode(node)) {
		return true;
	}
	return node != nullptr && node->unknown_int_77 == 1; // +0x77
}

// gamemd 0x5EA920 NetShare::RowCountry(int) (?)
int NetShare::RowCountry(int row)
{
	int country = -2;
	NodeNameType const * const node = RowNode(row);
	SessionClass const & session = SessionClass::Instance;
	if (session.MPGameMode != nullptr && (session.GameMode == 3 || session.GameMode == 4)) { // +0x04, +0x00
		country = session.MPGameMode->vt_entry_28(); // slot 10
	}
	if (IsComputerRowNode(node)) {
		return session.Config.AISlots.Countries[row]; // +0x64
	}
	if (!IsEmptyRowNode(node)) {
		if (node == NodeNameType::OpenObserverSlot) {
			return -3;
		}
		// Deliberate change: an empty row (null) keeps the value so far
		// (the executable calls through null).
		if (node != nullptr) {
			country = node->GetCountry(); // 0x696F10
		}
	}
	return country;
}

// gamemd 0x5EA9B0 NetShare::RowColor(int) (?)
int NetShare::RowColor(int row)
{
	return RowValue(row, SessionClass::Instance.Config.AISlots.Colors, &NodeNameType::GetColor); // +0x84; 0x696F20
}

// gamemd 0x5EAA10 NetShare::RowStart(int) (?)
int NetShare::RowStart(int row)
{
	return RowValue(row, SessionClass::Instance.Config.AISlots.Starts, &NodeNameType::GetStartPoint); // +0xA4; 0x696F50
}

// gamemd 0x5EAA70 NetShare::RowTeam(int) (?)
int NetShare::RowTeam(int row)
{
	return RowValue(row, SessionClass::Instance.Config.AISlots.Allies, &NodeNameType::GetTeam); // +0xC4; 0x696F70
}

// gamemd 0x5EAAD0 NetShare::RowAcceptControl(int) (?)
int NetShare::RowAcceptControl(int row)
{
	if (row >= 0 && row <= 7) {
		return 0x6D2 + row;
	}
	return -1;
}

// gamemd 0x5EAB30 NetShare::RowColorsText(char *) (?)
void NetShare::RowColorsText(char * out)
{
	RowValuesText(out, &RowColor);
}

// gamemd 0x5EAC00 NetShare::RowStartsText(char *) (?)
void NetShare::RowStartsText(char * out)
{
	RowValuesText(out, &RowStart);
}

// gamemd 0x5EACD0 NetShare::RowTeamsText(char *) (?)
void NetShare::RowTeamsText(char * out)
{
	RowValuesText(out, &RowTeam);
}

// gamemd 0x5EADA0 NetShare::SelectRowStarts(HWND) (?)
void NetShare::SelectRowStarts(void * dialog)
{
	for (int row = 0; row < 8; ++row) {
		int const id = GDlgSupp::ControlCId(row); // 0x4E4E60
		GDlgSupp::SelectStart(dialog, id, RowStart(row)); // 0x4E5480
	}
}

// gamemd 0x5EAE40 NetShare::SelectRowTeams(HWND) (?)
void NetShare::SelectRowTeams(void * dialog)
{
	for (int row = 0; row < 8; ++row) {
		int const id = GDlgSupp::ControlDId(row); // 0x4E5940
		GDlgSupp::SelectTeam(dialog, id, RowTeam(row)); // 0x4E5ED0
	}
}

char NetShare::OldColorsText[0x24] = {};  // 0xAC0AC8
char NetShare::ColorsText[0x24] = {};     // 0xAC0AEC
char NetShare::OptionsText[0x38] = {};    // 0xAC0B10
char NetShare::OldOptionsText[0x38] = {}; // 0xAC0EA4

// gamemd 0x5E8B40 NetShare::ClearOptionTexts() (?)
void NetShare::ClearOptionTexts()
{
	OldColorsText[0] = '\0';
	ColorsText[0] = '\0';
	OldOptionsText[0] = '\0';
	OptionsText[0] = '\0';
}

// gamemd 0x5EE190 NetShare::ReadObserverMode() (?)
void NetShare::ReadObserverMode()
{
	Game::ObserverMode = CCINIClass::INI_RA2MD.ReadInteger("MultiPlayer", "ObserverMode", 0); // 0x5276D0; 0xAC10C8
}

// gamemd 0x5E2620 NetShare::HashName(Wstring const &) (?)
unsigned NetShare::HashName(Wstring const & name)
{
	unsigned hash = static_cast<unsigned>(name.Length()); // 0x7B54B0
	for (unsigned i = 0; i < name.Length(); ++i) {
		hash += static_cast<unsigned>(static_cast<int>(static_cast<signed char>(name.PeekBuffer()[i])) + static_cast<int>(i)); // movsbl
		hash = (hash << 8) ^ (hash >> 24);
	}
	return hash;
}

// gamemd 0x5E2670 NetShare::HashWideName(WideWstring const &) (?)
unsigned NetShare::HashWideName(WideWstring const & name)
{
	unsigned hash = static_cast<unsigned>(name.Length()); // 0x7B71B0
	for (unsigned i = 0; i < name.Length(); ++i) {
		hash += static_cast<unsigned>(name.PeekBuffer()[i]) + i; // 0x7B7100; movzwl
		hash = (hash << 8) ^ (hash >> 24);
	}
	return hash;
}
