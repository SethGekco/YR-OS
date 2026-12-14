#pragma once

// Not a game function: library Alpha 2, RockPatch 1.05 to 1.05c (series
// RP-2; docs/LIBRARIES.md), what the series added to Alpha 1's changes
// (src/library/alpha1.h, which it kept). Written from RockPatch's own help
// pages (the 1.06 help, the earliest; the 1.05 changes as it gives them).

#include "core/basicstructures.h"

class AnimTypeClass;
class BuildingTypeClass;
class BulletClass;
class BulletTypeClass;
class CCINIClass;
class CellClass;
class ColorScheme;
class INIClass;
class ObjectTypeClass;
class OverlayTypeClass;
class SuperWeaponTypeClass;
class TechnoClass;
class WarheadTypeClass;
class WeaponTypeClass;
struct LightingStruct;

namespace Library {
namespace Alpha2 {

// The infantry's own keys (1.05): IsCow= gives the type the cow's idle
// ways (the executable's by the name COW: wandering off half the time),
// IsDesolator= the Desolator's deploy (the executable's by the name DESO:
// an area-fire deploy weapon waits out the deploy frames instead of aiming
// at its own cell). Kept by the type's ID; a key missing keeps its value.
void Read_Infantry_Type(ObjectTypeClass const * type, INIClass * ini);

// The vehicles' own keys (1.05): IsIFV= gives the type the IFV's ways (the
// executable's by the name FV: the turret keys NormalTurretIndex= and the
// rest, read right after this; its repair voice), VoiceIFVRepair= its own
// repair voice (the rules' by default). Read before the turret keys.
void Read_Unit_Type(ObjectTypeClass const * type, INIClass * ini);

// Whether a type has IsCow=, IsDesolator=, IsIFV= set: false without the
// series (2 or later) or for a type of another kind.
bool Is_Cow(ObjectTypeClass const * type);
bool Is_Desolator(ObjectTypeClass const * type);
bool Is_IFV(ObjectTypeClass const * type);

// An IFV's repair voice: its VoiceIFVRepair=, else `rules` (the rules'
// [General] one).
int IFV_Repair_Voice(ObjectTypeClass const * type, int rules);

// A superweapon's own keys (1.05): Type=NewDominator and the Dom* keys
// below, and EvaReady=, EvaActivated= and EvaDetected=, the EVA lines of a
// clone's events. Kept by the type's ID; a key missing keeps its value.
void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini);

// Type=NewDominator (1.05): a Psychic Dominator clone, the Psychic
// Dominator's launch with its own keys: DomWarhead=, DomFirstAnim=,
// DomSecondAnim=, DomFireAtPercentage=, DomCaptureRange= and DomDamage=
// in place of the rules' [General] Dominator ones, DomActivateSound= of
// PsychicDominatorActivateSound=, and DomAmbient=, DomRed=, DomGreen=,
// DomBlue=, DomGround=, DomLevel= and DomAmbientChangeRate= of the map's
// [Lighting] Dominator ones, as integers in the units the game keeps
// them in (hundredths; the ground, level and change rate thousandths).
// A key missing takes the original's value (modelled: the help asks for
// all of them), DomGround= and DomLevel= 0 (the help). Its lines are the
// Psychic Dominator's unless EvaReady=, EvaActivated= or EvaDetected= say
// others (modelled). Like Alpha 1's paradrop clones, a clone's kind is
// none (-1). Series 3 (Alpha 3, 1.06) adds DomLight= and DomCapture=
// (yes by default): DomLight=no keeps the run from lighting the map (each
// reader of the Dominator's lighting takes the one it would take without
// it), DomCapture=no keeps it from capturing (the damage is still dealt).
bool Is_Dominator_Clone(SuperWeaponTypeClass const * type);

// A Psychic Dominator launched: `type`'s keys are in force for the run
// when it is a clone, the rules' and the map's when not (null for the
// original).
void Start_Dominator(SuperWeaponTypeClass const * type);
// While a clone's run is in force its rules values stand in the rules'
// place for PsyDom's own functions: `in` puts them there, `!in` puts the
// rules' own back, and ends the run once PsyDom is inactive. Around
// PsyDom::Start and PsyDom::Update.
void Swap_Dominator_Rules(bool in);
// Gamma 2 (Ares 0.2): Read_Ares_Dominator makes each Type=PsychicDominator
// weapon a clone with SW.Range= (DominatorCaptureRange), SW.Damage=
// (DominatorDamage; 0 or lower deals none), SW.Warhead=,
// SW.ActivationSound=, Dominator.FirstAnim=, .SecondAnim=,
// .FireAtPercentage= and its own: Dominator_Anim_Height
// (.FirstAnimHeight= 750 and .SecondAnimHeight= 0 leptons over the
// ground), Dominator_Control_Anim (.ControlAnim=:
// PermaControlledAnimationType), Dominator_Ripple (.Ripple=: the ion
// ripple), Dominator_Damages, Dominator_Captures (.Capture=),
// Dominator_Catches (.CaptureImmuneToPsionics= no,
// .CaptureMindControlled= and .CapturePermaMindControlled= yes, then
// SW.AffectsHouse= all and SW.AffectsTarget= infantry,units: a building
// only when that names buildings) and Dominator_Permanent
// (.PermanentCapture=: the victims stay out of other mind control's
// reach). Light.* is Gamma 2's. Ares_Dominator: such a run in force.
void Read_Ares_Dominator(SuperWeaponTypeClass const * type, INIClass * ini);
bool Ares_Dominator();
int Dominator_Anim_Height(bool second, int height);
AnimTypeClass * Dominator_Control_Anim(AnimTypeClass * anim);
bool Dominator_Ripple();
bool Dominator_Damages();
bool Dominator_Permanent();
bool Dominator_Catches(TechnoClass * techno, bool catchable);
// A clone's DomActivateSound=, else `sound`.
int Dominator_Activate_Sound(SuperWeaponTypeClass const * type, int sound);

// Nuclear missile clones (1.05b): Type=NewNuke makes a superweapon type a
// clone of the nuclear missile, fired from a silo of its own (NukeSilo=yes
// with the clone as its SuperWeapon=) with the clone's keys in place of
// the original's: ActivateSound= (gamemd's sound, the rules' DigSound),
// TakeOff= (the rules' NukeTakeOff), Projectile= (the weapon's),
// PsiWarning= (PSIWARN), Payload= (NukePayload), Warhead= (the payload's),
// FirstAnim= (NUKEBALL) and ScreenFlash= (yes). A key missing takes the
// original's (modelled). Its lines are the nuclear missile's unless
// EvaReady= or EvaDetected= say others. Its kind is none (-1); its silo is
// told its index (gamemd tells the silo the kind, which the silo then
// reads as an index: the original's 0). Without the series none of these
// answers anything but the original's.
// Gamma 2 (Ares 0.2): Read_Ares_Nuke makes each Type=MultiMissile weapon
// a clone with SW.Damage= (below 0: the payload's; Nuke_Damage, the
// payload's damage), SW.Warhead= (none: the payload's), Nuke.Payload=
// (NukePayload), Nuke.TakeOff= ([General] NukeTakeOff), Nuke.PsiWarning=
// (PSIWARN) and Nuke.SiloLaunch= (yes; Nuke_Silo_Launch: no drops the
// payload from above the cell, as a one-time missile's); its sound is
// Gamma 1's SW.ActivationSound= (DigSound). Its missile is its own
// WeaponType='s, from any silo type the house has (Nuke_Any_Silo; gamemd
// and Alpha 2's clones: the first silo type only); its payload is not
// tagged, so it comes down as gamemd's (the NUKE warhead's flash and
// NUKEBALL, Gamma 2's PreImpactAnim=).
void Read_Ares_Nuke(SuperWeaponTypeClass const * type, INIClass * ini);
int Nuke_Damage(int super, int damage);
bool Nuke_Silo_Launch(SuperWeaponTypeClass const * type);
bool Nuke_Any_Silo(SuperWeaponTypeClass const * type);
bool Is_Nuke_Clone(SuperWeaponTypeClass const * type);
// By a superweapon type's index (a silo's FiringSWType):
bool Is_Nuke_Clone_At(int super);
int Nuke_Activate_Sound(SuperWeaponTypeClass const * type, int sound);
// The clone's PsiWarning, null when `super` is no clone or names none.
AnimTypeClass * Nuke_Psi_Warning(int super);
// The PsiWarning's name, else `name`.
char const * Nuke_Psi_Warning_Name(int super, char const * name);
AnimTypeClass * Nuke_Take_Off(int super, AnimTypeClass * anim);
BulletTypeClass * Nuke_Projectile(int super, BulletTypeClass * projectile);
// The clone's Payload, else the weapon named NukePayload (null: none).
WeaponTypeClass * Nuke_Payload(int super);
WarheadTypeClass * Nuke_Warhead(int super, WarheadTypeClass * warhead);
// The clone's FirstAnim, else the animation named NUKEBALL (null: none).
AnimTypeClass * Nuke_First_Anim(int super);
bool Nuke_Screen_Flash(int super);
// A clone's missiles in flight, the one going up and the payload coming
// down, are kept with the clone's index until the bullet is gone (-1:
// none). Not saved with a game (open).
void Tag_Nuke(BulletClass const * bullet, int super, bool payload);
int Nuke_Up_Of(BulletClass const * bullet);
int Nuke_Payload_Of(BulletClass const * bullet);
void Untag_Nuke(BulletClass const * bullet);
// The lighting of a clone's run in force, null while none is; for a run
// with DomLight=no the lighting the readers take after the Dominator's
// (the nuclear flash's while it fades in, else the map's).
LightingStruct const * Dominator_Lighting();
// False while a clone's run with DomLight=no (Dominator_Lit) or
// DomCapture=no (Dominator_Captures) is in force.
bool Dominator_Lit();
bool Dominator_Captures();
// A clone's run's ambient and ambient change rate, else the values given;
// for a run with DomLight=no the rate without the Dominator.
int Dominator_Ambient(int ambient);
int Dominator_Change_Rate(int rate);

// The EVA line of a superweapon's event: the clone's own (EvaReady=,
// EvaDetected=; EvaActivated= for Dominator clones only, as the help
// says), else `line`. Only clones have their own (a paradrop clone of
// Alpha 1's, 1.04b); other superweapons, and the series before 2, say
// `line`.
char const * Eva_Ready(SuperWeaponTypeClass const * type, char const * line);
char const * Eva_Activated(SuperWeaponTypeClass const * type, char const * line);
char const * Eva_Detected(SuperWeaponTypeClass const * type, char const * line);

// What the series reads from the rules' own sections: [MousePointers] and
// [General] FourthPowerPlant=.
void Read_General(CCINIClass * ini);

// A fourth side (1.05): a fourth [Sides] entry (FourthSide= in the help)
// is side 3, and gamemd already loads its SIDEC04.MIX by number. The
// series adds the AI's power plant for it, [General] FourthPowerPlant=
// (null when not given, for another side, or from series 8 on, which
// dropped it: gamemd's choice then, the Soviet one; Alpha 8 its own),
// and its loading screen's text colour, [Colors] FourthLoad=
// (null when there is none, or for another side).
BuildingTypeClass * Fourth_Power_Plant(int side);
ColorScheme * Fourth_Load_Scheme(int side);

// A new country's taunts (1.05): taunts\tauCCXX.wav, CC the country's
// number and XX the taunt's. `name` (20 bytes) is given the file's name
// for a country past the executable's ten (10 to 15: the taunt's code
// holds four bits of it); false without the series or for another
// country.
bool Taunt_Name(unsigned country, int number, char * name);

// [MousePointers] (1.05): custom actions for a superweapon's Action=, each
// with its own cursor, `name=StartFrame,Frames,Interval,MiniFrame,
// MiniFrames` in frames of mouse.sha (from 0). Entry n is the action
// 73 + n (after the executable's 73) and the cursor 86 + n (after its
// 86). As the help says, a custom cursor neither animates nor has a
// minimap form (it shows its first frame), and each action fires the
// first superweapon that has it. Only the first entry is an action in
// this series: 1.06 lists "Now more than 1 custom Mouse Pointer (Action)
// work" as a bug fix. Without the series none.
//
// Whether an Action= read must know the custom names.
bool Has_Custom_Actions();
// CCINIClass::ReadSWAction with the custom names after the executable's
// `count` `names` (any letter case); a custom default is read by its
// name. An unknown name is 0, as there.
int Read_SW_Action(CCINIClass * ini, char const * section, char const * key, int defaultValue,
	char const * const * names, int count);
// The action a name gives, -1 for none.
int Custom_Action(char const * name);
// A custom action's name, null for another action.
char const * Custom_Action_Name(int action);
// A custom action's cursor, -1 for another action.
int Custom_Cursor(int action);

// TrainBridgeSet (1.05; alpha2bridge.cpp): "re-enabled and can be used
// like BridgeSet and WoodBridgeSet", with RAILBRDG1 and RAILBRDG2, "already
// declared in the rules", as its overlays that "work like the original
// bridge overlays do". gamemd reads no such key and its high bridge code
// knows two kinds, each a set of sixteen tiles from the theater INI's
// [General] and two bridge overlays (0x18 and 0x19 concrete, 0xED and 0xEE
// wood). The series adds a third: the [General] TrainBridgeSet= set (read
// with the other set keys) and the rules' overlays 0x3B and 0x3C (RAILBRDG1
// along X, RAILBRDG2 along Y). Modelled: where gamemd's two kinds differ
// the rail one does as the concrete one, and units kept to their own land
// (trains) cross it as they cross a wood one; where a cell would be both,
// gamemd's kinds come first. Without the series, or with no such set in
// the theater, there is no rail bridge.
//
// The theater INI's [General] TrainBridgeSet= (a set number, -1 for
// none), read with the other set keys; then each set as it is placed
// (the rail set's first tile when it is the one named), and the sets
// cleared where gamemd clears its bridge sets (theater 5).
void Read_Theater_Sets(CCINIClass & ini);
void Place_Theater_Set(int set, int first);
void Clear_Theater_Sets();
// The rail set's first tile, -1 for none.
int Rail_Bridge_Set();
// The rail set's first tile when the cell shows one of its sixteen tiles,
// else -1.
int Rail_Set_Of(CellClass const * cell);
// Whether the cell shows one of the rail set's sixteen tiles.
bool Tile_Is_Rail_Bridge(CellClass const * cell);
// Whether an overlay is a rail bridge overlay (0x3B, 0x3C).
bool Is_Rail_Overlay(int index);
// Whether a rail bridge is at the cell `at` (`owner` the owner cell of
// the bridge overlay over it, or null): the owner's overlay is a rail one
// or the tile a middle piece of the rail set. Rail_Takes_Hit: the same,
// when neither of gamemd's tests (concrete, then wood) holds.
bool Is_Rail_High_Bridge(CellClass const * owner, CellClass const * at);
bool Rail_Takes_Hit(CellClass const * owner, CellClass const * at);
// Whether a bridge repair hut at `cell` takes a rail bridge: one of the
// 5 x 5 cells around shows a rail bridge tile and none a concrete one
// (the hut's own wooden test comes first).
bool Rail_Bridge_Near(CellStruct const & cell);
// A rail bridge in hand: while the concrete bridge's functions work on a
// rail bridge (pushed true around the work; false around gamemd's own
// kinds), the set they take is the rail one and the overlay a repair
// lays the rail one. Work_Set: the rail set for the concrete kind
// (`concrete`) while a rail bridge is in hand, else `set`. Work_Overlay:
// RAILBRDG1 (`direction` 2) or RAILBRDG2 for the concrete kind while a
// rail bridge is in hand, else null (and when the rules have no 0x3C).
void Push_Rail_Work(bool rail);
void Pop_Rail_Work();
int Work_Set(bool concrete, int set);
OverlayTypeClass * Work_Overlay(bool concrete, int direction);
// The rail bridges' part of Reset.
void Reset_Rail_Bridges();

// Everything back to the defaults (Library::Clear).
void Reset();

} // namespace Alpha2
} // namespace Library
