#pragma once

// Not game functions: library Gamma 4, Ares 0.4 (docs/LIBRARIES.md,
// "Gamma 4"), from the release's documentation. Gamma 4 carries Gamma 3,
// 2 and 1 (their In_Series() hold with it); what 0.4 changed asks for the
// series there (Library::Gamma_Series() >= 4).

class BuildingClass;
class CCINIClass;
class HouseClass;
class InfantryClass;
class ObjectClass;
class SuperClass;
class TechnoClass;

namespace Library {
namespace Gamma4 {

// Whether Gamma 4 is chosen (Library::Gamma_Series() >= 4).
bool In_Series();

// "Chaos Gas and the Stop Command" (Type 1): in the series a berserk
// techno (Psychedelic= warheads) ignores the player's stop (the Idle
// event, EventClass::Execute).
bool Stop_Refused(TechnoClass const * techno);

// "Aborting the Chronoshift" (Type 1): the chronosphere's first click
// leaves it not ready with its timer run out, so it is ready again the
// next frame and its ready line is said (only the warp's launch silences
// it, so a cancelled warp let it be heard). Note_Chrono_Aimed (the player's
// first click, in the series) marks the weapon; Chrono_Ready_Quiet
// (SuperClass::HasChargeProgressed, when it is ready again) answers
// whether the line and the ready message are left out, and forgets the
// mark.
void Note_Chrono_Aimed(SuperClass const * super);
bool Chrono_Ready_Quiet(SuperClass const * super);

// "Pip Distortion Bug" (Type 1) and Pips (0.4): CCINIClass::ReadPip in
// the series. gamemd reads the default through the name table indexed by
// the default value (the wrong name, or past the table, for a section
// without the key); here a missing key keeps the default. A known name
// gives its value, else an integer is taken (a frame of pips.shp /
// pips2.shp, out of range not checked); neither is logged and the default
// kept (modelled: what Ares keeps then). False outside the series
// (gamemd's reader runs).
bool Read_Pip(CCINIClass * ini, char const * section, char const * key, int defaultValue, int & pip);

// "Robot Tank Sounds On Loading Screen" (Type 1): in the series a techno
// switched off while a scenario is cleared or read (ScenarioInit raised:
// the last game's robot control centres going) makes no DeactivateSound.
bool Deactivate_Quiet();

// "Spying on Allied Buildings" (Type 1): in the series a spy is not
// ordered into its own or an allied building (Spy_Refused, the
// infiltrator's Attack in InfantryClass::MouseOverObject), does not enter
// one (Infiltration_Refused, as it walks in: it comes out) and gives no
// effect there (BuildingClass::Infiltrate).
bool Spy_Refused(InfantryClass const * spy, ObjectClass const * object);
bool Infiltration_Refused(BuildingClass const * building, HouseClass const * spyHouse);

// Forgets the series' state.
void Reset();

} // namespace Gamma4
} // namespace Library
