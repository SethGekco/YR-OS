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

// (?) The options dialog's procedure (0x55FDB0, a __stdcall DLGPROC the
// ledger does not list): not converted, pending without a marker. Named
// by behavior.
std::intptr_t Options_Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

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
