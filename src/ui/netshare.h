#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"

#include <cstdint>

class IPXAddressClass;
class MPGameModeClass;
struct NodeNameType;

// Helpers of the multiplayer setup dialogs outside GDlgSupp (wave 14a,
// dialog pass); the executable keeps them with the netshare.cpp code.
// Names by behavior.
namespace NetShare {

// (?) The item data of item `index` of the combo box `id` on `dialog` (the
// selected item when `index` is -1), 0 instead of CB_ERR (-1). A
// __fastcall (`dialog` in ECX, `id` in EDX). The data is an LRESULT (a
// player node's address in the player name combos).
std::intptr_t ComboItemData(void * dialog, int id, std::intptr_t index);

// (?) The multiplayer game mode chosen in the session (MPGameModeClass::Get
// of SessionClass Config.MPModeIndex), or the first mode when that index
// names none.
MPGameModeClass * ChosenMode();

} // namespace NetShare

// The player rows of the multiplayer setup (wave 17b, middle range): the
// netshare code fills SessionClass::PlayerRowNodes with the players' nodes
// and, where a row has no player, with one of seven placeholder nodes made
// once by MakePlaceholders. The seventh is NodeNameType::OpenObserverSlot
// (0xAC11B4). All named by behavior (YRpp names none of them).
namespace NetShare {

// (?) The placeholders, each a node whose name is the label's text: an
// open row (GUI:Open), a closed one (GUI:Closed), the three computer
// players (GUI:AIEasy, GUI:AINormal, GUI:AIHard) and a row waiting for a
// player (GUI:Waiting). Null until made.
extern NodeNameType * OpenSlot;     // 0xAC119C
extern NodeNameType * ClosedSlot;   // 0xAC11A0
extern NodeNameType * EasyAISlot;   // 0xAC11A4
extern NodeNameType * NormalAISlot; // 0xAC11A8
extern NodeNameType * HardAISlot;   // 0xAC11AC
extern NodeNameType * WaitingSlot;  // 0xAC11B0

// (?) The seven names, looked up in the string table once (the six above,
// then GUI:OpenObserver); null until then.
extern WideChar const * PlaceholderNames[7]; // 0xAC117C

// (?) The row an observer takes, -1 for none (the lobbies set 0, 7 or a
// value of the game's setup). With 0, the open rows reach one row further.
extern int ObserverRow; // 0x8316A4

// (?) Deletes every node of `nodes` (operator delete; a node has no
// destructor) and empties the list (its slot 3, Clear). The lobbies call it
// on NodeNameType::Array and the session's two other node lists.
void DeleteNodes(DynamicVectorClass<NodeNameType *> & nodes);

// (?) Deletes the seven placeholders (each nulled), then every node of
// NodeNameType::Array (DeleteNodes).
void DeletePlaceholders();

// (?) Looks the seven names up (when the first is not there yet) and makes
// each placeholder that is still null: a node of 0x85 bytes whose address
// is the broadcast address (IPXAddressClass's default constructor on +0x28)
// and whose name is the text, copied whole (wcscpy).
void MakePlaceholders();

// (?) Whether `node` is a player's: not null and none of the seven
// placeholders.
bool IsPlayerNode(NodeNameType const * node);
// (?) Whether `node` is one of the three computer player placeholders.
bool IsAINode(NodeNameType const * node);
// (?) Whether `node` fills its row: not null, not open, closed, waiting or
// the open observer row (a player or a computer player).
bool IsTakenNode(NodeNameType const * node);

// (?) How many rows hold a computer player placeholder.
int CountAIRows();
// (?) False when a row holds the open observer placeholder, else true.
bool NoOpenObserverRow();
// (?) Whether the row ObserverRow holds an observer (a taken row whose
// node's SpectatorFlag is -1).
bool ObserverRowTaken();

// (?) Puts `node` in the first row open to it: an open row for a player,
// the open observer row for an observer (SpectatorFlag -1). The row, or
// -1 when there is none (the rows are left as they were).
int PlaceNode(NodeNameType * node);
// (?) Gives the first row whose node's address equals `address`
// (IPXAddressClass::operator==) back: the open observer placeholder for
// an observer's row, else an open row when the row is among the open ones
// (OpenRowCount) and a closed one past them.
void FreeRowOfAddress(IPXAddressClass const & address);
// (?) The same for the first row whose node's name, as narrow text, is
// `name` (ignoring case).
void FreeRowOfName(char const * name);
// (?) Every row open up to the count of open rows (8; 6 in an internet
// game, 2 in a tournament game that does not lock the teams), the rest
// closed.
void ResetRows();
// (?) Row `row` holds `node` (not checked). A __fastcall.
void SetRowNode(int row, NodeNameType * node);
// (?) The first row holding a node named `name` (ignoring case), -1 when
// none.
int RowOfName(WideChar const * name);
// (?) The row of the first player of NodeNameType::Array (this computer's),
// by name as RowOfName, -1 when the list is empty or the name is in no row.
int RowOfFirstNode();

// (?) The controls of this computer's player row (RowOfFirstNode, inline)
// in `dialog` enabled or disabled: nothing when that row is the observer
// row (ObserverRow, also when both are -1); else the row's columns A, B
// and C (GDlgSupp::ControlAId .. ControlCId, each looked up with
// GetDlgItem and passed over when missing) take `enable`, and column D
// (ControlDId) too, except that it is disabled when it is to be enabled in
// a game whose mode (SessionClass::MPGameMode) allows no allies. Nothing
// without a dialog. A __fastcall (`dialog` in ECX, `enable` in DL); the
// game dialogs (0x5DBE20, 0x5E00B0, ...) call it. Named by behavior.
void EnableOwnRow(void * dialog, bool enable);

// (?) Whether a player's row or a computer player's slot has the colour
// `color`; never for -2 (random).
bool ColorTaken(int color);
// (?) The same for the start position.
bool StartTaken(int start);

// (?) The dialog control of row `row`: 0x411 + row for 0 to 7, else -1.
int RowControlId(int row);
// (?) The reverse: the row of control 0x411 .. 0x418, else -1.
int ControlRow(int id);
// (?) The text shown for a row's node: STT:PlayerOpen, STT:PlayerClosed,
// STT:PlayerDumbAI, STT:PlayerSmartAI, STT:PlayerGeniusAI or
// STT:PlayerOpenObserver for the placeholders, STT:PlayerHuman for any
// other node (the waiting placeholder too).
WideChar const * RowText(NodeNameType const * node);
// (?) The node named `name` (case counts): the placeholders first, then
// NodeNameType::Array in order; null when none.
NodeNameType * FindNode(WideChar const * name);

// ---- Wave 18a (foundation pass): the functions SessionClass's OwnRow
// (+0x2854) and ScenarioMaxPlayers (+0x8D4) unblocked. Named by behavior.

// (?) The rows' texts the lobby compares to see whether a row changed
// (0x5E8DC0, not converted, writes RowsText; the lobby copies it into
// LastRowsText first). The sizes are the room up to the next global
// the executable uses.
extern WideChar RowsText[0xD8];     // 0xAC0B94
extern WideChar LastRowsText[0xB0]; // 0xAC0D44

// (?) Whether node `index` of NodeNameType::Array (unchecked) has the name
// in Game::NetworkText (wcscmp, case counts). A __fastcall.
bool IsNetworkNameNode(int index);
// (?) Whether the session's Handle, widened (CharToWideRing), is
// Game::NetworkText.
bool IsHandleNetworkName();
// (?) Whether `name` (ECX) is the session's Handle, widened.
bool IsHandle(WideChar const * name);

// (?) The rows reset for a new setup: the first 8 rows open (6 in an
// internet game, 2 in a tournament game that does not lock the teams, as
// ResetRows counts them, inline), the rest closed; OwnRow -1; the
// computer players cleared (GameOptionsType::Clear_AI_Players); both
// rows' texts emptied.
void ResetRowsAndAI();

// (?) This computer's player in row `row` (ECX, unchecked): OwnRow =
// `row`, the row holding the first node of NodeNameType::Array (Items[0],
// unchecked).
void SetOwnRow(int row);

// (?) Whether no row is open for another player: among the first rows, as
// many as the fewer of MPlayerMax and ScenarioMaxPlayers, none holds the
// open placeholder, and when ObserverRow is 0 (the open rows reach one
// further) neither does the row after them (below 8).
bool AreRowsFull();

// (?) Whether the game's channel is full: the players (NodeNameType::
// Array's count), less one when the observer row (ObserverRow) holds an
// observer (a taken row whose node's SpectatorFlag is -1), are more than
// the fewer of MPlayerMax and ScenarioMaxPlayers. The debug print
// ("Channel full - Session.ScenarioMaxPlayers = %d") is compiled out.
bool IsChannelFull();

// (?) The setup's start button made usable again and every other
// player's mark at NodeNameType +0x77 cleared: unless the top dialog is
// 0xBC (UI::GetTopDialogValue), control 0x59F of the first of the dialogs
// 0xC2, 0xC9, 0xBC and 0xBD that is open (UI::FindDialog; the last one
// asked whatever it answers) is enabled; then every node of
// NodeNameType::Array whose name is not Game::NetworkText gets its
// unknown_int_77 cleared.
void ResetOtherMarks();

// (?) The handlers of the setup's combo boxes in player rows (each a
// __fastcall: `dialog` in ECX, the combo `id` in EDX). The choice is the
// combo's selected item (GDlgSupp::SelectedSide / SelectedColor /
// SelectedStart / SelectedTeam with -1) and the row the combo's
// (RowOfControlA .. D). In this computer's row (OwnRow) the choice is the
// player's: the session's side or colour (SetSide / SetColor, not random)
// and the first node's (NodeNameType::Array Items[0], when the list is not
// empty); a colour or start position that a player's row (IsPlayerNode,
// its node's GetColor / GetStartPoint) or a computer slot already has
// becomes -2 (random) first, and the combo takes the choice
// (TakeSelectedColor / TakeSelectedStart, before the check); a team is
// selected in the combo (GDlgSupp::SelectTeam). In another row the choice
// is that computer slot's (Config.AISlots); a side in a row that does not
// hold a computer placeholder (IsAINode) empties the slot instead (its
// country, difficulty and colour -1). For an id of no row (-1) while
// OwnRow is not -1 the executable writes the word before each array (the
// previous array's last, AIDifficulty before Difficulties); so does this.
void SideComboChanged(void * dialog, int id);
void ColorComboChanged(void * dialog, int id);
void StartComboChanged(void * dialog, int id);
void TeamComboChanged(void * dialog, int id);

// (?) TeamComboChanged (inline) for the team combo of each of the eight
// rows (GDlgSupp::ControlDId) of `dialog` (ECX).
void TeamCombosChanged(void * dialog);

// (?) How many players map `index` of the session's list
// (SessionClass::MultiMission; ECX) takes, read from its file (a
// CCFileClass of its FileName into an INIClass): the start waypoints among
// keys 0 to 7 of [Waypoints] (each ReadInteger with -1 that is not -1), or
// when none [RandomMap] NumPlayers, or 8 when that is 0 or missing. 0 for
// an index outside the list or a file that does not load. A __fastcall.
int MapPlayerCount(int index);

// The player rows as the online game's options read them (wave 20a, WOL
// pass; helpers of 0x5EA3E0, not converted). Each takes the row in ECX
// (__fastcall); a row's node is SessionClass PlayerRowNodes[row]. A
// computer row is one whose node is not null and is one of the three
// computer placeholders (inline; unlike IsAINode a null node is none).

// (?) Whether row `row` is a computer row or its player has accepted
// (the node's mark, +0x77, is 1). Deliberate change: an empty row (null
// node) is not (the executable reads the mark through null).
bool RowIsSettled(int row);

// (?) Row `row`'s country: a computer row's Config.AISlots Countries
// entry; the open, closed and waiting rows -2, or in a LAN or Internet
// game (GameMode 3 or 4) with a game mode its slot 10 (vt_entry_28); the
// open observer row -3; a player's its node's GetCountry (deliberate
// change: an empty row, a null node, keeps the value before; the
// executable calls through null).
int RowCountry(int row);

// (?) Row `row`'s colour, start position and team: a computer row's
// AISlots Colors, Starts or Allies entry; -2 for the open, closed,
// waiting and open observer rows; otherwise the node's GetColor,
// GetStartPoint or GetTeam (deliberate change: -2 for an empty row, a
// null node, which the executable calls through).
int RowColor(int row);
int RowStart(int row);
int RowTeam(int row);

// (?) The accept mark control of row `row`: 0x6D2 + row for 0 to 7, else
// -1.
int RowAcceptControl(int row);

// (?) The eight rows' colours, start positions or teams (as RowColor,
// RowStart, RowTeam) as text: each "%d," (sprintf into 4 bytes, appended
// with strcat) after `out` is emptied. Quirk kept: a value of three or more
// characters (with the comma, -10 and below or 100 and up) overruns the
// four bytes in the executable; here the text is whole (Deliberate).
void RowColorsText(char * out);
void RowStartsText(char * out);
void RowTeamsText(char * out);

// (?) Each row's start position (as RowStart) selected in its start combo
// (GDlgSupp::ControlCId, SelectStart) of `dialog`; the same for the teams
// (ControlDId, SelectTeam).
void SelectRowStarts(void * dialog);
void SelectRowTeams(void * dialog);

// (?) Texts of the game's options the online lobby builds and compares
// (0x5EA3E0, not converted): the rows' colours (RowColorsText) and the
// text they were before, and a text built at 0xAC0B10 with its copy at
// 0xAC0EA4. Sizes up to the next global the code uses (the last as the
// one it copies). Named by behavior.
extern char OldColorsText[0x24];   // 0xAC0AC8
extern char ColorsText[0x24];      // 0xAC0AEC
extern char OptionsText[0x38];     // 0xAC0B10
extern char OldOptionsText[0x38];  // 0xAC0EA4

// (?) The four texts emptied (their first byte 0), so that the next
// options are all sent.
void ClearOptionTexts();

// (?) Game::ObserverMode read from the settings INI (CCINIClass::
// INI_RA2MD): [MultiPlayer] ObserverMode, 0 by default. Called through a
// pointer.
void ReadObserverMode();

// (?) The hash of a name for the online code's dictionaries (their
// HashFunction, a __fastcall with the key in ECX): the length, then for
// each character (signed, as char) the character and its index added and
// the sum rotated left by 8 bits. The wide one reads 16-bit characters.
unsigned HashName(Wstring const & name);
unsigned HashWideName(WideWstring const & name);

} // namespace NetShare
