#pragma once

// Not game functions: library Gamma 3, Ares 0.3 (docs/LIBRARIES.md,
// "Gamma 3"), from the release's documentation. Gamma 3 carries Gamma 2
// and Gamma 1 (Gamma2::In_Series() and Gamma1::In_Series() hold with it);
// what 0.3 changed asks for the series there (Library::Gamma_Series() >=
// 3).

class BuildingClass;
class INIClass;
class InfantryClass;
class InfantryTypeClass;
class SuperWeaponTypeClass;
class TechnoTypeClass;
class UnitClass;

namespace Library {
namespace Gamma3 {

// Whether Gamma 3 is chosen (Library::Gamma_Series() >= 3).
bool In_Series();

// "Chrono-Transport Deploy Inconsistency" (Type 2): true in the series
// while `unit` phases in after a teleport (TechnoClass::IsWarpingIn): its
// self-deploy action, the mouse's, is refused (the no-deploy cursor) as
// the keyboard's deploy is.
bool Deploy_Refused(UnitClass const * unit);

// "Passengers and TurretCount" (Type 2): whether a deploying transport
// keeps its last passenger aboard: gamemd's `keep` (a type with
// TurretCount above 0), in the series only for a Gunner=yes type.
bool Keeps_Last_Passenger(UnitClass const * unit, bool keep);

// "Crew with Engineer=yes could freeze the game" (Type 2): a sold
// building's next crew member once an engineer is out. True in the series
// with `*type` drawn: up to Crew_Draws draws of `building`'s crew
// (GetCrew) for one that is not an engineer (or none); when every draw is
// an engineer, none (nobody for that place; modelled). False outside it
// (gamemd draws until one comes, forever when every crew type is an
// engineer).
int const Crew_Draws = 32;
bool Draw_Crew(BuildingClass const * building, InfantryTypeClass ** type);

// "Crash with undefined Engineer, Technician and Crew" (Type 2): true in
// the series for a survivor not made (`soldier` null): a destroyed
// building's survivor print, which reads the soldier's type (a fault in
// gamemd), is skipped.
bool Survivor_Print_Skipped(InfantryClass const * soldier);

// "Radiation Color and Snow Theater" (Type 2): true in the series: the
// snow theater keeps RadColor's red and blue (gamemd forces -128 there).
bool Snow_Keeps_Rad_Color();

// [TechnoType] Gattling.Cycle= (boolean, default no; read by
// Read_Techno_Type, Library's reader; a later read without the key keeps
// it).
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);

// Whether `type` cycles its gattling stages: in the series, IsGattling=yes
// and Gattling.Cycle=yes. TechnoClass::GattlingRateUp then goes back to
// stage 0 (value 0) at the shot after the value reached the last stage's
// threshold, the target kept (gamemd holds the last stage).
bool Gattling_Cycles(TechnoTypeClass const * type);

// Type=UnitDelivery's wait from the launch to the delivery: in the series
// the weapon's SW.Deferment= (Gamma2::Deferment), `fallback` (Gamma 1's
// 20) when not given; `fallback` outside it.
int Delivery_Frames(SuperWeaponTypeClass const * type, int fallback);

// Cursor.MiniFrame=-1: true in the series when the superweapon type at
// `index` (DisplayClass's aimed weapon, -1 for none) has that key as -1:
// the radar does not aim it (its plain cursor, no order; a click moves
// the view). Modelled: the plain cursor and the units' order.
bool Radar_Aim_Refused(int index);

// Forgets the series' state.
void Reset();

} // namespace Gamma3
} // namespace Library
