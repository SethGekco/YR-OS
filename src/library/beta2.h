#pragma once

// Library Beta 2: NPatch Special Edition (NP-2, builds #0020 to #0022,
// 2007-09 to 2008-01; "internal version 1.05"), as its help
// (NP_SE_MDK_1/NPatch_chm, the MDK's Update 1) describes it. SE kept every
// change of NPatch 1.00 (Beta 1, whose In_Series is true with it) but the
// [MenuColors] system ("MenuColors system was deprecated. You should use
// a new system instead."); docs/LIBRARIES.md lists what each reproduces
// and how. Not game functions.

class AircraftClass;
class BuildingClass;
class TechnoClass;
class CCINIClass;
class INIClass;
class INIClass;
class InfantryClass;
class InfantryTypeClass;
class TechnoTypeClass;
class WaveClass;
class WeaponTypeClass;

namespace Library {
namespace Beta2 {

// True in NPatch's series 2 and on (Beta 3 to Beta 6 have SE's changes).
bool In_Series();

// Its own [UISettings] UseDropDownColors (Use_UISettings.htm,
// Customizing_the_Dropdown_Colors.htm), read with the rules' [General] (a
// later read without it keeps it). With the drop-down colours on, the
// colours are put in (Drop_Down_Colors).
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

// The new main menu (NewMenus.htm; beta2menu.cpp). [UISettings]
// UseNewMainMenu ("Default value of this tag is "yes""), read from the
// rules file as the menu opens (Read_Main_Menu_Key; the menu opens before
// any game reads the rules' sections): on, the main menu is MainMenu.ini's
// [MainMenu] ("can be placed in YR directory or in the MIX file"), run by
// gamemd's own graphic menu (GraphicMenu, its WDT theater choice screens'
// engine: "This file have the same format as NewMenu.ini"), and the
// chosen item's ID is the menu's answer: gamemd's own answer codes (1 the
// single player menu .. 15 the credits) are the help's IDs. Fit_Main_Menu
// puts the help's ways into the INI first: no Background is Title
// ("default Title.PCX"), and a shortcut's "ctrl+", "alt+" and "shift+"
// ("ctrl+v for example") are gamemd's reader's "ctrl-", "alt-", "shift-";
// false without a [MainMenu]. Run_Main_Menu: the ID chosen, or -1 for
// gamemd's menu (another series, off, no file or section).
void Read_Main_Menu_Key(CCINIClass * rules);
bool Use_New_Main_Menu();
bool Fit_Main_Menu(INIClass & ini);
int Run_Main_Menu();
void Reset_Main_Menu();

// CrewType= (Pilot_from_destroyed_aircraft.htm; beta2crew.cpp), read
// from any techno type's section (a later read without it keeps it): the
// type's crew whatever the owner's side ("It will override default
// settings in [General] section (AlliedCrew=, SovietCrew= and
// ThirdCrew=)"), as TechnoClass::GetCrew picks the side's (its chance of
// the Technician, and a construction yard's of the Engineer, kept). A
// name not in [InfantryTypes] gives none. Null outside the series or
// not given.
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
InfantryTypeClass * Crew_Type(TechnoTypeClass const * type);

// "Crewed=yes now works on aircraft units! The crew from aircraft unit
// dropped with parachute if possible" (AircraftClass::ReceiveDamage, the
// aircraft destroyed): one of its crew (TechnoClass::GetCrew), down by
// parachute from where the aircraft was (ObjectClass::SpawnParachuted:
// none where the soldier cannot stand, "if plane will be destroyed above
// building, you will have no crew"), guarding for a human's house,
// hunting for another. Modelled on a vehicle's crew leaving its wreck:
// a type with passengers, or a death that keeps them in, gives none, and
// the rules' CrewEscape is the chance. Null outside the series.
InfantryClass * Aircraft_Crew(AircraftClass * aircraft, bool preventPassengerEscape);
void Reset_Crews();

// Toggle power (TogglePower.htm; beta2power.cpp). gamemd keeps the
// power toggle of its forerunner whole (DisplayClass::SetTogglePowerMode,
// building TogglePower=, the PowerOn and PowerOff events, the action and
// its cursor) but nothing turns its mode on. With [UISettings]
// UseTogglePower=yes in the rules file itself ("only valid in primary
// rules file", read as the commands are made: Add_Commands, with
// Game::Init_Commands' before the keys are read) the "Toggle power"
// command (keyboardmd.ini TogglePower=, the Interface category) turns
// the mode on and off; NoRepairButToggle=yes (with it) makes the
// sidebar's repair button do so in place of the repair mode (its image
// and the repair key unchanged). A building that is off (HasPower false,
// one that can be: Drain= above 0 or Powered=yes) shows POWEROFF.SHP
// over it in the mouse's palette, as the wrench over one being repaired
// (Shows_Power_Off; TechnoClass::DrawExtras).
void Add_Commands();
bool Use_Toggle_Power();
bool Repair_Button_Toggles();
bool Shows_Power_Off(BuildingClass const * building);
void Reset_Power();

// Custom beams (Custom_beams.htm, BVG.htm; beta2beam.cpp): weapon
// IsBeam=yes with BeamValue= (a later read without a key keeps it). The
// beam is gamemd's sonic wave ("like magnetron and sonic beams"; the
// weapon is made IsSonic=yes, so it is fired, aimed and drawn as one),
// its ripple shading the picture behind it by BeamValue's bits, as the
// help's generator makes them: 0x01 red changed, 0x02 raised (else
// lowered); 0x04 and 0x08 green; 0x10 and 0x20 blue ("one color from 27
// available colors"; gamemd's sonic wave is 60, green and blue raised);
// 0x40 "Damage objects on all beam length" (the wave's own damage to the
// cells it crosses; without it only the weapon's shot). The wave's beam
// is its firer's first weapon's, as gamemd's wave takes its damage from
// that weapon. Beam_Value: -1 for none (outside the series, not a beam).
void Read_Weapon_Type(WeaponTypeClass * weapon, INIClass * ini);
int Beam_Value_Of(WeaponTypeClass const * weapon);
int Beam_Value(WaveClass const * wave);
bool Beam_Damages_Along(WaveClass const * wave);
// One channel (0 red, 1 green, 2 blue) of a pixel the ripple of size
// `raise` (WaveClass::RadiusTable) shades, as gamemd's sonic ripple
// raises green and blue by color * raise / 256 (cut to 255; lowered, cut
// at 0); kept when the beam leaves the channel alone.
int Beam_Channel(int value, int channel, int color, int raise);
// The beam whose ripple is being drawn (WaveClass::DrawSonic), for
// WaveClass::ShadeBeamPixel.
void Drawing_Beam(int value);
int Drawn_Beam();
void Reset_Beams();

// New factories (Using_a_new_factory_type.htm; beta2bay.cpp), read from
// any techno type's section (a later read without a key keeps it):
// ChronoBay=, DropPodBay=, ParaDropBay= with ParaDropPlane= (an aircraft
// type; another name gives none) and WholeBib= (read; what it changes the
// help does not say). A building with one and no WeaponsFactory=yes lets
// its vehicles and infantry out its own way (BuildingClass::KickOutUnit,
// Kick_Out_Bay: -1 for gamemd's way): the chrono bay's appear where
// gamemd puts a war factory's (ExitCoord=) with the rules' WarpIn and
// ChronoInSound, then go to the exit cell; the drop pod bay's come down by
// gamemd's drop pod onto the exit cell; the paradrop bay's are flown in
// aboard a ParaDropPlane= plane as gamemd's paradrop and dropped near the
// building. Bay_Kind: 1 chrono, 2 drop pod, 3 paradrop (with a plane), 0
// none.
void Read_Bay_Keys(TechnoTypeClass const * type, INIClass * ini);
int Bay_Kind(TechnoTypeClass const * type, int * plane);
int Kick_Out_Bay(BuildingClass * building, TechnoClass * techno);
void Reset_Bays();

// Forgets the keys read (Library::Clear).
void Reset();

} // namespace Beta2
} // namespace Library
