#pragma once

// The options menu of the main menu (wave 23b, middle range): the options
// dialog, run again after each of its two sub-dialogs, and the copy of the
// options kept aside while it runs.

#include "game/gameoptionsclass.h"

#include <cstdint>

// (?) The options menu (0x55FC80, Seam::Options_Dialog to Select_Game;
// the dialogs pass named it): Game::IsActive cleared meanwhile and
// restored at the end. Each round: the options copied aside
// (OptionsBackup, 0xB8 bytes), dialog 0xD5 begun with
// Options_Dialog_Procedure (BeginDialog until one is made), its answer
// word (-1 to start) in its DWL_USER, the dialog focused, then while the
// word is negative and UI::Updated is not true the dialog frame
// refreshed; the dialog's settings taken over (Apply_Options_Dialog) and
// the dialog ended. Answer 0x5CD: SessionClass's settings read
// (Read_Settings) and dialog 0xD7 run the same way with its own word and
// Options_Network_Dialog_Procedure (nothing when it is not made), then
// the next round; 0x5CE: the keyboard dialog (GameOptionsClass::
// Run_Keyboard_Dialog), then the next round; anything else: the settings
// saved (Save_Settings) and the end. Named by behavior.
void Options_Dialog();

// (?) The options dialog's procedure (0x55FDB0, a __stdcall DLGPROC;
// wave 26, w26c07). The standard procedure first (its answer when not 0);
// then the dialog's answer word (its DWL_USER) read for every message.
// Answers 0.
// - 0x497 (filled): OptionsSlidersReady cleared; slider 0x52B the detail
//   level (0x4AC, range 0 to 1, DetailLevel not 0), the list 0x6ED the
//   screen modes of Get_Display_Modes (640 x 480 to 1024 x 768, 4096 x
//   4096 under HiResCheat; 16 bits) kept in OptionsModeList: each mode
//   640, 800 or 1024 wide (any under HiResCheat) added as "%d x %d x 16"
//   (0x4BC) with its index in the block (CB_SETITEMDATA), the entry of
//   ChosenModeWidth x ChosenModeHeight chosen (CB_SETCURSEL, -1 when none;
//   the list not checked) and noted in OptionsModeSelection; slider 0x50F
//   Difficulty (0 to 2), check boxes 0x601, 0x604 and 0x602
//   UnitActionLines, ShowHidden and Tooltips (BM_SETCHECK), slider 0x52A
//   6 - ScrollRate (0 to 6); the volume sliders 0x52F, 0x532 and 0x536
//   (0x4AE, 0 to 10) MovieVolume, SoundVolume and VoiceVolume x 10 + 0.5
//   truncated, each enabled only with a sound device (Audio::HasDevice).
//   OptionsSlidersReady set.
// - WM_HSCROLL with SB_THUMBTRACK: the label beside slider 0x52B (0x673),
//   0x50F (0x670) or 0x52A (0x672) takes the name of the thumb's position
//   (OptionsSliderNames: TXT_LOW or TXT_HIGH for the detail; 0x4B2, line
//   0x229 of MainOpt.cpp). Once the dialog is filled, sliders 0x52F, 0x532
//   and 0x536 set the music, sound and voice volumes (position x 0.1;
//   SetScoreVolume, SetSoundVolume, SetVoiceVolume with `play` true).
// - WM_COMMAND 0x5CD or 0x5CE: the mode list freed (::operator delete)
//   and cleared, the answer word the id; 0x686 (BN_CLICKED): the same with
//   the answer 0x5CB; 0x6ED (CBN_SELCHANGE): the dialog centred in the game
//   window (Game::CenterWindowIn), and when the list is there the mode of
//   its choice (CB_GETITEMDATA into OptionsModeList, unchecked) becomes
//   ChosenModeWidth x ChosenModeHeight and the options' ScreenWidth x
//   ScreenHeight.
// - WM_DESTROY: a mode list left is freed and cleared.
// Named by behavior.
std::intptr_t Options_Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The names the options dialog's sliders show (0x82A248, 13 in a row):
// the detail level's TXT_LOW, TXT_MEDIUM and TXT_HIGH (0 to 2; only 0 and
// 2 are shown), the difficulty's TXT_EASY, TXT_NORMAL and TXT_HARD (3 to
// 5) and the scroll rate's TXT_SLOWEST to TXT_FASTEST (6 to 12). Named by
// behavior.
extern char const * const OptionsSliderNames[13];

// (?) The screen modes the options dialog lists (0xABCF58): its block from
// Get_Display_Modes, freed (::operator delete) and cleared by its buttons
// and when it closes. Named by behavior.
extern int * OptionsModeList;

// (?) Whether the options dialog is filled (0xABCF54): its volume sliders
// set the volumes only then. Named by behavior.
extern bool OptionsSlidersReady;

// (?) The mode list's choice when the options dialog was filled (0x82A27C,
// -1 at start). Nothing reads it. Named by behavior.
extern int OptionsModeSelection;

// (?) The procedure of dialog 0xD7, the network options, which the
// options dialog's button 0x5CD opens after SessionClass::Read_Settings
// (0x560480, a __stdcall DLGPROC; wave 26, w26c04). The standard procedure
// first (its answer when not 0); then the dialog's answer word (its
// DWL_USER) read for every message.
// - 0x497 (filled): with no Winsock interface an IPX one is made and
//   initialised for the while; the addresses of network cards 0 to 19
//   (IPXInterfaceClass::Get_Net_Card_Address_String, 64 bytes) logged and
//   put in list 0x5D4 (0x4B8, and 0x4BC when that answers -1); the
//   interface made is deleted. An empty list gets TXT_NO_BOUND_NET_CARD
//   (0x4C2); GameOptionsClass's NetCard is chosen (CB_SETCURSEL; 0 when
//   negative or past the list), 0x464 sent to the dialog and
//   NetworkCardChoice set to -1. The Socket (unless 0xFFFF, "%d") into
//   0x5D1 (5 characters at most), NetID (unless empty) into 0x5D3 (11),
//   SendDelay into check box 0x762, PortNumberOverride (unless 0) into
//   0x5D7 when that control is not -1.
// - WM_COMMAND 1 (OK): 0x5D1's text (16 bytes) is the socket (0xFFFF when
//   empty), refused (TXT_INVALID_SOCKET) past 5 characters or when its low
//   word is above 0x3FFF; 0x5D3's (32 bytes), when not empty, must hold
//   four "."-separated hexadecimal bytes (TXT_DESTNET_ADDR_ERROR); 0x5D7's
//   (8 bytes, atoi) must not be above 0xFFFF (TXT_PORT_NUMBER_ERROR). A
//   refusal shows its box (TXT_OK) and leaves the dialog open. Otherwise
//   NetCard (the list's CB_GETCURSEL), Socket and NetID taken; SendDelay
//   from the check box (set newly: TXT_FIREWALL_SETTINGS_WARNING1), a port
//   above 0 where there was none warns (TXT_FIREWALL_SETTINGS_WARNING2)
//   and becomes PortNumberOverride; the firewall helper reset; both
//   written to RA2MD.INI's MultiPlayer section; the answer word 2.
// - WM_COMMAND 2: the answer word 2; 0x5D4: NetworkCardChoice the list's
//   CB_GETCURSEL.
// - 0x4DB: the focus moved from the control in lParam
//   (OwnerDraw::Focus_Next_Tab_Item, backwards when wParam is not 0).
// Answers 0. Named by behavior.
std::intptr_t Options_Network_Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The network card the network options' list was last set to (0x82A280,
// -1 at start): -1 when the dialog is filled, the list's choice when it
// sends its command. Nothing reads it. Named by behavior.
extern int NetworkCardChoice;

// (?) The options as they were when the options dialog last began (0xABCE70;
// built by the static initializer 0x55F970 with the GameOptionsClass
// constructor; read by nothing converted). Named by behavior.
extern GameOptionsClass OptionsBackup;
