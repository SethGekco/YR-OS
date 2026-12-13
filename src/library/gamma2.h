#pragma once

// Not game functions: library Gamma 2, Ares 0.2 to 0.2p2 (docs/LIBRARIES.md,
// "Gamma 2"), from the releases' documentation. Gamma 2 carries Gamma 1
// (Gamma1::In_Series() holds with it); what 0.2 changed in 0.1's features
// asks for the series there (Library::Gamma_Series() >= 2).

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

// Gamma 2's state back to none (Library::Clear).
void Reset();

} // namespace Gamma2
} // namespace Library
