#pragma once

// Library Beta 3: NPatch AE (Autumn Edition, NP-3, #0011, 2008-01;
// "internal version 1.07"), as its help (NP_AE_MDK/NPatch_chm) describes
// it. AE's help is SE's with the changes docs/LIBRARIES.md lists, so Beta 3
// has every Beta 2 change (Beta2::In_Series() is true with it;
// Library::Beta_Series() is 3). Not game functions.

#include "runtime/vectorclass.h"

class BuildingClass;
class BuildingTypeClass;
class CCINIClass;
class ColorScheme;
class INIClass;
class InfantryTypeClass;

namespace Library {
namespace Beta3 {

// True with Beta 3 and Beta 5 (NPExt on AE).
bool In_Series();

// "NPatch Autumn Edition allow to add three new sides (Fourth, Fifth and
// Sixth)": the side sections are read for sides 0 to 5 (Adding_a_new_Side
// .htm; the side files, load colours and voices of sides 3 to 5).
inline constexpr int MaxSides = 6;

// The side sections (Adding_a_new_Side.htm: "Old Fourth side tags NO
// LONGER SUPPORTED"; "You can also change any items from existing sides
// under side section"; beta3side.cpp): each side's own section (its
// [Sides] name, where RockPatch 1.10's PowerPlant= is read, Alpha 8), read
// with the rules' [General] (a later read without a key keeps it):
// SurvivorDivisor=, Crew=, Disguise=, BaseDefenseCounts=, BaseDefenses=,
// ParaDropInf= and ParaDropNum=. Each answers for its side whatever its
// number, where gamemd asks the Allied, Soviet and Third keys of [General]
// and [AI] (and gives a side past the third the Technician, no survivors,
// no defence gaps, the third side's defences and disguise and the Soviet
// paradrop); the fourth side's [General] and [AI] Fourth* keys and
// FthParaDrop* (Alpha 3, Alpha 7) are no longer asked. A name that makes
// no type is none (gamemd's stands).
void Read_General(CCINIClass * ini);

// Crew=: the side's crew, or null.
InfantryTypeClass * Crew(int side);

// Disguise=: what the side's spies and mirage-like disguises look like, or
// null.
InfantryTypeClass * Disguise(int side);

// SurvivorDivisor=: the number of survivors of `building` with its side's
// divisor, as gamemd counts them with its own (none for 0, the divisor
// doubled when captured, the refund over it, 1 to 5); -1 when the side's
// section gives none.
int Survivors(BuildingClass const * building);

// BaseDefenseCounts= (one number a difficulty): whether the side's
// section gives them, and the one of `difficulty` (0 past the list).
bool Counts_Answer(int side);
int Base_Defense_Count(int side, int difficulty);

// BaseDefenses=: how many the side's section lists (-1 when it gives
// none), and each (null for a name that makes no building type).
int Base_Defenses(int side);
BuildingTypeClass * Base_Defense(int side, int index);

// ParaDropInf= and ParaDropNum=: whether the side's section gives either;
// then its infantry and their numbers appended (none when the lists'
// lengths differ, as gamemd's paradrop lists).
bool Para_Drop(int side, DynamicVectorClass<InfantryTypeClass *> & kinds, DynamicVectorClass<int> & numbers);

// Whether `side` is one of the sides AE adds (3 to 5) in the series.
bool New_Side(int side);

// The new sides' UI (beta3ui.cpp; "The UI of new side"): each of sides 3
// to 5 shows its own score screens, score bars and message dialog by its
// one-based number ("xx is ONE-BASED side number": MP05SCRN.SHP for the
// fifth side), as Alpha 8 shows the fourth side's (Alpha8::Fourth_Ui and
// on), with [Maximums] _StillUseYuriUI for all of them ("Third side(Yuri)
// UI will be used for new side").

// [Colors] S03Load, S04Load, S05Load ("S03Load= - for fourth side",
// "Default value is SovietLoad= color"): the loading screen text colour of
// sides 3 to 5 (the [Colors] entry's scheme), null without one (gamemd's
// SovietLoad); FourthLoad (Alpha 2) is no longer asked. Modelled: the
// number is the side's zero-based one, as the new-side page's list gives
// it (S03 the fourth side); LoadColors.htm calls it "ONE-BASED".
ColorScheme * Load_Scheme(int side);

// evamd.ini SideName= ("Game will use S[XX][SideName].WAV file for voice,
// where [XX] - ZERO-BASED side number"), kept by the line's name whatever
// the series (eight characters, as the line's other names; forgotten with
// the library, as Alpha 7's Fourth=); Fourth= is no longer asked. Side_Eva: the file
// sides 3 to 5 hear for the line ("s03c001" for the fourth side with
// SideName=c001), "" (nothing heard: "If you didn't add EVA for side, you
// won't listen any EVA voices in game at all") for a line without one;
// null for any other side (gamemd's).
void Read_Eva(char const * line, INIClass * ini);
char const * Side_Eva(char const * line, int side);
void Reset_Eva();

// -MOD<path> on the command line (ExtendedCommandLineSwitches.htm: "NPatch
// support multi-mod system. So you can launch mods from any folder! Just
// add to command line -MOD<path to mod dir>. Example: -MODC:\MyMod";
// beta3mod.cpp), read as the game starts (Library::Start_Up; any letter
// case, the last one given): every file the game looks for by a name of
// its own (no drive or root) is looked for in the mod's folder first, then
// where gamemd looks (its folder, then its search paths; CDFileClass::
// SetFileName, not when the file's search is off). Modelled: files the
// game writes anew go where gamemd puts them; the mod's folder does not
// stand for -CD (a disc is asked for as before). Mod_File: the mod's path
// of `fileName`, null when there is no folder or the name is not the
// game's own; Set_Mod_Folder as the switch sets it (a trailing separator
// added unless it ends in '\', '/' or ':': '/' when the folder has one,
// else '\'); Mod_Folder: the folder, "" for none.
void Start_Up(int argc, char const * const * argv);
void Set_Mod_Folder(char const * folder);
char const * Mod_Folder();
char const * Mod_File(char const * fileName);
void Reset_Mod();

// "Can be placed only in primary rules file" (Misc.htm, of
// DisableLoadScreenText): whether `ini` may give such a key, the rules
// file itself (CCINIClass::INI_Rules); any file outside the series.
bool Primary_Rules(CCINIClass const * ini);

// Forgets the keys read (Library::Clear).
void Reset_Sides();
void Reset();

} // namespace Beta3
} // namespace Library
