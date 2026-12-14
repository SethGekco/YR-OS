#pragma once

// Library Delta 2: Phobos 0.2 to 0.2.2.2 (2021-07 to 09), series P2
// (re/survey/phobos.md, docs/LIBRARIES.md "Delta 2"). Delta 1's keys and
// fixes go on (Delta_Series() 2); Deployed.RememberTarget's fix is
// always on. This header is read by gamemd's own files: forward
// declarations only (VC6).

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AircraftClass;
class AnimTypeClass;
class BuildingClass;
class CaptureManagerClass;
class EBolt;
class INIClass;
struct Matrix3D;
class InfantryClass;
class SuperWeaponTypeClass;
class TActionClass;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class WarheadTypeClass;
class WeaponTypeClass;
enum class AbstractType : int;
class AbstractClass;

namespace Library {
namespace Delta2 {

// Delta_Series() is 2 or more.
bool In_Series();

// A unit already dead but still on the map (sinking, crashing, its death
// animation) is not killed again (TechnoClass::ReceiveDamage, first): a
// hit on one whose Health is 0 changes nothing (PostMortem, the damage
// 0). gamemd's base answers Unaffected and the techno layer then made it
// NowDead again. Modelled: the answer PostMortem.
bool Dead_Already(TechnoClass const * techno);

// DebrisMaximums= (TechnoClass's death, voxel debris): with more than one
// maximum given, one pass over DebrisTypes=, each at most its maximum
// (gamemd went round again until the count was used up, past the
// maximums); what is left goes on to DebrisAnims= as gamemd's code reads
// it (modelled).
bool Debris_One_Pass(TechnoTypeClass const * type);

// InfiniteMindControl=yes with Damage=1 (CaptureManagerClass::CaptureUnit):
// the controller keeps its victims (gamemd freed them all for a single
// node).
bool Keep_Victims(bool infinite);

// A cloaked deployed Desolator (InfantryClass's Guard_Deployer, its
// ground fire): CLOAKED uncloaks it to fire, as an ordinary shot does
// (gamemd never fired). Deploy_Fire_Ready answers whether it fires now.
bool Deploy_Fire_Ready(InfantryClass * infantry, AbstractClass * target);

// Team script action Move to cell (TeamClass's Step_MoveToCell): the
// argument is 1000 * Y + X (gamemd: 128 * Y + X).
int Move_Cell_Scale();

// Trigger action 125 Build At... (TActionClass::SpawnBuilding): with its
// third parameter set (FAData.ini's "Play BuildUp"), the building plays
// its buildup (Construction) when it has one and is not already.
// Modelled: gamemd's placement first, the buildup asked after it.
void Build_At_Placed(TActionClass const * action, BuildingClass * building);

// DeployFire vehicles (not simple deployers; UnitClass::Mission_Unload):
// the DeployFireWeapon= weapon (gamemd: the primary), FireOnce= ends the
// deploy fire after the shot (Guard), and a mission given meanwhile (a
// stop) ends it. True when it answered (`delay` the frames). Modelled: a
// DeployFireWeapon= without a weapon fires the primary.
bool Deploy_Fire(UnitClass * unit, int & delay);

// A building that undeploys (UndeploysInto=, no unit factory) moved
// with a click (BuildingClass::CellClickedAction): no
// EVA_NewRallyPointEstablished.
bool Rally_Sound(BuildingClass const * building);

// The tab hotkeys after a failed placement (HouseClass's Place event,
// "cannot deploy here"): the building is the tab's again, so its hotkey
// begins the placement once more after it was cancelled (gamemd had
// dropped it when the click was sent).
void Placement_Failed(TechnoClass * product);

// Broken NE-SW bridges with a tile index of 255 (MapClass's repair flag,
// SetTileFlag2000): 255 is a tile (gamemd took it for none, as 0xFFFF).
// Modelled: the one byte-sized tile test in the bridge code.
bool No_Bridge_Tile(int tile);

// Aircraft (AircraftClass::Mission_Attack): a non-fighter's later shots
// and a strafing run's passes fire the weapon's Burst= as the first shot
// does (gamemd: one each). Extra_Burst fires the rest after a shot.
void Extra_Burst(AircraftClass * aircraft);

// Typing (the chat line, InputManagerClass; the dialogs' edit boxes,
// OwnerDraw): a character of a keyboard layout outside Latin-1 through
// the layout's ANSI code page (gamemd took the byte as Latin-1).
unsigned short Typed_Char(unsigned key);

// A map preview of no size (PreviewClass::DrawMap): nothing drawn past
// the start squares (gamemd divides by the size; YR OS' own FIX
// PreviewMapEmptyPicture has it with the fixes).
bool Preview_Empty(int width, int height);

// Blowfish.dll that cannot be registered (WinMain's system DLLs; no
// administrator rights): the DLL used in process, its class object
// registered for this run, and the class made again (gamemd: the String
// Manager's fatal error). True when it was.
bool Dll_In_Process(char const * dll, ClassID const & id);

// The warheads' keys (delta2warheads.cpp), read with the type (the rules,
// then a map's): RemoveDisguise=, RemoveMindControl=, Crit.Chance=,
// Crit.ExtraDamage=, Crit.Affects=, Crit.AnimList=, SplashList=,
// SplashList.PickRandom=, AnimList.PickRandom=, MindControl.Anim=; and
// [TechnoType] ImmuneToCrit=.
void Read_Warhead_Keys(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Techno_Keys(TechnoTypeClass const * type, INIClass * ini);

// BulletClass::Detonate: disguises taken off (RemoveDisguise=), mind
// control broken (RemoveMindControl=; not one controlled for good) and,
// on a roll of Crit.Chance= for the detonation, Crit.ExtraDamage= dealt
// with the warhead and one of Crit.AnimList= played on each techno of a
// kind Crit.Affects= names (infantry; units: vehicles and aircraft;
// buildings) whose type is not ImmuneToCrit=. Modelled: the technos
// within CellSpread= of the point (with no spread, the target when it is
// a techno).
void Detonated(WarheadTypeClass * warhead, CoordStruct const & coords, TechnoClass * firer, AbstractClass * target);

// MapClass::SelectDamageAnimation on water (a Conventional warhead): the
// warhead's SplashList= in place of [CombatDamage]'s, by damage as gamemd
// chooses or at random (SplashList.PickRandom=). True when it chose.
bool Splash(WarheadTypeClass const * warhead, int damage, AnimTypeClass *& chosen);

// The same, its AnimList=: picked at random with AnimList.PickRandom=
// (gamemd: with EMEffect=, which no longer picks in the series).
// Modelled: EMEffect= no longer counts.
bool Anim_List_Random(WarheadTypeClass const * warhead);

// A MindControl= warhead's capture (BulletClass::Detonate): its
// MindControl.Anim= is the ring CaptureUnit makes (Control_Anim;
// [AudioVisual] ControlledAnimationType otherwise; none: no ring).
bool Capture(CaptureManagerClass * manager, AbstractClass * target, WarheadTypeClass const * warhead);
AnimTypeClass * Control_Anim(AnimTypeClass * fallback);

// Forgets every key (Library::Clear).
void Reset();

// The types' keys (delta2types.cpp), read with the type: Locomotor= by
// name (Drive, Jumpjet, Hover, Rocket, Tunnel, Walk, DropPod, Fly,
// Teleport, Mech, Ship; any case), TurretOffset=F,L(,H), CameoPriority=,
// NoManualMove=, WarpOut=, WarpIn=, WarpAway=, ChronoTrigger=,
// ChronoDistanceFactor=, ChronoMinimumDelay=, ChronoRangeMinimum=,
// ChronoDelay=; the weapons' Bolt.Disable1= to 3=, Strafing.Shots=,
// Strafing.SimulateBurst=; the super weapons' CameoPriority=.
void Read_Techno_Changes(TechnoTypeClass * type, INIClass * ini);
void Read_Weapon_Keys(WeaponTypeClass const * weapon, INIClass * ini);
void Read_Super_Keys(SuperWeaponTypeClass const * type, INIClass * ini);

// TurretOffset='s lateral and height (leptons; 0 without them): the
// turret's place (TechnoClass's FLH and turret position) and drawing
// (Turret_Draw on the voxel and SHP units' and the buildings' turret
// matrices, `scale` leptons to the drawing's units). Turret_Sideways:
// either is given (the voxel turret's cache key keeps the body's turn).
// Modelled: L along the matrix's Y as the FLH's, H along its Z.
float Turret_Lateral(TechnoTypeClass const * type);
float Turret_Height(TechnoTypeClass const * type);
bool Turret_Sideways(TechnoTypeClass const * type);
void Turret_Draw(Matrix3D * matrix, TechnoTypeClass const * type, double scale);

// CameoPriority= (BuildType::SortsBefore, before gamemd's rules): 1 when
// the first goes first, -1 when the second does, 0 when equal.
int Cameo_Order(AbstractType kind1, int index1, AbstractType kind2, int index2);

// [AudioVisual] MissingCameo= (TechnoTypeClass's missing cameo; read from
// the rules INI as asked): the SHP's name, `fallback` (XXICON.SHP)
// without it. Modelled: a .pcx name falls back.
char const * Missing_Cameo(char const * fallback);

// NoManualMove= (FootClass::MouseOverCell and MouseOverObject): the
// player's move (1) a no-move (2).
int Manual_Action(TechnoTypeClass const * type, int action);

// Bolt.Disable1= to 3= (TechnoClass::CreateEBolt, EBolt's lines and its
// destructor): Mark_Bolt records the weapon's, Bolt_Line_Off asks a line
// (0 to 2, as Ares' Bolt.Color1= to 3= number them), Forget_Bolt drops it.
void Mark_Bolt(EBolt const * bolt, WeaponTypeClass const * weapon);
bool Bolt_Line_Off(EBolt const * bolt, int line);
void Forget_Bolt(EBolt const * bolt);

// Strafing.Shots= (1 to 5; AircraftClass::Mission_Attack): the step after
// the run's first shot (gamemd: `next`, 6; steps 6 to 9 fire shots 2 to
// 5 and 9 ends the run); one shot ends it (3). Strafing.SimulateBurst=
// with Burst=1: each later shot's CurrentBurstIndex its number in the
// run, so the FLH's side alternates. Ammo is spent once a run (gamemd's).
int Strafe_Next_Step(AircraftClass * aircraft, int next);
void Strafe_Burst(AircraftClass * aircraft, int step);

// The per-type chrono keys (TeleportLocomotionClass::Process): each given
// value in place of [General]'s. Warp_Out and Warp_In: the animations of
// a warp's start and end (gamemd: WarpOut= for both; Warp_In falls to the
// type's WarpOut= then `fallback`). Warp_Away: TemporalClass's erasing.
void Chrono_Keys(TechnoTypeClass const * type, int & delay, int & factor, bool & trigger, int & minimum, int & range);
AnimTypeClass * Warp_Out(TechnoTypeClass const * type, AnimTypeClass * fallback);
AnimTypeClass * Warp_In(TechnoTypeClass const * type, AnimTypeClass * fallback);
AnimTypeClass * Warp_Away(TechnoTypeClass const * type, AnimTypeClass * fallback);

// Forgets the types' keys (Library::Clear).
void Reset_Types();

} // namespace Delta2
} // namespace Library
