#pragma once
// Not game functions: library Gamma 5, Ares 0.5 (2013-12-21), from the
// release's documentation diffed against 0.4's (docs/LIBRARIES.md,
// "Gamma 5"). Gamma 5 carries Gamma 4 to 1: `Gamma4::In_Series()` and the
// earlier ones hold for it, and what 0.5 changed asks for the series here.

class BulletClass;
class FootClass;
class InfantryClass;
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

// Forgets the series' state.
void Reset();

} // namespace Gamma5
} // namespace Library
