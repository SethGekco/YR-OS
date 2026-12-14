#pragma once

// Not game functions: library Gamma 3, Ares 0.3 (docs/LIBRARIES.md,
// "Gamma 3"), from the release's documentation. Gamma 3 carries Gamma 2
// and Gamma 1 (Gamma2::In_Series() and Gamma1::In_Series() hold with it);
// what 0.3 changed asks for the series there (Library::Gamma_Series() >=
// 3).

#include "core/basicstructures.h"
#include "runtime/structures.h"

enum class AbstractType : int;
class AircraftTypeClass;
class BuildingClass;
class CCINIClass;
class HouseTypeClass;
class INIClass;
class InfantryClass;
class InfantryTypeClass;
class SuperWeaponTypeClass;
class Surface;
class TechnoTypeClass;
class UnitClass;
class WarheadTypeClass;
struct BuildType;
struct RocketStruct;
struct StripClass;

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
// Read_Techno_Type, Library's reader, with the missile keys; a later read
// without the key keeps it).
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

// The FPS counter (gamma3fps.cpp; "FPS Counter", a keyboard command in
// Gamma 1's table, AresFPSCounter):
// - Toggle_Fps: shows or hides it (the command's action).
// - Fps_Shown: in the series and shown.
// - Fps_Text: "FPS: <FPSCounter::CurrentFrameRate>  Average:
//   <TotalFramesElapsed / TotalTimeElapsed>" (0 before a second has
//   passed), cut to `size` characters with its terminator.
// - Draw_Fps (GScreenClass::Render, after the message list): while shown,
//   the text in white at the lower left of `surface` (the composite: the
//   battlefield's view), 2 pixels in.
// - Reset_Fps: hidden.
// Modelled: the words, the command's name and labels, the place.
void Toggle_Fps();
bool Fps_Shown();
void Fps_Text(WideChar * text, unsigned size);
void Draw_Fps(Surface * surface);
void Reset_Fps();

// The 0.3 INI reader ("If values cannot be parsed correctly, Ares puts a
// message to the debug log"): in the series, a debug-log line for an
// R,G,B key of the library's (Gamma 1's weapon colours, Gamma 2's UI and
// drop-down colours) whose value is not three numbers; the readers take
// no such value in any series (0.1 and 0.2's "inconsistent" partial
// value is not reproduced). Modelled: the line's words.
void Note_Bad_Triple(char const * section, char const * key, char const * value);

// Custom missiles (gamma3missile.cpp; new/custommissiles), [AircraftType]
// keys read by Read_Missile_Keys (from Read_Techno_Type; a later read
// without a key keeps it):
// - Missile.Custom= (default no) with Missile.PauseFrames=, TiltFrames=,
//   PitchInitial=, PitchFinal=, TurnRate=, RaiseRate= (truncated, as the
//   rules' rockets), Acceleration=, Altitude=, Damage=, EliteDamage=,
//   BodyLength=, LazyCurve= (each 0 or no: no fallback to [General]'s,
//   on the original types either) and Warhead=, EliteWarhead= (none).
//   Is_Custom_Missile: a missile of its own (the spawn manager launches
//   it as the rules' rockets, AircraftClass::IsOnFloor and IsInAir ask
//   its locomotor). Custom_Rocket (RocketLocomotionClass's rocket, the
//   spawn manager's take-off wait): its values, null for another.
//   Missile_Warhead (RocketLocomotionClass::Explode): its warhead (the
//   elite one for an elite spawner), null for another or none given
//   (gamemd's then: the DMisl's, as for any other rocket).
// - Missile.TakeOffAnim= (V3TAKOFF), Missile.TrailerAnim= (V3TRAIL) and
//   Missile.TrailerSeparation= (3) for any missile: Missile_Anim makes
//   the type's take-off or trailer animation (none: nothing) and answers
//   true when the key was given, false (gamemd's by name) otherwise;
//   Trailer_Separation the frames between trailers, `fallback` when not
//   given.
// Modelled: a custom missile tilts as the V3 and Dreadnought ones do (only
// the CMisl's type rises in place); the CMisl's launch smoke is its
// take-off animation.
void Read_Missile_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Is_Custom_Missile(AircraftTypeClass const * type);
RocketStruct const * Custom_Rocket(AircraftTypeClass const * type);
WarheadTypeClass * Missile_Warhead(AircraftTypeClass const * type, bool elite);
bool Missile_Anim(AircraftTypeClass const * type, bool takeOff, CoordStruct const & where, int loopDelay, int zAdjust);
int Trailer_Separation(AircraftTypeClass const * type, int fallback);
void Reset_Missiles();

// The observer's country pictures (gamma3observer.cpp; new/
// sidescountries): [Country] File.ObserverBackground= (.pcx or .shp,
// 121x96), File.ObserverFlag= (.pcx or .shp) and
// File.ObserverFlagAltPalette= (yes: the SHP flag with yrii.pal, the
// drawer gamemd gives Yuri's flag; no: observer.pal), read by
// Read_Observer_Keys (from Gamma 1's Read_Side_Faces; a later read
// without a key keeps it). Observer_File: the file named (lower case) for
// the background or the flag, null for none or outside the series.
// Draw_Observer_Piece (StripClass's observer row, in place of gamemd's
// background by side and flag by country index): the background at
// `where` or the flag (`where` is then the flag's place, 0x46 in), a PCX
// copied as Gamma 2's PCX cameos (magenta left out), an SHP's first frame
// drawn with its palette; false (gamemd's) for none, a file that cannot
// be read or another extension. Modelled: a file that cannot be read
// leaves gamemd's picture.
void Read_Observer_Keys(CCINIClass * ini);
char const * Observer_File(HouseTypeClass const * country, bool flag);
bool Observer_Alt_Palette(HouseTypeClass const * country);
bool Draw_Observer_Piece(HouseTypeClass const * country, bool flag, Point2D const & where);
void Reset_Observer();

// The Whiteboy fix (gamma3sidebar.cpp; bugfixes/type2/whiteboybug): in
// series 3 a sidebar tab lists any number of cameos. The strip's array
// holds the first 75 (gamemd's layout and save image), the rest are kept
// here by strip. Cameos_Unbounded: in the series. Cameo: slot `slot` of
// the list (made empty when new); Cameo_Read: the same, an empty slot past
// those kept. Slot: the slot's address in the series, `own` (gamemd's,
// read past the array for the slot past the 75th) outside it. Add_Cameo:
// StripClass::AddCameo through the list (false outside the series);
// Shift_Cameos_Up: Recalc's removal through the list (false outside);
// Flash_Bound: how far a flash looks (75, or the count past it);
// Flash_Cameo: StripClass::Flash_Cameo through the list (false outside);
// Clear_Extra_Cameos: StripClass::Init_Clear's. Cameos_After_Load
// (ScenarioClass::Post_Load_Game): a save holds a tab's first 75, so the
// count is cut there and the rest are listed again without the speech
// (what the player's factory buildings offer, the present superweapons),
// the factories producing shown on theirs again. Modelled: on a loaded
// game those past the 75th lose their click state (the build bar's
// smoothing).
bool Cameos_Unbounded();
BuildType & Cameo(StripClass & strip, int slot);
BuildType const & Cameo_Read(StripClass const & strip, int slot);
BuildType * Slot(StripClass & strip, int slot, BuildType * own);
BuildType const * Slot(StripClass const & strip, int slot, BuildType const * own);
bool Add_Cameo(StripClass & strip, AbstractType kind, int index);
bool Shift_Cameos_Up(StripClass & strip, int slot);
int Flash_Bound(StripClass const & strip);
bool Flash_Cameo(StripClass & strip, int index, int frames);
void Clear_Extra_Cameos(StripClass const & strip);
void Cameos_After_Load();
void Reset_Sidebar();

// Forgets the series' state.
void Reset();

} // namespace Gamma3
} // namespace Library
