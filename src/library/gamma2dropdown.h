#pragma once

// Not game functions: library Gamma 2 (Ares 0.2), "Customizable Dropdown
// Colors" (gamma2dropdown.cpp; docs/LIBRARIES.md, Gamma 2's UI rows):
// uimd.ini's [Colors] Count= (8 to 16, held there; default 8),
// SlotX.DisplayColor= (R,G,B), SlotX.ColorScheme= (a rules [Colors]
// entry), SlotX.Tooltip= (a CSF label), X 1 to 16, and Observer.* alike.
// Slots 1 to 8 are the player colours 0 to 7, the observer colour 8,
// slots 9 to 16 the colours 9 to 16 (Alpha 7's extra colours, shown up
// to Count=). Read_Drop_Down_Colors takes the keys from `ui` (the first
// ask in the series reads UIMD.INI). Apply_Slot_Colors (Alpha 7's
// Init_Color_Choices) puts the slots' colours in the menu tables and
// answers true in the series; Slot_Scheme: the colour's scheme (the
// key's, or for colours 9 on the slot's default; false: gamemd's);
// Slot_Label: the colour's tooltip label (given, or for colours 9 on the
// default; null: gamemd's). Reset_Drop_Down forgets the keys.

class INIClass;

namespace Library {
namespace Gamma2 {

void Read_Drop_Down_Colors(INIClass * ui);
bool Apply_Slot_Colors();
bool Slot_Scheme(int color, int * scheme);
char const * Slot_Label(int color);
int Slot_Count();
void Reset_Drop_Down();

} // namespace Gamma2
} // namespace Library
