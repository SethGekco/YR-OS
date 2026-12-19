#pragma once

// The in-game dialogs the main loop opens through Game::SpecialDialog
// (YRpp Game::ShowSpecialDialog, 0x48C8B0) and the small dialogs only it
// runs: the mission's briefing restated, the sound controls, the diplomacy
// dialog and the in-game chat (wave 23a, dialog pass). Their window
// procedures are code addresses (Platform::DialogProc); the ones the ledger
// does not list are pending calls without a marker. Names by behavior
// unless YRpp gives one.

#include "platform/systemcall.h"
#include "core/basicstructures.h"

#include <cstdint>

class ScenarioClass;

namespace Game {

// YRpp's name: the dialog Game::SpecialDialog asks for opened and run, then
// SpecialDialog cleared. Nothing when it is 0. In a network game (GameMode
// not 0) nothing either, SpecialDialog cleared, when the player's house
// has lost, won or is out (IsLoser, IsWinner, IsGameOver), or while
// SpecialDialogsAllowed is clear and the house is not defeated (a defeated
// house sets it again). Otherwise the scenario is paused (ScenarioClass::
// PauseGame), the mouse given back to the system (WWMouseClass slot 5) and
// shown until no hide is left (slot 4 while slot 10 is not 0), and the
// dialogs run in a loop on SpecialDialog:
// - 1: the options (GameOptionsDialog::Run); done unless it asked for
//   another dialog;
// - 2: with Game::ObserverMode the player's leaving queued
//   (EventClass::Queue_Exit); else, unless the house has lost, won, is
//   out or is defeated, the "surrender?" box (MPLayer::OK_Cancel_Box of
//   TXT_SURRENDER) and on OK a Destruct event of the player's house queued
//   (OutList, nothing when it holds 128), the leaving queued and
//   SpecialDialogsAllowed cleared; done;
// - 3: the "leave the game" dialog (AbortDialog::Run): 2 the leaving
//   queued; 3 a Destruct event queued, SpecialDialogsAllowed cleared and
//   the leaving queued; 4 a Destruct event queued and SpecialDialogsAllowed
//   cleared; 5 a restart asked for (Game::RestartRequested); done;
// - 4: the keyboard dialog (GameOptionsClass::Run_Keyboard_Dialog), then 5;
// - 5: the game controls (GameControlsDialog::Run); 1 (back to the
//   options) unless it asked for another dialog;
// - 6: the sound controls (SoundControlsDialog::Run), then 5;
// - 7: the in-game chat (ChatDialog::Run); done;
// - 8: the diplomacy dialog (DiplomacyDialog::Run); done unless it asked
//   for another;
// - 9: the briefing restated (RestateDialog::Run on ScenarioClass::
//   Instance); done unless it asked for another.
// A dialog that set SpecialDialog to 0 ends the loop without the clear.
// A value above 9 loops forever (see FIX SpecialDialogUnknownValue). Then
// the game window is repainted (UpdateWindow), the
// cursor hidden once more while the scenario locks the player's input
// (UserInputLocked, slot 3), the mouse captured again (slot 6), the
// session and the scenario resumed (SessionClass::Resume, ScenarioClass::
// ResumeGame). The mouse (WWMouseClass::Instance) is called unchecked (see
// FIX SpecialDialogNoMouse).
void ShowSpecialDialog();

// (?) Whether the in-game dialogs may open in a network game (the byte at
// 0x822CFC, true at start): cleared once the player's Destruct event (the
// surrender) is queued, after which ShowSpecialDialog opens nothing until
// the player's house is defeated (which sets it again). Named by
// behavior.
extern bool SpecialDialogsAllowed; // 0x822CFC

} // namespace Game

// (?) The mission's briefing shown again (the executable's Restate.cpp;
// Game::ShowSpecialDialog's dialog 9 and the options' 0x3EC). Named by
// behavior.
namespace RestateDialog {

// (?) The briefing restated (a __thiscall on the scenario in the
// executable, a ScenarioClass member there: it reads the scenario's
// FileName, +0x125C, and nothing else of it). Game::ScenarioStarted is
// cleared for the length of it. MISSIONMD.INI, when it exists, is read
// (CCINIClass::ReadCCFile) and the text is the string table's entry named
// by the Briefing key of the scenario's section (read into 256 bytes) when
// the section has that key, else "Brief:Error"; it goes to Text. Then the
// dialog 0x10C with Procedure: the player's input locked (Unsorted::
// UserInputLocked) and the input manager's pump (DoSomething) around it;
// with a dialog the answer is its value, the dialog focused, the answer set
// to 0 (after the focus: an answer given while focusing is lost) and the
// wait round run until the answer is set (0x423 when the game is over);
// the dialog ended. The input lock goes back to the scenario's
// (ScenarioClass::UserInputLocked) and the sidebar is redrawn
// (MapClass::RedrawSidebar(2)). Without MISSIONMD.INI none of this, only
// the ScenarioStarted dance. The input manager is called unchecked (see
// FIX UIFocusNoInputManager).
void Run(ScenarioClass const * scenario);

// (?) The dialog's procedure (0x65F710, a __stdcall DLGPROC):
// UI::StandardWndProc first, its answer when nonzero. WM_COMMAND from the
// control 0x423 (GetDlgCtrlID of lParam) with the notification 0 stores
// 0x423 through the dialog's value; 0x497 sends Text to the control 0x6E7
// (message 0x4B2). Otherwise 0. The value is stored through unchecked
// (see FIX RestateAnswerNull).
std::intptr_t OPENYR_CALLBACK Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The briefing's text the dialog shows (0xB04CA0, a string table
// entry). Null until Run sets it.
extern WideChar const * Text; // 0xB04CA0

} // namespace RestateDialog

// (?) The in-game sound controls (the executable's log line "SoundControls:
// GameSpeed = %d ..." names it; Game::ShowSpecialDialog's dialog 6, opened
// from the game controls' 0x52D). Named by behavior.
namespace SoundControlsDialog {

// (?) The dialog run (a __thiscall on a stack object it never reads):
// Prepared cleared, the dialog 0xB8 while a game runs (Game::IsActive),
// 0xD6 otherwise, with Procedure; with a dialog the answer (-1 to start)
// is its value, the dialog focused, and while the answer stays -1 the
// wait round runs (2 when the game is over) and, outside a game, the
// dialog frame is refreshed (Refresh_Dialog_Frame(false)); the dialog
// ended. The options' speed, scroll rate and detail go to the compiled-out
// debug print before and after.
void Run();

// (?) The procedure (0x6B6300, a __stdcall DLGPROC): UI::StandardWndProc
// first, its answer when nonzero; otherwise 0 always.
// - 0x497: Prepared cleared; the music (0x52F), sound (0x532) and voice
//   (0x536) sliders, each that exists, get message 0x4AE, the range 0..10
//   and the position volume x 10 + 0.5 (chopped, truncated), enabled only
//   with a sound device (Audio::HasDevice). In a game (Game::IsActive)
//   also the shuffle (0x533) and repeat (0x534) boxes checked as the
//   options have them and enabled the same way, and the list 0x530
//   emptied and filled with every available theme (ThemeClass::
//   IsAvailable) as "%02d - %s [%d:%02d]": its number among them from 1,
//   UIName, minutes and seconds (message 0x4CD; the theme's index as the
//   line's data), the line of the theme the player stands at (LastTheme,
//   QueuedTheme when that is -1) selected and on top (else line 0), the
//   list enabled the same way. Prepared set.
// - WM_HSCROLL, once Prepared: the slider that sent it (compared with
//   GetDlgItem's answers) sets its volume, position x 0.1 chopped, with
//   the second argument true.
// - WM_COMMAND: 0x533 (any notification) shuffle as checked, a check
//   clearing repeat (box and option); 0x534 the other way round; with the
//   notification 0: 0x531 the list's chosen theme: InGameMusic set and,
//   unless the player stands at it, the music stopped with a fade and the
//   theme queued; 0x535 stopped with a fade, -3 queued, InGameMusic
//   cleared; 0x686 the three volumes taken over (nothing played; a music
//   volume of 0 queues the theme the player stands at and stops the music
//   at once) and 1 stored through the dialog's value, unchecked (see FIX
//   SoundControlsAnswerNull).
std::intptr_t OPENYR_CALLBACK Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) Set by the procedure once it has prepared the dialog (0x497); Run
// clears it first. The byte at 0xB0B800.
extern bool Prepared; // 0xB0B800

} // namespace SoundControlsDialog

// (?) The in-game diplomacy dialog (Game::ShowSpecialDialog's dialog 8; its
// procedure keeps the alliances, RadarClass::Refresh_Diplomacy_Dialog
// redraws it). Named by behavior.
namespace DiplomacyDialog {

// (?) The dialog run (a __thiscall on the map in the executable, which it
// never reads): the dialog 0x73 with Procedure, the player's input locked
// and the input manager's pump around it as in RestateDialog::Run, the
// same answer loop (0x423 when the game is over), the input lock back to
// the scenario's and the sidebar redrawn.
void Run();

// (?) The procedure (0x657DA0, a __stdcall DLGPROC): UI::StandardWndProc
// first, its answer when not 0; else 0 for every message, after:
// - 0x497 (prepare): every row's name and kills emptied (0x4B2 with the
//   empty string); rows 1 to 7 (the player's own number standing for
//   house 0) with a Multiplay house (HouseClass::Array, its count read
//   once): the alliance box hidden when the rules allow no alliances, the
//   player is the Observer or the session's unknown_0C is 2, else marked
//   (SendFlag4E5), checked by the player's alliance with the house,
//   SendFlag4E6 by the house's with the player and disabled for an
//   observer or a computer house; the chat box hidden for a computer
//   house, else checked by ChatRecipients (an observer's checked and
//   disabled); a row without such a house has its flag (ControlEId of the
//   row's number), name, both boxes and kills disabled and hidden. 0x597
//   hidden without an alliance box shown, 0x425 without a chat box; the
//   taunts box 0x730 shown with LANTaunts or WOLTaunts in a LAN (3) or
//   internet (4) game, else hidden; the map's
//   RadarClass::Refresh_Diplomacy_Dialog; in those games 0x426 the game
//   mode's UIName (MPGameMode unchecked); 0x71B the map's description;
//   timer 0 at 250 ms.
// - WM_TIMER (any): Refresh_Diplomacy_Dialog and the dialog invalidated
//   with erasing.
// - WM_COMMAND from control (lParam) 0x423 with notification 0: timer 0
//   killed and 0x423 stored through the dialog's value (see FIX
//   DiplomacyAnswerNull). An alliance box (any of the eight ids, row 0's
//   -1 too), notification 0 or 1: checked (0) or cleared (1) and
//   Game::RequestAlly for its row (the player's number for 0). A chat
//   box, notification 0 or 1: ChatRecipients of its row (likewise) set to
//   notification 1. 0x730, notification 0 or 1: LANTaunts (mode 3) or
//   WOLTaunts (mode 4) set to notification 1.
std::intptr_t OPENYR_CALLBACK Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace DiplomacyDialog

// (?) The in-game chat dialog (0xCF; Game::ShowSpecialDialog's dialog 7).
// Named by behavior.
namespace ChatDialog {

// (?) The dialog run (a __fastcall without arguments): the dialog 0xCF with
// Procedure (BeginDialog, the value 0), the player's input locked and the
// input manager's pump, the dialog shown (SW_SHOWNORMAL); then
// WOL::Run_Modal_Dialog on it (unused 0, foreground and shown) with
// Service while the LAN lobby's dialog (0xC2, NetShare::Lobby_Dialog) is
// open, else with UI::Updated; the pump again, the input lock back to the
// scenario's and the sidebar redrawn. The input manager unchecked, as in
// RestateDialog::Run (see FIX UIFocusNoInputManager).
void Run();

// (?) The wait's idle work while the lobby dialog is open (0x77D820,
// marked since wave 26; the online procedures name it
// WOL::Find_Page_Service): one wait round (UI::Updated,
// its answer dropped), the lobby dialog repainted (InvalidateRect with
// erasing) when it is open; false (the wait goes on).
bool Service();

// (?) The procedure (0x78D120, a __stdcall DLGPROC the ledger does not
// list, about 2,300 bytes): the find page's, WOL::Find_Page_Proc
// (wol/setupprocs.h), which this calls.
std::intptr_t OPENYR_CALLBACK Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace ChatDialog
