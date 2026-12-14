#pragma once

// Not game functions: library Gamma 12, Ares 3.0 and 3.0p1 (series A12;
// docs/LIBRARIES.md, "Gamma 12"; the survey
// re/survey/ares-3.0-3.0p1-changes.md). Gamma 12 carries Gamma 11 to 1:
// what 3.0 and 3.0p1 changed asks for the series here (In_Series:
// Library::Gamma_Series() >= 12). Sources src/library/gamma12*.cpp.

#include "runtime/structures.h"

class BuildingClass;
class HouseClass;
class INIClass;
class ObjectClass;
class TechnoClass;
class TechnoTypeClass;
class TerrainClass;
class WarheadTypeClass;
enum class DamageState : int;

namespace Library {
namespace Gamma12 {

bool In_Series();

// Warheads (gamma12warheads.cpp; new/warheads/culling, diesound,
// relativedamage):
// - Culling.RookieBelowHealth=, .VeteranBelowHealth= (0), .EliteBelowHealth=
//   (-1): the line a victim must be below, by the firer's rank (a firer
//   that is no techno is a rookie): 1 to 100 a percentage of Strength
//   (strictly below), 0 the red, -1 the yellow or red, -2 any health.
//   Culling.Chance= (100) sets the three ranks' chances,
//   Culling.RookieChance=, .VeteranChance=, .EliteChance= one each (given
//   after Culling.Chance, they win); a chance of 100 or more draws no
//   random number. Culls answers both for gamemd's Culling=yes parasite
//   (ParasiteClass's bite, in place of its red, or yellow for an elite
//   owner) and for any other hit: Cull (TechnoClass::ReceiveDamage after
//   ObjectClass's) finishes a vehicle, soldier or aircraft a Culling=yes
//   warhead hurt (Unchanged, NowYellow or NowRed) and left below the line,
//   the rest of its health dealt without defences on the attacker's
//   account; not a building, and not the victim of the parasite inside it
//   (the parasite decides). The answer is the damage state to go on with.
// - DieSound.Override=, VoiceDie.Override= (soundmd entries; <none> or an
//   unknown name: silence): Die_Override for TechnoClass::ReceiveDamage's
//   death, the sound in place of a type's own DieSound= (VoiceDie=); a type
//   with none plays none. NoOverride: not given.
// - RelativeDamage.Terrain= (0, -100 to 100; Gamma 10's reader):
//   Relative_Terrain for TerrainClass::ReceiveDamage, after the Wood= and
//   Immune= test, a share of the tree's Strength (positive) or health
//   (negative); true when the share is 0 (no damage).
int const NoOverride = -2;
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
bool Culls(TechnoClass const * victim, WarheadTypeClass const * warhead, ObjectClass const * firer);
DamageState Cull(TechnoClass * victim, int * damage, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool preventPassengerEscape, HouseClass * attackingHouse, DamageState result);
int Die_Override(WarheadTypeClass const * warhead, bool voice);
bool Relative_Terrain(TerrainClass const * terrain, WarheadTypeClass const * warhead, int * damage);
void Reset_Warheads();

// Buildings (gamma12buildings.cpp):
// - SpyEffect.RevealProduction= (3.0p1, new/spyeffects): Production_Shown,
//   for BuildingClass::DrawInfoTipAndSpiedSelection, is true while the
//   player sees the selected building's production (the spied mask and a
//   product); the power and money tip is not drawn then.
// - EVA.Lost= on structures (3.0, new/losteva): Structure_Lost, for
//   BuildingClass::Destroyed (the player's building, a killer), says the
//   given line; none by default, nor for DontScore=yes, Insignificant=yes
//   or Spawned=yes types.
bool Production_Shown(BuildingClass const * building, HouseClass const * player);
void Structure_Lost(BuildingClass const * building);

// Units (gamma12techno.cpp):
// - [InfantryOrVehicle] ClonedAs= (3.0, new/cloning): Clone_Type, for
//   Gamma 2's cloning, the type a clone of `type` is made as: the
//   InfantryType (for infantry) or VehicleType (for a vehicle) named, else
//   `type` itself (none, an unknown name or one of the other kind).
// - Operator= (3.0, new/operator; Gamma 1's reader takes the list in this
//   series: InfantryTypes, VehicleTypes and _ANY_, any passenger for
//   _ANY_): Unoperated, for TechnoClass::UpdateCloak, keeps a techno
//   that needs an operator and has none from cloaking itself (a cloak
//   generator's field still cloaks it).
// - [InfantryType] IsDesolator= (3.0, new/desolator): the deployed ground
//   fire InfantryClass::Guard_Deployer gives an ImmuneToRadiation=yes
//   soldier (by its cell's radiation and its secondary weapon's RadLevel)
//   follows Gamma 1's Is_Desolator (the key, else gamemd's [DESO] name)
//   in place of ImmuneToRadiation=.
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
TechnoTypeClass * Clone_Type(TechnoTypeClass * type);
bool Unoperated(TechnoClass const * techno);
void Reset_Technos();

// Forgets the series' state.
void Reset();

} // namespace Gamma12
} // namespace Library
