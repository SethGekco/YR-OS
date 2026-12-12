#pragma once

// Library Alpha 6: RockPatch 1.08 SE ("Second Edition", RP-6), as its
// help pages (RockPatch_1.08_Help, the rows marked 1.08 SE) describe it.
// Every change of Alpha 5 stays; docs/LIBRARIES.md lists what each
// reproduces and how. Not game functions.

class AircraftClass;
class INIClass;
class SuperWeaponTypeClass;
class TechnoClass;
class TechnoTypeClass;

namespace Library {
namespace Alpha6 {

// Important_Changes.htm: "DomActivateSound is deprecated. Use
// ActivateSound instead." True in series 6, where a Psychic Dominator
// clone's start sound is ActivateSound= and DomActivateSound= no longer
// counts (as 1.08's renamed keys).
bool Sound_Renamed();

// Psychic Dominator clones (Adding_a_new_Psychic_Dominator.htm, "New Tags
// (RP 1.08 SE)"): DomCaptureAll=yes captures ImmuneToPsionics units too,
// DomCaptureBuildings=yes buildings too. Note_Dominator takes the keys of
// the clone a run starts with (Alpha2::Start_Dominator; none for the
// original); Dominator_Catchable answers for a techno in the run's capture
// range, `catchable` being gamemd's answer: gamemd's unless the clone has
// either key. Modelled: a building on several cells in range is caught
// once; the other tests (the iron curtain, BalloonHover, the air) stay.
void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini);
void Note_Dominator(SuperWeaponTypeClass const * type);
bool Dominator_Catchable(TechnoClass * techno, bool catchable);

// Customizing_the_Dropdown_Colors.htm: since 1.08 SE "you must list all
// 8" [MenuColors] entries. Menu_Color_Default gives the colour an entry
// left out reads as: black in series 6 (modelled: the help says only that
// a single entry no longer changes a single colour), else `current`.
int Menu_Color_Default(int current);

// Using_AACombat_tag.htm: "allow you to set aircraft target to another
// flying unit" with AACombat=yes on the AircraftType, Fighter=yes and a
// projectile with AA=yes. Read_Techno_Type takes the key (aircraft types
// only); Air_To_Air is true for an aircraft of such a type in series 6
// with a weapon (primary or secondary, elite when elite) whose projectile
// is AA: AircraftClass::Update then keeps a target in the air that gamemd
// drops every frame. Gamemd's mouse already offers Attack over a flyer to
// such a weapon (TechnoClass::GetFireError passes AA projectiles).
// Modelled: the computer's own target picking is unchanged (the help
// speaks of the player's mouse only). Sources: alpha6air.cpp.
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
bool Air_To_Air(AircraftClass * aircraft);
void Reset_Air();

// Forgets the keys read (Library::Clear).
void Reset();

} // namespace Alpha6
} // namespace Library
