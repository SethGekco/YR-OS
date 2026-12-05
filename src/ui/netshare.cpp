#include "ui/netshare.h"

#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "ipx/ipxaddressclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/stricmp.h"
#include "platform/wcsicmp.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "session/nodenametype.h"
#include "session/multimission.h"
#include "session/netsharelobby.h"
#include "session/netsharechat.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/ui.h"
#include "wol/channelusers.h"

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
// name. The other bytes are left as the allocator gave them, here too
// (FIX NetSharePlaceholderBytes zeroes them; see MakePlaceholders).
// Modelling: a failed allocation stores null and copies the name to null
// (a crash) in the executable; new throws instead.
NodeNameType * MakePlaceholder(WideChar const * name)
{
	NodeNameType * node;
	if constexpr (Fixes::Enabled) {
		node = new NodeNameType(); // FIX NetSharePlaceholderBytes
	} else {
		node = new NodeNameType; // the heap's bytes
	}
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
	return NetShare::Most_Rows(); // inlined: 0x5E6440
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
	// FIX NetSharePlaceholderBytes: the executable leaves every byte of a
	// placeholder but the name and the address as the heap gave them
	// (garbage C++ cannot reproduce); this zeroes them (MakePlaceholder).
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
		if constexpr (Fixes::Enabled) {
			// FIX NetShareFreeRowNullNode: the executable compares the
			// address of a null row's node (+0x28 of null: a fault); this
			// lets a null row match nothing.
			if (node == nullptr) {
				continue;
			}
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
	// The placeholders are compared without a null check.
	NodeNameType * const placeholders[7] = {OpenSlot, ClosedSlot, EasyAISlot, NormalAISlot, HardAISlot,
		WaitingSlot, NodeNameType::OpenObserverSlot};
	for (NodeNameType * node : placeholders) {
		if constexpr (Fixes::Enabled) {
			// FIX NetShareFindNodeNoPlaceholder: the executable reads the
			// name of a placeholder not made yet (null: a fault); this
			// lets it match nothing.
			if (node == nullptr) {
				continue;
			}
		}
		if (SameName(node->Name, name)) { // 0x7CA5D3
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
	if constexpr (Fixes::Enabled) {
		if (node == nullptr) { // FIX NetShareRowValueNull (see RowColor)
			return -2;
		}
	}
	return (node->*own)(); // through null for an empty row (a fault)
}

// The rows' values as "%d," each, appended (sprintf 0x7C8EF4 with
// 0x831D44; strcat inline). The executable formats each into a 4-byte
// local (its push ecx), enough for the values the rows hold (-3 to 99);
// a longer one overruns its stack (the terminator lands on the return
// address). FIX NetShareRowTextOverrun (see RowColorsText).
void RowValuesText(char * out, int (*value)(int))
{
	out[0] = '\0';
	for (int row = 0; row < 8; ++row) {
		if constexpr (Fixes::Enabled) {
			char text[16]; // FIX NetShareRowTextOverrun
			std::snprintf(text, sizeof(text), "%d,", value(row));
			std::strcat(out, text);
		} else {
			char text[4]; // overrun by a value of three or more characters
			std::sprintf(text, "%d,", value(row));
			std::strcat(out, text);
		}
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
	if constexpr (Fixes::Enabled) {
		// FIX NetShareRowSettledNull: the executable reads the mark
		// (+0x77) of an empty row's null node (a fault); this takes the
		// row for unsettled.
		if (node == nullptr) {
			return false;
		}
	}
	return node->unknown_int_77 == 1; // +0x77, through null for an empty row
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
		if constexpr (Fixes::Enabled) {
			// FIX NetShareRowCountryNull: the executable calls GetCountry
			// through null for an empty row (a fault); this keeps the
			// value so far.
			if (node == nullptr) {
				return country;
			}
		}
		country = node->GetCountry(); // 0x696F10
	}
	return country;
}

// gamemd 0x5EA9B0 NetShare::RowColor(int) (?)
int NetShare::RowColor(int row)
{
	// FIX NetShareRowValueNull: the executable calls the node's getter
	// (0x696F20, 0x696F50, 0x696F80) through null for an empty row (a
	// fault) in RowColor, RowStart and RowTeam; this gives -2 (RowValue).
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
	// FIX NetShareRowTextOverrun: the executable sprintf's each value into
	// a 4-byte stack local, so a value of three or more characters with its
	// comma (-10 and below, 100 and up) overruns its stack; this formats
	// into 16 bytes (RowValuesText, RowStartsText, RowTeamsText and the
	// countries in RefreshRows too).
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
char NetShare::StartsText[0x28] = {};     // 0xAC0B6C
char NetShare::OldStartsText[0x2C] = {};  // 0xAC0A9C
char NetShare::TeamsText[0x24] = {};      // 0xAC0B48
char NetShare::OldTeamsText[0x24] = {};   // 0xAC0278
void * NetShare::MapDialog = nullptr;     // 0xAC0D40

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

// gamemd 0x5EA2A0 NetShare::ShowAcceptMarks(HWND) (?)
void NetShare::ShowAcceptMarks(void * dialog)
{
	for (int row = 0; row < 8; ++row) {
		void * const control = Platform::Get_Dialog_Item(dialog, RowAcceptControl(row)); // 0x7E14A8; the ids inline
		NodeNameType * const node = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
		BSurface * picture = nullptr;
		if (IsPlayerNode(node) && SameName(node->Name, Game::NetworkText)) { // inline; 0x7CA5D3, 0xA8D610
			picture = PCX::Instance.GetSurface("wolhost.pcx", nullptr); // 0x6BA140 on 0xAC4848; 0x8316CC -> 0x81B2B8
		} else if (RowIsSettled(row)) { // inline
			picture = PCX::Instance.GetSurface("wolacpt.pcx", nullptr); // 0x8316D0 -> 0x81B2AC
		}
		OwnerDraw::SetStaticPCX(control, picture); // 0x603D30
	}
}

// ---- Wave 21a (lobby pass): the rows' combos and the lobby's refresh -----

namespace {

// The most players the session's map takes: MapMaxPlayers (0x5E64C0) of
// Config.ScenarioIndex (0xA8B254), inline twice in 0x5EB060 and once in
// 0x5E9E70.
int Scenario_Players()
{
	return NetShare::MapMaxPlayers(SessionClass::Instance.Config.ScenarioIndex);
}

// A combo item: the text (message 0x4C2 answers its index) and the node as
// its data (CB_SETITEMDATA).
void Add_Row_Item(void * combo, WideChar const * text, NodeNameType * node)
{
	std::intptr_t const index = Platform::Send_Message(combo, 0x4C2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E14A4
	Platform::Send_Message(combo, 0x151, static_cast<std::uintptr_t>(index), reinterpret_cast<std::intptr_t>(node)); // CB_SETITEMDATA
}

WideChar const * Row_Label(char const * label, int line)
{
	return StringTable::LoadString(label, nullptr, NetShareFile, line); // 0x734E60
}

// wcscat (0x7CA45F, ledger/library.tsv) on the game's 16-bit characters.
void Append_Wide(WideChar * to, WideChar const * text)
{
	while (*to != 0) {
		++to;
	}
	while ((*to++ = *text++) != 0) {
	}
}

// strcmp (inline) of an option text's copy and the text built after it.
bool Text_Changed(char const * old, char const * now)
{
	return std::strcmp(old, now) != 0;
}

void Keep_Text(char * old, std::size_t oldSize, char const * now)
{
	// strcpy inline, unbounded (a text of the eight rows fits; one a
	// RowValuesText overrun lengthened runs on past the global).
	if constexpr (Fixes::Enabled) {
		// FIX NetShareKeepTextBound (see RefreshRows).
		std::strncpy(old, now, oldSize - 1);
		old[oldSize - 1] = '\0';
	} else {
		(void)oldSize;
		std::strcpy(old, now);
	}
}

// Each row's flag (GDlgSupp::SideIcon of RowCountry) on its column E
// control (inline twice in 0x5EA3E0).
void Show_Side_Icons(void * dialog)
{
	for (int row = 0; row < 8; ++row) {
		void * const control = Platform::Get_Dialog_Item(dialog, GDlgSupp::ControlEId(row)); // 0x4E3320
		OwnerDraw::SetStaticPCX(control, GDlgSupp::SideIcon(NetShare::RowCountry(row))); // 0x5EA920, 0x4E3560
	}
}

// Each row's country selected in its column A combo (inline twice).
void Select_Row_Sides(void * dialog)
{
	for (int row = 0; row < 8; ++row) {
		int const id = GDlgSupp::ControlAId(row); // 0x4E37D0
		GDlgSupp::SelectSide(dialog, id, NetShare::RowCountry(row)); // 0x4E3F70
	}
}

// The game mode's slot 30 given the dialog (its HWND).
void Mode_Rows_Shown(void * dialog)
{
	MPGameModeClass * const mode = SessionClass::Instance.MPGameMode; // 0xA8B23C
	if (mode != nullptr) {
		mode->vt_entry_78(dialog); // slot 30
	}
}

} // namespace

// gamemd 0x5EB060 NetShare::FillRowCombos(HWND) (?)
void NetShare::FillRowCombos(void * dialog)
{
	SessionClass & session = SessionClass::Instance;
	// Computer players may be offered: no game mode or its slot 16 says
	// so, and the game is not a tournament.
	bool const computers = (session.MPGameMode == nullptr || session.MPGameMode->vt_entry_40()) // +0x04; slot 16
		&& !WOL::IsTournamentGame(); // 0x77D940
	int openRows = OpenRowCount(); // inline
	if (ObserverRow == 0) { // 0x8316A4
		// The open rows reach one row further: with computer players, or
		// when the count is below its most (a tournament's 2).
		if (computers) {
			++openRows;
		} else {
			int further = OpenRowCount();
			if (session.GameMode == 4 ? further < 6 : further < 8) {
				++further;
			}
			if (further > openRows) {
				++openRows;
			}
		}
	}

	for (int row = 0; row < 8; ++row) {
		// The observer row past the map's players offers no computer
		// players and, below, no open row.
		bool observerOnly = false;
		if (row == ObserverRow) {
			int const players = Scenario_Players();
			NodeNameType * const node = session.PlayerRowNodes[row]; // 0xA8DA90
			if (row > players && node != OpenSlot
				&& (node == nullptr || (node != EasyAISlot && node != NormalAISlot && node != HardAISlot))) {
				observerOnly = true;
			}
			if (row == ObserverRow && session.MPGameMode != nullptr) {
				session.MPGameMode->vt_entry_BC(); // slot 47; the answer is not used
			}
		}
		int const id = RowControlId(row); // inline
		void * const combo = Platform::Get_Dialog_Item(dialog, id); // 0x7E14A8
		bool const hidden = Platform::Show_Window(combo, 0) == 0;    // 0x7E1498, SW_HIDE
		Platform::Send_Dialog_Item_Message(dialog, id, 0x14B, 0, 0); // 0x7E1490, CB_RESETCONTENT

		NodeNameType * const node = session.PlayerRowNodes[row];
		// The row's text: a placeholder's label, else the node's name (+0x00).
		WideChar const * text = nullptr;
		if (node == OpenSlot) {
			text = Row_Label("GUI:Open", 0x153C);
		} else if (node == ClosedSlot) {
			text = Row_Label("GUI:Closed", 0x153E);
		} else if (node == EasyAISlot) {
			text = Row_Label("GUI:AIEasy", 0x1540);
		} else if (node == NormalAISlot) {
			text = Row_Label("GUI:AINormal", 0x1542);
		} else if (node == HardAISlot) {
			text = Row_Label("GUI:AIHard", 0x1544);
		} else if (node == WaitingSlot) {
			text = Row_Label("GUI:Waiting", 0x1546);
		} else if (node == NodeNameType::OpenObserverSlot) { // 0xAC11B4
			text = Row_Label("GUI:OpenObserver", 0x1548);
		} else if (node != nullptr) {
			text = node->Name;
		}
		if (node != nullptr && (node == EasyAISlot || node == NormalAISlot || node == HardAISlot) && !computers) {
			text = Row_Label("GUI:Open", 0x154F);
		}
		WideWstring const shown(text); // 0x7B66D0 (u"" for null)

		if (!IsHandleNetworkName()) { // 0x735120 of +0x148, 0x7CA5D3 with 0xA8D610 (inline)
			Add_Row_Item(combo, text, node);
		} else {
			if (IsPlayerNode(node)) { // inline
				Add_Row_Item(combo, text, node);
			}
			// An empty row (a null node, not a placeholder) has no text
			// (null); the executable compares it all the same.
			WideChar const * compared = text;
			if constexpr (Fixes::Enabled) {
				// FIX NetShareFillRowNullText: the executable compares the
				// null text of an empty row with the handle (a fault);
				// this compares the empty text.
				if (compared == nullptr) {
					compared = u"";
				}
			}
			if (!IsHandle(compared)) { // inline: this computer's own row offers nothing else
				bool open = row < openRows;
				if (open && observerOnly && row == ObserverRow && row >= Scenario_Players()) {
					open = false;
				}
				if (open) {
					Add_Row_Item(combo, Row_Label("GUI:Open", 0x1567), OpenSlot);
				}
				if (row == ObserverRow) {
					Add_Row_Item(combo, Row_Label("GUI:OpenObserver", 0x1571), NodeNameType::OpenObserverSlot);
				}
				Add_Row_Item(combo, Row_Label("GUI:Closed", 0x1578), ClosedSlot);
				if (computers && !observerOnly) {
					Add_Row_Item(combo, Row_Label("GUI:AIEasy", 0x1580), EasyAISlot);
					Add_Row_Item(combo, Row_Label("GUI:AINormal", 0x1586), NormalAISlot);
					Add_Row_Item(combo, Row_Label("GUI:AIHard", 0x158C), HardAISlot);
				}
			}
		}
		// The row's text selected (message 0x4C0, wParam -1).
		Platform::Send_Message(combo, 0x4C0, static_cast<std::uintptr_t>(-1),
			reinterpret_cast<std::intptr_t>(shown.PeekBuffer())); // 0x7B7140
		if (!hidden) {
			Platform::Show_Window(combo, 5); // SW_SHOW
		}
	}
}

// gamemd 0x5EDEF0 NetShare::PlaceholderCode(NodeNameType const *) (?)
Wstring NetShare::PlaceholderCode(NodeNameType const * node)
{
	// The result is built in ECX (a hidden pointer), the node in EDX.
	char const * code = "@Waiting@"; // 0x83170C -> 0x831754; also any other node
	if (node == OpenSlot) {
		code = "@Open@"; // 0x831704 -> 0x83176C
	} else if (node == ClosedSlot) {
		code = "@Closed@"; // 0x831708 -> 0x831760
	} else if (node == WaitingSlot) {
		code = "@Waiting@";
	} else if (node == EasyAISlot) {
		code = "@EasyAI@"; // 0x831710 -> 0x831748
	} else if (node == NormalAISlot) {
		code = "@MediumAI@"; // 0x831714 -> 0x83173C
	} else if (node == HardAISlot) {
		code = "@HardAI@"; // 0x831718 -> 0x831730
	} else if (node == NodeNameType::OpenObserverSlot) {
		code = "@OpenObserver@"; // 0x83171C -> 0x831720
	}
	return Wstring(code); // 0x7B4630
}

// gamemd 0x5E8DC0 NetShare::BuildRowsText(WideChar *) (?)
void NetShare::BuildRowsText(WideChar * out)
{
	out[0] = 0;
	for (int row = 0; row < 8; ++row) {
		NodeNameType * const node = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
		WideWstring text; // 0x7B66C0
		if (!IsPlayerNode(node)) { // inline: null or a placeholder
			Wstring const code = PlaceholderCode(node); // 0x5EDEF0
			WideWstring wide;
			wide.FromNarrow(code); // 0x7B7ED0
			text = wide;           // 0x7B68E0
		} else {
			text = node->Name; // 0x7B6880
		}
		Append_Wide(out, text.PeekBuffer()); // 0x7B7100; 0x7CA45F
		Append_Wide(out, u",");              // 0x8304FC
	}
}

// gamemd 0x5EAEE0 NetShare::SelectRowColors(HWND) (?)
void NetShare::SelectRowColors(void * dialog)
{
	// This computer's row first (RowOfFirstNode, inline), then the others;
	// each row's colour as RowColor reads it (inline; an empty row calls
	// through null as RowColor does: FIX NetShareRowValueNull gives -2).
	int const own = RowOfFirstNode();
	if (own != -1) {
		GDlgSupp::SelectColor(dialog, GDlgSupp::ControlBId(own), RowColor(own)); // 0x4E41D0, 0x4E49A0
	}
	for (int row = 0; row < 8; ++row) {
		if (row != own) {
			GDlgSupp::SelectColor(dialog, GDlgSupp::ControlBId(row), RowColor(row));
		}
	}
}

// gamemd 0x5EA3E0 NetShare::RefreshRows(HWND, bool) (?)
void NetShare::RefreshRows(void * dialog, bool full)
{
	SessionClass & session = SessionClass::Instance;
	if (full) {
		FillRowCombos(dialog); // 0x5EB060
		Show_Side_Icons(dialog);
		Select_Row_Sides(dialog);
		SelectRowColors(dialog); // the same steps inline (RowOfFirstNode 0x5E8D40, RowColor 0x5EA9B0)
		SelectRowStarts(dialog); // inline (RowStart 0x5EAA10, SelectStart 0x4E5480)
		SelectRowTeams(dialog);  // inline (RowTeam 0x5EAA70, SelectTeam 0x4E5ED0)
		ShowAcceptMarks(dialog); // the same steps inline
		if (session.GameMode == 4) { // 0xA8B238
			WOL::Show_Row_Pings(); // 0x7A0E50
		}
		Mode_Rows_Shown(dialog);
		return;
	}

	Mode_Rows_Shown(dialog);
	ShowAcceptMarks(dialog); // inline
	// The rows' names: the combos filled again when they changed. wcscpy
	// (0x7CA489) of RowsText (0xD8 units) into LastRowsText (0xB0 units),
	// unbounded.
	std::size_t i = 0;
	if constexpr (Fixes::Enabled) {
		// FIX NetShareLastRowsBound: the executable copies a RowsText
		// longer than LastRowsText's 0xB0 units on past it (into the
		// globals behind it); this cuts the copy there.
		for (; i + 1 < sizeof LastRowsText / sizeof LastRowsText[0] && RowsText[i] != 0; ++i) {
			LastRowsText[i] = RowsText[i];
		}
		LastRowsText[i] = 0;
	} else {
		WideChar * const to = LastRowsText; // past its end for a long text
		while ((to[i] = RowsText[i]) != 0) {
			++i;
		}
	}
	BuildRowsText(RowsText); // 0x5E8DC0
	if (!SameName(LastRowsText, RowsText)) { // 0x7CA5D3
		FillRowCombos(dialog);
		if (session.GameMode == 4) {
			WOL::Show_Row_Pings(); // 0x7A0E50
		}
	}
	Show_Side_Icons(dialog);
	// The countries ("%d," each, sprintf 0x7C8EF4 into a 4-byte local, the
	// overrun as RowValuesText's) in OptionsText; changed: selected again.
	// FIX NetShareKeepTextBound: the executable strcpy's each text into
	// its old copy unbounded (a text a RowValuesText overrun lengthened
	// runs on past the copy's global); this cuts the copy at the global's
	// end (Keep_Text).
	Keep_Text(OldOptionsText, sizeof OldOptionsText, OptionsText); // 0xAC0EA4 <- 0xAC0B10
	RowValuesText(OptionsText, &RowCountry);
	if (Text_Changed(OldOptionsText, OptionsText)) {
		Select_Row_Sides(dialog);
	}
	Keep_Text(OldColorsText, sizeof OldColorsText, ColorsText); // 0xAC0AC8 <- 0xAC0AEC
	RowColorsText(ColorsText); // 0x5EAB30
	if (Text_Changed(OldColorsText, ColorsText)) {
		SelectRowColors(dialog); // 0x5EAEE0
	}
	Keep_Text(OldStartsText, sizeof OldStartsText, StartsText); // 0xAC0A9C <- 0xAC0B6C
	RowStartsText(StartsText); // 0x5EAC00
	if (Text_Changed(OldStartsText, StartsText)) {
		SelectRowStarts(dialog); // 0x5EADA0
	}
	Keep_Text(OldTeamsText, sizeof OldTeamsText, TeamsText); // 0xAC0278 <- 0xAC0B48
	RowTeamsText(TeamsText); // 0x5EACD0
	if (Text_Changed(OldTeamsText, TeamsText)) {
		SelectRowTeams(dialog); // 0x5EAE40
	}
}

// gamemd 0x5E64C0 NetShare::MapMaxPlayers(int) (?)
int NetShare::MapMaxPlayers(int index)
{
	SessionClass & session = SessionClass::Instance;
	if (index == -1) {
		return 8;
	}
	int count = MapPlayerCount(index); // 0x5E6520, the index passed on in ECX
	if (session.MPGameMode != nullptr) { // 0xA8B23C (+0x04)
		int const most = session.MPGameMode->vt_entry_98(); // slot 38
		if (most != -1 && most < count) {
			count = most;
		}
	}
	if (session.GameMode == 4) { // 0xA8B238
		if (WOL::IsTeamLockedGame()) { // 0x77D970
			return count & ~1;
		}
		if (WOL::IsTournamentGame()) { // 0x77D940
			count = 2;
		}
	}
	return count;
}

// gamemd 0x5EBC00 NetShare::HideRowsFrom(HWND, int) (?)
void NetShare::HideRowsFrom(void * dialog, int row)
{
	for (; row < 8; ++row) {
		if (row == ObserverRow) { // 0x8316A4
			continue;
		}
		// The accept and name ids inline (RowAcceptControl, RowControlId),
		// then columns E, A, B, C, D; every GetDlgItem before the first
		// ShowWindow.
		int const ids[7] = {RowAcceptControl(row), RowControlId(row), GDlgSupp::ControlEId(row),
			GDlgSupp::ControlAId(row), GDlgSupp::ControlBId(row), GDlgSupp::ControlCId(row),
			GDlgSupp::ControlDId(row)};
		void * windows[7];
		for (int i = 0; i < 7; ++i) {
			windows[i] = Platform::Get_Dialog_Item(dialog, ids[i]); // 0x7E14A8
		}
		for (void * window : windows) {
			Platform::Show_Window(window, 0); // 0x7E1498, SW_HIDE
		}
	}
}

namespace {

// The observer test of 0x5E9E70: the row is ObserverRow and holds the
// open observer placeholder, is row 0 (quirk kept: whatever the node), or
// holds a node marked an observer's (SpectatorFlag, +0x6B, -1), read
// unchecked (FIX NetShareEnableRowNullNode: a null node is not; see
// EnableRow).
bool Is_Observer_Row(int row)
{
	if (NetShare::ObserverRow < 0 || row != NetShare::ObserverRow) {
		return false;
	}
	NodeNameType const * const node = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
	if (node == NodeNameType::OpenObserverSlot || row == 0) {
		return true;
	}
	if constexpr (Fixes::Enabled) {
		if (node == nullptr) { // FIX NetShareEnableRowNullNode
			return false;
		}
	}
	return node->SpectatorFlag == 0xFFFFFFFFu; // +0x6B of null for an empty row (a fault)
}

} // namespace

// gamemd 0x5E9E70 NetShare::EnableRow(HWND, int, bool) (?)
void NetShare::EnableRow(void * dialog, int row, bool enable)
{
	SessionClass & session = SessionClass::Instance;
	int const a = GDlgSupp::ControlAId(row); // 0x4E37D0
	int const b = GDlgSupp::ControlBId(row); // 0x4E41D0
	int const c = GDlgSupp::ControlCId(row); // 0x4E4E60
	int const d = GDlgSupp::ControlDId(row); // 0x4E5940
	// FIX NetShareEnableRowNullNode: the executable reads SpectatorFlag
	// (+0x6B) of a null node when the observer row is empty (a fault);
	// this takes it for no observer's (Is_Observer_Row).
	if (Is_Observer_Row(row)) {
		GDlgSupp::SelectSide(dialog, a, -3);  // 0x4E3F70
		GDlgSupp::SelectColor(dialog, b, -2); // 0x4E49A0
		GDlgSupp::SelectStart(dialog, c, -2); // 0x4E5480
		GDlgSupp::SelectTeam(dialog, d, -2);  // 0x4E5ED0
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, a), 0); // 0x7E14A0
		for (int const id : {b, c, d}) {
			void * const window = Platform::Get_Dialog_Item(dialog, id);
			Platform::Enable_Window(window, 0);
			Platform::Show_Window(window, 0);
		}
		return;
	}
	if (!enable) {
		GDlgSupp::SelectSide(dialog, a, -2);
		GDlgSupp::SelectColor(dialog, b, -2);
		GDlgSupp::SelectStart(dialog, c, -2);
		GDlgSupp::SelectTeam(dialog, d, -2);
	}
	int const on = enable ? 1 : 0; // the byte widened (and 0xFF)
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, a), on);
	void * const columnB = Platform::Get_Dialog_Item(dialog, b);
	Platform::Enable_Window(columnB, on);
	void * const columnC = Platform::Get_Dialog_Item(dialog, c);
	Platform::Enable_Window(columnC, on);
	void * const columnD = Platform::Get_Dialog_Item(dialog, d);
	// Column D (the team) stays disabled where the game mode allows no
	// allies (its byte at +0x3C).
	bool const teams = enable && !(session.MPGameMode != nullptr && !session.MPGameMode->AlliesAllowed);
	Platform::Enable_Window(columnD, teams ? 1 : 0);
	int count = MapMaxPlayers(session.Config.ScenarioIndex); // inline, on 0xA8B254
	if (ObserverRow == 0 && count < 7) {
		++count;
	}
	if (row < count || row == ObserverRow) {
		Platform::Show_Window(columnB, 5); // SW_SHOW
		Platform::Show_Window(columnC, 5);
		if (session.GameMode != 4 || !WOL::IsTeamLockedGame()) { // 0x77D970
			Platform::Show_Window(columnD, 5);
		}
	}
}

namespace {

// One row's controls shown, the body of 0x5EB7B0's loop and inline in
// 0x5EBA00: the accept mark, the name combo and column E shown; an
// observer's row (the open observer placeholder, or a node that is not
// null, open, closed or waiting with SpectatorFlag -1) hides B, C and D,
// any other shows B and C, and D unless a team-locked internet game; A
// is shown last. Every GetDlgItem first (accept, name, E, B, A, C, D).
void Show_Row(void * dialog, int row)
{
	SessionClass & session = SessionClass::Instance;
	int const accept = NetShare::RowAcceptControl(row); // inline
	int const name = NetShare::RowControlId(row);       // inline
	int const e = GDlgSupp::ControlEId(row);             // 0x4E3320
	int const b = GDlgSupp::ControlBId(row);             // 0x4E41D0
	int const a = GDlgSupp::ControlAId(row);             // 0x4E37D0
	int const c = GDlgSupp::ControlCId(row);             // 0x4E4E60
	int const d = GDlgSupp::ControlDId(row);             // 0x4E5940
	void * const acceptWindow = Platform::Get_Dialog_Item(dialog, accept);
	void * const nameWindow = Platform::Get_Dialog_Item(dialog, name);
	void * const columnE = Platform::Get_Dialog_Item(dialog, e);
	void * const columnB = Platform::Get_Dialog_Item(dialog, b);
	void * const columnA = Platform::Get_Dialog_Item(dialog, a);
	void * const columnC = Platform::Get_Dialog_Item(dialog, c);
	void * const columnD = Platform::Get_Dialog_Item(dialog, d);
	// A negative row (0x5EBA00 with a negative ScenarioMaxPlayers) reads
	// the word before the array (FIX NetShareObserverRowNegative: no node;
	// see ShowObserverRow).
	NodeNameType const * node = nullptr;
	if constexpr (Fixes::Enabled) {
		if (row >= 0) { // FIX NetShareObserverRowNegative
			node = session.PlayerRowNodes[row]; // 0xA8DA90
		}
	} else {
		node = session.PlayerRowNodes[row]; // 0xA8DA90, unchecked
	}
	bool const observer = node == NodeNameType::OpenObserverSlot
		|| (node != nullptr && node != NetShare::OpenSlot && node != NetShare::ClosedSlot
			&& node != NetShare::WaitingSlot && node->SpectatorFlag == 0xFFFFFFFFu); // +0x6B
	Platform::Show_Window(acceptWindow, 5); // 0x7E1498, SW_SHOW
	Platform::Show_Window(nameWindow, 5);
	Platform::Show_Window(columnE, 5);
	if (observer) {
		Platform::Show_Window(columnB, 0);
		Platform::Show_Window(columnC, 0);
		Platform::Show_Window(columnD, 0);
	} else {
		Platform::Show_Window(columnB, 5);
		Platform::Show_Window(columnC, 5);
		if (session.GameMode != 4 || !WOL::IsTeamLockedGame()) { // 0xA8B238; 0x77D970
			Platform::Show_Window(columnD, 5);
		}
	}
	Platform::Show_Window(columnA, 5);
}

bool Is_AI_Slot(NodeNameType const * node)
{
	return node != nullptr
		&& (node == NetShare::EasyAISlot || node == NetShare::NormalAISlot || node == NetShare::HardAISlot);
}

} // namespace

// gamemd 0x5EBA00 NetShare::ShowObserverRow(HWND) (?)
void NetShare::ShowObserverRow(void * dialog)
{
	if (ObserverRow < 0) { // 0x8316A4
		return;
	}
	int row = ObserverRow;
	if (row == 0) {
		row = SessionClass::Instance.ScenarioMaxPlayers; // 0xA8BB0C (+0x8D4)
	}
	if (row >= 8) {
		return;
	}
	// FIX NetShareObserverRowNegative: the executable reads the word
	// before PlayerRowNodes as the row's node when ScenarioMaxPlayers is
	// negative (another field of the session, or garbage); this reads no
	// node (Show_Row).
	Show_Row(dialog, row); // inline
}

// gamemd 0x5EB7B0 NetShare::ShowRows(HWND, int, int) (?)
void NetShare::ShowRows(void * dialog, int first, int count)
{
	if (first < 0) {
		first = 0;
	}
	int end = count + first;
	if (end > 8) {
		end = 8;
	}
	for (int row = first; row < end; ++row) {
		Show_Row(dialog, row);
	}
}

// gamemd 0x5EE510 NetShare::ResetRowTeams(int) (?)
void NetShare::ResetRowTeams(int row)
{
	SessionClass & session = SessionClass::Instance;
	void * const dialog = Lobby_Dialog(); // 0x5E26C0 inline (UI::FindDialog of 0xC2, 0xC9, 0xBC, 0xBD)
	MPGameModeClass * const mode = session.MPGameMode; // 0xA8B23C, read again for each call
	if (dialog == nullptr || mode == nullptr) {
		return;
	}
	int first = 0;
	int end = 8;
	if (row < 8 && row >= 0) {
		first = row;
		end = row + 1;
	}
	for (int r = first; r < end; ++r) {
		NodeNameType * const node = session.PlayerRowNodes[r]; // 0xA8DA90
		int & allies = session.Config.AISlots.Allies[r];       // 0xA8B2FC
		int const id = GDlgSupp::ControlDId(r);                // 0x4E5940
		if (id < 0 || Platform::Get_Dialog_Item(dialog, id) == nullptr) {
			continue;
		}
		if (Is_AI_Slot(node)) {
			allies = mode->vt_entry_30(); // slot 12
			GDlgSupp::SelectTeam(dialog, id, mode->vt_entry_30()); // 0x4E5ED0
		} else if (node == OpenSlot || node == NodeNameType::OpenObserverSlot || node == ClosedSlot) {
			allies = mode->vt_entry_2C(); // slot 11
			GDlgSupp::SelectTeam(dialog, id, mode->vt_entry_2C());
		} else {
			allies = mode->vt_entry_2C();
			GDlgSupp::SelectTeam(dialog, id, mode->vt_entry_2C());
			int const team = mode->vt_entry_2C();
			if constexpr (Fixes::Enabled) {
				// FIX NetShareResetTeamNullNode: the executable calls
				// SetTeam on null for an empty row (a write through null:
				// a fault); this leaves the row alone.
				if (node == nullptr) {
					continue;
				}
			}
			node->SetTeam(team); // 0x697020
		}
	}
}

// gamemd 0x5EE3A0 NetShare::EnableTeamCombos() (?)
void NetShare::EnableTeamCombos()
{
	SessionClass & session = SessionClass::Instance;
	void * const dialog = Lobby_Dialog(); // 0x5E26C0 inline (UI::FindDialog of 0xC2, 0xC9, 0xBC, 0xBD)
	if (dialog == nullptr) {
		return;
	}
	bool allies = true;
	if (session.MPGameMode != nullptr) { // 0xA8B23C
		allies = session.MPGameMode->AlliesAllowed; // +0x3C
	}
	for (int row = 0; row < 8; ++row) {
		NodeNameType * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		int const id = GDlgSupp::ControlDId(row);                // 0x4E5940
		if (id < 0) {
			continue;
		}
		void * const combo = Platform::Get_Dialog_Item(dialog, id); // 0x7E14A8
		if (combo == nullptr) {
			continue;
		}
		// The host (the session's handle is the network name, inline:
		// 0x735120 of +0x148, 0x7CA5D3 with 0xA8D610) sets the computers'
		// teams.
		if (Is_AI_Slot(node) && IsHandleNetworkName()) {
			if (allies) {
				Platform::Enable_Window(combo, 1); // 0x7E14A0
			} else {
				session.Config.AISlots.Allies[row] = -2; // 0xA8B2FC
				Platform::Enable_Window(combo, 0);
			}
			continue;
		}
		if (node == OpenSlot || node == ClosedSlot) {
			Platform::Enable_Window(combo, 0);
			continue;
		}
		if (row == session.OwnRow) { // 0xA8DA8C
			Platform::Enable_Window(combo, allies ? 1 : 0);
		}
		if (!allies && IsHandleNetworkName()) {
			if constexpr (Fixes::Enabled) {
				// FIX NetShareEnableTeamNullNode: the executable calls
				// SetTeam on null for an empty row (a write through null:
				// a fault); this leaves the row alone.
				if (node == nullptr) {
					continue;
				}
			}
			node->SetTeam(-2); // 0x697020
		}
	}
}

namespace {

// The codes through the pointers at 0x831704 .. 0x83171C, in their order
// there; the same strings PlaceholderCode (0x5EDEF0) builds.
char const * const PlaceholderCodes[7] = {"@Open@", "@Closed@", "@Waiting@", "@EasyAI@", "@MediumAI@", "@HardAI@",
	"@OpenObserver@"};

} // namespace

// gamemd 0x5EDFC0 NetShare::PlaceholderOfCode(WideWstring const &) (?)
NodeNameType * NetShare::PlaceholderOfCode(WideWstring const & code)
{
	if (!code.IsNarrowable()) { // 0x7B7D90
		return nullptr;
	}
	Wstring narrow;
	narrow.FromWide(code); // 0x7B7F90, into an unconstructed local
	NodeNameType * const nodes[7] = {OpenSlot, ClosedSlot, WaitingSlot, EasyAISlot, NormalAISlot, HardAISlot,
		NodeNameType::OpenObserverSlot}; // 0xAC119C, 0xAC11A0, 0xAC11B0, 0xAC11A4, 0xAC11A8, 0xAC11AC, 0xAC11B4
	for (int i = 0; i < 7; ++i) {
		if (narrow == PlaceholderCodes[i]) { // 0x7B4710
			return nodes[i];
		}
	}
	return nullptr; // ~Wstring (0x7B46F0) on each way out
}

// gamemd 0x5EE100 NetShare::IsPlaceholderCode(Wstring const &) (?)
bool NetShare::IsPlaceholderCode(Wstring const & text)
{
	for (char const * code : PlaceholderCodes) {
		if (text == code) { // 0x7B4710
			return true;
		}
	}
	return false;
}

// gamemd 0x5EE200 NetShare::ShowObserverChoice(HWND) (?)
void NetShare::ShowObserverChoice(void * dialog)
{
	if (dialog == nullptr) {
		return;
	}
	bool const observer = Game::ObserverMode != 0; // 0xAC10C8
	void * const box = Platform::Get_Dialog_Item(dialog, 0x760); // 0x7E14A8
	if (box != nullptr) {
		Platform::Send_Message(box, 0xF1, observer ? 1 : 0, 0); // BM_SETCHECK
	}
	BSurface * const picture = PCX::Instance.GetSurface(observer ? "wolob.pcx" : "wolnob.pcx", nullptr); // 0x6BA140 on 0xAC4848
	OwnerDraw::SetStaticPCX(Platform::Get_Dialog_Item(dialog, 0x75F), picture); // 0x603D30
	void * const label = Platform::Get_Dialog_Item(dialog, 0x6CD);
	if (label != nullptr) {
		WideChar const * const text = observer ? StringTable::LoadString("GUI:Observe", nullptr, NetShareFile, 0x1A5F)
			: StringTable::LoadString("GUI:Join", nullptr, NetShareFile, 0x1A61); // 0x734E60
		Platform::Send_Message(label, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // the tooltip
		Platform::Invalidate_Rect(label, nullptr, 0); // 0x7E149C
	}
	void * const button = Platform::Get_Dialog_Item(dialog, 0x62D);
	if (button == nullptr) {
		return;
	}
	WideChar const * text = nullptr;
	if (observer) {
		text = StringTable::LoadString("GUI:Observe", nullptr, NetShareFile, 0x1A6A);
	} else if (UI::FindDialog(0x113) == dialog) { // 0x775940
		text = StringTable::LoadString("GUI:JoinGame", nullptr, NetShareFile, 0x1A6E);
	} else {
		text = StringTable::LoadString("GUI:Join", nullptr, NetShareFile, 0x1A70);
	}
	Platform::Send_Message(button, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
	Platform::Invalidate_Rect(button, nullptr, 0);
}

// gamemd 0x5EE350 NetShare::ShowObserverChoices(void*) (?)
void NetShare::ShowObserverChoices(void * dialog)
{
	if (dialog != nullptr) {
		ShowObserverChoice(dialog); // 0x5EE200
	}
	// The dialogs pushed with 0x116, 0x113 and 0xBB, each when there.
	for (int const value : {0x116, 0x113, 0xBB}) {
		if (void * const other = UI::FindDialog(value)) { // 0x775940
			ShowObserverChoice(other);
		}
	}
}

// gamemd 0x5EE1B0 NetShare::SaveObserverMode() (?)
void NetShare::SaveObserverMode()
{
	RawFileClass file("RA2MD.INI"); // 0x65CA80; 0x826444
	CCINIClass & ini = CCINIClass::INI_RA2MD; // 0x8870C0
	ini.WriteInteger("MultiPlayer", "ObserverMode", Game::ObserverMode, false); // 0x5275C0; 0x82642C, 0x831DA4; 0xAC10C8
	ini.WriteCCFile(&file, false); // 0x474430, its answer dropped
} // ~RawFileClass 0x65CA00

// gamemd 0x5EE6A0 NetShare::TakeSelectedStarts(void*) (?)
void NetShare::TakeSelectedStarts(void * dialog)
{
	if (dialog == nullptr) {
		return;
	}
	for (int row = 0; row < 8; ++row) {
		int const id = GDlgSupp::ControlCId(row); // 0x4E4E60
		GDlgSupp::TakeSelectedStart(dialog, id); // 0x4E5700
		int const start = GDlgSupp::SelectedStart(dialog, id, -1); // 0x4E5900, asked whether or not the row has a node
		NodeNameType * const node = SessionClass::Instance.PlayerRowNodes[row]; // +0x2858, 0xA8DA90
		if (node != nullptr) {
			node->SetStartPoint(start); // 0x696FF0
		}
	}
}

// gamemd 0x5EC880 NetShare::RowsInUse(HWND, int, bool, bool) (?)
bool NetShare::RowsInUse(void * dialog, int start, bool ignoreComputers, bool ignoreObservers)
{
	SessionClass & session = SessionClass::Instance;
	int first = start;
	if (ObserverRow == 0) { // 0x8316A4
		++first;
	}
	for (int row = 0; row < 8; ++row) {
		int const id = RowControlId(row); // inline
		std::intptr_t const index = Platform::Send_Dialog_Item_Message(dialog, id, 0x147, 0, 0); // CB_GETCURSEL
		std::intptr_t data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150, static_cast<std::uintptr_t>(index),
			0); // CB_GETITEMDATA
		NodeNameType * node = reinterpret_cast<NodeNameType *>(data);
		if (data == -1) { // CB_ERR
			node = nullptr;
		} else if (node != nullptr && (node == EasyAISlot || node == NormalAISlot || node == HardAISlot)
			&& session.MPGameMode != nullptr && !ignoreComputers) {
			return true;
		}
		if (row < first) {
			continue;
		}
		bool const someone = node != nullptr && node != OpenSlot && node != ClosedSlot
			&& node != NodeNameType::OpenObserverSlot && node != WaitingSlot;
		if (someone && node->GetCountry() != -3) { // 0x696F10
			return true;
		}
		if (session.MPGameMode != nullptr && !ignoreObservers && someone && node->GetCountry() == -3) {
			return true;
		}
	}
	return false;
}

// gamemd 0x5E66D0 NetShare::SelectedMapItem() (?)
std::intptr_t NetShare::SelectedMapItem()
{
	return Platform::Send_Dialog_Item_Message(MapDialog, 0x553, 0x188, 0, 0); // 0x7E1490, LB_GETCURSEL
}

// gamemd 0x5E70D0 NetShare::SelectMapByData(void*, int) (?)
int NetShare::SelectMapByData(void * dialog, std::intptr_t data)
{
	if (data == 0) {
		return -1;
	}
	int found = 0;
	int const count = static_cast<int>(Platform::Send_Dialog_Item_Message(dialog, 0x553, 0x18B, 0, 0)); // LB_GETCOUNT
	for (int i = 0; i < count; ++i) {
		// Every item is asked; the last match wins.
		if (Platform::Send_Dialog_Item_Message(dialog, 0x553, 0x199, static_cast<std::uintptr_t>(i), 0) == data) { // LB_GETITEMDATA
			found = i;
		}
	}
	Platform::Send_Dialog_Item_Message(dialog, 0x553, 0x186, static_cast<std::uintptr_t>(found), 0); // LB_SETCURSEL
	Platform::Send_Dialog_Item_Message(dialog, 0x553, 0x197, static_cast<std::uintptr_t>(found), 0); // LB_SETTOPINDEX
	return found;
}

// The executable's own copy of DynamicVectorClass<NodeNameType *>'s
// RemoveItem (the template's body, runtime/vectorclass.h), called on the
// session's vector at 0xA8DA5C by 0x5DB720.
// gamemd 0x5E23D0 DynamicVectorClass<NodeNameType *>::RemoveItem(int)
template bool DynamicVectorClass<NodeNameType *>::RemoveItem(int);

// gamemd 0x5E39C0 NetShare::SetMapStatus(char const *, int) (?)
void NetShare::SetMapStatus(char const * name, int status)
{
	SessionClass & session = SessionClass::Instance;
	if (name == nullptr) {
		name = session.Handle; // 0xA8B380 (+0x148)
	}
	if (SameName(CharToWideRing(name), Game::NetworkText)) { // 0x735120; 0x7CA5D3 with 0xA8D610
		status = 1;
	}
	// The first player whose name, narrowed (0x7350C0), is `name` without
	// regard to case (_stricmp, 0x7C8D20); nothing when none is.
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		if (Platform_Stricmp(WideToCharRing(node->Name), name) != 0) {
			continue;
		}
		node->unknown_int_7F = static_cast<unsigned>(status); // +0x7F
		WideChar const * const map = reinterpret_cast<WideChar const *>(session.Config.MapDescription); // 0xA8B322
		if (status == 0) {
			NetShare::Print_To_Chat_Output(-1, StringTable::LoadString("GUI:HostNoMap", nullptr, NetShareFile, 0x491),
				node->Name, map); // 0x5E2700
		} else if (status == 2) {
			NetShare::Print_To_Chat_Output(-1,
				StringTable::LoadString("GUI:HostMapTransfer", nullptr, NetShareFile, 0x495), node->Name, map);
		}
		return;
	}
}

// ---- Wave 26 (w26a13): the row helpers no caller reaches.

// gamemd 0x5E6440 NetShare::Most_Rows() (?)
int NetShare::Most_Rows()
{
	if (SessionClass::Instance.GameMode != 4) { // 0xA8B238
		return 8;
	}
	if (WOL::IsTournamentGame() && !WOL::IsTeamLockedGame()) { // 0x77D940, 0x77D970
		return 2;
	}
	return 6;
}

// gamemd 0x5E6470 NetShare::Most_Rows_With_Observer() (?)
int NetShare::Most_Rows_With_Observer()
{
	// Most_Rows in line, then the game mode read again.
	int rows = 8;
	if (SessionClass::Instance.GameMode == 4) { // 0xA8B238
		rows = WOL::IsTournamentGame() && !WOL::IsTeamLockedGame() ? 2 : 6; // 0x77D940, 0x77D970
	}
	if (SessionClass::Instance.GameMode == 4) {
		if (rows > 5) {
			return rows;
		}
	} else if (rows > 7) {
		return rows;
	}
	return rows + 1;
}

// gamemd 0x5E8720 NetShare::IsNetworkName(WideChar const *) (?)
bool NetShare::IsNetworkName(WideChar const * name)
{
	return SameName(name, Game::NetworkText); // 0x7CA5D3; 0xA8D610
}

// gamemd 0x5E94A0 NetShare::AIDifficulty(NodeNameType const *) (?)
int NetShare::AIDifficulty(NodeNameType const * node)
{
	if (node == EasyAISlot) { // 0xAC11A4
		return 2;
	}
	if (node == NormalAISlot) { // 0xAC11A8
		return 1;
	}
	if (node == HardAISlot) { // 0xAC11AC
		return 0;
	}
	return -1;
}

// gamemd 0x5E97A0 NetShare::SlotKind(NodeNameType const *) (?)
int NetShare::SlotKind(NodeNameType const * node)
{
	if (node == OpenSlot) { // 0xAC119C
		return 2;
	}
	if (node == ClosedSlot) { // 0xAC11A0
		return 3;
	}
	if (node == EasyAISlot) {
		return 4;
	}
	if (node == NormalAISlot) {
		return 5;
	}
	if (node == HardAISlot) {
		return 6;
	}
	return node == NodeNameType::OpenObserverSlot ? 7 : 2; // 0xAC11B4; the sbb form
}

// gamemd 0x5E9800 NetShare::SlotNode(int) (?)
NodeNameType * NetShare::SlotNode(int kind)
{
	switch (kind) {
	case 2:
		return OpenSlot;
	case 3:
		return ClosedSlot;
	case 4:
		return EasyAISlot;
	case 5:
		return NormalAISlot;
	case 6:
		return HardAISlot;
	case 7:
		return NodeNameType::OpenObserverSlot; // 0xAC11B4
	default:
		return nullptr; // the sbb form: (kind != 7) - 1 masks the pointer
	}
}

// gamemd 0x5E9AA0 NetShare::Select_Item_Data(HWND, int, int) (?)
void NetShare::Select_Item_Data(void * dialog, int id, std::intptr_t data)
{
	void * const combo = Platform::Get_Dialog_Item(dialog, id); // 0x7E14A8
	Platform::Show_Window(combo, 0);                            // SW_HIDE; 0x7E1498
	std::intptr_t const count = Platform::Send_Dialog_Item_Message(dialog, id, 0x146, 0, 0); // CB_GETCOUNT; 0x7E1490
	for (std::intptr_t i = 0; i < count; ++i) {
		std::intptr_t const item = Platform::Send_Dialog_Item_Message(dialog, id, 0x150,
			static_cast<std::uintptr_t>(i), 0); // CB_GETITEMDATA
		if (item == data) {
			Platform::Send_Dialog_Item_Message(dialog, id, 0x14E, static_cast<std::uintptr_t>(i), 0); // CB_SETCURSEL
			break;
		}
	}
	Platform::Show_Window(combo, 5); // SW_SHOW
}

// gamemd 0x5EA0D0 NetShare::Enable_Name_Combos(HWND, int) (?)
void NetShare::Enable_Name_Combos(void * dialog, int row)
{
	for (int i = 0; i < 8; ++i) {
		// RowControlId in line: 0x411 .. 0x418.
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, RowControlId(i)), 1); // 0x7E14A8, 0x7E14A0
		EnableRow(dialog, i, false); // 0x5E9E70
	}
	EnableRow(dialog, row, true);
}
