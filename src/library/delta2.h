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
class BulletClass;
class BulletTypeClass;
class CCINIClass;
class CaptureManagerClass;
class EBolt;
class HouseClass;
class INIClass;
struct Matrix3D;
class InfantryClass;
class ObjectClass;
class ParticleTypeClass;
class RadSiteClass;
class SuperWeaponTypeClass;
class TActionClass;
class TechnoClass;
class TerrainClass;
class TerrainTypeClass;
struct SHPStruct;
class ShapeButtonClass;
class Surface;
class TechnoTypeClass;
class UnitClass;
class WarheadTypeClass;
class WeaponTypeClass;
enum class AbstractType : int;
class AbstractClass;
class CellClass;
struct ScriptActionNode;
class TeamClass;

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

// Phobos' Affected Target lists (Crit.Affects=, Delta 3's CanTarget=):
// the bits, and Read_Affects, a list's bits (none, land, water, empty,
// infantry, units, buildings, all; other words add none).
enum {
	AffectsLand = 1,
	AffectsWater = 2,
	AffectsEmpty = 4,
	AffectsInfantry = 8,
	AffectsUnits = 16,
	AffectsBuildings = 32,
	AffectsAll = 63
};
unsigned Read_Affects(char * value);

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
//
// Delta 3 (Phobos 0.3) adds: Crit.Chance= in percents too ("25%");
// Crit.ApplyChancePerTarget= (a roll for each techno); Crit.Warhead= (that
// warhead goes off on each techno hit, Crit.ExtraDamage= its damage, by
// Delta 3's Detonate_On); Crit.AffectBelowPercent= (only technos with at
// most that share of Strength left); Crit.AnimList= in place of the
// warhead's AnimList= pick after a critical hit (Crit_Anim; with no
// bullet, where the warhead went off), picked at random with
// Crit.AnimList.PickRandom= (AnimList.PickRandom= when not given), by
// damage as AnimList= otherwise; Crit.AnimOnAffectedTargets= (on each
// techno hit instead, the AnimList= pick kept); Crit.SuppressWhenIntercepted=
// (no crits from an intercepted bullet). RemoveDisguise= takes a
// PermaDisguise soldier's off too, and a sinking unit is no target of
// any of these. `bullet` is the detonating one (BulletClass::Detonate).
void Detonated(WarheadTypeClass * warhead, CoordStruct const & coords, TechnoClass * firer, AbstractClass * target,
	BulletClass const * bullet = nullptr);

// Delta 6 ApplyPerTargetEffectsOnDetonate=no (Phobos 0.5; Delta6::
// Damage_Effects from TechnoClass::ReceiveDamage): Detonated's per-target
// effects (the shield keys, ConvertN.*=, AttachEffect.*=, BuildingSell=
// and BuildingUndeploy=, RemoveDisguise=, RemoveMindControl=, Crit.*) on
// the one techno the warhead hurt, by `firer` and `house`, in Detonated's
// order; each techno rolls its own crit chance, an interception does not
// count, and the animations play where it is.
void Damage_Effects(WarheadTypeClass * warhead, TechnoClass * techno, TechnoClass * firer, HouseClass * house);
// The bullet's damage animation (`stock`, MapClass::SelectDamageAnimation's)
// after its detonation's critical hit: one of Crit.AnimList= when `stock`
// is the AnimList= pick or none (a splash stays). Once per bullet.
AnimTypeClass * Crit_Anim(BulletClass const * bullet, AnimTypeClass * stock);
void Forget_Crit(BulletClass const * bullet);

// MapClass::SelectDamageAnimation on water (a Conventional warhead): the
// warhead's SplashList= in place of [CombatDamage]'s, by damage as gamemd
// chooses or at random (SplashList.PickRandom=). True when it chose.
bool Splash(WarheadTypeClass const * warhead, int damage, AnimTypeClass *& chosen);

// The same, its AnimList=: picked at random with AnimList.PickRandom=
// (gamemd: with EMEffect=, which no longer picks in the series).
// Modelled: EMEffect= no longer counts.
bool Anim_List_Random(WarheadTypeClass const * warhead);
// For Delta 4 (Phobos 0.4): the warhead's own SplashList= and its
// Crit.AnimList= entry by entry (null past the end); whether Crit_Anim's
// last answer was a critical hit's animation; the type name of the shield
// standing on a techno (null without one).
AnimTypeClass * Splash_At(WarheadTypeClass const * warhead, int index);
AnimTypeClass * Crit_Anim_At(WarheadTypeClass const * warhead, int index);
bool Last_Pick_Was_Crit();
char const * Shield_Type_Name(TechnoClass const * techno);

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
// The weapon's Strafing.Shots= as written (5 without it; Delta 4 counts
// past 5), and whether it was given.
int Strafe_Shots_Of(WeaponTypeClass const * weapon, bool * given);

// The per-type chrono keys (TeleportLocomotionClass::Process): each given
// value in place of [General]'s. Warp_Out and Warp_In: the animations of
// a warp's start and end (gamemd: WarpOut= for both; Warp_In falls to the
// type's WarpOut= then `fallback`; from Delta 4, [General] WarpIn= when
// given before those).
void Chrono_Keys(TechnoTypeClass const * type, int & delay, int & factor, bool & trigger, int & minimum, int & range);
AnimTypeClass * Warp_Out(TechnoTypeClass const * type, AnimTypeClass * fallback);
AnimTypeClass * Warp_In(TechnoTypeClass const * type, AnimTypeClass * fallback);
// The animation at a warp's start or end; `chronosphere`: the Teleport
// locomotor rides on the unit's own (the superweapon's warp).
// - Not chronosphere: Warp_In or Warp_Out.
// - Chronosphere, before Delta 6 (Phobos 0.2 to 0.4.0.2): the type's
//   WarpAway= in place of [General] WarpOut= at the start, `fallback`
//   ([General] WarpOut=) at the end.
// - Chronosphere, Delta 6 (0.5): Chronoshift.WarpOut= and .WarpIn=, else
//   Warp_Out and Warp_In.
AnimTypeClass * Warp_Anim(TechnoTypeClass const * type, bool arriving, bool chronosphere, AnimTypeClass * fallback);
// TemporalClass's erasing: from Delta 6 (0.5) the type's WarpAway= when
// given, over the warhead's Temporal.WarpAway= (`fallback`). Before, the
// key was the chronosphere's (Warp_Anim) and `fallback` stands.
AnimTypeClass * Warp_Away(TechnoTypeClass const * type, AnimTypeClass * fallback);

// Forgets the types' keys (Library::Clear).
void Reset_Types();

// Shields (delta2shields.cpp): [ShieldTypes] and their sections (Strength=,
// Armor=, Powered=, AbsorbOverDamage=, SelfHealing(.Rate)=,
// Respawn(.Rate)=, BracketDelta=, IdleAnim(.OfflineAction,
// .TemporalAction)=, BreakAnim=, HitAnim=), [AudioVisual] Pips.Shield=
// and Pips.Shield.Building= (Read_Shield_Types, with [General]),
// [TechnoType] ShieldType= (a type no list names read from its own
// section there), [Warhead] PenetratesShield= and BreaksShield=.
void Read_Shield_Types(CCINIClass * ini);
void Read_Shield_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Shield_Warhead(WarheadTypeClass const * warhead, INIClass * ini);

// TechnoClass::ReceiveDamage, first: a standing, online shield takes the
// blow through its own armor (not PenetratesShield=, not a blow that
// ignores defenses). True when it took all of it (`damage` 0). Healing
// goes to a shield not full. BreaksShield= breaks it whatever is left;
// what passes a break goes on unless AbsorbOverDamage=. Modelled: the
// share of the blow the shield did not take goes on as the warhead's own
// damage.
bool Shield_Takes(TechnoClass * techno, int * damage, int distance, WarheadTypeClass * warhead, bool ignoreDefenses);

// TechnoClass::Update: a shield made full for a type that has one,
// offline (Powered=: low power for a Powered= building, EMP,
// deactivation), self-healing and respawning every Rate= game minutes
// (900 frames; 0 at once), its idle animation kept (looping, on the
// techno; hidden, paused or frozen as the actions say).
void Update_Shield(TechnoClass * techno);

// The armor the techno is aimed at with (targeting, weapon choice,
// threat): the shield's while it stands and is online, unless the
// warhead PenetratesShield=.
int Armor_Of(ObjectClass const * object, int armor, WarheadTypeClass const * warhead);

// TechnoClass::DrawHealthBar: the shield's pips over the health bar
// (`top` the health bar's offset; buildings' along their line of pips
// from `start`, `bars` long). Modelled: four pixels over, as Phobos'
// pip frames (Pips.Shield=: one value always, three by condition).
void Draw_Shield(TechnoClass const * techno, Point2D const * location, RectangleStruct const * bounds, int top);
void Draw_Building_Shield(TechnoClass const * techno, Point2D const & start, int bars, RectangleStruct const * bounds);

// A deploy or undeploy (DeploysInto=, UndeploysInto=): the new techno's
// shield the old one's share, or the share kept until a conversion back
// when the new type has none.
void Convert_Shield(TechnoClass const * from, TechnoClass const * to);

// The techno's end (its destructor); its shield's strength (-1 for none).
void Forget_Shield(TechnoClass const * techno);
int Shield_Strength(TechnoClass const * techno);
// Delta 4 (Phobos 0.4; the digital display): a shield's strength, its
// type's Strength= and its condition (0 green, 1 yellow, 2 red); false
// without one.
bool Shield_Numbers(TechnoClass const * techno, int * strength, int * maximum, int * condition);
// Delta 4 (Phobos 0.4): a standing shield's Tint.Color= (0xRRGGBB, -1 for
// none), Tint.Intensity= and Tint.VisibleToHouses=; false without a shield
// or a tint (delta4tint.cpp).
bool Shield_Tint(TechnoClass const * techno, int * color, double * intensity, int * houses);

// Forgets the shield types and every shield (Library::Clear).
void Reset_Shields();
// Delta 3 (Phobos 0.3): a warhead's Shield.AttachTypes=, RemoveTypes=
// (ReplaceOnly=, ReplaceNonRespawning=, MinimumReplaceDelay=,
// InheritStateOnReplace=), Shield.Respawn.* and Shield.SelfHealing.* on a
// techno it reached with positive Verses (Detonated).
void Shield_Warhead_Hit(WarheadTypeClass const * warhead, TechnoClass * techno);
bool Has_Shield_Keys(WarheadTypeClass const * warhead);
// Delta 3 (Phobos 0.3): whether a healing weapon of `warhead` wants the
// target for its shield (up and not full; not Shield.Penetrate=).
bool Shield_Wants_Heal(ObjectClass const * target, WarheadTypeClass const * warhead);

// Radiation (delta2radiation.cpp): [RadiationTypes] and their sections
// (RadDurationMultiple=, RadApplicationDelay(.Building)=, RadLevelMax=,
// RadLevelDelay=, RadLightDelay=, RadLevelFactor=, RadLightFactor=,
// RadTintFactor=, RadColor=, RadSiteWarhead=; modelled: a key not given
// the value the documentation lists) and [Radiation]
// RadApplicationDelay.Building= (Read_Radiation_Types, with [General]);
// [Weapon] RadType= (Radiation, [Radiation] itself, by default; a type no
// list names read from its own section there) and Rad.NoOwner= (no).
void Read_Radiation_Types(CCINIClass * ini);
void Read_Weapon_Rad(WeaponTypeClass const * weapon, INIClass * ini);

// BulletClass::Detonate, after Alpha 4's: a weapon of a type, or whose
// radiation has an owner (the firer's house unless Rad.NoOwner=), makes a
// tracked site (or adds to one of the same type and owner on the base
// cell); true then. False for gamemd's ApplyRadiationToCell.
bool Apply_Radiation(CellStruct const & cell, int spread, WeaponTypeClass const * weapon, TechnoClass const * firer);

// Around each RadSiteClass function that reads [Radiation]: a typed site
// runs with its type's values in the rules' place (Alpha 4's swap).
void Enter_Rad_Site(RadSiteClass const * site);
void Leave_Rad_Site();
// ~RadSiteClass: the site forgotten; the cell keeps another site beside a
// tracked one (null: gamemd's clearing).
RadSiteClass * Forget_Rad_Site(RadSiteClass const * site);

// FootClass::Update: gamemd's step takes the cell's level less what
// tracked sites left there (Plain_Rad_Level); Irradiate hurts with each
// type and owner every its RadApplicationDelay= frames: its level there
// (at most RadLevelMax=) times RadLevelFactor= from its RadSiteWarhead=,
// the owner's house as the attacking house (the kill scored; no
// experience: no attacking techno), sparing what the warhead's
// AffectsAllies= (Gamma 11's AffectsOwner=) and Gamma 1's
// AffectsEnemies= spare. TechnoClass::Update: Irradiate_Building does the
// same to a building every RadApplicationDelay.Building= frames (0
// never), gamemd's own sites by [Radiation]'s. Modelled: a building takes
// the most any of its foundation cells holds.
int Plain_Rad_Level(CellStruct const & cell, int level);
bool Irradiate(TechnoClass * techno);
bool Irradiate_Building(TechnoClass * techno);

// A tracked site's owner and type name (null for none).
HouseClass * Rad_Site_Owner(RadSiteClass const * site);
char const * Rad_Site_Type(RadSiteClass const * site);

// Forgets the types and the tracked sites (Library::Clear).
void Reset_Radiation();
// Delta 3 (Phobos 0.3): a site's invoker forgotten (TechnoClass's
// destructor): it no longer deals the damage.
void Forget_Rad_Invoker(TechnoClass const * techno);

// The controllers' and carriers' keys (delta2spawns.cpp): [TechnoType]
// MindControlRangeLimit= (cells; above 0 a victim farther away goes free,
// TechnoClass::Update), MultiMindControl.ReleaseVictim= (a controller of
// more than one node, full, may still capture: CaptureManagerClass::
// CanCapture asks Release_Victim; CaptureUnit frees its first victim with
// Release_First), Spawner.LimitRange= and Spawner.ExtraLimitRange= (the
// spawns' target dropped past the carrier's primary weapon's range and so
// many cells more; modelled: cells), Promote.IncludeSpawns= (the spawns
// as veteran as the carrier); [BuildingType] Powered.KillSpawns= (a
// Powered= building without power drops its spawns' target, and its
// spawns in the air destroy themselves with C4Warhead).
void Read_Control_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Release_Victim(TechnoClass const * controller);
void Release_First(CaptureManagerClass * manager);
void Update_Controls(TechnoClass * techno);
void Reset_Controls();

// The ore keys (delta2ore.cpp): [TerrainType] SpawnsTiberium.Type= (0),
// .Range= (1, CellSpread's rings: 1 is the 3x3 square; at most 11),
// .GrowthStage= (3) and .CellsPerAnim= (1), each of the last two one
// number or a range "low,high" (Read_Terrain_Keys). Spawn_Tiberium, where
// an animated ore tree spawns (TerrainClass::Update): for a type with any
// key, so many cells drawn at random (the scenario's generator) from
// those of the spread around it, not its own, where the ore can grow,
// each given the ore at a stage drawn from the range; true then. False:
// gamemd's spread to one of the eight neighbours. Delta 6 adds
// SpawnsTiberium.Particle= (a particle type, found or made by name): one
// at the centre of each cell given ore, through Ore_Particle (a seam for
// the tests; the scenario's particle system, 0xA8ED78, SpawnParticle).
void Read_Terrain_Keys(TerrainTypeClass const * type, INIClass * ini);
bool Spawn_Tiberium(TerrainClass * terrain);
extern void (*Ore_Particle)(ParticleTypeClass * type, CoordStruct const & where);
// The draw behind Spawn_Tiberium: the ore (`type`), up to `most` cells and
// their stages; -1 for a tree of no such type (gamemd's spread).
int Plan_Tiberium(TerrainClass const * terrain, int * type, CellStruct * cells, int * stages, int most);
// [TechnoType] OreGathering.Anims=, .FramesPerDir= (15), .Tiberiums= (0):
// UnitClass::DrawIt's gathering animation, for the ore under the
// harvester (the entry of its index in .Tiberiums=), is that animation's
// shape with so many frames a direction; OREGATH.SHP and 15 otherwise.
// Modelled: drawn with the same palette and flags as OREGATH.SHP.
void Read_Gathering_Keys(TechnoTypeClass const * type, INIClass * ini);
SHPStruct * Ore_Gather_Shape(UnitClass const * unit, SHPStruct * fallback);
int Ore_Gather_Frames(UnitClass const * unit);
void Reset_Ore();

// Interception (delta2intercept.cpp): [TechnoType] Interceptor=,
// Interceptor.(Elite)(Minimum)GuardRange= (cells) and [Projectile]
// Interceptable=. TechnoClass::Update: an Interceptor that is rearmed,
// on the map and working fires its primary weapon at the nearest enemy
// Interceptable projectile within its guard range (no farther than the
// weapon's range) and not within its minimum one (Update_Interceptor;
// the weapon is meant to be Inviso= and AA=). BulletClass::Detonate:
// Interceptor_Hit marks the projectile the interceptor's shot hit;
// BulletClass::Update: Intercepted, and the projectile goes off where it
// is and is removed. Modelled: an elite range of 0 is the normal one;
// only projectiles whose firer lives and is no ally are aimed at;
// interceptors fire whatever else they do.
// With Delta 3 (Phobos 0.3): Interceptor.Weapon= (0 or 1),
// Interceptor.CanTargetHouses= (enemies; a dead firer's projectile by the
// firer's house), Interceptor.(Rookie|Veteran|Elite)(Minimum)GuardRange=
// (each rank's over the plain key; elite falls back to veteran),
// Interceptor.DeleteOnIntercept=, .WeaponOverride=,
// .WeaponReplaceProjectile=, .WeaponCumulativeDamage=, .KeepIntact= and
// [Projectile] Interceptable.DeleteOnIntercept=, .WeaponOverride=,
// Armor= with gamemd's Strength=. Only an interceptor with no target
// scans; a warhead doing nothing to an armored projectile, or a shot not
// AA= (in the air) or AG= (below), is not tried. Interceptor_Hit (with the
// shot): an armored projectile loses the shot's damage against its armor
// (MapClass::GetTotalDamage) and is intercepted once its strength is 0 or
// less (at once with none). Intercept_Fate (BulletClass::Update, after
// Intercepted): the override weapon (the interceptor's, else the
// projectile's) gives the warhead and damage (added with cumulative), the
// interceptor's replaces the type and speed too; then it flies on (kept
// intact; not aimed at again), is deleted (the interceptor's
// DeleteOnIntercept= when given, else the projectile's) or goes off where
// it is. Without Delta 3 always Fate_Detonates.
enum { Fate_Flies = 0, Fate_Detonates = 1, Fate_Deleted = 2 };
void Read_Interceptor_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Interceptable(BulletTypeClass const * type, INIClass * ini);
BulletClass * Intercept_Target(TechnoClass * techno);
bool Update_Interceptor(TechnoClass * techno);
void Interceptor_Hit(TechnoClass const * firer, AbstractClass const * target, BulletClass const * shot = 0);
bool Intercepted(BulletClass const * bullet);
int Intercept_Fate(BulletClass * bullet);
// Whether the bullet going off is the last one Intercepted answered yes
// for (Delta 3's Crit.SuppressWhenIntercepted=).
bool Was_Intercepted(BulletClass const * bullet);
void Forget_Bullet(BulletClass const * bullet);
void Reset_Interception();

// Sidebar (delta2ui.cpp). The harvester counter: uimd.ini [Sidebar]
// HarvesterCounter.Show=, .Label= (a CSF label, <none> for U+26CF),
// .ConditionYellow= and .ConditionRed= (shares, "99%" or 0.99);
// [TechnoType] Harvester.Counted= (unset: Harvester= units and Enslaves=
// types); [Side] Sidebar.HarvesterCounter.Offset=, .ColorYellow=,
// .ColorRed=. TabDataClass::Draw prints Label, active/total beside the
// credits (Draw_Harvester_Counter), in yellow or red when the active
// share is at or under the conditions; TabDataClass::Update redraws on a
// change (Counter_Changed). Modelled: placed 50 pixels right of the
// credits' centre; a counted building is active while working (no EMP,
// not deactivated, powered when Powered=), a unit while harvesting or
// unloading. Delta 6 (Phobos 0.5): [Side] .ColorGreen= above
// ConditionYellow (unset: the text's own), .HideMaxValue= (only the
// working count) and .OnlyMaxValue= (only the total; Counter_Numbers).
// Producing progress: uimd.ini [Sidebar] ProducingProgress.Show=, [Side]
// Sidebar.ProducingProgress.Offset=; ShapeButtonClass::Draw puts a frame
// of TAB0xPP.SHP over tab x (Draw_Tab_Progress) for the furthest primary
// factory of the tab (Tab_Progress_Frame; modelled: the stage's share
// of the frames).
// Hotkeys (Add_UI_Commands, TXT_INTERFACE): NextIdleHarvester selects and
// centres the next of the player's counted technos that guards, sleeps
// or has no mission (Next_Idle_Harvester); DumpObjectInfo, only with
// [GlobalControls] DebugKeysEnabled=yes, logs the hovered or last
// selected object (Dump_Target, Dump_Object_Info) and shows its first
// line. Names and descriptions from TXT_NEXT_IDLE_HARVESTER(_DESC) and
// TXT_DUMP_OBJECT_INFO(_DESC), with English fallbacks.
void Read_UI_Keys(INIClass * ui);
void Read_UI_Techno_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_UI_Rules(CCINIClass * ini);
bool Harvesters(int * active, int * total);
bool Counter_Changed();
unsigned Counter_Color(unsigned normalColor);
int Counter_Numbers(); // 0 active/total, 1 active only, 2 total only
void Draw_Harvester_Counter(unsigned normalColor);
int Tab_Progress_Frame(int tab, int frames);
void Draw_Tab_Progress(ShapeButtonClass const * button, Surface * surface, Point2D const & where,
	RectangleStruct const & bounds);
bool Progress_Changed();
TechnoClass * Next_Idle_Harvester(ObjectClass const * after);
ObjectClass const * Dump_Target();
bool Dump_Object_Info(ObjectClass const * object, char * line, unsigned size);
// [GlobalControls] DebugKeysEnabled= in the series (Delta 3's Display
// Damage Numbers asks it too).
bool Debug_Keys_Enabled();
void Add_UI_Commands();
// A hotkey command of the library's (the TXT_INTERFACE category; the
// labels' English when the CSF lacks them).
void Add_Command(char const * name, char const * label, WideChar const * labelText, char const * description,
	WideChar const * descriptionText, void (*run)());
void Reset_UI();

// Team scripts and stationary vehicles (delta2scripts.cpp). TeamClass's
// script step, after Gamma 12's: 71,n Timed Area Guard (the members guard
// the area for n seconds, 15 frames each, on the team's guard timer),
// 72,0 Load Onto Transports (each member a transport of the team can
// carry is sent into the first with room, Size= against Passengers= and
// no more than SizeLimit=; the step ends, action 43 waits) and 73,0 Wait
// until ammo is full; Phobos 0.2's numbers (0.3 renumbered them).
// [VehicleType] Speed=0 (0.2.1): a stationary vehicle takes no
// destination (UnitClass::SetDestination), and the player's cursor and
// its turret are a deployed IsSimpleDeployer's (UnitClass's mouse
// actions, UnitClass::Update). Modelled: stationary only when Speed= is
// given as 0 or less (gamemd's default speed is 0 too).
bool Script_Step(TeamClass * team, ScriptActionNode const & node, bool firstPass);
void Read_Stationary(TechnoTypeClass const * type, INIClass * ini);
bool Stationary(TechnoClass const * techno);
void Reset_Scripts();

// Waypoints 702 to 2147483647 (delta2waypoints.cpp; gamemd 0 to 701):
// [Waypoints] keys past 701 (ReadWaypoints, WriteWaypoints), kept beside
// ScenarioClass::Waypoints and asked by its waypoint functions; letter
// names past ZZ (AAA is 702, Waypoint::Name and Index). Each answers
// "not mine" (false, -1, null) for 0 to 701 or without the series.
// Modelled: like all library state, not in saved games.
bool Far_Waypoint(int index, CellStruct * cell);
int Far_Defined(int index);
bool Set_Far_Waypoint(int index, CellStruct const & cell);
bool Clear_Far_Waypoint(int index);
void Clear_Far_Waypoints();
void Read_Far_Waypoints(INIClass & ini);
void Write_Far_Waypoints(INIClass & ini);
char const * Far_Waypoint_Name(int index);
int Far_Waypoint_Index(char const * name);
CellClass * Waypoint_Cell(int index, CellStruct const * waypoints);
int Far_Waypoint_Count();

// Ares' GenericWarhead super weapons (Gamma 1, Generic_Warhead): the
// warhead's Delta 2 keys go off too (Detonated; 0.2). Modelled: with no
// CellSpread=, on the first techno of the target cell.
void Generic_Warhead_Detonated(WarheadTypeClass * warhead, CoordStruct const & where, TechnoClass * firer,
	CellStruct const & cell);

} // namespace Delta2
} // namespace Library
