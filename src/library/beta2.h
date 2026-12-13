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
class CCINIClass;
class INIClass;
class InfantryClass;
class InfantryTypeClass;
class TechnoTypeClass;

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

// Forgets the keys read (Library::Clear).
void Reset();

} // namespace Beta2
} // namespace Library
