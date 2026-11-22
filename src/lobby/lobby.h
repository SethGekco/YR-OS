#pragma once

#include "core/basicstructures.h"
#include "runtime/refcountptr.h"

#include <cstdint>

// The lobby dialogs' procedures and their helpers (wave 22a, lobby pass):
// the netshare.cpp code the earlier waves left, kept with the rest of
// NetShare. Names by behavior (YRpp names none of them).
class MPGameModeClass;
struct NodeNameType;
struct SessionOptionsClass;

namespace NetShare {

// (?) Whether this computer has the chosen scenario (a byte, 0xAC11C2):
// set when the game options name a map that is here (or need none), clear
// when it must come from the host; the accept button (0x59F) is enabled
// only while it is set. Named by behavior.
extern bool HaveScenario;

// (?) What the lobby reads of the rules object an Internet ladder game
// looks up (0x7B0390: the WOL map at 0xB77F6C by the session's +0x08):
// its RefCounted base and the option switches at +0x3C. MERGE: the WOL
// class once it is converted (NEEDS, wave 22a). Named by behavior.
class LadderRules : public RefCounted
{
public:
	unsigned char unknown_08[0x34] = {}; // +0x08
	unsigned AllowedOptions = 0;         // +0x3C  bits 0x20 MCV redeploy, 0x100 crates, 0x400 short game, 0x8000 units, 0x20000 money
};

// (?) The own player's acceptance withdrawn after the options changed
// (online: the WOL list's; otherwise Node_Mark of this computer): +0x2878
// cleared and the accept button cleared; when this computer had accepted
// (mark 1) its mark is cleared, "A0" sent with the public game options and
// the accept button (0x59F of the first of the lobby dialogs 0xC2, 0xC9,
// 0xBC, 0xBD found) enabled as HaveScenario says; otherwise the button is
// enabled when it is not and HaveScenario is set (no repaint when nothing
// changed). Then the button repainted.
void Withdraw_Accept();

// (?) The session's game options shown on `dialog` (ECX): with `setUp`
// (EDX) the sliders' ranges first (speed 0..6, money and units from the
// rules) and, in an Internet ladder game (GameMode 4, +0x0C 3), the
// switches its rules do not allow disabled (0x544 and 0x6D4 always); then
// the speed (6 less it), money and unit sliders and the five check boxes.
void Show_Game_Options(void * dialog, bool setUp);

// (?) The chosen scenario's preview picture made again for `dialog` (ECX):
// the old one deleted; a map missing here is asked for (0x77 on the serial
// line, 1,800 ticks a try; 0x1B on the LAN while the top dialog is 0xBD)
// and nothing else done; online a map that is here as a loose file is
// left without a picture. Otherwise the picture read from the scenario
// file (RMG::StartsToScenario for a random map), the dialog repainted.
void Fetch_Preview(void * dialog);

// (?) A message box of the lobby (0x5E2CD0, a __fastcall: `text` in ECX,
// `kind` in EDX; `service` and `flag` on the stack): 0 for a null or empty
// text; otherwise dialog 0xFB with `flag`, else 0xD0 for kind 0, 0xFC for
// kind 1, 0x126 for kind 4 and 0xFB for any other, opened on the game's
// window (Message_Box_Proc) and registered; its buttons shown (WS_VISIBLE
// or'ed into their style): 1 for kind 0 (placed at the bottom side with
// `flag`), 1 and 2 for kind 1, 6 and 7 for kind 4, none for another kind;
// the text put in control 0x5B0 (message 0x4B2), the box shown and run
// (WOL::Run_Modal_Dialog with `service`, brought to the front and shown):
// its answer, the button that closed it (2 when `service` answered true).
int Message_Box(WideChar const * text, int kind, bool (*service)(), bool flag);

// (?) The message box's window procedure (0x5E2E40, not in the ledger).
std::intptr_t Message_Box_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The map preview fetched from the host: the global channel's timing
// 0x32, -1, 5,000 meanwhile (0x1E, -1, 600 after); command 0x1A (the
// whole 0x1C7-byte packet) sent to the route address on the LAN, else to
// the first flagged WOL user by name (none: on without it), until a send
// is taken, the idle work run between tries and after it until the sends
// are out; the route address kept as GlobalReceiveAddress; the file
// fetched (Get_Scenario_From_Host with game mode 3): when it came, its
// first word the picture's size and the rest an LZO stream unpacked
// (BufferStraw, LZOStraw 1, 0x2000) into a new preview's surface
// (CreatePreviewSurface; the old preview deleted) and the top dialog
// repainted.
void Download_Preview();

// (?) The name combo of a player row changed: the row (`id`, EDX, the
// combo 0x411 .. 0x418; ECX the dialog) now holds `node` (stack), `mode`
// (stack) telling who changed it: 1 or 2 a player at this computer (the
// host tells the others: a player whose row became a placeholder is
// kicked, the slot list sent), 2 also sends the game options. Computer
// players and observers do not mix: a computer player put in a row while
// an observer is there (Game::ObserverMode, or the observer row's node an
// observer) is refused (TXT_NO_AI_WITH_OBSERVER, the combo shows the row's
// node again, a computer's as GUI:Closed); the open observer placeholder
// put in a row closes every other row's computer player (each through this
// function with mode 0; TXT_OBSERVER_BOOTED_AI). A row that turns into an
// observer's gets the observer's side combo, its name combo sent 0x4F1
// with 1, the random colour combo with colour 8 and the random start combo
// in columns C and D; a row that was an observer's gets the side, colour
// (-2), start and team combos back (0x4F1 with 0); either is disabled
// (EnableRow) and its computer slot emptied. A computer player's row is
// enabled and its slot set (difficulty 2, 1 or 0 for easy, normal, hard;
// -2 country, colour and start; the game mode's slot 12 as its team); a
// row that held one is disabled and its slot emptied. Then the WOL channel
// limit (online), the row's team reset, and when a computer player or an
// observer came or went the computer players counted (Config.AIPlayers)
// and, for mode 2, the player list refreshed and the options sent.
// Deliberate change: an id of no row does nothing (the executable reads
// and writes the word before PlayerRowNodes, OwnRow).
void Row_Node_Changed(void * dialog, int id, NodeNameType * node, int mode);

// (?) The session's scenario chosen from the map list (index `index` of
// SessionClass::MultiMission, ECX): false and every scenario field emptied
// for -1; false when the map's file is not there and it is not on the CD
// at hand (TXT_UNABLE_READ_SCENARIO when the game wants no CD, else the CD
// asked for); otherwise the map's description, digest (+0x8AA), file name
// (ScenarioFilename and the scenario's FileName), tournament flag (+0x8D0),
// most players (ScenarioMaxPlayers: MapPlayerCount cut to the mode's slot
// 38, in an internet game made even for a team-locked game or 2 for a
// tournament) and file size (+0x8CC) taken: true.
bool Choose_Scenario(int index);

// (?) The lobby set up on `dialog` (ECX) from the kept options `options`
// (EDX; the session's Skirmish, LAN or WOL): the game mode (the first one
// when the kept one is out of range, missing, or not allowed in a
// tournament or team-locked game) and the scenario (Choose_Scenario; the
// mode's first valid map when the map is not valid for the mode or is a
// random map with no start points) chosen, the mode's slots 8, 9, 6 and
// 31 run; then rows 1 to 7 (row 0, the host's, is left): each row's kind
// (SlotData[row][0]: 2 open, 3 closed, 4 to 6 the computer players, 7 an
// observer; a computer player is open in a tournament, with ObserverRow 0
// or in observer mode; rows past the most players, 8, 6 online, 2 in a
// tournament that does not lock the teams, one more with ObserverRow 0,
// closed) put in its name combo (Row_Node_Changed with mode 0); an open or
// closed row gets the mode's side (slot 10), colour and start -2 and team
// (slot 11), all four disabled; any other row the kept side (SideCombo-
// Changed), colour and start (each -2 when another player or computer
// slot has it, in this computer's row) and the mode's team. Then the kept
// game speed, money, unit count and the five switches. The kind 7 branch
// is unreachable (quirk kept: 7 becomes 2 first).
void Apply_Session_Options(void * dialog, SessionOptionsClass * options);

} // namespace NetShare
