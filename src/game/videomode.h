#pragma once

// The game's off-screen surfaces, made anew for each display mode (wave
// 15b, middle range). Game::ChangeVideoMode (game/game.h) calls the maker.

#include "platform/systemcall.h"
#include <cstdint>

struct RectangleStruct;

namespace Game {

// YRpp Game::bVideoBackBuffer: the composite and tile surfaces may live in
// video memory (otherwise they are asked in system memory). The
// executable's data has it set.
extern bool VideoBackBuffer; // 0x840A6C

// YRpp: Allocate_Surfaces. Deletes the five off-screen surfaces
// (Alternate, Hidden, Composite, TileSurface, Sidebar, each nulled) and
// makes them anew at the given sizes, each only when both sides of its
// rectangle are positive, and fills each new one with 0 (slot 6):
// Composite and TileSurface in system memory unless VideoBackBuffer, as
// 3D-device surfaces where Direct3D is allowed; when exactly one of the
// two ended up in video memory, both are deleted and made again in system
// memory (not filled). Sidebar in system memory unless the options allow
// a video-memory sidebar; Hidden in neither, and last Alternate (the size
// of `hidden`) in system memory. `flag` set: Hidden is made first, before
// Composite; clear: after Sidebar. Always answers true. A __fastcall with
// `hidden` in ECX and `composite` in EDX.
bool Allocate_Surfaces(RectangleStruct * hidden, RectangleStruct * composite, RectangleStruct * tile,
	RectangleStruct * sidebar, bool flag);

// (?) A display mode tried with the player's consent (0x561180, a
// __fastcall: `width` in ECX, `height` in EDX; wave 23b, middle range):
// logged ("Testing display mode @ %dx%d"); the cursor hidden (slot 3),
// the hidden surface cleared to 0 (slot 6) and shown (UpdatePrimarySurface
// with the cursor); ChangeVideoMode to the size: false when that fails
// (quirk kept: the cursor stays hidden). Then the hidden surface cleared
// and shown again, the cursor shown (slot 4), the dialog frame drawn
// (Draw_Dialog_Frame(null, true)) and dialog 0xD9 run with
// Mode_Confirm_Dialog_Proc: its answer (-1 first) through DWL_USER, the
// dialog focused, and while the answer is negative and UI::Updated is
// false: the frame refreshed (Refresh_Dialog_Frame(false)), and once 600
// ticks of the system clock have passed (then every 300) the dialog sent
// WM_COMMAND 0x6CA (PostMessage), which answers 2. The dialog ended, an
// answer of 1 keeps the mode (logged "Keeping display mode @ %dx%d" with
// the size, true); any other answer goes back to the options' ScreenWidth
// and ScreenHeight (logged "Resetting display mode @ %dx%d",
// ChangeVideoMode, its answer dropped, false). A dialog that cannot be
// made keeps the mode (true). DSurface::Temp is set to the hidden surface
// on every path past the switch. Named by behavior.
bool Test_Display_Mode(int width, int height);

// (?) The mode confirmation dialog's procedure (a __stdcall DLGPROC):
// StandardWndProc's answer when it is not 0; 0x497 (the start) puts "GUI:ConfirmModeChange" in the static 0x5DB
// (0x4B2); WM_COMMAND from 0x5C1 answers 1 (keep), from 0x6CA 2 (the time
// is up), whatever the notification; 0 otherwise. The answer pointer is
// not checked. Named by behavior.
std::intptr_t OPENYR_CALLBACK Mode_Confirm_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The warning dialog before a mode is tried (template 0xD9 with its
// own procedure): Mode_Confirm_Dialog_Proc's code with the text
// "TXT_ABOUT_TO_TRY_MODE" (line 0xA2 of MainOpt.cpp) in the static
// 0x5DB at the start; 0x5C1 answers 1, 0x6CA answers 2. The answer
// pointer is not checked. No caller in the executable reaches the pair.
// Named by behavior.
std::intptr_t OPENYR_CALLBACK Try_Mode_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) Runs that dialog: its answer (-1 first) through DWL_USER, the dialog
// focused, and while the answer is negative and UI::Updated is false the
// frame refreshed (Refresh_Dialog_Frame(false)); the dialog ended. True
// for an answer of 1 (false when the dialog cannot be made). No caller in
// the executable. Named by behavior.
bool Ask_Try_Mode();

// (?) The display mode chosen in the options dialogs (0xABCE94, 0xABCE98):
// Mode_List_Dialog_Proc and the options dialog's procedure (0x55FDB0,
// Options_Dialog_Procedure) set them from their lists and select the
// matching entry. Named by behavior. They are the options' backup's
// ScreenWidth and ScreenHeight (OptionsBackup, 0xABCE70, +0x24 and
// +0x28) by their addresses: the backup copied at the dialog's start
// sets them too.
extern int & ChosenModeWidth;  // 0xABCE94
extern int & ChosenModeHeight; // 0xABCE98

// (?) The list of Mode_List_Dialog_Proc (0xABCF5C): Get_Display_Modes'
// block, freed (::operator delete) and cleared when the dialog closes.
// Named by behavior.
extern int * ModeListModes; // 0xABCF5C

// (?) The mode list's selection (0x82A284, -1 at first: the list's
// LB_GETCURSEL as it changes) and the one it opened with (0x82A288, -1);
// 0x82A28C is set (1, its value from the start too) as the list is filled
// and read nowhere else. Named by behavior.
extern int ModeListSelection;      // 0x82A284
extern int ModeListStartSelection; // 0x82A288
extern bool unknown_82A28C;        // 0x82A28C

// (?) The video mode list dialog's procedure (0x561400, a __stdcall
// DLGPROC; no caller in the executable reaches it): StandardWndProc's
// answer when it is not 0; else the answer pointer is read (DWL_USER) and:
// - 0x497 (the start): the list 0x5D9 filled from Get_Display_Modes(640,
//   480, 1024, 768, 16) (4096 x 4096 under HiResCheat), kept in
//   ModeListModes: each mode 640, 800 or 1024 wide (any under HiResCheat)
//   added as "%d x %d x 16" (0x4C8) with its number in the list as its
//   data (LB_SETITEMDATA), the entry of ChosenModeWidth x ChosenModeHeight
//   selected (LB_SETCURSEL, -1 for none) and kept in ModeListSelection and
//   ModeListStartSelection; the check box 0x674, when there is one,
//   checked for GameOptionsClass StretchMovies while the screen can
//   stretch (Game::CanStretchBlit) and enabled as it can;
// - WM_COMMAND 0x5D9 (the list, any notification): ModeListSelection read
//   back (LB_GETCURSEL); 0x686 (cancel): the list freed, the answer 2;
//   1 or 0x6CB (OK): when the selection moved, the dialog centred on the
//   game window (Game::CenterWindowIn) and, with the list there, the mode
//   of the selected entry's data (LB_GETITEMDATA) becomes the chosen one;
//   StretchMovies set from the check box (BM_GETCHECK 1) when there is
//   one; the list freed, the answer 1.
// 0 for everything else. The answer pointer is not checked. Named by
// behavior.
std::intptr_t OPENYR_CALLBACK Mode_List_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace Game
