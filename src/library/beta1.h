#pragma once

// Library Beta 1: NPatch 1.00 (NP-1, 2007-07; its MDK), as its help
// (NP_1_00_MDK/NPatch_chm) describes it. NPatch carried RockPatch 1.10 on
// (the same help, renamed, with changes), so Beta 1 has every change of
// Alpha 8 (Library::Alpha_Series() is 8 with it) but the ones NPatch 1.00
// dropped or changed; docs/LIBRARIES.md lists what each reproduces and
// how. Not game functions.

class CCINIClass;

namespace Library {
namespace Beta1 {

// True in NPatch's series 1 and on.
bool In_Series();

// Its own [General] and [UISettings] keys, read with the rules' [General]
// (a later read without a key keeps it): [UISettings] UseSpecialThirdUI.
void Read_General(CCINIClass * ini);

// [UISettings] UseSpecialThirdUI=yes (Use_UISettings.htm,
// Using_sidec03.mix_for_Yuri's_GUI.htm): the third side's own sidebar
// archive and files, as [General] LoadSpecialYuriUI=yes gave them before
// (that key no longer read).
bool Use_Special_Third_UI();

// The patch's own archive: NPATCH.MIX, the file NPatch 1.00's installer
// puts in the game folder (in ROCKPATCH.MIX's place).
inline constexpr char const * MixName = "NPATCH.MIX";

// Forgets the keys read (Library::Clear).
void Reset();

} // namespace Beta1
} // namespace Library
