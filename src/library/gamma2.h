#pragma once

// Not game functions: library Gamma 2, Ares 0.2 to 0.2p2 (docs/LIBRARIES.md,
// "Gamma 2"), from the releases' documentation. Gamma 2 carries Gamma 1
// (Gamma1::In_Series() holds with it); what 0.2 changed in 0.1's features
// asks for the series there (Library::Gamma_Series() >= 2).

class HouseClass;
class TeamTypeClass;
class TechnoClass;
class TechnoTypeClass;

namespace Library {
namespace Gamma2 {

// Whether Gamma 2 is chosen (Library::Gamma_Series() >= 2).
bool In_Series();

// "Animated Super Weapon Cursor" (Type 1): the paradrop's (47), the
// Chronosphere's (58) and the Iron Curtain's (57) cursors play all their
// frames, at the interval of gamemd's own animated superweapon cursors
// (4; modelled, the page gives none): gamma2cursor.h's Cursor_Data.

// "Chronoshift Will Sink Jumpjet Units" (Type 1): true in the series for
// a jumpjet type (its locomotor the jumpjet's, or JumpJet=yes) with
// SpeedType=Hover (3): the teleport locomotor sinks it on water (gamemd
// floats every Hover type).
bool Jumpjet_Sinks(TechnoTypeClass const * type);

// "Firing Voices and Veterancy" (Type 1): an elite's attack voice for a
// weapon slot (TechnoClass's attack response): with no elite voice for
// the slot (-1) the rookie's for it, `rookie` (gamemd goes straight to
// VoiceAttack); without the series `elite` as it is.
int Elite_Attack_Voice(int elite, int rookie);

// "Mind-Controlled Buildings Stopped Working When Freed" (Type 1): a
// freed building (CaptureManagerClass::FreeUnit, after the fate gamemd
// decides) goes on guard; a building cannot hunt, gamemd's mission for a
// freed object.
void Free_Building(TechnoClass * unit);

// "Hijackers are reimbursed when a unit is grinded" (Type 2): the refund
// of the hijacker inside `unit` (its HijackerInfantryType's, for the
// unit's house), which UnitClass's grinding pays with the vehicle's; 0
// for none or without the series.
int Hijacker_Refund(TechnoClass const * unit);

// "Mind-Controlled Slaves" (Type 2): a slave master changing hands
// (TechnoClass::SetOwningHouse: captured, mind-controlled or freed) takes
// its slaves along: each that exists is given `house` too (gamemd left
// them with the old owner).
void Slaves_Follow(TechnoClass * master, HouseClass * house);

// "Negatively Damaging Weapons With AnimList" (Type 2): the AnimList entry
// MapClass's pick by damage reads, `index` (damage over 25): below 0 (a
// damage of -25 or less, gamemd reading before the list) the first, as
// -24 to -1 give in gamemd. Modelled: the page does not say which plays.
// Without the series `index` as it is.
int Anim_List_Index(int index);

// "Reinforcements and Multiplayer Map Triggers" (Type 2): true in the
// series when `type`'s teams have no house (a Player@X slot nobody
// plays): the actions Reinforcement, Reinforcement at Waypoint and
// Reinforcement by Chrono make no team (gamemd crashed).
bool No_Team_House(TeamTypeClass const * type);

// "Remappable Walls" (Type 2): the colour scheme a Wall=yes overlay is
// drawn in (CellClass::DrawOverlay): the scheme of the house the cell's
// WallOwnerIndex names, else `current` (gamemd: the player's always).
int Wall_Scheme(int owner, int current);

// "Summoned Airstrikes No Longer Dependent On SovParaDropInf" (Type 2):
// true in the series when that list is empty (`count` 0): the airstrike
// (AirstrikeClass::Launch) passes no passenger type (-1) instead of
// reading the list's first entry; it carries none anyway.
bool Airstrike_Without_Paradrop(int count);

// Gamma 2's state back to none (Library::Clear).
void Reset();

} // namespace Gamma2
} // namespace Library
