#pragma once

// Library Beta 2: NPatch Special Edition (NP-2, builds #0020 to #0022,
// 2007-09 to 2008-01; "internal version 1.05"), as its help
// (NP_SE_MDK_1/NPatch_chm, the MDK's Update 1) describes it. SE kept every
// change of NPatch 1.00 (Beta 1, whose In_Series is true with it) but the
// [MenuColors] system ("MenuColors system was deprecated. You should use
// a new system instead."); docs/LIBRARIES.md lists what each reproduces
// and how. Not game functions.

class CCINIClass;

namespace Library {
namespace Beta2 {

// True in NPatch's series 2 and on.
bool In_Series();

// Its own [UISettings] keys, read with the rules' [General] (a later read
// without a key keeps it): UseDropDownColors (Use_UISettings.htm,
// Customizing_the_Dropdown_Colors.htm) and UseNewMainMenu ("Default value
// of this tag is "yes""). With the drop-down colours on, the colours are
// put in (Drop_Down_Colors).
void Read_General(CCINIClass * ini);

// [UISettings] UseDropDownColors=yes: the players' colours are the
// [Colors] entries MPC01 to MPC16 (hue, saturation, value; "Engine
// automatically calculate number of colors (it can be from 8 up to 16)",
// "Position in list isn't important"; MPC09 the observer's). Each one
// given is the colour of its place in the dialogs' lists (its hue,
// saturation and value as gamemd turns a scheme's base colour into red,
// green and blue) and its house colour (the entry's scheme as gamemd
// makes it, 53 shades). Modelled: one of MPC01 to MPC09 not given keeps
// gamemd's colour there; MPC10 to MPC16 as many as are given in a row.
// Off, the dialogs show gamemd's eight colours: [MenuColors] is no longer
// read.
bool Use_Drop_Down_Colors();
void Drop_Down_Colors();

// The house colour scheme of drop-down colour `color` (0 to 15; -2,
// random, as 8) when the drop-down colours are on and its MPC entry is
// given; false: as before.
bool Drop_Down_Scheme(int color, int * scheme);

// [UISettings] UseNewMainMenu (default yes) as read.
bool Use_New_Main_Menu();

// Forgets the keys read (Library::Clear).
void Reset();

} // namespace Beta2
} // namespace Library
