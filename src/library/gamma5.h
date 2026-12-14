#pragma once
// Not game functions: library Gamma 5, Ares 0.5 (2013-12-21), from the
// release's documentation diffed against 0.4's (docs/LIBRARIES.md,
// "Gamma 5"). Gamma 5 carries Gamma 4 to 1: `Gamma4::In_Series()` and the
// earlier ones hold for it, and what 0.5 changed asks for the series here.

#include <vector>

class BuildingTypeClass;
class BulletClass;
class CCINIClass;
class FootClass;
class InfantryClass;
class InfantryTypeClass;
class RulesClass;
class WarheadTypeClass;

namespace Library {
namespace Gamma5 {

// Whether a Gamma series of 5 or later is chosen.
bool In_Series();

// "C4 Veteran Ability" (Type 2): gamemd's soldier that reaches the
// building it was sent to sabotage plants its charge only for a C4=yes
// type, though Mission_Attack sends one whose veteran or elite abilities
// give C4 as well; in the series that one plants it too.
bool C4_Ability(InfantryClass const * infantry);

// Hover units no longer rock under a ripple (the ion cannon's, Gamma 1's
// Ripple.Radius=): true for a unit of a SpeedType=Hover type in the series
// (IonBlastClass::Update skips its tilt). Source: the LP blueprints, no
// page; modelled by the speed type.
bool Ripple_Spares(FootClass const & unit);

// Ivan bombs as shrapnel (new/weapons, 0.5: "supports shrapnel weapons, as
// long as they have a CellSpread of 0.5 or more"): read as a bomb
// projectile that detonates on a cell (a shrapnel fragment's target)
// planting its bomb on the first unit or building in that cell without
// one, when the warhead's CellSpread is 0.5 or more (BulletClass::Detonate,
// before gamemd's plant on a techno target). Modelled.
void Plant_In_Cell(BulletClass * bullet, WarheadTypeClass const * warhead);

// The nine keys whose default 0.5 made their global's last read value
// (migration, "From Ares 0.4 and below"): [Side] DefaultDisguise=, Crew=,
// SurvivorDivisor=, AI.BaseDefenses=, AI.BaseDefenseCounts= and [Weapon]
// IvanBomb.Warhead=, .Damage=, .Delay=, .FlickerRate=. Rules_Read, at the
// end of RulesClass::Read_File, keeps the globals the rules INI's read
// leaves (rulesmd.ini's); in series 1 to 4 a side or weapon without the
// key takes those, in series 5 the live global (after the game mode and the
// map) as gamemd's callers read it. gamma5defaults.cpp.
void Rules_Read(RulesClass const * rules, CCINIClass const * ini);
// Whether rulesmd.ini's values are the defaults: series 1 to 4 after the
// rules INI was read.
bool First_Read_Defaults();
// By gamemd's side order (Allied, Soviet, else Third; GetCrew's Technician
// past the third, no divisor or counts there); none (nullptr, false) when
// the defaults are the live globals: the callers read those.
InfantryTypeClass * First_Disguise(int side);
InfantryTypeClass * First_Crew(int side);
bool First_Divisor(int side, int * divisor);
std::vector<BuildingTypeClass *> const * First_Defenses(int side);
std::vector<int> const * First_Counts(int side);
// The Ivan bomb's: rulesmd.ini's in series 1 to 4, else the live value
// given (the delay: -1, gamemd's Plant set the live one).
WarheadTypeClass * Ivan_Warhead(WarheadTypeClass * live);
int Ivan_Damage(int live);
int Ivan_Delay();
int Ivan_Flicker(int live);
void Reset_Defaults();

// Forgets the series' state.
void Reset();

} // namespace Gamma5
} // namespace Library
