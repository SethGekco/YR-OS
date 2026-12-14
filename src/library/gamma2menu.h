#pragma once

// Not game functions: library Gamma 2 (Ares 0.2), "Menu Button
// Customization" (gamma2menu.cpp; docs/LIBRARIES.md, Gamma 2's UI rows).
// uimd.ini's [UISettings] SinglePlayerButton=, WWOnlineButton=,
// NetworkButton=, MoviesAndCreditsButton= (the main menu, 0),
// CampaignButton=, SkirmishButton= (the single player menu, 1),
// SneakPeeksButton=, PlayMoviesButton=, ViewCreditsButton= (the extras
// menu, 2): default (the button's own), disable (not clickable), hide
// (gone; the buttons of the menu's column below it move up into the free
// places), message (a box with TXT_<KEY>_MSG and OK), credits (the credits
// roll), sneakpeek (the sneak peek movie). Read_Menu_Buttons takes the
// keys from `ui` (Menu_Action reads UIMD.INI at its first ask in the
// series); Menu_Action: a button's action; Menu_Message_Label: the CSF
// label of its message; Menu_Hook, from the menus' procedures: at the
// dialog's start (0x497) the disabled and hidden buttons set, false; for
// a click (WM_COMMAND) of a button with an action other than default true
// (the click is the action's; `answer` set for credits, 0xF, and the sneak
// peek, 0xD), else false. Reset_Menu forgets the keys.

#include <cstdint>
#include <string>

class INIClass;

namespace Library {
namespace Gamma2 {

enum { Menu_Default, Menu_Disable, Menu_Hide, Menu_Message, Menu_Credits, Menu_Sneak_Peek };
void Read_Menu_Buttons(INIClass * ui);
int Menu_Action(int menu, int id);
std::string Menu_Message_Label(int menu, int id);
bool Menu_Hook(void * dialog, int menu, unsigned message, std::uintptr_t wParam, int * answer);
void Reset_Menu();

} // namespace Gamma2
} // namespace Library
