#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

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

} // namespace NetShare
