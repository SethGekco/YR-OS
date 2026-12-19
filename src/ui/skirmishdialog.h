#pragma once

#include "platform/systemcall.h"
#include "core/basicstructures.h"

#include <cstdint>

// (?) The skirmish set-up dialog (the executable's source file
// Skirmish.cpp; its functions at 0x6ACB20-0x6AEF00): wave 22u (upper
// range) and wave 23a (dialog pass). Its template is resource 0x102; the
// computer rows 1 to 7 have the player combos 0x50B, 0x50E, 0x516, 0x51A,
// 0x51B, 0x51C and 0x51D (item data -1 none, 2 easy, 1 normal, 0 hard).
// Named by behavior.
namespace SkirmishDialog {

// (?) A computer row's player combo `id` (a __fastcall: `dialog` in ECX,
// `id` in EDX) took a new choice. The combos 0x50B, 0x50E, 0x516, 0x51A,
// 0x51B, 0x51C and 0x51D are rows 1 to 7; any other id counts as row 0.
// With a dialog and a game mode (SessionClass's MPGameMode) the row's team
// combo (column D; for row 0 those of rows 1 to 7) selects team 3 when the
// mode allows allies (AlliesAllowed), else none (-2) (GDlgSupp::
// SelectTeam). The combo's selected item data 0, 1 or 2 (a computer
// player) enables the row's colour, side, start and team controls (columns
// B, A, C, D); any other disables them, after their colour, side and start
// went back to random (-2: GDlgSupp::SelectColor, SelectSide,
// SelectStart). Named by behavior.
void Computer_Choice_Changed(void * dialog, int id);

// (?) The team controls follow the game mode (a __fastcall: `dialog` in
// ECX; null means the dialog pushed with 0x102, UI::FindDialog). Without
// control 0x76D (row 0's team combo) nothing happens. It is enabled when
// the session's MPGameMode allows allies (AlliesAllowed, +0x3C; not
// without a mode); then the team combos of rows 1 to 7 are enabled when
// allies are allowed and the row's player combo (0x50B ... 0x51D) has a
// choice whose item data is not -1 (open, closed or a computer). Named by
// behavior.
void Update_Team_Controls(void * dialog);

// (?) Whether any computer row from `row` (a __fastcall: `row` in ECX) to
// 7 has a computer player (item data 0, 1 or 2 in its player combo) in
// the dialog at Window. Nothing is asked for a row of 8 or more. Row 0
// asks control -1 first (quirk kept: no such control in the executable,
// whose answer, 0, counts as a computer). Named by behavior.
bool Any_Computer_From(int row);

// (?) The skirmish dialog's window while it is open (0xB0B59C).
extern void * Window;

// (?) The team combos of computer row `row` (a __fastcall: `dialog` in
// ECX, `row` in EDX; rows 1 to 7 when `row` is not 1 to 7) select team 3
// when the game mode allows allies (MPGameModeClass::AlliesAllowed, read
// again each row), else none (-2) (GDlgSupp::SelectTeam). Nothing without
// a dialog or a mode (SessionClass's MPGameMode). Named by behavior.
void Reset_Row_Teams(void * dialog, int row);

// (?) The map changed from list index `oldIndex` (-1 none; EDX) to
// `newIndex` (on the stack; `dialog` in ECX): the rows follow the maps'
// player counts (NetShare::MapPlayerCount; 8 for none). Two random maps
// (both indices in the session's MultiMission list, MultiMission::
// Is_Random_Map) hide rows 1 on and show rows 1 to the new count less one;
// then rows the new count adds from the old count on are shown
// (Show_Rows), or rows from the new count on hidden when it is smaller
// (Hide_Rows); last the teams of rows 1 to 7 reset as Reset_Row_Teams
// does (in line). Named by behavior.
void Players_Changed(void * dialog, int oldIndex, int newIndex);

// (?) Shows `count` computer rows from row `first` (a __fastcall: `dialog`
// in ECX, `first` in EDX, `count` on the stack): each row's player combo
// and its controls E, B, A, C and D (GDlgSupp; ShowWindow 5 in that
// order), then the row's player choice applied (Computer_Choice_Changed).
// A row past 7 asks the controls of id -1. Named by behavior.
void Show_Rows(void * dialog, int first, int count);

// (?) Hides the computer rows from row `first` to 7 (a __fastcall:
// `dialog` in ECX, `first` in EDX): first each row's player combo selects
// its first item whose data is -1 (none) and the choice is applied
// (Computer_Choice_Changed), then each row's player combo and its controls
// E, A, B, C and D are hidden (ShowWindow 0). Nothing for a row of 8 or
// more. Named by behavior.
void Hide_Rows(void * dialog, int first);

// (?) The skirmish dialog run: the
// countries, the sides and every house type read again from the rules
// (RulesClass::Read_Countries, Read_Sides, HouseTypeClass slot 25 with
// CCINIClass::INI_Rules), the co-op set-up art loaded, dialog 0x102 made
// with Procedure (UI::BeginDialog with 0) and kept in Window, its value
// pointing at the answer (-1 first), and the frame refreshed
// (Refresh_Dialog_Frame(false)) until the answer is 0x617 (start) or 0x5C0
// (back) or UI::Updated says to stop; then the dialog ended, the map
// preview deleted (ModemLobby::Preview), the art unloaded and the
// session's settings written (SessionClass::Write_Settings); for 0x5C0 the
// dialog frame drawn again (Draw_Dialog_Frame(null, true)). Whether the
// answer is 0x617. Without a dialog the answer stays -1. Named by
// behavior.
bool Run();

// (?) The skirmish dialog's procedure: UI::StandardWndProc first, its
// answer when not 0. 0x497 prepares the dialog (Prepare, its answer);
// WM_PAINT draws the map preview's start points (PreviewClass::
// DrawStartPoints) unless control 0x468 is skipped (OwnerDraw::
// WindowSkipDraw), then validates the dialog, 0; WM_COMMAND goes to
// Command (control id, lParam, notification), 1; 0x4E9 (a tooltip's text,
// an OwnerDraw::TooltipTextRequest) empties the text and, for a control
// and a value not -1, names a player combo's computer (STT:PlayerNone,
// STT:PlayerDumbAI, STT:PlayerSmartAI, STT:PlayerGeniusAI for data -1, 2,
// 1, 0; empty for other data), a side combo's side (GDlgSupp::SideName,
// not for -1), a colour combo's colour or a start combo's STT:
// HostComboStart, 1. Others 0. Named by behavior.
std::intptr_t OPENYR_CALLBACK Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The dialog prepared (message 0x497; a __fastcall: `dialog` in ECX,
// wParam in EDX, lParam on the stack, neither used): no computer players
// (GameOptionsType::Clear_AI_Players), the player's name (Handle) in edit
// 0x6A0 (19 characters at most), the seven player combos filled (GUI:None
// -1, GUI:AIEasy 2, GUI:AINormal 1, GUI:AIHard 0; the first chosen), the
// side, colour, start and team combos filled and row 0's chosen, each
// computer row set from the skirmish options' slot (SlotData: kind 1 none,
// 4 hard, 5 normal, 6 easy, others none; a row without a computer has its
// controls reset and disabled, else its side and colour chosen); the game
// mode and the map checked and chosen (Players_Changed from -1 shows the
// rows), the speed, money and unit sliders and the five check boxes set
// from the skirmish options, a random map's preview read (RandMap.img)
// and otherwise the map's preview fetched (NetShare::Fetch_Preview). 0.
// Named by behavior.
std::intptr_t Prepare(void * dialog, std::uintptr_t wParam, std::intptr_t lParam);

// (?) A WM_COMMAND (a __fastcall: `dialog` in ECX, the control id in EDX,
// the control and the notification code on the stack; the control is not
// used). A player combo applies its choice (Computer_Choice_Changed) and
// the team controls follow (Update_Team_Controls(null)); a side combo
// (column A, 0x6A1 the player's) updates its row's icon (GDlgSupp::
// UpdateSideIcon); a colour or start combo (columns B and C; 0x6A2, 0x6A3
// the player's) takes its choice on CBN_SELCHANGE (GDlgSupp::
// TakeSelectedColor / TakeSelectedStart). 0x5AA runs the map list
// (NetShare::Map_Dialog on Game::hWnd, this dialog faded and hidden): when
// cancelled (2) the old mode and map come back; else the starts and teams
// refilled for the new map, the rows follow (Players_Changed), and the map
// chosen (NetShare::Choose_Scenario; the old mode and map back when it
// cannot be) with its mode's name, description and team controls; a
// random map's preview read again (RandMap.img), another's fetched.
// 0x5C0 (back) and 0x617 (start), clicked (code 0): the computers counted
// into Config.AIPlayers; a start is refused (a message box, the start
// button enabled again) when the map has fewer players than the player
// and the computers (TXT_SCENARIO_TOO_SMALL), without a computer
// (TXT_NEED_AT_LEAST_TWO_PLAYERS), when the player and every computer
// share a team (TXT_CANNOT_ALLY), or when the game mode's check (slot 5)
// refuses with its message; then the mode, map, name, side, the
// computers' slots (Config.AISlots), the skirmish options (SlotData, the
// sliders, the check boxes), the player's colour, start and team are
// kept, the player's node added to NodeNameType::Array, the random
// choices made (SessionClass::Process_Random_Assignments), fog of war,
// harvester truce and multiple engineers off and bridge destruction on,
// the preview deleted, and the dialog's answer set to the id. Named by
// behavior.
void Command(void * dialog, int id, void * control, int code);

// (?) Stand-ins for the player's start and team, SessionClass +0x164
// (0xA8B39C) and +0x16C (0xA8B3A4), which Command keeps and puts in the
// player's node. MERGE: read through a `requires` guard (PlayerStart,
// PlayerTeam) while SessionClass does not declare them (NEEDS). Named by
// behavior.
extern int PlayerStartStandIn;
extern int PlayerTeamStandIn;

// (?) The player combo of computer place `place` (0 to 6 are rows 1 to
// 7: 0x50B, 0x50E, 0x516, 0x51A, 0x51B, 0x51C, 0x51D), -1 for any other
// (a __fastcall, 0x6ACB60). No caller in the executable (the dialog has
// it in line). Named by behavior.
int Player_Combo_Of(int place);

// (?) Player_Combo_Of turned around: the place of player combo `id`, -1
// for another id (a __fastcall, 0x6ACBC0). No caller in the executable.
// Named by behavior.
int Place_Of_Player_Combo(int id);

// (?) The name of a computer choice's item data `data` (a __fastcall,
// 0x6ACC20): STT:PlayerNone, STT:PlayerDumbAI, STT:PlayerSmartAI or
// STT:PlayerGeniusAI for -1, 2, 1 and 0 (StringTable::LoadString with
// Skirmish.cpp's lines 0x87 .. 0x8D), null for any other. No caller in
// the executable (the dialog's tooltip has it in line). Named by
// behavior.
WideChar const * Computer_Name(int data);

} // namespace SkirmishDialog
