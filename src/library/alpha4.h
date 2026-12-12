#pragma once

// Not a game function: library Alpha 4, RockPatch 1.07 to 1.07b (series
// RP-4; docs/LIBRARIES.md), what the series added to Alpha 3's changes
// (src/library/alpha3.h, which it kept but for [SpecialColors]). Written
// from RockPatch's own 1.07 help pages (feat.htm lists the version of each
// change).

class HouseClass;
class INIClass;
class SuperClass;
class SuperWeaponTypeClass;

namespace Library {
namespace Alpha4 {

// The superweapon keys of 1.07, read at the end of
// SuperWeaponTypeClass::LoadFromINI and kept by the type's ID:
//
// - Type=Money (any case; moneysw.htm): a clone that gives its owner
//   Money= credits ("default is none": 0) when fired. Its Type= is not
//   gamemd's, so the type's kind stays none (-1), as Alpha 1's to 3's
//   clones.
// - Type=SpySat (any case; feat.htm, "a new RA1-like superweapon that
//   reveals the map"): a clone that uncovers the whole map for its owner
//   when fired, as gamemd's spy satellite uplink does when it comes
//   online (MapClass::Reveal), without its sound. Modelled: the help
//   names no sound or line.
// - AutoFire=yes (any superweapon; tags_swtypes.htm, "only senseful with
//   non-target SWs like Money or SpySat"): the weapon fires itself once
//   charged (Auto_Fire). Modelled: at the owner's base centre
//   (HouseClass::GetBaseCenter), through HouseClass::Fire_SW as the AI
//   fires, so every house's copy of the game fires it on the same frame.
//
// Another Type= (gamemd's kinds or another library's) on a later read
// ends the clone; a key not given keeps its value.
void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini);

// Whether a superweapon is a 1.07 clone (series 4 or later), and which.
bool Is_Clone(SuperWeaponTypeClass const * type);
bool Is_Money_Clone(SuperWeaponTypeClass const * type);
bool Is_Spy_Sat_Clone(SuperWeaponTypeClass const * type);
// A Money clone's Money=, 0 for another type.
int Money(SuperWeaponTypeClass const * type);
// Whether a superweapon has AutoFire=yes (series 4 or later).
bool Auto_Fires(SuperWeaponTypeClass const * type);

// For each of a house's superweapons every frame, after its charge is
// advanced (HouseClass::AI): an AutoFire weapon that is present, ready and
// not on hold is fired (HouseClass::Fire_SW, its index in the house's
// list) at the base centre. Answers whether it fired.
bool Auto_Fire(HouseClass * house, SuperClass * super);

// Forgets the keys (Library::Clear).
void Reset();

} // namespace Alpha4
} // namespace Library
