#pragma once

// Library Alpha 7: RockPatch CE ("Celebration Edition", internally 1.09,
// builds #0030 to #0055) and its CE74 branch (#0100 to #0106, the "74 unit
// bug" fixed, no tag changes), RP-7, as its help pages (RockPatch_CE_Help)
// describe it. Every change of Alpha 6 stays but the keys CE renamed and
// the one it dropped; docs/LIBRARIES.md lists what each reproduces and how.
// Not game functions.

class BulletClass;
class CCINIClass;
class INIClass;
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

// Forgets the keys read (Library::Clear).
void Reset();
void Reset_UI();
void Reset_Cursors();
void Reset_Supers();

} // namespace Alpha7
} // namespace Library
