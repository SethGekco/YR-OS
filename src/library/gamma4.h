#pragma once

// Not game functions: library Gamma 4, Ares 0.4 (docs/LIBRARIES.md,
// "Gamma 4"), from the release's documentation. Gamma 4 carries Gamma 3,
// 2 and 1 (their In_Series() hold with it); what 0.4 changed asks for the
// series there (Library::Gamma_Series() >= 4).

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AnimClass;
class AnimTypeClass;
class BuildingClass;
class CCINIClass;
class HouseClass;
class HouseTypeClass;
class INIClass;
class InfantryClass;
class ObjectClass;
class RulesClass;
class SuperClass;
class SuperWeaponTypeClass;
class Surface;
class TechnoClass;
class TechnoTypeClass;
class VoxClass;
class WarheadTypeClass;
struct ColorStruct;
template <class T>
class TypeList;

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

// The six keys that 0.4 points at the globals' last read value (after
// the game mode and the map): IvanBomb.AttachSound=, IvanBomb.TickingSound=
// (Gamma 1), Lightning.Sounds=, .Clouds=, .Bolts=, .Debris= (Gamma 2's,
// Alpha 5's storm clones). Ares 0.1 to 0.3 took rulesmd.ini's value
// instead: Rules_Read (the end of RulesClass::Read_File) keeps the six
// globals as the rules INI's read leaves them, and in series 1 to 3 the
// defaults below answer those (modelled: the values that read leaves);
// in series 4, and before a read, the live value given.
void Rules_Read(RulesClass const * rules, CCINIClass const * ini);
bool First_Read_Defaults();
int Bomb_Sound_Default(bool attach, int live);
TypeList<int> const & Lightning_Sounds_Default(TypeList<int> const & live);
enum class Anims { Clouds, Bolts, Debris };
TypeList<AnimTypeClass *> const & Lightning_Anims_Default(Anims which, TypeList<AnimTypeClass *> const & live);

// Gates (0.4): [BuildingType] GateDownSound= (opening) and GateUpSound=
// (closing), default [AudioVisual] GateDown / GateUp (BuildingClass's gate
// mission). Gate_Sound answers the type's sound, else `sound`.
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
int Gate_Sound(TechnoTypeClass const * type, bool opening, int sound);

// [SuperWeapon] EVA.SelectTarget= (0.4), the EVA line when the cameo is
// clicked and a target must be picked: `line` (EVA_SelectTarget) when not
// given, null for none. SW.ActivationSound= of Type=UnitDelivery (0.4,
// default none): Delivered plays it at the cell when the units are placed
// (Gamma 1's delivery).
void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini);
char const * Select_Target_Line(SuperWeaponTypeClass const * type, char const * line);
int Delivery_Sound(char const * weapon);
void Delivered(char const * weapon, CellStruct const & cell);

// -LOG-CSF (0.4): each CSF label not found (neither in the tables nor in
// ares.mix's) written once to debug.log, "[CSFLoader] <label>".
void Start_Up(int argc, char const * const * argv);
bool Logs_Csf();
void Note_Missing(char const * label);

// The release note (0.4): the CSF text TXT_RELEASE_NOTE, when not empty,
// red on black in the lower left corner in the game (ares.mix holds it
// empty, Gamma 1's strings in the series). Draw_Release_Note after the
// messages, next to Gamma 3's FPS counter.
char16_t const * Release_Note();
void Draw_Release_Note(Surface * surface);

// [AircraftType] Crashable= (0.4, default yes for aircraft; gamemd reads
// the key for every techno type, but no aircraft obeys it): no, the
// aircraft explodes in mid-air and is gone (AircraftClass::ReceiveDamage:
// its Explosion= played, no crash).
bool Explodes_In_Air(TechnoTypeClass const * type);

// [Country] VeteranBuildings= (0.4): the buildings that start veteran for
// the country (BuildingClass::Init), their veteran cameo shown (Gamma 1's
// Builds_Veteran).
void Read_Country(HouseTypeClass const * country, INIClass * ini);
bool Veteran_Building(HouseTypeClass const * country, TechnoTypeClass const * type);

// [BuildingType] SpyEffect.KeepRadar= (0.4): with Gamma 1's
// SpyEffect.RevealRadar=yes on a Radar=yes building, the spy's house keeps
// seeing what the owner reveals after the building is gone, sold or
// captured. Radar_Spied (Gamma 1's effect) keeps the spy's bit; Kept_Radar
// answers the bits put back after gamemd's two recounts of the owner's
// RadarVisibleTo (the building's death, its capture). Cleared with the
// scenario (Scenario_Cleared, Game::Clear_All_Objects); not saved
// (modelled: after a load the next recount drops them).
void Radar_Spied(TechnoTypeClass const * type, HouseClass const * owner, unsigned spyBit);
unsigned Kept_Radar(HouseClass const * owner);
void Scenario_Cleared();

// A superweapon's cameo greyed while its owner cannot pay its
// Money.Amount= (0.4; Gamma 1's key, Gamma 2's abort).
bool Cameo_Unaffordable(SuperClass const * super);

// Animations with an owner (0.4): gamemd's AnimClass damage (over time,
// and the tumble's) passes no house; Anim_Damage marks the animation
// around the call. Anim_Damage_House answers its owner for Gamma 1's
// AffectsEnemies= from series 1 (the 0.4 page: they respected it before),
// and Spares_Ally (series 4) spares the owner's allies from a warhead with
// AffectsAllies=no (gamemd's own check needs an attacking techno).
// Modelled: only these checks see the owner; the damage is gamemd's.
void Anim_Damage(AnimClass const * anim);
HouseClass * Anim_Damage_House();
bool Spares_Ally(WarheadTypeClass const * warhead, ObjectClass const * attacker, HouseClass const * house,
	HouseClass const * victim);

// EVA types (0.4): evamd.ini's [EVATypes] names voices past Allied,
// Russian and Yuri; each EVA line's section gives a file for each (eight
// characters at most; none, no sound). [Side] EVA.Tag= picks the side's
// voice: none disables EVA; default Russian for Nod, Yuri for ThirdSide,
// Allied otherwise, by the side's name (modelled: a name that is no type
// keeps the default). Read_Eva (VoxClass::LoadFromINI) reads a line's
// files; Eva_Type answers the side's voice (-2 none); Eva_File
// (VoxClass::GetFilename, EVAIndex the player's side) the line's file
// ("" for none), null outside the series.
void Read_Eva(char const * name, INIClass * ini);
int Eva_Type(int side);
char const * Eva_File(VoxClass const * vox, int side);

// [Side] ToolTipColor= (R,G,B; 0.4): tool tips, the credits and the tab
// text (OwnerDraw::Set_Side_Color); default 255,255,0 for Nod and
// ThirdSide, else 164,210,255. [Side] MessageTextColor= (a colour scheme;
// 0.4): map action 11's messages (TActionClass::PrintMessage); default the
// 6th scheme for Nod, the 13th for ThirdSide, the 11th otherwise. Both
// defaults by the side's name. Read with Gamma 1's side keys
// (Read_Side_Keys).
void Read_Side_Keys(CCINIClass * ini);
ColorStruct Side_Text_Color(int side, ColorStruct const & color);
int Message_Scheme(int side, int scheme);
void Reset_Sides();

// AttachEffect (0.4): [TechnoType] and [Warhead] AttachEffect.Animation=,
// .Duration= (frames, -1 for ever, 0 none), .TemporalHidesAnim=,
// .SpeedMultiplier=, .ArmorMultiplier=, .FirepowerMultiplier=,
// .Cloakable=; a TechnoType's .Delay= (renewed that many frames after it
// ends, never when negative), a Warhead's .Cumulative= and
// .AnimResetOnReapply=. A type's effect is on its own units from their
// first frame; a warhead's on what its CellSpread reaches (modelled: allies
// only with AffectsAllies=yes, nothing at a Verses of 0%). No time passes
// in a transport or under a temporal weapon; the animation follows the
// unit and loops, gone while it is cloaked, in limbo or (with
// TemporalHidesAnim=yes) being warped out. Modelled: an armour multiplier
// of 0 or less is not taken; nothing is saved with a game.
// Read_Effect (Read_Techno_Type) and Read_Warhead_Type read the keys;
// Apply_Effects (BulletClass::Detonate) attaches a warhead's;
// Update_Effects (TechnoClass::Update) counts down; Effect_Speed,
// Effect_Armor and Effect_Firepower are the products at work (1.0 none),
// multiplied where gamemd multiplies the unit's own; Forget_Effects
// (TechnoClass's destructor) and Forget_Anim (AnimClass's) drop pointers;
// Effects_Cleared (Scenario_Cleared) forgets the units. Effect_Count and
// Effect_Anim are for the tests.
void Read_Effect(TechnoTypeClass const * type, INIClass * ini);
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
void Apply_Effects(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass * firer);
void Update_Effects(TechnoClass * techno);
double Effect_Speed(TechnoClass const * techno);
double Effect_Armor(TechnoClass const * techno);
double Effect_Firepower(TechnoClass const * techno);
int Effect_Count(TechnoClass const * techno);
AnimClass * Effect_Anim(TechnoClass const * techno, int index);
void Forget_Effects(TechnoClass const * techno);
void Forget_Anim(AnimClass const * anim);
// Gamma 5 (0.5): AttachEffect.ForceDecloak= decloaks the unit (Uncloak)
// each time the effect is put on it; AttachEffect.DiscardOnEntry= ends
// the effect as the unit leaves the map for limbo (Discard_On_Entry, from
// TechnoClass::Limbo: entering a building, a transport or anything that
// takes it in; a type's own is renewed as after it ends).
void Discard_On_Entry(TechnoClass * techno);
// Gamma 11 (2.0): AttachEffect.ROFMultiplier= (1.0): Effect_Rof
// (TechnoClass::GetROF, after gamemd's own multipliers) multiplies the
// reload's delay by the effects' product, so it holds for the reload that
// started under it. Modelled: a delay multiplier like the house's (above
// 1 slower), multiplied with the others.
int Effect_Rof(TechnoClass const * techno, int rof);
void Effects_Cleared();
void Reset_Effects();

// Forgets part B's keys (Reset calls it).
void Reset_Keys();

// Forgets the series' state.
void Reset();

} // namespace Gamma4
} // namespace Library
