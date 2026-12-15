#pragma once
// Not game functions: library Gamma 6, Ares 0.6 (2014-04-03), 0.7
// (2014-07-03) and 0.8, series A6, from the releases' documentation each
// diffed against the one before (docs/LIBRARIES.md, "Gamma 6"). Gamma 6
// carries Gamma 5 to 1: `Gamma5::In_Series()` and the earlier ones hold
// for it, and what 0.6 to 0.8 changed asks for the series here.

#include "core/basicstructures.h"
#include "runtime/structures.h"

#include <vector>

class AbstractClass;
class AircraftClass;
class AnimClass;
class AnimTypeClass;
class BSurface;
class BuildingClass;
class BuildingTypeClass;
class BulletClass;
class BulletTypeClass;
class CCINIClass;
class CellClass;
class ConvertClass;
class FactoryClass;
class FootClass;
class HouseClass;
class INIClass;
class InfantryClass;
class InfantryTypeClass;
class ObjectClass;
class ParticleSystemTypeClass;
class Randomizer;
class RulesClass;
class SuperClass;
struct SHPStruct;
class SuperWeaponTypeClass;
class TechnoClass;
class TechnoTypeClass;
class TerrainClass;
class UnitClass;
class UnitTypeClass;
class WarheadTypeClass;
class WeaponTypeClass;

namespace Library {
namespace Gamma6 {

// Whether a Gamma series of 6 or later is chosen.
bool In_Series();

// Read with the techno type and the rules' (a game mode's, a map's)
// [General], after Gamma 5's (Library's readers).
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
void Read_General(CCINIClass * ini);
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);

// Forgets what was read (Library::Clear).
void Reset();

// 0.6's fixes (bugfixes/type1, bugfixes/type2; gamma6fixes.cpp). Each
// answers gamemd's way outside the series.
// - Red_Refuses (BuildingClass::CanBeOccupiedBy's red-health test): a
//   building that keeps its occupants at red health (TechLevel other than
//   -1, a Battle Bunker) takes new ones too; the neutral ones that throw
//   them out (BuildingClass::UpdateGarrisonOwner) still refuse.
// - Ivan_Grinder_Action (InfantryClass::MouseOverObject, before the
//   Grinder test): an Ivan's IvanBomb action over a Grinder of a friend,
//   without force fire, is Select, which that test turns into gamemd's
//   Grinder answer (the player's own: enter; an ally's: no entry). An
//   enemy's Grinder keeps the bomb.
// - Factory_Shelters (UnitClass::ReceiveDamage): a vehicle on the cell of
//   the weapons factory it is linked to takes no damage, except on a
//   UnitRepair one (the shipyard) that is repairing (Mission::Repair).
// - Engineer_Anim_Down (BuildingClass::PlayAnim): an animation that
//   replaces one of a NeedsEngineer building without its engineer stops
//   as DisableStuff stopped it (a Powered slot), when the type's own
//   Powered= did not stop it already (the damaged art at yellow health).
// - Counted_Twice (HouseClass::IsAtBuildLimit): 1 for the vehicle or
//   soldier in the factory when the house already counts it as owned (a
//   BuildLimit above zero); the queue counts once.
// - Only_Cloaking (TechnoClass::PointerExpired and the bomb list in
//   AbstractClass::AnnounceExpiredPointer): a techno that disappears as
//   it cloaks (Gamma5::Is_Disappearing, not removed) keeps its spawns,
//   its spawns their carrier, and the bomb it planted its owner.
// - Retaliation_Target (BuildingClass::ReceiveDamage): a building hit by
//   a passenger firing from an open-topped transport takes the transport
//   as its target.
// - Super_Weapons_Allowed (0.8; for Unsorted::SWAllowed in HouseClass::
//   CanBuild, the AI's base planning and building choice, the super
//   weapons' availability and their grant on placing): the lobby's super
//   weapons option, or a campaign in the series (the option reaches only
//   the other games there, as MCVRedeploy).
// - Wrench_Hidden (0.8; TechnoClass::DrawExtras, the wrench over a
//   building being repaired): none while it is being warped out, or while
//   it is cloaked, but to the observer. Modelled: cloaked is the cloak
//   state's fully cloaked; the owner sees no wrench either, as the page
//   reads.
// - Note_Launch (SuperClass::Launch, first) and Defend_After
//   (HouseClass::Fire_SW, the AI houses' DefendAgainstSuperWeapon; 0.8):
//   gamemd asks every house to defend whatever ClickFire did; in the
//   series only after a launch (ClickFire's own answer is false after
//   some launches, ManualControl= ones, so the launches are counted).
// Modelled: the open-topped exploit read as the defence taking the
// passenger (in the transport, no target) at each hit, the page naming
// no mechanism; the shipyard's repair is its Repair mission; the loose
// shapes need nothing (FileSystem::Free_Pip_Shapes frees a plain block,
// as the carbon copy reads the executable's intent).
bool Red_Refuses(BuildingClass const * building);
int Ivan_Grinder_Action(InfantryClass const * infantry, ObjectClass const * object, int action, bool forceFire);
bool Factory_Shelters(BuildingClass const * link);
bool Engineer_Anim_Down(BuildingClass const * building, int slot);
int Counted_Twice(FactoryClass const * factory, TechnoTypeClass const * type);
bool Only_Cloaking(AbstractClass const * object, bool removed);
ObjectClass * Retaliation_Target(ObjectClass * attacker);
bool Super_Weapons_Allowed();
bool Wrench_Hidden(BuildingClass const * building);
void Note_Launch();
int Launches();
bool Defend_After(int launches);

// 0.6's small tags (gamma6tags.cpp), read by Read_Techno_Type
// (Read_Tag_Keys) and Read_Warhead_Type.
// - Air_Rate (FootClass::Update, after the walk and idle frames):
//   [TechnoType] AirRate= (0 off) of a foot in the air, which then steps
//   its frame every AirRate frames, over WalkRate= and IdleRate=.
// - No_Crash_Spin (FootClass::Crash, after the tumble's draws): an
//   aircraft with [AircraftType] CrashSpin=no glides down, no tumble.
// - Driver_Spared (Gamma2::Kill_Driver): [Warhead]
//   KillDriver.KillBelowPercent= (100%); a vehicle above it only takes the
//   damage.
// - Protect_Duration (Gamma2::Protect): the super weapon's protection
//   times the type's [BuildingType] ForceShield.Modifier= (100%) for
//   Type=ForceShield, IronCurtain.Modifier= (Gamma 2's) for
//   Type=IronCurtain; 0% or less: none.
// - Max_Affect (MapClass::DamageArea, before the damage): [Warhead]
//   CellSpread.MaxAffect= (-1 no limit), the most hits one object takes
//   from one blast; its nearest are kept (the earlier of two as near).
// - Local_Drain (HouseClass::UpdatePower, for a drained building that
//   gives power): -1 unless the drainer's or the building's [TechnoType]
//   Drain.Local= (no) says yes (gamemd: the house's whole output goes);
//   else the power taken from the house: the building's output, limited by
//   the drainer's Drain.Amount= (0), then the building's (positive: the
//   most; negative: the least). The house is then not drained; its output
//   stops at 0. Modelled: the start is the building's output as it
//   stands (Ares says its Power=).
// Modelled: KillBelowPercent as 0.7 words it (at the level the driver
// dies; 0.6's "below" would spare a whole unit at the 100% default); the
// Iron Curtain super weapon's IronCurtain.Modifier= from 0.6's super
// weapon page.
void Read_Tag_Keys(TechnoTypeClass const * type, INIClass * ini);
int Air_Rate(FootClass const * foot);
bool No_Crash_Spin(FootClass const * foot);
bool Driver_Spared(UnitClass const * vehicle, WarheadTypeClass const * warhead);
int Protect_Duration(TechnoClass const * techno, int duration, bool shield);
int Max_Affect(WarheadTypeClass const * warhead);
int Local_Drain(BuildingClass const * building);
void Reset_Tags();

// 0.7's projectile keys (gamma6projectiles.cpp), read by Read_Bullet_Type
// and Read_Weapon_Type, and [Warhead] PreventScatter= (gamma6tags.cpp).
// - Scatter_Draw (TechnoClass::Fire, the draw of an Inaccurate=yes
//   Arcing=yes projectile): [Projectile] BallisticScatter.Min= and .Max=
//   (cell ranges); a key not given keeps gamemd's end (Min: 0 for
//   FlakScatter=yes Inviso=no, else BallisticScatter / 2; Max:
//   BallisticScatter); false without either key (gamemd draws). The
//   extra scatter of FlakScatter=yes Inviso=yes (BulletClass::MoveTo)
//   stays the global's ("not customizable yet").
// - Fuel_Up (BulletClass::MoveTo, once the place to reach is set) and
//   Burn_Fuel (BulletClass::Update, after the flight step): a [Projectile]
//   Ranged=yes projectile goes off where it is once it has flown its
//   weapon's [Weapon] ProjectileRange= (390 cells). Modelled: the distance
//   is the flight's own (each frame's step), kept in the projectile's
//   Range (saved with it, unused by gamemd).
// - Prevent_Scatter: [Warhead] PreventScatter= (no). gamemd scatters on
//   an attack in three places: a soldier an attacker hurts
//   (InfantryClass::ReceiveDamage: the warhead), the cell an aircraft
//   fires at (its weapon at the target: Holds_Scatter) and the cell a
//   soldier fires at with a primary weapon slower than Incoming (the
//   primary's warhead, as gamemd asks the primary's speed).
void Read_Bullet_Keys(BulletTypeClass const * type, INIClass * ini);
void Read_Weapon_Keys(WeaponTypeClass const * weapon, INIClass * ini);
bool Scatter_Draw(BulletTypeClass const * type, Randomizer & random, int * draw);
int Projectile_Range(WeaponTypeClass const * weapon);
void Fuel_Up(BulletClass * bullet);
bool Burn_Fuel(BulletClass * bullet, CoordStruct const & to);
bool Prevent_Scatter(WarheadTypeClass const * warhead);
bool Holds_Scatter(TechnoClass * attacker);
void Reset_Projectiles();

// 0.7's split and airburst projectiles (gamma6splits.cpp). Read_Split_Keys
// (Read_Bullet_Keys): [Projectile] Splits=, RetargetAccuracy= (0.0),
// AirburstSpread= (1.5 cells), AroundTarget= (Splits= when not given).
// Burst (BulletClass::Detonate, before gamemd's airburst; true when it
// did the burst): a Splits=yes projectile (Airburst= or not) sends Cluster=
// projectiles of its AirburstWeapon (that weapon's Damage, Warhead, Speed
// and Bright), each at the original target when a draw falls under
// RetargetAccuracy, else at an enemy of the firer's house within two cells
// (picked at random), else at a random cell of the 7 by 7 around; an
// Airburst=yes one with another AirburstSpread or AroundTarget=yes bombs
// every cell within AirburstSpread as gamemd's 3 by 3 does. Around the
// original target with AroundTarget, else where it went off. Each
// projectile leaves as gamemd's bomblets do. Modelled: the enemy search
// (an object on a cell, techno, alive, on the map), the draws (the
// scenario's numbers) and the launch.
void Read_Split_Keys(BulletTypeClass const * type, INIClass * ini);
bool Splits(BulletTypeClass const * type);
bool Burst(BulletClass * bullet);
// gamemd's bomblet launch (BulletClass::Detonate's airburst) from `from`:
// falling at the weapon's Speed / 10, turned at random (Delta 4's bursts
// too).
void Drop_Bomblet(BulletClass * made, CoordStruct const & from, WeaponTypeClass const * weapon);
void Reset_Splits();

// 0.7's civilian enemies and team retaliation (gamma6civil.cpp), read by
// Read_Techno_Type (Read_Civil_Keys) and Read_General.
// - Civilian_Enemy (TechnoClass::CanAutoTargetObject, over gamemd's two
//   neutral tests: a MultiplayPassive owner in multiplayer, an
//   Insignificant=yes type): a [TechnoType] CivilianEnemy=yes target, or
//   a civilian's (MultiplayPassive owner) whose target belongs to a house
//   allied with the searcher's when [CombatDamage] AutoRepel= (a computer
//   player's searcher) or PlayerAutoRepel= (a human's) says yes. Modelled:
//   both tests lifted (the page: "considered an enemy").
// - Team_Retaliate (TeamClass::TookDamage, its end, where gamemd only
//   asks the source what it is): with [General] TeamRetaliate=yes the
//   armed members without a target take the offender. Left out, as the
//   page says: aircraft, ConsideredAircraft=yes units and parasites inside
//   a victim, on either side (modelled: both); an allied offender. A
//   member's target stands (not reset by a second offender).
void Read_Civil_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Civil_General(CCINIClass * ini);
bool Civilian_Enemy(TechnoClass * searcher, TechnoClass * target);
void Team_Retaliate(FootClass * first, HouseClass const * owner, ObjectClass * source);
void Reset_Civil();

// 0.7's airstrike voices and 0.8's EnemyWrench= (gamma6voices.cpp), read
// by Read_Techno_Type (Read_Voice_Keys) and Read_General.
// - Airstrike_Voice (AirstrikeClass: the attack voice when the flight is
//   made, the abort sound when the designator goes): [TechnoType]
//   VoiceAirstrikeAttack= / VoiceAirstrikeAbort= of the designator, then
//   of the flight's first aircraft, over the [AudioVisual] global
//   (`live`); a name that is no sound is not given. (The page's "empty
//   sound", to silence one, is a sound entry that plays nothing: gamemd's
//   loader keeps no empty value.)
// - Enemy_Wrench_Hidden (in Wrench_Hidden): [General] EnemyWrench=no
//   hides the wrench from a player not allied with the owner; an observer
//   sees it.
void Read_Voice_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Voice_General(CCINIClass * ini);
int Airstrike_Voice(TechnoClass const * designator, FootClass const * flight, bool abort, int live);
bool Enemy_Wrench_Hidden(BuildingClass const * building);
void Reset_Voices();

// 0.7's deactivated units (gamma6dim.cpp), read by Read_General.
// - Deactivated_Light (UnitClass's voxel draw, in place of gamemd's half):
//   the first reason that holds: EMP ([AudioVisual] DeactivateDimEMP=,
//   0.8), no operator (Gamma 1's Operator=: DeactivateDimOperator=, 0.65),
//   no power (a PoweredUnit=yes type without a control centre, Gamma 2's
//   PoweredBy=: DeactivateDimPowered=, 0.5); another reason (a killed
//   driver) keeps gamemd's half. SHP vehicles were never dimmed.
// - No_Sparks (UnitClass::Update's sparks of a deactivated unit): true
//   unless the unit is unpowered (0.7: EMP and Operator no longer spark).
int Deactivated_Light(UnitClass const * unit, int light);
bool No_Sparks(UnitClass const * unit);
void Read_Dim_General(CCINIClass * ini);
void Reset_Dim();

// 0.7's damage particle systems and aircraft smoke (gamma6particles.cpp),
// read by Read_Techno_Type (Read_Particle_Keys).
// - Damage_Sparks (TechnoClass::Update's sparks, over the type's
//   DamageSparks field): [TechnoType] DamageSparks= (Cyborg= for an
//   InfantryType, no otherwise; gamemd cleared the field on a read without
//   the section).
// - Damage_System_Count / Damage_System (the list Update draws sparks
//   from, the list ReceiveDamage draws smoke from): DamageSparksParticle
//   Systems= / DamageSmokeParticleSystems= in place of the type's
//   DamageParticleSystems that behave as sparks / smoke; -1 when not
//   given.
// - Smoke_Chance / Smoke_Anim (AircraftClass::Update's smoke trail):
//   [AircraftType] Smoke.ChanceRed= (10), Smoke.ChanceDead= (80, no
//   health left), Smoke.Anim= (SGRYSMK1, found once at the read).
void Read_Particle_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Damage_Sparks(TechnoTypeClass const * type);
int Damage_System_Count(TechnoTypeClass const * type, bool sparks);
ParticleSystemTypeClass * Damage_System(TechnoTypeClass const * type, bool sparks, int index);
int Smoke_Chance(AircraftClass const * aircraft, int live);
bool Smoke_Anim(AircraftClass const * aircraft, AnimTypeClass ** anim);
void Reset_Particles();

// 0.8's berserk reload and ApplyDamage= (gamma6combat.cpp), read by
// Read_Techno_Type (Read_Combat_Keys), Read_Weapon_Type (Read_Damage_Keys)
// and Read_General.
// - Berserk_ROF (TechnoClass::Fire, a berserk firer's reload in place of
//   gamemd's half): [TechnoType] Berserk.ROFMultiplier=, else
//   [CombatDamage] BerserkROFMultiplier= (0.5).
// - No_Damage (TechnoClass::Fire, the shot's damage zeroed): [Weapon]
//   ApplyDamage=no; not given, gamemd's IsSonic=yes or
//   UseFireParticles=yes.
void Read_Combat_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Damage_Keys(WeaponTypeClass const * weapon, INIClass * ini);
void Read_Combat_General(CCINIClass * ini);
int Berserk_ROF(TechnoClass const * techno, int rof);
bool No_Damage(WeaponTypeClass const * weapon);
void Reset_Combat();

// 0.8's super weapon range limits (gamma6range.cpp), read by
// Library::Read_Super_Weapon_Type (Read_Range_Keys) and Read_Techno_Type
// (Read_Designator_Keys). Out_Of_Range (Gamma 1's Super_Action, the
// player's cursor: NoCursor; the AI makes no range checks, as the page
// says): SW.RangeMaximum= and SW.RangeMinimum= (cells, centre cell to
// cell; below 0, no check) need one of the firer's live buildings granting
// the weapon (SuperWeapon=, SuperWeapon2= or an upgrade's) within both;
// SW.Designators= (TechnoTypes) or SW.AnyDesignator=yes need one of the
// firer's live designators with the cell within its DesignatorRange=
// (cells; default Sight=). Type-specific defaults (EMPulse's) come with
// those types.
void Read_Range_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
void Read_Designator_Keys(TechnoTypeClass const * type, INIClass * ini);
int Designator_Range(TechnoTypeClass const * type);
bool Out_Of_Range(SuperWeaponTypeClass const * type, HouseClass const * firer, CellStruct const & cell);
// The designator part alone (Delta 3's LaunchSW.IgnoreDesignators=no).
bool Undesignated(SuperWeaponTypeClass const * type, HouseClass const * firer, CellStruct const & cell);
// Whether `kind` designates for the weapon (SW.Designators= lists it, or
// SW.AnyDesignator=yes; Delta 4's range circles).
bool Designates(SuperWeaponTypeClass const * type, TechnoTypeClass const * kind);
void Reset_Range();

// 0.8's Force Shield eligibility (gamma6tags.cpp): Shield_Refused (Gamma
// 1's Super_Action, the player's cursor; Alpha 3's AI_Fire_As, the AI's
// shield) for a Type=ForceShield weapon at a cell whose first building has
// [BuildingType] ForceShield.Modifier= of 0% or less.
bool Shield_Refused(SuperWeaponTypeClass const * type, CellStruct const & cell);

// 0.8's napalm animations (gamma6fires.cpp). Expired (AnimClass::Update,
// as the animation's last loop ends with no Next=): Expiry_Fires' fires,
// each a new animation of the expiring one's house; a Scorch= fire also
// follows the expiring one's object. Expiry_Fires: [Animation] Scorch=yes
// (without Flamer=) gives an [AudioVisual] SmallFire= where the animation
// is; Flamer=yes a SmallFire= close by, half the time another farther
// off and half the time a LargeFire= between (ModEnc's Tiberian Sun
// counts; the reaches modelled); none on water, beach, ice or rock, none
// when the fire is not set (Tiberian Sun crashed). At most three.
struct ExpiryFire
{
	AnimTypeClass * Type;
	CoordStruct Where;
	bool Attached;
};
int Expiry_Fires(AnimTypeClass const * type, CoordStruct const & here, Randomizer & random, ExpiryFire * fires);
void Expired(AnimClass * anim);

// 0.8's forest fires (gamma6forest.cpp). Sparked (TerrainClass::
// ReceiveDamage, a hit the tree lives through): Sets_Alight, a Sparky=yes
// and Wood=yes warhead with damage on an [TerrainType] IsFlammable=yes
// tree, ignites it (TerrainClass::Ignite: wood, no ore, the first two
// [AudioVisual] TreeFire= animations). Burn_Trees (the main loop, after
// LogicClass::Update; YR's trees have no update of their own): each
// burning tree's Fire_Spread, one frame in a hundred, gives every
// terrain object of the eight cells around a [General] TreeFlammability=
// chance, then ignites the IsFlammable=yes ones not yet alight (at most
// Most_Caught). Burning down is gamemd's (the fire's damage, then
// Extinguish).
enum { Most_Caught = 16 };
bool Sets_Alight(TerrainClass const * tree, WarheadTypeClass const * warhead, int damage);
void Sparked(TerrainClass * tree, WarheadTypeClass const * warhead, int damage);
int Fire_Spread(TerrainClass const * tree, Randomizer & random, TerrainClass ** caught);
void Burn_Trees();

// 0.8's academies (gamma6academy.cpp), read by Read_Techno_Type
// (Read_Academy_Keys, building types). Academy (the Init promotions of
// UnitClass, its constructor's too, InfantryClass, AircraftClass and
// BuildingClass, after gamemd's own): a Trainable=yes object's Veterancy
// raised to Academy_Bonus, the best of its owner's live academies'
// [BuildingType] Academy.InfantryVeterancy= (infantry, Organic=yes
// vehicles), .AircraftVeterancy= (aircraft, ConsideredAircraft=yes
// vehicles), .VehicleVeterancy= (other vehicles) or .BuildingVeterancy=
// (no stacking; at most elite, 2.0), for types in Academy.Types= (empty:
// all) and not in Academy.Ignore=; a higher level stays.
void Read_Academy_Keys(TechnoTypeClass const * type, INIClass * ini);
double Academy_Bonus(TechnoClass const * techno);
void Academy(TechnoClass * techno);
void Reset_Academy();

// 0.8's mod information (gamma6version.cpp). Read_Version (Gamma 2's
// Read_Settings, as uimd.ini is read for the UI): [VersionInfo] Name=
// (Yuri's Revenge) and Version= (1.001), at most 63 characters each,
// then a debug log line with both (shown nowhere else, as the page says).
void Read_Version(INIClass * ui);
char const * Mod_Name();
char const * Mod_Version();
void Reset_Version();

// 0.7's loading themes (gamma6theme.cpp). Read_Country_Themes (Read_General:
// [Country] LoadingTheme=), Read_Map_Theme (ScenarioClass::StartScenario,
// the mission file it reads for its movie: [Basic] LoadingTheme=).
// Loading_Theme (StartScenario's theme, in place of LOADING's index): a
// mission (GameMode 0) its map's, a match the local player's country's
// (NodeNameType::Array's first); none: -1, no music; not given: `fallback`.
void Read_Country_Themes(CCINIClass * ini);
void Read_Map_Theme(INIClass * map);
int Loading_Theme(int fallback);
void Reset_Theme();

// 0.7's side dialog backgrounds (gamma6dialog.cpp). Read_Side_Dialogs
// (Read_General): [Side] DialogBackground.Image= (an SHP) and
// DialogBackground.Palette= (a PAL). Side_Dialog (OwnerDraw's dialog
// painting in game, after gamemd's and Alpha 8's choice): with both given
// and both files there, the side's, loaded once (Library::Clear frees
// them); else false, the choice stands. Dialog_File: a name as read.
void Read_Side_Dialogs(CCINIClass * ini);
char const * Dialog_File(int side, bool image);
bool Side_Dialog(int side, SHPStruct *& shape, ConvertClass *& convert);
void Reset_Dialog();

// 0.7's score screens (gamma6score.cpp). Read_Side_Scores (Read_General):
// [Side] CampaignScore.Background=, .Transition=, .Animation=, .Palette=,
// .UnderParTheme=, .OverParTheme=; MultiplayerScore.Background=,
// .Palette=, .Bars=, .WinTheme=, .LoseTheme=; GraphicalText.Image=,
// .Palette=. Campaign_Score_File (OwnerDraw's score art: 0 the
// background, 1 the transition, 2 the animation, 3 the palette) and
// Multiplayer_Score_File: the side's name at every screen size, else
// `fallback`. Score_Bar_File: the side's bar name (every ~~ the bar's
// 01 to 10); Score_Bar (LoadScreen::Bar_Picture): its picture, loaded when
// first asked; null without one or its file. The themes (the mission
// score's under or over par; the match score's won, the local player's
// IsWinner, or lost): the local player's side's, none -1, else `fallback`.
// Text_Shape, Text_Convert (the tactical view's banner): the local
// player's side's, loaded once, else `fallback`.
void Read_Side_Scores(CCINIClass * ini);
char const * Campaign_Score_File(int side, int which, char const * fallback);
char const * Multiplayer_Score_File(int side, bool palette, char const * fallback);
bool Score_Bar_File(int side, int bar, char * name, int size);
BSurface * Score_Bar(int side, int bar);
int Campaign_Score_Theme(bool underPar, int fallback);
int Multiplayer_Score_Theme(int fallback);
SHPStruct * Text_Shape(SHPStruct * fallback);
ConvertClass * Text_Convert(ConvertClass * fallback);
void Reset_Score();

// CellSpread past 11 (new/cellspread; gamma6spread.cpp). Spread_Cells, in
// MapClass::DamageArea for its ring (CellSpread + 0.99, truncated), after
// Alpha 4's: in the series, for a ring past 10, the count and cells to
// walk, true. They are gamemd's offsets through ring 10, then rings 11 to
// Widest_Ring (255; a wider ring takes it) of the cells whose longer side
// plus half the shorter (truncated) is the ring, the rule gamemd's table
// follows through ring 10, rows from the top, each row from the left. Ares
// replaced the table, whose ring 11 has errors (Alpha 4's note): ring 11
// is the rule's here too. False otherwise (gamemd's table). Modelled: the
// widest ring is the library's (Ares names none); the library's own area
// effects measure a circle over the technos already, with no limit.
bool Spread_Cells(int ring, int * count, CellStruct const ** cells);
int Widest_Ring();
// Sight past 10 (new/sight; gamma6spread.cpp), in MapClass::RevealArea1
// and RevealArea2 (the reveal walk, gamemd's cap 10) and RevealArea3 (the
// shroud pictures, cap 11): in the series Reveal_Cap is Widest_Ring less
// 3 (the pictures go 3 rings further) and Picture_Cap Widest_Ring;
// gamemd's caps otherwise. Past a walk's own cap, Spread_Count,
// Spread_Table and Spread_Steps answer the wide cells (Spread_Cells')
// and a step table beside them (gamemd's CellSpreadInwardStep for rings
// 0 to 10, then one cell toward the centre: along the longer axis when it
// is more than twice the shorter, else diagonally, the rule gamemd's
// table follows); gamemd's tables up to it. Sight_Circle: past 10 no
// distance cut, so the field is the rings' octagon, as Ares documents;
// gamemd's circle up to 10. Modelled: the widest sight (252), the steps
// past ring 10.
int Reveal_Cap();
int Picture_Cap();
int Spread_Count(int ring, int cap);
CellStruct const * Spread_Table(int ring, int cap);
CellStruct const * Spread_Steps(int ring, int cap);
int Sight_Circle(int radius);

// Tech structures return to neutral (new/techstructures;
// gamma6return.cpp). [General] ReturnStructures= (no) and [BuildingType]
// Returnable= (ReturnStructures=; 0.6's page labels it [General], 0.7's
// [BuildingType]). Note_Owner (BuildingClass::SetOwningHouse, as it
// changes hands) notes the first MultiplayPassive=yes house a building
// leaves; Return_Building (HouseClass::DestroyAll, before the damage)
// gives such a Returnable building of the defeated house back to it,
// outside campaigns (its occupants die with their house), and the walk
// spares it. Forget_Techno (~TechnoClass) drops the note. Modelled: the
// initial owner is the passive house it was first taken from (captured or
// garrisoned); skirmish counts as multiplayer.
void Read_Return_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Return_General(CCINIClass * ini);
void Note_Owner(TechnoClass const * building, HouseClass const * from);
bool Return_Building(TechnoClass * techno, HouseClass const * defeated);
void Forget_Techno(TechnoClass const * techno);
void Reset_Return();

// Spawners (new/spawners; gamma6spawns.cpp). Launch_From_Carrier
// (AircraftClass::Unlimbo): a spawn that is no missile, of a carrier in
// the air, starts at the launch point (gamemd: on the ground the first
// time, at its flight level after). Home_Cell (the spawn manager's send
// home): a carrier in the air is reached through its cell (gamemd's
// AircraftClass::SetDestination drops a destination in the air, and the
// spawn wanders); none for one on the ground. The spawn docks as in
// gamemd, in the carrier's cell less than 20 leptons above it: a spawn
// flying lower than the carrier docks in mid-air, as Ares warns. A
// cloaking carrier keeps its spawns (Only_Cloaking). Spawn experience:
// Gamma2::Share_Experience, [TechnoType] Experience.SpawnOwnerModifier=
// (0%) and Experience.SpawnModifier= (100%) on the carrier, read with
// Gamma 2's keys: a spawn's kill, both trainable, gives the spawn its
// share and the carrier its own (a mind-controlled carrier: both times
// its MindControlVictimModifier=, its controller its
// MindControlSelfModifier= share of the carrier's); otherwise Gamma 2's.
// Modelled: in the air is the carrier's IsInAir.
bool Launch_From_Carrier(AircraftClass const * spawn);
CellClass * Home_Cell(TechnoClass const * carrier);

// Factory owners (new/prerequisites, "Require Factory Built By Country";
// gamma6factory.cpp). [TechnoType] FactoryOwners= and
// FactoryOwners.Forbidden= (countries), [BuildingType]
// FactoryOwners.HaveAllPlans= (no). Factory_Owners_Met (HouseClass::
// CanBuild, after Owner= and ForbiddenHouses=; false: Unbuildable): with
// FactoryOwners=, a placed factory of the house for the type (its
// Factory= kind; for a vehicle the same Naval=) first owned by a listed
// country, or that country's plans; with FactoryOwners.Forbidden=, such a
// factory or plans of a country not listed. The AI ignores both on
// buildings. Take_Plans (BuildingClass::SetOwningHouse): a HaveAllPlans
// building's taker gains the plans of its first owner's country and the
// plans that house had gained, for good. Modelled: the first owner is
// the techno's InitialOwner (its builder or the map's owner); a house has
// only the plans it gained (its own country's factories count by
// themselves); PrerequisiteOverride= lifts the keys, as it does Owner=.
void Read_Factory_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Factory_Owners_Met(HouseClass const * house, TechnoTypeClass const * type);
void Take_Plans(BuildingClass const * building, HouseClass const * taker);
void Reset_Factory();

// The 25 defaults 0.6 made their source's last read value (migration,
// "From Ares 0.5 and below"; gamma6defaults.cpp): [Side] ParaDrop.Num=,
// ParaDrop.Types=, Parachute.Anim=; [Country] ParaDrop.Num=,
// ParaDrop.Types=, AI.PowerPlants=; [Weapon] Wave.Color=; [SuperWeapon]
// SW.Damage=, SW.Range=, SW.Deferment=, SW.Animation=, SW.Sound=,
// SW.ActivationSound=, Lightning.Duration=, .RadarOutage=, .HitDelay=,
// .ScatterDelay=, .Separation=, .PrintText=, .BoltExplosion=,
// Nuke.TakeOff=, Dominator.FireAtPercentage=, Chronosphere.BlastSrc=,
// .BlastDest=, Mutate.Explosion=. Every default here was the live global
// already (the 0.6 reading). Rules_Read (the end of RulesClass::Read_File,
// after Gamma 5's) keeps the globals the rules INI's read leaves; from the
// series the key came in to series 5 the First_* answers give those, in
// series 6 (and before a read) the live value passed. They stand at the
// fallbacks: Gamma 1's paradrop lists (House_Lists; a house without keys
// drops through them when the rules' lists differ), House_Parachute,
// Ai_Power_Plant (the side's power plant global it was), Nuke_Sound;
// Alpha 5's Start_Storm and Alpha 2's Start_Dominator, Dominator and nuke
// sounds and Nuke_Take_Off for the Ares clones (every Type=0, 2 and 7 in
// series 2 on); Gamma 2's Type_Anim, Chrono_Anim, Chrono_Blast and Mutate;
// gamemd's own launch where no key gives one (the Iron Curtain's, the
// mutator's and the Force Shield's anims, the mutator's and the reveal's
// sounds, the reveal's radius). Nothing to keep: Wave.Color= (gamemd
// shades a wave by its kind, no global), SW.Damage= of GenericWarhead and
// GeneticConverter, SW.Deferment= and SW.ActivationSound= of UnitDelivery
// and the fixed SW.Range= areas (constants), MultiMissile's SW.Damage= (its
// payload weapon's).
enum FirstInt {
	FirstLightningDeferment, FirstLightningDamage, FirstLightningDuration, FirstLightningHitDelay,
	FirstLightningScatterDelay, FirstLightningCellSpread, FirstLightningSeparation, FirstStormSound,
	FirstDominatorFireAt, FirstDominatorRange, FirstDominatorDamage, FirstRevealRadius,
	FirstMutatorSound, FirstRevealSound, FirstDigSound, FirstDominatorSound, FirstIntCount
};
enum FirstBool { FirstLightningPrintText, FirstMutateExplosion, FirstBoolCount };
enum FirstAnim {
	FirstParachute, FirstBoltExplosion, FirstCurtainAnim, FirstIonBlast, FirstShieldAnim,
	FirstChronoPlacement, FirstChronoBlast, FirstChronoBlastDest, FirstNukeTakeOff, FirstAnimCount
};
void Rules_Read(RulesClass const * rules, CCINIClass const * ini);
int First_Int(int which, int live);
bool First_Bool(int which, bool live);
AnimTypeClass * First_Anim(int which, AnimTypeClass * live);
// A side's paradrop lists (0 Allied, 2 Yuri's, any other Soviet): none
// when the live ones stand.
std::vector<InfantryTypeClass *> const * First_Para_Types(int side);
std::vector<int> const * First_Para_Nums(int side);
BuildingTypeClass * First_Power_Plant(BuildingTypeClass * live);
void Reset_Defaults();

// 0.7's MakeInfantryOwner= on the generic infantry deaths (gamma6owner.cpp;
// InfantryClass::ReceiveDamage: InfantryExplode, FlamingInfantry, the
// electrocution, InfantryHeadPop, InfantryNuked, InfantryVirus,
// InfantryMutate, InfantryBrute). Own_Death_Anim: an animation whose type
// names another owner than invoker, and that (or its Next= chain) makes
// infantry, owned and coloured as Gamma 1 owns one (the killer a techno
// attacker's owner, else the attacking house); invoker keeps gamemd's
// (none, the killer's for the virus and the mutant). The animation back.
AnimClass * Own_Death_Anim(AnimClass * anim, ObjectClass * attacker, HouseClass * attackingHouse, HouseClass * victim);

// 0.7's drop pod trailer (gamma6droppod.cpp). Read_Drop_Pod (Read_General):
// [General] DropPodTrailer= (SMOKEY when not given). Drop_Pod_Trailer
// (DropPodLocomotionClass::Process, a falling pod, before its weapon is
// asked for): every sixth frame the trailer at the pod's place, with or
// without DropPodWeapon (gamemd's own smoke, only with one, is skipped).
// Drop_Pod_Trailer_Type: the animation, found once after each read; null
// for a name that is none (none).
void Read_Drop_Pod(CCINIClass * ini);
AnimTypeClass * Drop_Pod_Trailer_Type();
void Drop_Pod_Trailer(CoordStruct const & where);
void Reset_Drop_Pod();

// 0.7's Drop Pod super weapon (gamma6droppod.cpp): Type=DropPod, Gamma
// 1's new kind 4 (no kind of gamemd's; Gamma 2's AI aims it as a
// paradrop). Read_Drop_Pod also reads [General] DropPodTypes=,
// DropPodMinimum=, DropPodMaximum= (none, 0, 0); Read_Drop_Pod_Super (the
// family 2 super weapon read): DropPod.Types= (infantry; a name that is
// none left out), DropPod.Veterancy= (2.0; held to 0 .. VeteranCap),
// DropPod.Minimum=, DropPod.Maximum= (the general ones when not given).
// Launch_Drop_Pod (Gamma 1's Launch_New_Type): EVA.Activated=
// (EVA_DropPodActivated) announced, then Drop_Pod_Count pods (a draw
// from the minimum to the maximum), each a type drawn from Drop_Pod_Types
// sent down as Beta 1 sends NPatch's (Ride_Down) on the first clear cell
// (nothing on it, the soldier able to stand there, no other pod of this
// launch bound for it) of the nine about the last pod's cell, starting at
// the target, with at least Drop_Pod_Veterancy; a soldier that finds none
// is a retry: another type, another cell up to two away; after three
// retries a pod the weapon stops. The soldiers placed back. Kind_Eva
// (Gamma 1's EVA.Detected=, EVA.Ready= and Announce: 0 detected, 1
// ready, 2 activated): a new kind's default lines, else `line`.
// Modelled: the clear-ground test, the nine cells and the next cell's
// draw (the page: "new cell close to the last cell").
void Read_Drop_Pod_Super(SuperWeaponTypeClass const * type, INIClass * ini);
int Drop_Pod_Count(SuperWeaponTypeClass const * type, Randomizer & random);
std::vector<InfantryTypeClass *> const & Drop_Pod_Types(SuperWeaponTypeClass const * type);
double Drop_Pod_Veterancy(SuperWeaponTypeClass const * type);
int Launch_Drop_Pod(SuperClass * super, CellStruct const & cell);
char const * Kind_Eva(SuperWeaponTypeClass const * type, int which, char const * line);

// 0.7's Hunter Seeker (gamma6hunter.cpp). Type=HunterSeeker: Gamma 1's
// new kind 5 (Gamma 2's AI fires it at no target; Kind_Eva's lines
// EVA_HunterSeekerDetected, EVA_HunterSeekerReady,
// EVA_HunterSeekerLaunched; Kind_Ready_Text, Gamma 2's Text.Ready=
// default: TXT_RELEASE). Read_Hunter_General (Read_General): [General]
// HunterSeekerDetonateProximity=, HunterSeekerDescendProximity=,
// HunterSeekerAscentSpeed=, HunterSeekerDescentSpeed=,
// HunterSeekerEmergeSpeed= (0 each: off), [SpecialWeapons] HSBuilding=
// and each side's HunterSeeker= (none). Read_Hunter_Keys
// (Read_Techno_Type): HunterSeeker.DetonateProximity= and the rest (the
// general one when not given), HunterSeeker.Ignore=. Read_Hunter_Super
// (the family 2 super weapon read): HunterSeeker.Buildings= (in place of
// HSBuilding=), HunterSeeker.Type= (in place of the side's),
// HunterSeeker.RandomOnly= (no). Launch_Hunter_Seeker (Gamma 1's
// Launch_New_Type): EVA.Activated= announced; Hunter_Type out on the
// nearest free cell (as a building puts out a unit) by one of the
// house's Hunter_Launcher buildings, picked by the scenario's generator
// (none, or no hunter: nothing), after Hunter_Target. Hunter_Target:
// gamemd's hunter scan (the fly locomotor's Acquire_Hunter_Seeker_Target:
// alive, visible, a legal target, harvesters spared under
// HarvesterImmune, in a multiplayer game the computer's chosen enemy
// only and a human's hunter preferring a player's things) without
// HunterSeeker.Ignore=yes types and within SW.AffectsHouse= (enemies)
// and SW.AffectsTarget= (all); RandomOnly=yes: any, no preference, no
// chosen enemy. Hunter_Update (UnitClass::Update): a hunter whose target
// is gone takes another by its weapon's rules (none: it destroys
// itself); a Suicide weapon in range fires; within
// HunterSeeker.DetonateProximity= (three dimensions) its Primary fires at
// the target and it is destroyed. The fly locomotor: Hunter_Flight_Level
// (within HunterSeeker.DescendProximity= of its destination a hunter
// that is not taking off or landing dives, its flight level the share of
// the distance left), Hunter_Climb (HunterSeeker.EmergeSpeed= taking
// off, else .AscentSpeed=), Hunter_Descent (.DescentSpeed=), each a
// frame's most (0: gamemd's). Forget_Hunter (~TechnoClass) drops a
// hunter's weapon. Modelled: one hunter a launch from a random launch
// site's nearest free cell, the retargeting, the dive's shape, and
// RandomOnly= lifting the chosen-enemy rule.
enum HunterFlightKey { HunterDetonate, HunterDescend, HunterAscent, HunterDescent, HunterEmerge };
void Read_Hunter_General(CCINIClass * ini);
void Read_Hunter_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Hunter_Super(SuperWeaponTypeClass const * type, INIClass * ini);
bool Is_Hunter(TechnoTypeClass const * type);
int Hunter_Flight(TechnoTypeClass const * type, int which);
bool Hunter_Ignored(TechnoTypeClass const * type);
UnitTypeClass * Hunter_Type(SuperWeaponTypeClass const * weapon, HouseClass const * house);
bool Hunter_Launcher(SuperWeaponTypeClass const * weapon, BuildingTypeClass const * type);
TechnoClass * Hunter_Target(TechnoClass const * hunter, SuperWeaponTypeClass const * weapon, Randomizer & random);
UnitClass * Launch_Hunter_Seeker(SuperClass * super, CellStruct const & cell);
bool Hunter_Update(UnitClass * unit);
int Hunter_Flight_Level(TechnoTypeClass const * type, int level, int distance, bool gliding);
int Hunter_Climb(TechnoTypeClass const * type, int wanted, int climb, bool emerging);
int Hunter_Descent(TechnoTypeClass const * type, int wanted, int drop);
char const * Kind_Ready_Text(SuperWeaponTypeClass const * type);
void Forget_Hunter(TechnoClass const * techno);
void Reset_Hunter();

// 0.8's EMPulse super weapon (gamma6empulse.cpp). Type=EMPulse: Gamma
// 1's new kind 6 (Gamma 2's AI: none, as the page's default). Read_Pulse_
// Super (the family 2 super weapon read): EMPulse.Cannons= (building
// types; none given: every EMPulseCannon=yes type), EMPulse.TargetSelf=
// (no), EMPulse.Linked= (no), EMPulse.PulseBall= (PULSBALL; none: no
// ball), EMPulse.PulseDelay= (32), SW.MaxCount= (1; below 0: no limit),
// SW.RangeMinimum= (0: off; below 0: the Primary's MinimumRange) and
// SW.RangeMaximum= (-1: the Primary's Range; Range=-2 reaches all), in
// cells from the cannon's centre cell. Pulse_Cannon: a live building of
// the firer's of those types with a Primary. Pulse_Cannons: those within
// range of the cell (TargetSelf: all; Linked: all when one is), in the
// house's building order, up to SW.MaxCount=. Pulse_Out_Of_Range (Out_Of_
// Range, the targeting cursor; not with TargetSelf): no cannon. Launch_
// Pulse (Gamma 1's Launch_New_Type): each cannon with TargetSelf has one
// bullet of its Primary detonated on it at once (as a death weapon; it
// harms itself only with DamageSelf=yes); an EMPulseCannon=yes cannon
// fires as gamemd's (Mission_Missile at the house's EMPTarget: turned,
// the ball, the delay, one bullet thrown) with this weapon's
// Pulse_Ball and Pulse_Delay; any other building fires its Primary at
// the cell, uncharged; the cannons fired back. In the series a pulse
// cannon's ball is looked up safely and a Primary with no Report= sound
// plays none (the page's two crash fixes). Forget_Pulse (~TechnoClass)
// drops a cannon's weapon. Modelled: the cell distances, the building
// order for SW.MaxCount=, and EMPTarget shared by the house's cannons.
void Read_Pulse_Super(SuperWeaponTypeClass const * type, INIClass * ini);
bool Is_Pulse(SuperWeaponTypeClass const * type);
bool Pulse_Cannon(SuperWeaponTypeClass const * type, BuildingClass * building, HouseClass const * firer);
bool Pulse_In_Range(SuperWeaponTypeClass const * type, BuildingClass * building, CellStruct const & cell);
std::vector<BuildingClass *> Pulse_Cannons(SuperWeaponTypeClass const * type, HouseClass * firer, CellStruct const & cell);
bool Pulse_Out_Of_Range(SuperWeaponTypeClass const * type, HouseClass const * firer, CellStruct const & cell);
int Launch_Pulse(SuperClass * super, CellStruct const & cell);
AnimTypeClass * Pulse_Ball(BuildingClass const * cannon);
int Pulse_Delay(BuildingClass const * cannon);
void Forget_Pulse(TechnoClass const * techno);
void Reset_Pulse();

// 0.8's Toggle Power (gamma6power.cpp). Read_Power_General
// (Read_General): [General] TogglePowerAllowed= (no), TogglePowerDelay=
// (45 frames; below 0: no AI), TogglePowerCursor= and
// TogglePowerNoCursor= (Gamma 1's cursor keys, one line or separate;
// gamemd's cursor for both actions, the cannot cursor 60, by default; no
// minimap form: "not supported"), [IQ] TogglePower= (-1: no AI).
// Add_Power_Command (Game::Init_Commands, before the keys are read):
// "Toggle Power" in the Interface category, always listed; it turns
// gamemd's power toggle mode (DisplayClass::SetTogglePowerMode) on and off
// only with TogglePowerAllowed=yes (Toggle_Allowed). Toggle_Cursor
// (DisplayClass's action cursor): action 0x21 (may toggle) and 0x22 (may
// not) show TogglePowerCursorId and TogglePowerNoCursorId (their data:
// gamma6cursor.h). Shows_Power_Off (TechnoClass::DrawExtras): a building
// switched off (HasPower false, of a type that drains or is Powered)
// shows POWEROFF.SHP to its owner and the observer only; Marker_Shift:
// with the wrench shown too, the wrench half its width left and the image
// half its width right (modelled). Power_Update (HouseClass::Update): a
// computer house of IQ at least [IQ] TogglePower= checks every
// TogglePowerDelay= frames, not while drained or blacked out
// (PowerBlackoutTimer: a spy's, a force shield's); short of power it
// switches off its TogglePower=yes buildings that drain, super weapons'
// first, base defences last, until the drain is met; with power to spare
// it switches them on again, base defences first, while the power
// lasts; the buildings changed back. Modelled: the order within a rank
// (the house's building order) and the command's text.
int const TogglePowerCursorId = 0x1F1;
int const TogglePowerNoCursorId = 0x1F2;
void Read_Power_General(CCINIClass * ini);
void Add_Power_Command();
bool Toggle_Allowed();
int Toggle_Cursor(int action);
bool Shows_Power_Off(BuildingClass const * building);
int Marker_Shift(BuildingClass const * building, bool wrench);
int Power_Update(HouseClass * house);
void Reset_Power();

// 0.7's infantry cloaking fix (bugfixes/type2; gamma6fixes.cpp).
// Uncloak_To_Fire (InfantryClass::UpdateFiring, the CLOAKED answer): only
// when the weapon reaches the target, as UnitClass's UpdateFiring asks;
// true outside the series (gamemd's soldier uncloaks at once).
bool Uncloak_To_Fire(TechnoClass const * techno, int weapon);

// [InfantryType] Doggie= (0.8; gamma6doggie.cpp), Tiberian Fiends
// (gamemd reads the key, +0xEC7, and does nothing with it). Doggie_Update
// (InfantryClass::Update, after FootClass's): a fiend guarding (Guard,
// Area_Guard) on ore (Tiberium land, not on a bridge) with no
// destination, no target, no panic and not turning sits down (Down, only
// with Crawls=yes) facing south-east; badly hurt (red health) it gives up
// Attack and Hunt (no target, Guard queued) and, guarding off ore, every
// DoggieScanFrames frames looks for ore as a harvester does
// (MoveToTiberium within [General] TiberiumShortScan) and moves there
// (standing up first). Answers 0 nothing, 1 attack given up, 2 running
// for ore, 3 sat down. Easily aggravated: Doggie_Retaliates and
// Doggie_Return_Fire (TechnoClass::CanRetaliateToAttacker) let a fiend
// shoot back whatever its mission and its owner's PlayerReturnFire;
// Doggie_Hurt there keeps a badly hurt one from it. Death animations are
// NotHuman='s, as the documentation says. Modelled: red health for
// "badly hurt", the search radius and its cadence, south-east as 0x6000,
// the missions it sits in and gives up, what aggravation means.
int const DoggieScanFrames = 15;
bool Is_Doggie(TechnoClass const * techno);
bool Doggie_Hurt(TechnoClass const * techno);
bool Doggie_Retaliates(TechnoClass const * techno, bool retaliate);
bool Doggie_Return_Fire(TechnoClass const * techno, bool returnFire);
int Doggie_Update(InfantryClass * soldier);

// [BuildingType] IsPassable= (0.7; gamma6passable.cpp). Is_Passable
// (UnitClass and InfantryClass IsCellOccupied, so the path search too;
// the guarding soldier's scatter in InfantryClass::Update): vehicles and
// infantry enter and stand on the building's cells as on an
// InvisibleInGame building's; it stays a building to everything else
// (targeting, the mouse, placement). Modelled: what clicking such a cell
// gives (the building's own action, not a move).
void Read_Passable_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Is_Passable(ObjectClass const * object);
void Reset_Passable();

} // namespace Gamma6
} // namespace Library
