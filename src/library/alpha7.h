#pragma once

// Library Alpha 7: RockPatch CE ("Celebration Edition", internally 1.09,
// builds #0030 to #0055) and its CE74 branch (#0100 to #0106, the "74 unit
// bug" fixed, no tag changes), RP-7, as its help pages (RockPatch_CE_Help)
// describe it. Every change of Alpha 6 stays but the keys CE renamed and
// the one it dropped; docs/LIBRARIES.md lists what each reproduces and how.
// Not game functions.

#include "core/basicstructures.h"

#include "runtime/vectorclass.h"

#include <cstdint>

class BuildingTypeClass;
class BulletClass;
class CCINIClass;
class INIClass;
class InfantryTypeClass;
class SuperWeaponTypeClass;
class WeaponTypeClass;

namespace Library {
namespace Alpha7 {

// True in series 7 and on, where CE's names replace the older ones
// (Important_Changes.htm, "Celebration Edition"): each reader asks Key
// for the name to read, `old` before CE and `renamed` from it on. Only the
// name in force is read (as 1.08's renames).
bool Renamed();
char const * Key(char const * old, char const * renamed);

// [UISettings] (Use_UISettings.htm; the rules', each no unless given):
// ShowMultiEngineerBox, HideCampaignButton, HideSelectCampaignsBtn.
// ShowTechLevelSlider is Alpha 5's slider's key, ShowThirdButton Alpha 3's
// campaign menu's, each read there in series 7.
void Read_General(CCINIClass * ini);

// The dialog template `source` (gamemd's or an earlier library's) with
// the keys' changes, nullptr when none: the skirmish menu's multi-engineer
// box (the multiplayer menus' 0x551, GUI:MultiEngineer), the single player
// menu's campaign button (0x688) and the campaign menu's list button
// (0x40E, modelled) hidden.
void const * Dialog_Template(int id, void const * source);

// The skirmish menu's box: checked as last kept (its dialog's start), and
// read into the game's MultiEngineer switch (gamemd: always off in a
// skirmish) when the game starts.
void Prepare_Engineer_Box(void * dialog);
void Apply_Engineer_Box(void * dialog, bool & multiEngineer);

// The box's state in RA2MD.INI [Skirmish] MultiEngineer= ("stored in
// RA2MD.INI"; the key's name modelled), as Alpha 5's TechLevel=.
void Read_Engineer_Box(INIClass * ini, char const * section);
void Write_Engineer_Box(INIClass * ini, char const * section);

// A weapon's Cursor= (Add_Custom_Cursor_for_Weapon.htm): a [MouseCursors]
// entry's name, or an executable's action name (its number then read as a
// cursor's: "you will see another image").
void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini);

// The cursor for `action` the selected objects' weapons give, -1 for
// gamemd's: for an attack (5 and 6) the first selected techno whose
// primary weapon has a Cursor= ("Currently only Primary weapon cursor is
// working"; "the most important cursor" of several, modelled as the
// first).
int Weapon_Cursor(int action);

// A superweapon's CE keys: Type=IonCannon (Using_the_new_IonCannon_SW.htm),
// a nuke clone's NukeDamage= (Adding_a_new_Nuke.htm).
void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini);

// A Type=IonCannon superweapon: fired, the ion cannon's blast at the cell
// ("The Ion Cannon works like the same trigger action", IonBlastAtWP).
bool Is_Ion_Cannon(SuperWeaponTypeClass const * type);

// NukeDamage= ("NukeDamage is a AtomDamage from CombatDamage section"):
// the rules' AtomDamage put in while a nuke clone's payload strikes
// (`in`), put back after.
void Swap_Atom_Damage(BulletClass const * bullet, bool in);

// [MenuColors] past the eight (Customizing_the_Dropdown_Colors.htm, "Since
// RPCE, you can add to dropdown list up to 16 color"; the rules'): 9 the
// observer's colour (GDlgSupp::ColorValues[8]) when given, 10 to 16 the
// players' colours 9 to 15, as many as are given in a row. An ini without
// the section keeps them. Not read with Beta 2 (NPatch SE: "MenuColors
// system was deprecated").
void Read_Menu_Colors(CCINIClass * ini);
// Beta 2's drop-down colours put in as [MenuColors] 9 to 16 are
// (Clear_Extra_Colors first): 9 the observer's, 10 to 16 the colours 9 to
// 15, as many as are put in a row from 10.
void Clear_Extra_Colors();
void Put_Menu_Color(int entry, int value);
bool Extended();
int Extra_Colors();

// GDlgSupp's colour choices with the extra colours (the dialogs' combos):
// their choices made with InitColorChoices, their names the help's
// STT:PlayerColor9 to STT:PlayerColorF, offered after the eight, held by a
// row as those. Each answers gamemd's when no colour past the eight was
// read (`name`, `found`, false).
void Init_Color_Choices();
WideChar const * Color_Name(int color, WideChar const * name);
bool Color_Taken(int color, bool * taken);
int Row_Color_Choice(int row, int found);
std::intptr_t Fill_Extra_Colors(void * combo, int row, void const * swatch, std::intptr_t selected);
bool Select_Color(void * dialog, int id, int color, int row);
bool Take_Selected_Color(void * dialog, int id, int row);
bool Extra_Color_Value(int color, int * value);

// The help's remap table: colour n's scheme the second of its [Colors]
// entry (MP00 01 .. MP07 07 as gamemd's table, MP08 00 the observer's and
// random's, MP09 02 .. MP15 16); false (gamemd's) before series 7, past
// 15, or when [Colors] is too short for the entry. With Beta 2's
// drop-down colours, a colour's MPC entry's scheme (Beta2::Drop_Down_Scheme).
bool Color_Scheme(int color, int * scheme);

// The fourth side's and the Soviet AI's [General] keys (Misc.htm,
// Adding_a_new_Side.htm; read with the rules' [General], a later read
// without a key keeps it):
// - SovietAdvancedPower= the Soviet AI's "source of greater power
//   supply": the rules' NodAdvancedPower in its place (`plant`), gamemd's
//   test whether the AI can build it kept; series 7 only (1.10: "no longer
//   supported");
// - FourthDisguise= side 3's spies' disguise (null: gamemd's, the third
//   side's);
// - FthParaDropInf=, FthParaDropNum= side 3's paradrop (false: gamemd's,
//   the Soviets'), into `kinds` and `numbers` (nothing when the lists'
//   lengths differ, as the Allies' and Yuri's; a name of no infantry left
//   out with its number).
void Read_Side_Keys(INIClass * ini);
BuildingTypeClass * Advanced_Power(BuildingTypeClass * plant);
InfantryTypeClass * Fourth_Disguise(int side);
bool Fourth_Para_Drop(int side, DynamicVectorClass<InfantryTypeClass *> & kinds, DynamicVectorClass<int> & numbers);

// evamd.ini Fourth= (Adding_a_new_Side.htm, "Since RPCE, you can add a
// fourth EVA"): side 3's (EVA index 3's) file for the line; in series 7
// side 3 hears it, or nothing when the line has none ("you will not been
// listen any EVA voices in game at all"); null before (gamemd's, Yuri's).
// Kept by the line's name whatever the series. Beta 3's SideName= is read
// with it; with Beta 3 sides 3 to 5 (EVA index `side`) hear Beta3::Side_Eva
// and Fourth= is no longer asked.
void Read_Eva(char const * line, INIClass * ini);
char const * Fourth_Eva(char const * line, int side);

// The modder tools (ExtendedCommandLineSwitches.htm, Use_MapSnap.htm):
// - -OUTMISSINGSTRS on the command line (any letter case, Start_Tools at
//   start-up): misstrout.txt in the game's directory, a line for every
//   string label the game asks for and the tables lack ("Each string can
//   be repeated many times"; Note_Missing, StringTable::LoadString);
// - the MapSnapshot keyboard command (keyboardmd.ini MapSnapshot=, "Map
//   snapshot" in the options' Interface category; Add_Commands, with
//   Game::Init_Commands' before the keys are read): the map written as the
//   first free SNAP0001.MAP to SNAP9999.MAP (Snapshot_Name, `exists`
//   null for the game directory's files) by gamemd's
//   ScenarioClass::Write_Scenario_INI, a campaign's as a mission's, a
//   multiplayer game's as a multiplayer map (modelled).
void Start_Tools(int argc, char const * const * argv);
void Note_Missing(char const * label);
void Add_Commands();
bool Snapshot_Name(char * name, bool (*exists)(char const *));
void Take_Snapshot();

// The added string tables (New_string_tables.htm): after the game's
// table is loaded (StringTable::LoadFile), stringtable00.csf to
// stringtable99.csf, each that exists, then the game directory's
// strtbl*.csf by name (their order modelled), each read as gamemd reads
// its own (StringTable::ReadFile) and merged: a label the table has takes
// the file's value and extra value, a label it lacks is added.
void Load_Extra_Tables();

// ROCKPATCH.MIX (Important_Changes.htm, "All Rock Patch data are stored
// now in ROCKPATCH.MIX"): opened as an expansion archive is
// (MixFileClass::Bootstrap, after the EXPANDMD archives) when it exists.
// CE refuses to run without it; here it is not required. With Beta 1,
// NPATCH.MIX instead (Beta1::MixName).
void Load_Rockpatch_Mix();

// Forgets the keys read (Library::Clear).
void Reset();
void Reset_UI();
void Reset_Cursors();
void Reset_Supers();
void Reset_Colors();
void Reset_Side();
void Reset_Tools();

} // namespace Alpha7
} // namespace Library
