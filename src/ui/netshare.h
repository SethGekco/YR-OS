#pragma once

#include <cstdint>

class MPGameModeClass;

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
