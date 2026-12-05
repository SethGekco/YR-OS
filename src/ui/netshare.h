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
// (BuildRowsText writes RowsText; the lobby copies it into LastRowsText
// first). The sizes are the room up to the next global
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
// pass; helpers of RefreshRows, 0x5EA3E0). Each takes the row in ECX
// (__fastcall); a row's node is SessionClass PlayerRowNodes[row]. A
// computer row is one whose node is not null and is one of the three
// computer placeholders (inline; unlike IsAINode a null node is none).

// (?) Whether row `row` is a computer row or its player has accepted
// (the node's mark, +0x77, is 1). An empty row (null node) reads the mark
// through null as the executable does (FIX NetShareRowSettledNull: it is
// not settled).
bool RowIsSettled(int row);

// (?) Row `row`'s country: a computer row's Config.AISlots Countries
// entry; the open, closed and waiting rows -2, or in a LAN or Internet
// game (GameMode 3 or 4) with a game mode its slot 10 (vt_entry_28); the
// open observer row -3; a player's its node's GetCountry (an empty row, a
// null node, calls through null as the executable does; FIX
// NetShareRowCountryNull: it keeps the value before).
int RowCountry(int row);

// (?) Row `row`'s colour, start position and team: a computer row's
// AISlots Colors, Starts or Allies entry; -2 for the open, closed,
// waiting and open observer rows; otherwise the node's GetColor,
// GetStartPoint or GetTeam (an empty row, a null node, is called through
// as the executable does; FIX NetShareRowValueNull: -2 for it).
int RowColor(int row);
int RowStart(int row);
int RowTeam(int row);

// (?) The accept mark control of row `row`: 0x6D2 + row for 0 to 7, else
// -1.
int RowAcceptControl(int row);

// (?) The eight rows' accept marks on `dialog` (ECX): each row's accept
// control (RowAcceptControl, its ids inline) shows wolhost.pcx when its
// node is a player's (IsPlayerNode, inline) named Game::NetworkText
// (wcscmp), else wolacpt.pcx when the row is settled (RowIsSettled,
// inline: a computer row, or any node marked 1 at +0x77, a placeholder's
// too), else no picture (OwnerDraw::SetStaticPCX). An empty row (null
// node) reads its mark through null as the executable does (FIX
// NetShareRowSettledNull: it shows none). RefreshRows holds the same
// steps inline twice. Wave 23b.
void ShowAcceptMarks(void * dialog);

// (?) The eight rows' colours, start positions or teams (as RowColor,
// RowStart, RowTeam) as text: each "%d," (sprintf into 4 bytes, appended
// with strcat) after `out` is emptied. Quirk kept: a value of three or more
// characters (with the comma, -10 and below or 100 and up) overruns the
// four bytes as in the executable (FIX NetShareRowTextOverrun: formatted
// into 16 bytes, the text whole).
void RowColorsText(char * out);
void RowStartsText(char * out);
void RowTeamsText(char * out);

// (?) Each row's start position (as RowStart) selected in its start combo
// (GDlgSupp::ControlCId, SelectStart) of `dialog`; the same for the teams
// (ControlDId, SelectTeam).
void SelectRowStarts(void * dialog);
void SelectRowTeams(void * dialog);

// (?) Texts of the game's options the online lobby builds and compares
// (RefreshRows, 0x5EA3E0): the rows' colours (RowColorsText) and the text
// they were before, and the rows' countries ("%d," each, as RowCountry)
// built at 0xAC0B10 with its copy at 0xAC0EA4. Sizes up to the next global the code uses (the last as the
// one it copies). Named by behavior.
extern char OldColorsText[0x24];   // 0xAC0AC8
extern char ColorsText[0x24];      // 0xAC0AEC
extern char OptionsText[0x38];     // 0xAC0B10
extern char OldOptionsText[0x38];  // 0xAC0EA4
// (?) The rows' start positions (RowStartsText) and teams (RowTeamsText)
// and the texts they were before (wave 21a). Sizes up to the next global
// the code uses (the last as the text it copies).
extern char StartsText[0x28];     // 0xAC0B6C
extern char OldStartsText[0x2C];  // 0xAC0A9C
extern char TeamsText[0x24];      // 0xAC0B48
extern char OldTeamsText[0x24];   // 0xAC0278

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

// ---- Wave 21a (lobby pass): the rows' combos and the lobby's refresh.
// Named by behavior.

// (?) The player name combo of each of the eight rows (RowControlId) of
// `dialog` (ECX) filled again, hidden meanwhile (shown again when it was
// visible) and emptied (CB_RESETCONTENT). Its row's text is a
// placeholder's label (GUI:Open, GUI:Closed, GUI:AIEasy, GUI:AINormal,
// GUI:AIHard, GUI:Waiting, GUI:OpenObserver) or the node's name, and a
// computer player's row reads GUI:Open where computer players are not
// offered (a game mode whose slot 16 says no, or a tournament). While the
// session's handle is not Game::NetworkText (IsHandleNetworkName) the row's
// text is the one item (message 0x4C2, the node as its data). Otherwise a
// player's row keeps its node as the first item and, unless the text is
// the handle (this computer's own row), the choices follow: GUI:Open
// (OpenSlot) for the open rows (OpenRowCount, one further when
// ObserverRow is 0 and computer players are offered or the count is below
// its most), GUI:OpenObserver on ObserverRow, GUI:Closed, and the three
// computer players when offered - except on the observer row when it lies
// past the map's players (the session map's MapPlayerCount, cut to the
// mode's slot 38, a team-locked game's even, a tournament's 2) and holds
// no computer player or open placeholder: there neither the computers nor
// the open item. The observer row also calls the mode's slot 47. The
// row's text is selected at the end (message 0x4C0, wParam -1).
void FillRowCombos(void * dialog);

// (?) The code of a placeholder node in the rows' text: "@Open@",
// "@Closed@", "@Waiting@", "@EasyAI@", "@MediumAI@", "@HardAI@" or
// "@OpenObserver@"; "@Waiting@" for any other node. (The result is built
// through a hidden pointer in ECX, the node in EDX.)
Wstring PlaceholderCode(NodeNameType const * node);

// (?) The rows' text into `out` (ECX): for each row its node's name, or
// PlaceholderCode for an empty row or a placeholder, each followed by a
// comma. RefreshRows compares it with the text before (RowsText).
void BuildRowsText(WideChar * out);

// (?) Each row's colour (RowColor) selected in its column B combo
// (GDlgSupp::SelectColor), this computer's row (RowOfFirstNode) first.
void SelectRowColors(void * dialog);

// (?) The lobby's rows shown again on `dialog` (ECX), `full` in DL. Full:
// the name combos filled (FillRowCombos), each row's flag on its column E
// control (GDlgSupp::SideIcon of RowCountry), the countries, colours
// (SelectRowColors), starts and teams selected, the accept marks shown
// (a player named Game::NetworkText: wolhost.pcx; a settled row:
// wolacpt.pcx; else none), in an internet game the rows' pings shown
// again (WOL::Show_Row_Pings), and the game mode's slot 30 given the
// dialog. Otherwise:
// slot 30 first, the accept marks, the rows' text rebuilt (LastRowsText,
// BuildRowsText into RowsText) and on a change the combos filled again
// (and WOL::Show_Row_Pings in an internet game), the flags; then for the countries
// (OptionsText), colours, starts and teams each text kept, rebuilt, and on
// a change its combos selected again.
void RefreshRows(void * dialog, bool full);

// (?) The most players the map of list index `index` (ECX) takes: 8 for
// -1 (no map); else MapPlayerCount, lowered to the game mode's slot 38
// unless that is -1; in an internet game a team-locked game's count made
// even, a tournament's 2. 0x5EB060 and 0x5E9E70 hold the same steps
// inline for Config.ScenarioIndex.
int MapMaxPlayers(int index);

// (?) Rows `row` (EDX) to 7 hidden on `dialog` (ECX), the observer row
// (ObserverRow) skipped: each row's accept mark, name combo and columns
// E, A, B, C and D (ShowWindow 0, in that order, after GetDlgItem of all
// seven).
void HideRowsFrom(void * dialog, int row);

// (?) Row `row` (EDX)'s columns A to D on `dialog` (ECX) enabled or not
// (`enable`, on the stack). The observer row (ObserverRow, when it holds
// the open observer placeholder, is row 0 - quirk kept: any node there -
// or holds an observer, SpectatorFlag -1) gets side -3 and -2 elsewhere,
// column A disabled and B to D disabled and hidden. Otherwise: disabled
// rows get -2 in all four; A to C follow `enable`, D too unless the game
// mode allows no allies; B, C and D (D not in a team-locked internet
// game) are shown for a row within the map's players (MapMaxPlayers of
// the session's map, one more when ObserverRow is 0 and fewer than 7) or
// on the observer row. An empty observer row (null node) is read through
// null as the executable does (FIX NetShareEnableRowNullNode: it is not
// an observer's).
void EnableRow(void * dialog, int row, bool enable);

// (?) The observer row shown on `dialog` (ECX): with ObserverRow -1
// nothing; row ObserverRow, or for 0 the session's ScenarioMaxPlayers,
// when below 8, shown as ShowRows shows a row. A negative row reads the
// words before PlayerRowNodes as the executable does (FIX
// NetShareObserverRowNegative: no node).
void ShowObserverRow(void * dialog);

// (?) Rows `first` (EDX; 0 when negative) to `first` + `count` (on the
// stack; at most 8) shown on `dialog` (ECX): each row's accept mark, name
// combo and column E shown; an observer's row (the open observer
// placeholder, or a node that is not null, open, closed or waiting with
// SpectatorFlag -1) hides B, C and D, any other shows B and C, and D
// unless a team-locked internet game; A is shown last.
void ShowRows(void * dialog, int first, int count);

// (?) The team (column D) of row `row` (ECX; every row when outside 0 to
// 7) reset on the lobby dialog (the first of the dialogs pushed with
// 0xC2, 0xC9, 0xBC, 0xBD; nothing without one or without a game mode),
// rows without a column D control skipped: a computer row gets the
// mode's slot 12 (Config.AISlots.Allies and SelectTeam), an open, open
// observer or closed row slot 11, a player's row slot 11 and its node's
// SetTeam(slot 11). An empty row's (null) node is written through null
// as in the executable (FIX NetShareResetTeamNullNode: passed over).
void ResetRowTeams(int row);

// (?) The team combos (column D) of the lobby dialog (as ResetRowTeams;
// nothing without one) enabled as the game mode's AlliesAllowed says
// (true without a mode): on the host (the handle is the network name) a
// computer row's combo follows it, its Allies entry -2 when disabled;
// the open and closed rows' combos disabled; this computer's row
// (OwnRow) follows it; with allies not allowed the host sets the team of
// every other row's node to -2 (SetTeam; never a computer row's, and the
// open and closed rows are passed by). An empty row's (null) node is
// written through null as in the executable (FIX
// NetShareEnableTeamNullNode: passed over).
void EnableTeamCombos();

// (?) The placeholder node of a rows' text code (the reverse of
// PlaceholderCode): "@Open@", "@Closed@", "@Waiting@", "@EasyAI@",
// "@MediumAI@", "@HardAI@" or "@OpenObserver@"; null for any other text
// and for a text that is not narrowable (a code unit above 0xFF).
NodeNameType * PlaceholderOfCode(WideWstring const & code);

// (?) Whether `text` (ECX) is one of the seven placeholder codes
// (PlaceholderCode's "@Open@" .. "@OpenObserver@"), compared exactly.
bool IsPlaceholderCode(Wstring const & text);

// (?) The observer choice on `dialog` (ECX; nothing for null) shown as
// Game::ObserverMode says: check box 0x760 checked or not (BM_SETCHECK),
// the picture of control 0x75F wolob.pcx or wolnob.pcx (SetStaticPCX),
// control 0x6CD's text (message 0x4B2) GUI:Observe or GUI:Join, and
// control 0x62D's GUI:Observe, or GUI:JoinGame on the dialog pushed with
// 0x113 (UI::FindDialog), else GUI:Join; each text control redrawn.
void ShowObserverChoice(void * dialog);

// (?) ShowObserverChoice on `dialog` (ECX) when it is not null, then on
// each of the dialogs pushed with 0x116, 0x113 and 0xBB (UI::FindDialog)
// that is there.
void ShowObserverChoices(void * dialog);

// (?) Game::ObserverMode written to RA2MD.INI ([MultiPlayer]
// ObserverMode in CCINIClass::INI_RA2MD, then the whole INI written to
// the file).
void SaveObserverMode();

// (?) For each of the eight player rows of `dialog` (ECX; nothing for
// null): the start position chosen in its column C combo taken
// (GDlgSupp::TakeSelectedStart) and read (SelectedStart of the selection),
// then given to the row's node (SessionClass::PlayerRowNodes) when there
// is one.
void TakeSelectedStarts(void * dialog);

// (?) Whether the rows' name combos on `dialog` (ECX) hold someone from
// row `start` (EDX; one further when ObserverRow is 0) on: each combo's
// selected item's data is its node (CB_ERR read as none). A computer
// player in any row answers true when there is a game mode and not
// `ignoreComputers`; from the start row a player or computer (a node not
// null, open, closed, waiting or the open observer) answers true unless
// its country is -3 (an observer's), and an observer with a game mode
// unless `ignoreObservers`.
bool RowsInUse(void * dialog, int start, bool ignoreComputers, bool ignoreObservers);

// (?) The map status (NodeNameType +0x7F) of the player named `name`
// (ECX; the session's handle for null) set to `status` (EDX; 1 when
// `name` is the network name, this computer's player): the first node of
// NodeNameType::Array whose name, narrowed, is `name` without regard to
// case; nothing without one. Status 0 prints GUI:HostNoMap, 2
// GUI:HostMapTransfer to the chat output (Print_To_Chat_Output, colour
// -1) with the player's name and the map's (Config.MapDescription).
void SetMapStatus(char const * name, int status);

// (?) The map list dialog (made by 0x5E68A0, its procedure 0x5E6920,
// lobby/lobby.h), null before. Named by behavior.
extern void * MapDialog; // 0xAC0D40

// (?) The selected item of MapDialog's list 0x553 (LB_GETCURSEL).
std::intptr_t SelectedMapItem();

// (?) In `dialog`'s map list 0x553, the last item whose data
// (LB_GETITEMDATA) is `data` (item 0 when none) is selected
// (LB_SETCURSEL) and scrolled to the top (LB_SETTOPINDEX); answers that
// index. -1, the list untouched, for a `data` of 0. A __fastcall (the
// dialog in ECX, `data` in EDX).
int SelectMapByData(void * dialog, std::intptr_t data);

} // namespace NetShare

// ---- Wave 21b (middle range): the LAN lobby's packets and set-up. Named
// by behavior.
namespace NetShare {

// (?) The LAN lobby's slot list sent to every other player: a global
// packet (0x1C7 bytes, zeroed) of command 0x16 with the session's Handle
// (strcpy) at +0x04 and the rows' text (BuildRowsText) at +0x2F, sent with
// acknowledgement to each node of NodeNameType::Array but the first
// (IPXManagerClass::Send_Global_Message to the node's address, +0x28),
// Game::CallBack after each. WOL::Send_Slot_List (0x77DB90) is the
// internet game's.
void Send_Slot_List();

// (?) The player of `node` (ECX) told to leave the LAN lobby: the session's
// GlobalReceivePacket (+0x2400, 0xA8D638) zeroed and used as the packet,
// command 8 with the byte 4 at +0x2F, sent with acknowledgement to the
// node's address. WOL::Kick_User (0x7A28B0) is the internet game's.
void Send_Kick(NodeNameType * node);

// (?) RowsInUse on the dialog pushed with 0xBC (UI::FindDialog, null when
// none): `start` in ECX, `ignoreComputers` in EDX, `ignoreObservers` on
// the stack.
bool LobbyRowsInUse(int start, bool ignoreComputers, bool ignoreObservers);

// (?) The network started for the LAN lobby: false when IPXManagerClass::
// Init fails; else, outside an internet game and with a destination
// network (HasDestNet), the global channel's translation cleared with the
// DestNet's network number (as Game::Network::Init does), then the
// placeholders made (MakePlaceholders), the option texts cleared
// (ClearOptionTexts) and the rows reset (ResetRowsAndAI): true.
bool Init_Lobby_Network();

// (?) The LAN lobby's periodic broadcasts (each a global packet of 0x1C7
// bytes, zeroed, sent without acknowledgement to everyone and, with a
// destination network (HasDestNet), to DestNet too), each paced by its own
// countdown on the system clock (three function statics, started expired
// on the first call; `restart` (stack) starts them at 120, 35 and 83
// ticks): the query for games (command 0, the session's Handle) when its
// countdown ran out or `announce` (ECX), unless the top dialog is 0xBC
// and not `announce` (the countdown restarts at 120 either way); the join
// request for the game PlayerListMode selects (command 2, that game's
// name, from the session's list at +0x2824) when its countdown ran out
// and the selection is one of that list's entries past the first, or
// whenever `join` (EDX), whatever the selection (35 ticks); the player's presence (command 4, the
// Handle, the session's UniqueID at +0x2F and PlayerColor at +0x33) when
// its countdown ran out and LobbyState is below 2, or whenever `present`
// (stack; 83 ticks). `join` with a selection outside the list reads past
// the list as the executable does (FIX NetShareJoinSelectionBound: it
// restarts its countdown but sends nothing).
void Broadcast_Lobby_Packets(bool announce, bool join, bool present, bool restart);

// (?) The game list (control 0x549) of the top dialog refreshed, when that
// dialog was pushed with 0xBB: a PlayerListMode past the list of games
// (the session's vector at +0x2824) becomes its last entry (and the join
// request goes out at once: Broadcast_Lobby_Packets(false, true, false,
// false)), one below 0 becomes 0; the top index kept, drawing held
// (0x49D), the list emptied and filled (0x4CD): TXT_LOBBY, then each game
// past the first through TXT_THATGUYS_GAME_BRACKET, or TXT_THATGUYS_GAME
// when its byte at +0x34 is set, as the format of its name (swprintf into
// 80 characters); PlayerListMode selected, the top index restored,
// drawing released and the list redrawn.
void Refresh_Game_List();

// (?) The session's unknown_2878 (+0x2878) set, then the host's accept
// request: the internet game's (0x7A2750) with a WOL chat, else
// Ask_Guest_To_Accept.
void Request_Accept();

} // namespace NetShare

// ---- Wave 21b (middle range): the lobby's player list (list box 0x53E).
// Named by behavior.
class BSurface;
template<class K, class V>
struct Dictionary;

namespace NetShare {

// (?) A cell of an owner-drawn list's row, as message 0x4A8 takes it
// (wParam: the column in the low word, the row in the high word). 0x18
// bytes in the executable (its constructor is 0x600630, the upper range's;
// pointers are host-sized here): what to draw (0 nothing, 2 a picture
// with a text, 4 a colour swatch), two texts, the swatch's COLORREF, the
// picture and a last word the lobby never sets.
struct ListCell
{
	int Kind;            // +0x00
	WideWstring Label;   // +0x04  (?) never set by the lobby
	WideWstring Text;    // +0x08
	int Color;           // +0x0C
	BSurface * Image;    // +0x10
	int Extra;           // +0x14
};

// (?) The set of names Remember_Selection fills: a Dictionary of wide
// names (the value is always true), its hash HashWideName.
using NameSet = Dictionary<WideWstring, bool>;

// (?) The texts of the items selected in list box `list` (ECX) put in
// `selected` (EDX; Insert with true, the table growing as Insert grows it):
// nothing for an empty list; in a multiple-selection list (LBS_MULTIPLESEL)
// every item whose LB_GETSEL is not 0, else, unless the list has
// LBS_NOSEL, the item of LB_GETCURSEL when there is one. An item's text is
// its wide text (0x4B6) when message 0x4CF says it has one, else its narrow
// text (0x4B7) widened (CharToWideString).
void Remember_Selection(void * list, NameSet * selected);

// (?) The selection Remember_Selection kept put back on `list` (ECX):
// nothing for an empty list. In a multiple-selection list every item
// whose text (as Remember_Selection reads it) `selected` holds is selected
// (LB_SETSEL; the bucket is walked even while the set is empty). Else,
// unless LBS_NOSEL, the first name of the set (the head of its first
// bucket that is not empty) is taken out (the set shrinking as Remove
// would let it) and the item with that text (0x4CA, the text copied with
// wcscpy) made the current one (LB_SETCURSEL).
void Restore_Selection(void * list, NameSet * selected);

// (?) The "column" words of the three cells message 0x4A8 sets in the
// lobby's player list: never written (BSS), so each is column 0 - quirk
// kept.
extern int PlayerListColorColumn; // 0xAC01A0
extern int PlayerListSideColumn;  // 0xAC01D0
extern int PlayerListMarkColumn;  // 0xAC01E0

// (?) Whether the player list shows the game's players (not 0) or the
// channel's (0): set by the dialogs that show it (0x5DB720, 0x5DB9B0,
// 0x5DC350, 0x5DF9E0, 0x5E00B0).
extern int PlayerListMode; // 0xAC0260

// (?) The lobby's player list refreshed. When the top dialog (UI::
// GetTopDialogValue) or one below it (UI::GetDialogBelow, each asked
// through OwnerDraw's dialog value) was pushed with 0xBC or 0xBD, that
// dialog's rows are refreshed instead (RefreshRows with `full`, in CL)
// and nothing else is done. Otherwise, on the top dialog's list 0x53E
// (nothing without both): its top index kept, drawing held (0x49D, 1),
// the selection remembered (a 128-bucket NameSet), the list emptied
// (LB_RESETCONTENT) and filled again (0x4CC): with PlayerListMode 0 the
// session's handle (widened) as line 0, then each node of the session's
// vector at +0x280C past the first (its name); else each player of
// NodeNameType::Array, with three cells: its colour swatch, its country's
// side name (TXT_GDI for 0 to 4, TXT_NOD for 5 to 8; another country keeps
// the text of the row before - quirk kept; on the first row the buffer as
// it is, never set (FIX NetShareListSideZeroed: empty)) with its flag
// (GDlgSupp::SideIcon), and a mark (wolhost.pcx for the player named Game::
// NetworkText, whose node's accept mark +0x77 is set to 1; wolacpt.pcx for
// an accepted player; none otherwise), then the game mode's slot 30 given
// the dialog. Then the selection put back, the top index restored,
// drawing released, the list redrawn (InvalidateRect, UpdateWindow) and
// the set emptied and freed.
void Refresh_Player_List(bool full);

// (?) The jump into Refresh_Player_List (0x5DAFD0, 7 bytes: CL cleared,
// so always Refresh_Player_List with false), as the lobby code calls it
// (wave 22a).
void Refresh_Player_List_Jump();

} // namespace NetShare

// ---- Wave 21b (middle range): the rows' updates from the other players.
// Named by behavior.
namespace NetShare {

// (?) The accept mark (NodeNameType +0x77) of the player named `name`
// (ECX; narrow, compared without regard to case with each node's name
// narrowed) set to `accepted` (EDX); a name that is Game::NetworkText
// (wcscmp of the name widened) always sets 1. A null `name` stands for the
// session's handle, and when `accepted` is 0 this computer's row on the
// dialog pushed with 0xBD is enabled first (EnableOwnRow with true). Then
// the player list refreshed (Refresh_Player_List with false), whether a
// player was found or not.
void Set_Accepted(char const * name, int accepted);

// (?) The options of the player named `name` (ECX; the first of the rows'
// nodes, SessionClass::PlayerRowNodes, whose name narrowed is `name`
// without regard to case; false when none) set: its country (`country`,
// EDX), start position and team each changed when they differ (the
// answer: whether one of the three changed), its column A to D combos on
// the dialog pushed with 0xBC (or else 0xBD) turned into an observer's
// row when the country becomes -3 (side combo FillObserverCombo, start
// and team combos the random and no-team ones, the name combo sent 0x4F1
// with 1, the colour combo the random one with colour 8 selected) or back
// into a player's when it was -3 (the side, start, team and colour
// combos filled again, 0x4F1 with 0, colour -2 selected); then its colour
// set when it differs (not counted), the session's PlayerColor set when
// the row is this computer's (the first node of NodeNameType::Array), and
// the player list refreshed (Refresh_Player_List with false).
// The executable widens the name of an empty row's node through null (a
// fault) (FIX NetShareApplyOptionsNullNode: an empty row is passed over).
bool Apply_Player_Options(char const * name, int country, int color, int start, int team);

// (?) The rows shown on `dialog` (ECX) follow a change of the number of
// players from `oldCount` (EDX) to `newCount` (stack). Each count is first
// cut to the most the game takes (8; in an internet game 6, or 2 in a
// tournament that does not lock the teams): the old one when the session
// has a game mode whose slot 16 says no and the game is no tournament,
// the new one when `newMode` is a mode whose slot 16 says no or the game
// is a tournament. More rows are then shown (ShowRows from `oldCount`),
// fewer hidden (HideRowsFrom `newCount`), and the observer row shown again
// either way (ShowObserverRow).
void Change_Row_Count(void * dialog, int oldCount, int newCount, MPGameModeClass * newMode);

// (?) The random map's settings as text: the 0x140 bytes of MapSeedClass::
// Instance from Theater (+0x38, 0xABE010) on, with the description
// (+0x78, 0x100 bytes) zeroed meanwhile, hashed four bytes at a time (the
// hash rotated left by one bit, the word added), printed "%08X" into a new
// block of 12 bytes (operator new; the caller frees it).
char * Settings_Hash_Text();

// (?) A random map chosen for the lobby (0x5E8590; ui/netsharerandom.cpp):
// the random map dialog run (Random_Map_Dialog, mapseed/rmgdialog.h) with
// the mode's idle work (a LAN game Lobby_Packets_Service, an internet one
// WOL::Pump, a modem or serial one ModemHost::Lobby_Service, any other
// Game::CallBack_False); not done (answer other than 1): -1. Otherwise
// WOL::PreviewReady set, the settings saved to RandMap.Sed (MapSeedClass::
// Save), the lobby's preview (ModemLobby::Preview) made anew from
// RandMap.img (ReadPCXPreview); the session's first random map
// (MultiMission::Is_Random_Map) takes the settings' description and hash
// (Set_Description, Set_Digest; the hash's block is not freed, a leak
// kept) and its index is the answer; without one a new MultiMission
// ("RandMap.Sed", the description, the hash, official, no modes, 2 to 4
// players) is added (AddItem, in line; kept out when the list may not
// grow, a leak kept) and the answer is the index it was given (the old
// count). Named by behavior.
int Choose_Random_Map();

// (?) The host's rows' text (BuildRowsText's, ECX) applied to the rows:
// nothing for an empty text. Which rows held an observer is noted (the
// open observer placeholder, or a node that is not null, open, closed or
// waiting with SpectatorFlag -1); the rows are reset (open up to the most
// players, 8 or in an internet game 6, 2 in a tournament that does not
// lock the teams; closed after); then each comma-separated item (wcstok on
// a copy) in turn fills the next row: a placeholder's code
// (PlaceholderOfCode), else the node of that name (FindNode), else the
// waiting placeholder. On the lobby dialog (Lobby_Dialog, inline) a row
// that turns into an observer's (the open observer placeholder, or a
// player's node with SpectatorFlag -1) gets the observer's side combo,
// its name combo sent 0x4F1 with 1 and the random colour combo with
// colour 8; a row that was an observer's and is no more, when its side
// combo still shows -3, gets the side combo, 0x4F1 with 0 and the colour
// combo with -2 selected. The copy is unbounded (wcscpy into 340 bytes)
// and every item fills a row, the ninth and later past the eight rows
// (their marks read from the copy) (FIX NetShareRowsTextBound: the copy
// cut at 169 characters, items past the eighth not read).
void Apply_Rows_Text(WideChar const * text);

// ---- Wave 26 (w26a13): small row helpers no caller reaches (their bodies
// are inline in the callers). Named by behavior.

// (?) The most player rows (0x5E6440): in an internet game (GameMode 4)
// 2 for a tournament that does not lock the teams, else 6; 8 otherwise.
int Most_Rows();

// (?) The same with the observer row (0x5E6470): one more unless the
// count is the mode's whole (6 online, 8 otherwise), so 3, 6 or 8.
int Most_Rows_With_Observer();

// (?) Whether `name` (ECX) is Game::NetworkText (wcscmp, case counts;
// 0x5E8720).
bool IsNetworkName(WideChar const * name);

// (?) A computer row's difficulty (ECX; 0x5E94A0): 2 for the easy
// placeholder, 1 normal, 0 hard, -1 for any other node.
int AIDifficulty(NodeNameType const * node);

// (?) The kind a row's node is saved as (ECX; 0x5E97A0): 2 open, 3
// closed, 4, 5 and 6 the computers, 7 the open observer row; any other
// node (a player, none) 2. The tests run in that order.
int SlotKind(NodeNameType const * node);

// (?) A kind's placeholder (ECX; 0x5E9800): 2 open, 3 closed, 4, 5 and 6
// the computers, 7 the open observer row; null for any other.
NodeNameType * SlotNode(int kind);

// (?) The item of combo `id` on `dialog` whose data is `data` selected
// (0x5E9AA0): the combo hidden, its items' data (CB_GETITEMDATA) read in
// order to the first equal one, which is selected (CB_SETCURSEL); the
// combo shown again (SW_SHOW). Nothing selected without one.
void Select_Item_Data(void * dialog, int id, std::intptr_t data);

// (?) Every row's name combo enabled and every row disabled
// (EnableRow false), then `row` enabled (0x5EA0D0).
void Enable_Name_Combos(void * dialog, int row);

} // namespace NetShare
