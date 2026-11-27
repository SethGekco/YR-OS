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

// (?) The procedure of dialog 0xD7, which the options dialog's button
// 0x5CD opens after SessionClass::Read_Settings (0x560480, a __stdcall
// DLGPROC the ledger does not list): not converted, pending without a
// marker. Named by behavior.
std::intptr_t Options_Network_Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The options as they were when the options dialog last began (0xABCE70;
// built by the static initializer 0x55F970 with the GameOptionsClass
// constructor; read by nothing converted). Named by behavior.
extern GameOptionsClass OptionsBackup;
