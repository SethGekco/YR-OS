#pragma once

// Library Delta 6: Phobos 0.5 (2026, the release branch until its stable
// is published), series P6 (docs/LIBRARIES.md "Delta 6"). Delta 5's keys
// and fixes go on in it; where 0.5 changed one of them (a renamed or
// redefined key, a new default), the earlier series keeps its own and
// this one asks for the new. Read by gamemd's own files: forward
// declarations only (VC6).

class AbstractClass;
class AircraftClass;
struct ClassID;
class BeaconClass;
class BaseClass;
struct BaseNodeClass;
class BuildingClass;
struct PolygonSpan;
class BuildingTypeClass;
class AnimClass;
class AnimTypeClass;
class BulletClass;
class BulletTypeClass;
class CCINIClass;
class CaptureManagerClass;
class ParticleSystemTypeClass;
struct ColorStruct;
struct RectangleStruct;
template <typename T> struct Vector2D;
template <typename T> struct Vector3D;
struct SHPStruct;
class FootClass;
class AirstrikeClass;
class ObjectClass;
class CellClass;
class EBolt;
class HouseClass;
class INIClass;
class InfantryTypeClass;
class JumpjetLocomotionClass;
class SuperClass;
class SuperWeaponTypeClass;
class TActionClass;
class TeamClass;
class TeamTypeClass;
class TechnoClass;
class TiberiumClass;
class TechnoTypeClass;
class TerrainTypeClass;
class WeaponTypeClass;
class UnitClass;
class UnitTypeClass;
class VoxelAnimTypeClass;
class WarheadTypeClass;
template <typename T> struct Vector3D;
enum class DamageState : int;
enum class DirType : unsigned char;

namespace Library {
namespace Delta6 {

// Delta_Series() is 6 or more.
bool In_Series();

// A key 0.5 renamed "for consistency" (its migration notes): the name to
// read in `section`. Before Delta 6 the old one. From Delta 6 the new one,
// unless only the old one is given there, which is still read and noted
// in debug.log (the new one wins when both are).
char const * Key(INIClass * ini, char const * section, char const * newer, char const * older);
// Whether `newer` is given in `section` and read (Delta 6 on): for the
// readers' checks of whether a section holds any of their keys.
bool Given(INIClass * ini, char const * section, char const * newer);

// The projectiles' keys (delta6projectiles.cpp): VerticalInitialFacing=
// and Vertical.AircraftFix=, read by Read_Bullet_Type.
void Read_Projectile(BulletTypeClass * type, INIClass * ini);
// [CombatDamage] Shrapnel.IgnoreHitBuildings= (and the projectile's, read
// above): Shrapnel_Begin at the start of BulletClass::Shrapnel's scan;
// Shrapnel_Hit_Again true for a building it has already shot at.
void Read_Projectile_Rules(CCINIClass * ini);
void Shrapnel_Begin();
bool Shrapnel_Hit_Again(BulletClass const * bullet, ObjectClass const * object);
// Shrapnel.ObeyWarheadTriggerConditions= ([CombatDamage]'s and the
// projectile's, read above): no fragments when the parent warhead would not
// affect the techno hit.
bool Shrapnel_Withheld(BulletClass * bullet);
// TechnoClass::Fire: whether the shot takes gamemd's voxel pitch (straight
// down at a target below, else level). Before Delta 6 the type's Voxel=;
// from Delta 6 its VerticalInitialFacing=, Voxel= or Vertical= by default.
bool Initial_Facing(BulletTypeClass const * type);
// AircraftClass::Fire: whether a Vertical= shot is to drop straight down
// (Vertical.AircraftFix=, yes; Delta 6) in place of gamemd's turns.
bool Aircraft_Drop(BulletTypeClass const * type);
// The velocity straight down, its length kept.
void Drop_Straight(Vector3D<double> & velocity);

// Airstrike target eligibility (delta6airstrike.cpp): [Warhead]
// AirstrikeTargets= (buildings) and a non-building's [TechnoType]
// AllowAirstrike= (yes), read by Read_Warhead_Type and Read_Techno_Type.
void Read_Airstrike_Warhead(WarheadTypeClass * warhead, INIClass * ini);
void Read_Airstrike_Techno(TechnoTypeClass * type, INIClass * ini);
// TechnoClass's weapon choice, an Airstrike= secondary warhead: 1 (the
// secondary) at an eligible target, 0 otherwise; -1 before Delta 6.
int Airstrike_Weapon(WarheadTypeClass const * warhead, AbstractClass const * target);
// TechnoClass::GetFireError and BulletClass's detonation: false for an
// Airstrike= warhead at an ineligible techno (Delta 6).
bool Airstrike_Allowed(WarheadTypeClass const * warhead, AbstractClass const * target);
// InfantryClass's MigAttackCursor= cursor: 1 over an eligible techno (not
// an InvisibleInGame= building), 0 otherwise; -1 before Delta 6.
int Airstrike_Cursor(WarheadTypeClass const * warhead, AbstractClass const * object);

// Paradropped technos' missions (delta6paradrop.cpp): [General] and a
// [TechnoType]'s ParadropMission= (Guard) and AIParadropMission= (Hunt),
// read by Read_General and Read_Techno_Type.
void Read_Paradrop_Rules(CCINIClass * ini);
void Read_Paradrop_Techno(TechnoTypeClass * type, INIClass * ini);
// AircraftClass::Drop_Paratrooper: the mission the dropped techno is
// given (a Mission value); -1 before Delta 6.
int Paradrop_Mission(FootClass const * foot);
// AircraftClass::Mission_ParaDropOverfly after a drop: the frames to wait,
// ParadropEndDelay= when `last` (the plane is empty), else ParadropDelay=,
// the aircraft type's or [General]'s (5), at least 1; `gamemd` before
// Delta 6.
int Paradrop_Delay(TechnoClass const * aircraft, bool last, int gamemd);

// A simple deployer's DeployDir= (delta6deploy.cpp; a VehicleType's, read
// by Read_Techno_Type): Deploy_Facing, the facing it turns to (0 to 224 in
// 32s, as RulesClass::DeployDir), -1 none; Deploy_Turn (UnitClass::Deploy
// on the ground): 1 while it turns (the deploy waits), 0 when it may
// deploy, -1 before Delta 6.
void Read_Deploy_Techno(TechnoTypeClass * type, INIClass * ini);
int Deploy_Facing(UnitClass const * unit);
int Deploy_Turn(UnitClass * unit);

// A NeedsEngineer= building of a MultiplayPassive= house poses no threat
// (delta6fixes.cpp; TechnoClass::GetThreatValue): false before Delta 6.
bool No_Threat(TechnoClass const * techno);

// The health kept by a deploy into a building or an undeploy into a
// vehicle (delta6fixes.cpp): `health` of Strength `from` as a share of
// Strength `to`, in whole numbers; gamemd's own value (`gamemd`, its x87
// share truncated) before Delta 6.
int Share_Health(int health, int from, int to, int gamemd);

// An ElectricAssault= foot's idle charge of an Overpowerable= building
// beside it: an ally's too (delta6fixes.cpp); false before Delta 6.
bool Charges_Ally(TechnoClass const * foot, TechnoClass const * building);
// Observer_Sees_Bombs (Phobos 0.6, BombListClass::Update): the observer sees
// every Ivan bomb.
bool Observer_Sees_Bombs();

// A hit on a building that does not put its owner on alert (LATime,
// LAEnemy, the base's defence): `damage` not above 0, or the attacker's
// house an ally of `owner` (delta6fixes.cpp); false before Delta 6.
bool Quiet_Hit(HouseClass const * owner, AbstractClass const * attacker, int damage);

// A techno the player had selected that a capture handed back to the
// player (freed to its first owner, then taken): selected again
// (delta6fixes.cpp); nothing before Delta 6.
void Keep_Selected(TechnoClass * techno, bool wasSelected);

// The sub-cell bits (OccupationFlags 0x4, 0x8, 0x10) the cell's terrain
// objects (trees) hold, which are no soldier's (delta6fixes.cpp); 0 before
// Delta 6.
unsigned Tree_Bits(CellClass const * cell);

// A building's air strike that is its own (an AirstrikeTeam= type's,
// made at its birth) and not aimed at it: no laser tint (delta6fixes.cpp);
// gamemd tints the building for any; false before Delta 6.
bool Strike_Owner(ObjectClass const * building, AirstrikeClass const * strike);

// A spawn coming home to a building carrier `dx`, `dy` cells from its
// top-left cell (GetMapCoords): home when that cell is within its
// foundation (delta6fixes.cpp); gamemd asks for the top-left cell itself,
// which a spawn sent to the centre of a building bigger than 1x1 never
// reaches; false before Delta 6 and for any other carrier.
bool Spawn_Home(TechnoClass const * owner, int dx, int dy);

// A visitor's MovementZone= that enters naval and land buildings alike as
// Amphibious (5) does: AmphibiousDestroyer (3) and AmphibiousCrusher (4)
// (delta6fixes.cpp); false before Delta 6.
bool Amphibious_Enters(int zone);

// FootClass::ApproachTarget: a vehicle that cannot move, its Speed= 0 or
// its MovementRestrictedTo= ground (or a tunnel) on none of the eight
// cells around it (delta6fixes.cpp); false before Delta 6 and for any
// other foot.
bool Cannot_Move(FootClass const * foot);

// TechnoClass::RenderVoxel: a section whose motion frame has a zero main
// diagonal (scaled to nothing on all three axes) is skipped
// (delta6fixes.cpp); false before Delta 6.
bool Hidden_Section(float x, float y, float z);

// [CombatDamage] Warhead.PreventScatter= (no): the default of Ares's
// [Warhead] PreventScatter= (Gamma 6) where a warhead does not give it
// (Read_Scatter_Rules, from the rules; delta6fixes.cpp); false before
// Delta 6.
void Read_Scatter_Rules(CCINIClass * ini);
// [General] SecondaryFireSequenceLandOnly= (yes; read with the scatter
// default): false when =no turns off Delta 4's WetAttack swap.
bool Secondary_Land_Only();
// [General] AllowDeployControlledMCV= (no; read with them): true when a
// mind-controlled vehicle may deploy into a construction yard.
bool Controlled_MCV_Deploys();
// [AudioVisual] DeploySound= (read with them): the deploy order's sound
// (Game::DeploySelected), `sound` (the rules' unread field) when not given.
int Deploy_Sound(int sound);
bool Prevent_Scatter_Default();

// Prone and damaged speeds (delta6speed.cpp): [General]
// ProneSpeed.Crawls= (0.67), ProneSpeed.NoCrawls= (1.5), DamagedSpeed=
// (0.75), an InfantryType's ProneSpeed= and a TechnoType's DamagedSpeed=.
// Prone_Speed, asked by InfantryClass::GetCurrentSpeed in Delta 6 only, is
// a prone soldier's `speed` times its multiplier, cut to a whole number;
// Damaged_Speed is a Drive or Ship locomotor's multiplier at yellow health
// (at most 1), `gamemd` before Delta 6.
void Read_Speed_Rules(CCINIClass * ini);
void Read_Speed_Techno(TechnoTypeClass * type, INIClass * ini);
int Prone_Speed(InfantryTypeClass const * type, int speed);
double Damaged_Speed(TechnoTypeClass const * type, double gamemd);

// Small keys (delta6keys.cpp): [BuildingType] DisableDamageSound= and
// PowerPlant.DamageFactor=, [General] AnimCraterDestroyTiberium= with an
// AnimType's Crater.DestroyTiberium=, [Warhead] CanKill=.
// - Quiet_Damage: the techno's damage sounds are not played.
// - Plant_Output: a building's power output for `output` at full health,
//   `gamemd` being gamemd's share by health.
// - Crater_Destroys: whether a Crater= animation takes the cell's ore
//   (true before Delta 6).
// - Spared_Damage: the damage a warhead deals to `health`, at most
//   health - 1 for CanKill=no; `damage` before Delta 6.
void Read_Keys_Rules(CCINIClass * ini);
void Read_Keys_Techno(TechnoTypeClass * type, INIClass * ini);
void Read_Keys_Anim(AnimTypeClass * type, INIClass * ini);
void Read_Keys_Warhead(WarheadTypeClass * warhead, INIClass * ini);
// [VoxelAnim] Trailer.SpawnDelay= (2): Trailer_Delay, the frames between
// a debris piece's trailers (2 before Delta 6, at least 1).
void Read_Voxel_Keys(VoxelAnimTypeClass * type, char const * section, INIClass * ini);
int Trailer_Delay(VoxelAnimTypeClass const * type);
// [TechnoType] InitialSpawnsNumber=: the spawns a carrier of `count`
// starts with (`count` before Delta 6, when not given, or when above it).
int Initial_Spawns(TechnoClass const * owner, int count);
bool Quiet_Damage(TechnoClass const * techno);
int Plant_Output(BuildingClass const * building, int output, int gamemd);
bool Crater_Destroys(AnimTypeClass const * type);
// [CombatDamage] AllowBerzerkOnAllies= (no; delta6keys.cpp): a
// Psychedelic= warhead's berserk reaches allies (TechnoClass::
// ReceiveDamage); false before Delta 6. The [General] DefaultToGuardArea=
// default is set by Read_Keys_Techno.
bool Berzerk_Allies();
// BunkerableAnyway= (a VehicleType's): TechnoClass::CanEnterBunker skips
// its turret, weapon and Hover tests.
bool Bunkerable_Anyway(TechnoClass const * techno);
// NoTurret.TrackTarget= ([General] and a VehicleType's, no): whether
// UnitClass::UpdateFiring turns a turretless vehicle to its target while
// it rearms.
bool Tracks_Target(TechnoClass const * techno);
// BuildingRadioLink.SyncOwner= ([General] and a BuildingType's, yes):
// whether BuildingClass::SetOwningHouse hands its radio links over.
bool Syncs_Links(TechnoClass const * building);
// BarracksExitCell= (a Factory=InfantryType BuildingType's): the foundation
// offset a soldier (`techno`, or anyone when null) leaves by, when given.
bool Barracks_Exit(BuildingClass const * building, TechnoClass const * techno, int * x, int * y);
int Spared_Damage(WarheadTypeClass const * warhead, int health, int damage);

// A techno the current player sees as its disguise, and that disguise an
// overlay or a terrain object (a tree): drawn with no Iron Curtain or air
// strike light and no tint of its own (delta6fixes.cpp); false before
// Delta 6.
bool Scenery_Disguise(TechnoClass const * techno);

// TechnoTypeClass::LoadFromINI's barrel recoil: Barrel_Note, before the
// turret's keys are read, notes which of the four barrel values differ
// from the turret's (an earlier read's Barrel keys set them); Barrel_Keep,
// after the barrel's keys are read, puts those back where `section` has
// no key for them (delta6fixes.cpp). Nothing before Delta 6.
void Barrel_Note(TechnoTypeClass const * type);
void Barrel_Keep(TechnoTypeClass * type, INIClass * ini, char const * section);

// Targeting, repair costs, mirage disguises and parasites
// (delta6targeting.cpp): [CombatDamage] CanTarget.IronCurtained= (yes),
// CanTargetAI.IronCurtained= (no), AutoTarget.IronCurtained= (yes) and a
// weapon's own; [General] DisableOveroptimizationInTargeting= (no) and
// FixRepairStepCost= (no); a VehicleType's DefaultMirageDisguises=; a
// warhead's RemoveParasite.Allow= and .Disallow=.
// - Curtain_Blocks (TechnoClass::GetFireError): whether the techno's
//   weapon may not fire at an iron-curtained techno; `gamemd` before
//   Delta 6.
// - Curtain_Skipped (TechnoClass::CanAutoTargetObject): a human player's
//   techno does not pick the iron-curtained `target` by itself.
// - Full_Scan (TechnoClass::GreatestThreat): the search does not stop at
//   a quarter or half of the way out.
// - Precise_Step_Cost: a repair step's cost without the cut quotient, -1
//   when FixRepairStepCost= is off (or before Delta 6).
// - Mirage_Count and Mirage_Disguise (UnitClass's mirage): the vehicle's
//   own list's size and entry, `count` and stock[index] without one.
// - Parasite_Removable (FootClass::ReceiveDamage): whether the warhead
//   takes this parasite off; true before Delta 6.
void Read_Targeting_Rules(CCINIClass * ini);
void Read_Targeting_Weapon(WeaponTypeClass * weapon, INIClass * ini);
void Read_Targeting_Techno(TechnoTypeClass * type, INIClass * ini);
void Read_Targeting_Warhead(WarheadTypeClass * warhead, INIClass * ini);
bool Curtain_Blocks(TechnoClass const * techno, int weaponIndex, bool gamemd);
bool Curtain_Skipped(TechnoClass const * techno, int weaponIndex, TechnoClass const * target);
bool Full_Scan();
// CanTarget.MaxHealth=, CanTarget.MinHealth= (a weapon's): whether
// `weapon` may take `target` by its health (Delta 3's Can_Target and
// Pick_Weapon); Health_Filters_Any: any weapon gives them.
bool Health_Allows(WeaponTypeClass const * weapon, AbstractClass const * target);
bool Health_Filters_Any();
// AffectsBelowPercent=, AffectsAbovePercent=, AffectsVeterancy= (a
// warhead's): whether `warhead` reaches `techno` at all (TechnoClass::
// ReceiveDamage; Delta 4's Effects_Reach). CanTargetVeterancy= is asked in
// Health_Allows.
bool Warhead_Affects(WarheadTypeClass const * warhead, TechnoClass const * techno);
// Sinking and drowning (delta6sink.cpp): [General] and a VehicleType's
// Sinkable=, SinkSpeed=, Sinkable.SquidGrab=, HoverDrownable=.
// - Sinkable (UnitClass::ReceiveDamage): 1 sinks on water, 0 never, -1
//   gamemd's test.
// - Sink_Speed (UnitClass::Update): leptons a frame down (5).
// - Squid_Sinks (ParasiteClass::UpdateSquid's cull): false, the victim is
//   dealt its health instead.
// - Hover_Drowns (HoverLocomotionClass::Process): false, no drop into the
//   water when the kick ends low.
void Read_Sink_Rules(CCINIClass * ini);
void Read_Sink_Techno(TechnoTypeClass * type, INIClass * ini);
int Sinkable(TechnoClass const * techno);
int Sink_Speed(TechnoClass const * techno);
bool Squid_Sinks(TechnoClass const * victim);
bool Hover_Drowns(TechnoClass const * techno);
int Precise_Step_Cost(int cost, int strength, int step, double percent);
int Mirage_Count(TechnoTypeClass const * type, int count);
TerrainTypeClass * Mirage_Disguise(TechnoTypeClass const * type, int index, TerrainTypeClass * const * stock);
bool Parasite_Removable(WarheadTypeClass const * warhead, TechnoClass const * parasite);
// TechnoClass::GetGuardRange: Guard_Range, the techno's GuardRange= (`guardRange`)
// or, on the Area Guard mission, its type's AreaGuardRange=;
// Max_Guard_Range, its type's MaxGuardRange= in place of `cap` (0x1000).
// HouseClass::RecalcCenter: Ignored_For_Center, a building whose type has
// IgnoreForBaseCenter=yes. All as gamemd before Delta 6.
int Guard_Range(TechnoClass const * techno, int guardRange);
int Max_Guard_Range(TechnoClass const * techno, int cap);
bool Ignored_For_Center(TechnoClass const * techno);
// Small combat keys (delta6combat.cpp): [General]
// AircraftFiringForceScatter= (yes) and an AircraftType's
// FiringForceScatter=; [General] BerzerkTargeting= (all); a weapon's
// Bolt.Duration= (17); EngineerRepairAmount= (a BuildingType's and an
// InfantryType's, 0) and a BuildingType's BuildingRepairedSound=.
// - Firing_Scatters (AircraftClass's attack): whether the target's cell
//   is scattered; true before Delta 6.
// - Berzerk_Refuses (TechnoClass::GetFireError): a berserk techno may not
//   fire at `target` of a house BerzerkTargeting= leaves out.
// - Bolt_Duration (TechnoClass::CreateEBolt): the bolt's lifetime.
// - Engineer_Repair, before TechnoClass::OnFinishRepair: notes the health
//   the engineer's repair reaches; Repaired_Health (OnFinishRepair) gives
//   it once for that building, `strength` otherwise; Repaired_Sound, the
//   building type's BuildingRepairedSound= in place of `sound`.
void Read_Combat_Rules(CCINIClass * ini);
void Read_Combat_Techno(TechnoTypeClass * type, INIClass * ini);
void Read_Combat_Weapon(WeaponTypeClass * weapon, INIClass * ini);
bool Firing_Scatters(TechnoClass const * aircraft);
bool Berzerk_Refuses(TechnoClass const * techno, TechnoClass const * target);
void Bolt_Duration(EBolt * bolt, WeaponTypeClass const * weapon);
// Bolt.FollowFLH= (a weapon's; yes for a vehicle, no for the rest):
// Follow_Bolt (TechnoClass::FireEBolt, after gamemd and Delta 4 took the
// bolt) lets a vehicle's bolt go or keeps another firer's; Bolt_Source
// (EBolt::DrawAll) answers that firer's position for a bolt with no owner;
// Bolt_Gone (EBolt's destructor) and Drop_Followed (TechnoClass's) forget.
void Follow_Bolt(TechnoClass * techno, EBolt * bolt, int weaponIndex, WeaponTypeClass const * weapon);
bool Bolt_Source(EBolt const * bolt, Vector3D<int> * where);
void Bolt_Gone(EBolt const * bolt);
void Drop_Followed(TechnoClass const * techno);
void Engineer_Repair(BuildingClass const * building, TechnoClass const * engineer);
int Repaired_Health(TechnoClass const * techno, int strength);
int Repaired_Sound(TechnoClass const * techno, int sound);
// NoRearm.UnderEMP=, NoRearm.Temporal=, NoReload.UnderEMP=,
// NoReload.Temporal= ([General] and a TechnoType's): TechnoClass::Update,
// each frame, holds the rearm or reload timer of a techno under EMP or
// held by a temporal weapon.
void Hold_Timers(TechnoClass * techno);
// RecountBurst= ([General] and a TechnoType's, no): Recount_Burst
// (TechnoClass::Fire) starts the burst over for another weapon than the
// last; Burst_Idle (TechnoClass::Update) after a while without a target.
void Recount_Burst(TechnoClass * techno, WeaponTypeClass const * weapon);
void Burst_Idle(TechnoClass * techno);
// RateDown.Delay=, .Reset=, .Cover.Value=, .Cover.AmmoBelow= (a gattling
// TechnoType's): Rate_Down (TechnoClass::GattlingRateDown) answers the rate
// to take, RateHold while the delay runs (the value kept), and empties the
// value with no target; Rate_Up (GattlingRateUp) ends the delay and
// empties it for another target.
int const RateHold = -0x7FFFFFFF - 1;
int Rate_Down(TechnoClass * techno, int rate);
void Rate_Up(TechnoClass * techno);
// Promotion animations and the spawns' facing (delta6anims.cpp):
// [AudioVisual] and a TechnoType's Promote.VeteranAnimation= and
// Promote.EliteAnimation= (lists), [General] and a TechnoType's
// Spawner.UseTurretFacing= (no).
// - Promote_Anim (Delta 4's Promote_Anim): plays the promoted techno's
//   animation; false before Delta 6 (Delta 4's own then).
// - Promote_Anim_Type: the animation for a promotion of `type` (one of
//   its list, picked at random when there are more).
// - Spawn_Facing (SpawnManagerClass's launch): the turret's facing in
//   place of `raw` (the carrier's body).
void Read_Anims_Rules(CCINIClass * ini);
void Read_Anims_Techno(TechnoTypeClass * type, INIClass * ini);
bool Promote_Anim(TechnoClass * techno, bool elite);
AnimTypeClass * Promote_Anim_Type(TechnoTypeClass const * type, bool elite);
unsigned Spawn_Facing(TechnoClass const * owner, unsigned raw);
// IsAnimDelayedBurst= (a building's art, yes): Read_Anims_Art
// (BuildingTypeClass's art reading); Burst_Uncharged
// (BuildingClass::Mission_Attack): a burst's later shot fires without the
// charge.
void Read_Anims_Art(BuildingTypeClass const * type, INIClass * art, char const * image);
bool Burst_Uncharged(BuildingClass const * building);
// The Mastermind's overload per type (delta6overload.cpp):
// [CombatDamage] Overload.ParticleSysCount= (5) and a TechnoType's
// Overload.Count=, .Damage=, .Frames= (lists), .DeathSound=,
// .ParticleSys=, .ParticleSysCount=.
// - Overload_Step: the step for `held` units of `type`'s overload with
//   its values; false (gamemd's own) before Delta 6 or with none given.
// - Overload (CaptureManagerClass::HandleOverload, once the wait is
//   done): the overload with those values; false: gamemd's own.
struct OverloadStep
{
	int Index = 0;
	int Frames = 0;
	int Damage = 0;
	int Sound = -1;
	ParticleSystemTypeClass * System = nullptr;
	int Systems = 5;
};
void Read_Overload_Rules(CCINIClass * ini);
void Read_Overload_Techno(TechnoTypeClass * type, INIClass * ini);
bool Overload_Step(TechnoTypeClass const * type, int held, OverloadStep & step);
bool Overload(CaptureManagerClass * manager);
// Radar invisibility per house and the airstrike's colours
// (delta6looks.cpp): a TechnoType's RadarInvisibleToHouse=,
// LaserTargetColor=, AirstrikeLineColor= ([AudioVisual]'s).
// - Radar_Hidden (RadarClass's objects): whether `viewer`'s radar leaves
//   `object` out (gamemd's RadarInvisible= test before Delta 6).
// - Laser_Color: the [ColorAdd] index for the target of `strike`.
// - Set_Flare (before TechnoClass::DrawFlickerLine, null after), Flare_Line
//   (false: gamemd's red flicker), Flare_Shade (the colour at a shade).
void Read_Looks_Rules(CCINIClass * ini);
void Read_Looks_Techno(TechnoTypeClass * type, INIClass * ini);
bool Radar_Hidden(TechnoClass const * object, HouseClass const * viewer);
int Laser_Color(AirstrikeClass const * strike, int stock);
void Set_Flare(TechnoClass const * designator);
bool Flare_Line(ColorStruct * color);
ColorStruct Flare_Dot();
ColorStruct Flare_Shade(ColorStruct const & color, int shade);
// The harvester's scan after it unloads (delta6harvest.cpp): [General]
// and a VehicleType's HarvesterScanAfterUnload= (no).
// - Note_Unloaded (UnitClass::UpdatePosition's NotifyUnloaded): marks the
//   harvester for one scan.
// - Return_Target (the harvest mission and the dock's leaving, in place
//   of the archive target): a nearer ore cell, or `archive`.
// Its rates and dump amount, in the same file: a VehicleType's own
// HarvesterLoadRate= and HarvesterDumpRate= (gamemd's [General] values,
// `gamemd`, when not given), and [General] and a VehicleType's
// HarvesterDumpAmount= (0.0: no limit): Harvester_Dump_Amount gives the
// most of `amount` one dump hands the refinery.
void Read_Harvest_Rules(CCINIClass * ini);
void Read_Harvest_Techno(TechnoTypeClass * type, INIClass * ini);
void Note_Unloaded(UnitClass * unit);
AbstractClass * Return_Target(UnitClass * unit, AbstractClass * archive);
int Harvester_Load_Rate(TechnoTypeClass const * type, int gamemd);
double Harvester_Dump_Rate(TechnoTypeClass const * type, double gamemd);
float Harvester_Dump_Amount(TechnoTypeClass const * type, float amount);
// The weapons forced by the target's state, range and kind
// (delta6force.cpp): a TechnoType's ForceWeapon.UnderEMP=,
// ForceWeapon.InRange= (.Overrides=, .TechnoOnly=, .ApplyRangeModifiers=),
// ForceAAWeapon.InRange= (.Overrides=, .ApplyRangeModifiers=),
// ForceWeapon.Buildings=, .Defenses=, .Infantry=, .Naval.Units=, .Units=,
// .Aircraft=, ForceAAWeapon.Infantry=, .Units=, .Aircraft=, and
// [General]'s ForceWeapon.InRange.TechnoOnly= and the two
// .ApplyRangeModifiers=. Forced_Weapon (Delta 4's Select_Weapon, after
// its own): the weapon's index, -1 not forced.
void Read_Force_Rules(CCINIClass * ini);
void Read_Force_Techno(TechnoTypeClass * type, INIClass * ini);
int Forced_Weapon(TechnoClass const * techno, AbstractClass * target);
// A unit just taken by mind control is left alone a while
// (delta6control.cpp): [General] and a warhead's MindControl.ThreatDelay=
// (0 frames).
// - Note_Captured (Delta 2's Capture, after a capture): the frames start,
//   for the side of `former` (the unit's owner before).
// - Threat_Delayed (TechnoClass::CanAutoTargetObject): whether `seeker`
//   leaves `target` alone.
void Read_Control_Rules(CCINIClass * ini);
// [AudioVisual] RemoveMindControl.Silent=, MindControl.Permanent.ReplaceSilent=
// and a warhead's RemoveMindControl.Silent=: Free_Controlled frees
// `techno` (one with a controller) from it for `warhead`'s
// RemoveMindControl= or (permanent) MindControl.Permanent=, hushing the
// MindClearedSound when Clear_Silent; Mind_Clear_Hushed is asked by
// CaptureManagerClass::FreeUnit.
bool Clear_Silent(WarheadTypeClass const * warhead, bool permanent);
void Free_Controlled(TechnoClass * techno, WarheadTypeClass const * warhead, bool permanent);
bool Mind_Clear_Hushed();

// uimd.ini [Sidebar] CreditsIndicator.MaxStep= (143), .Smooth= (yes):
// Credits_Step, the sidebar credits' step toward the money (TabDataClass::
// Update; `step` gamemd's, given back outside the series) for a gap of
// `gap`; Read_Credits_UI reads the keys (once from uimd.ini when first
// asked).
void Read_Credits_UI(INIClass * ui);
int Credits_Step(int gap, int step);
void Read_Control_Warhead(WarheadTypeClass * warhead, INIClass * ini);
void Note_Captured(TechnoClass * techno, WarheadTypeClass const * warhead, HouseClass const * former);
bool Threat_Delayed(TechnoClass const * seeker, TechnoClass const * target);
// MindControl.IgnoreSize= ([General] and a controller's, yes) and a
// target's MindControlSize= (1): Control_Fits (CaptureManagerClass::
// CanCapture) whether the target's size fits the room left; Make_Room
// (CaptureUnit, after Delta 2's Release_First) frees the first victims of
// a MultiMindControl.ReleaseVictim= controller until it does.
void Read_Control_Techno(TechnoTypeClass * type, INIClass * ini);
bool Control_Fits(CaptureManagerClass const * manager, TechnoClass const * target);
void Make_Room(CaptureManagerClass * manager, TechnoClass const * target);
// [AudioVisual] LeptonMindControlOffset=, MindControlRingOffset=: the
// default of a type that gives none of its own (`offset` the type's
// field, given back when the type gave one or no default is given).
int Lepton_Offset(TechnoTypeClass const * type, int offset);
int Ring_Offset(TechnoTypeClass const * type, int offset);

// [TechnoType] CrashSpin.Multiplier= (1.0; Locomotor=Fly): Crash_Spin
// (FootClass's crash, after the tumble's draws) scales the rocking.
// [AudioVisual] FlyNoWobbles=, [TechnoType] FlyNoWobbles= (read with
// CrashSpin.Multiplier=): Fly_Wobbles 1 bob, 0 none, -1 gamemd's rule
// (FlyLocomotionClass::Draw_Point: no wobble for IsDropship=yes).
void Read_Crash_Spin_Techno(TechnoTypeClass * type, INIClass * ini);
void Crash_Spin(FootClass * foot);
void Read_Fly_Rules(CCINIClass * ini);
int Fly_Wobbles(TechnoTypeClass const * type);
void Reset_Crash_Spin();

// [General] BuildingGuardRetryDelay=, [BuildingType] GuardRetryDelay= (a
// number or a range of frames): Guard_Retry_Delay, true with the wait of
// an armed building on guard (BuildingClass::Mission_Guard) when given.
void Read_Guard_Retry_Rules(CCINIClass * ini);
void Read_Guard_Retry_Techno(TechnoTypeClass const * type, INIClass * ini);
bool Guard_Retry_Delay(BuildingTypeClass const * type, int * delay);
void Reset_Guard_Retry();

// [WarheadType] PreventCrewEscape=, PreventPassengerEscape=,
// PreventOccupantEscape= (delta6escape.cpp): Escape_Prevented for a kind;
// Begin_Dying (BuildingClass::ReceiveDamage, before the occupants come
// out) kills the occupants and passengers it keeps in and holds the
// building for Crew_Prevented (BuildingClass::EjectSurvivors) until
// End_Dying (after Destory).
enum : unsigned { EscapeCrew = 1u, EscapePassenger = 2u, EscapeOccupant = 4u };
void Read_Escape_Warhead(WarheadTypeClass * warhead, INIClass * ini);
bool Escape_Prevented(WarheadTypeClass const * warhead, unsigned kind);
void Begin_Dying(BuildingClass * building, WarheadTypeClass const * warhead, ObjectClass * attacker);
void End_Dying(BuildingClass const * building);
bool Crew_Prevented(TechnoClass const * techno);
void Reset_Escape();

// [BuildingType] Cloning.Powered= (yes; delta6cloning.cpp): Vat_Clones,
// whether a cloning vat makes its copy (offline and powered: none).
void Read_Cloning_Techno(TechnoTypeClass const * type, INIClass * ini);
bool Vat_Clones(BuildingClass const * vat);
void Reset_Cloning();

// [AudioVisual] WarheadAnimZAdjust=, [WarheadType] AnimZAdjust=
// (delta6animzadjust.cpp): Warhead_Anim_ZAdjust, the ZAdjust a detonation's
// animation is made with (`zAdjust`, gamemd's -15, when neither is given;
// 0 the animation type's own).
void Read_Anim_ZAdjust_Rules(CCINIClass * ini);
void Read_Anim_ZAdjust_Warhead(WarheadTypeClass * warhead, INIClass * ini);
int Warhead_Anim_ZAdjust(WarheadTypeClass const * warhead, int zAdjust);
void Reset_Anim_ZAdjust();

// [CombatDamage] Temporal.ApplyVersus=, Temporal.ApplyMultiplier= and a
// warhead's (delta6temporal.cpp): Temporal_Step, a temporal weapon's warp
// of a step (TemporalClass::Update, GetWarpPerStep) as a hit would be.
void Read_Temporal_Rules(CCINIClass * ini);
void Read_Temporal_Warhead(WarheadTypeClass * warhead, INIClass * ini);
int Temporal_Step(TechnoClass * owner, TechnoClass * target, WeaponTypeClass const * weapon, int damage);
void Reset_Temporal();

// AutoDeath.OnOwnerChange= and its keys (delta6autodeath.cpp): Owner_Changing
// at TechnoClass::SetOwningHouse marks one whose death is due (Delta 3's
// AutoDeath check asks Owner_Change_Due); Reverting_Owner around Delta 3's
// giving a synced passenger its owner back.
void Read_Owner_Death_Rules(CCINIClass * ini);
void Read_Owner_Death_Techno(TechnoTypeClass * type, INIClass * ini);
void Owner_Changing(TechnoClass const * techno, HouseClass const * from, HouseClass const * to);
void Reverting_Owner(bool on);
bool Owner_Change_Due(TechnoClass const * techno);
void Forget_Owner_Change(TechnoClass const * techno);
// AutoDeath.AllowLimboed= ([CombatDamage]'s, yes): true when the techno is
// in limbo and may not die there by AutoDeath= (Delta 3's Death_Comes).
bool Limbo_Death_Held(TechnoClass const * techno);
void Reset_Owner_Death();

// Open-topped keys (delta6opentopped.cpp): Locomotor_Holds_Fire (TechnoClass::
// GetFireError) for OpenTopped.AllowFiringIfAttackedByLocomotor=;
// Moving_Holds_Fire (the same) for OpenTopped.FireWhileMoving=,
// OpenTransport.FireWhileMoving= and the weapon's FireWhileMoving=; the
// passenger's OpenTransport.RangeBonus= and .DamageMultiplier=, taken by
// Delta 3's Open_Range_Bonus and Open_Damage_Multiplier.
void Read_Open_Rules(CCINIClass * ini);
void Read_Open_Techno(TechnoTypeClass * type, INIClass * ini);
bool Locomotor_Holds_Fire(TechnoClass const * passenger);
bool Moving_Holds_Fire(TechnoClass const * passenger, WeaponTypeClass const * weapon);
int Passenger_Range_Bonus(TechnoClass const * passenger);
double Passenger_Damage_Multiplier(TechnoClass const * passenger);
void Reset_Open();

// CellSpread.Cylinder=, AffectsAir=, AffectsGround= (delta6spread.cpp), for
// MapClass::DamageArea and Delta 2's Reached: Spread_Height (the height
// counted in a distance; 0 for a cylinder), Spread_Flat, Spread_Spares.
void Read_Spread_Warhead(WarheadTypeClass * warhead, INIClass * ini);
bool Spread_Flat(WarheadTypeClass const * warhead);
int Spread_Height(WarheadTypeClass const * warhead, int height);
bool Spread_Spares(WarheadTypeClass const * warhead, ObjectClass const * target);
void Reset_Spread();

// AffectsInvokerOnly= and its keys (delta6invoker.cpp): Invoker_Spares for
// MapClass::DamageArea's damage loop and Delta 2's Reached.
void Read_Invoker_Rules(CCINIClass * ini);
void Read_Invoker_Warhead(WarheadTypeClass * warhead, INIClass * ini);
bool Invoker_Spares(WarheadTypeClass const * warhead, TechnoClass const * invoker, ObjectClass const * target);
void Reset_Invoker();

// RA2MD.INI [Phobos] HideShakeEffects=, HideLaserTrailEffects=
// (delta6hide.cpp): Shake_Hidden for BulletClass::Detonate's shakes,
// Trail_Hidden (a trail type's IsHideable=) for Delta 3's laser trails.
void Read_Hide_Options();
bool Shake_Hidden();
bool Trail_Hidden(bool hideable);
void Reset_Hide();

// RevealToAll.Radius= (delta6reveal.cpp): Reveal_Radius, the range a
// RevealToAll= building's sight is shown with (0: its Sight=), for
// BuildingClass::Place and DisplayClass's sight pass.
void Read_Reveal_Techno(TechnoTypeClass * type, INIClass * ini);
int Reveal_Radius(TechnoClass const * techno);
void Reset_Reveal();

// RELOAD and EMPTY_RELOAD abilities, VeteranReload=, VeteranEmptyReload=
// (delta6reload.cpp): Reload_Time, the frames TechnoClass::StartReloading
// sets (`empty`: the empty clip's EmptyReload=).
void Read_Reload_Rules(CCINIClass * ini);
void Read_Reload_Techno(TechnoTypeClass * type, INIClass * ini);
int Reload_Time(TechnoClass const * techno, int frames, bool empty);
void Reset_Reload();

// Psychedelic.StackingMode= ([CombatDamage]'s and a warhead's;
// delta6berzerk.cpp): Berzerk_Stack, the berzerk time a hit leaves
// (TechnoClass::ReceiveDamage; `left` the time still to go).
void Read_Berzerk_Rules(CCINIClass * ini);
void Read_Berzerk_Warhead(WarheadTypeClass * warhead, INIClass * ini);
int Berzerk_Stack(WarheadTypeClass const * warhead, bool berzerk, int left, int duration);
void Reset_Berzerk();

// [General] Terrain.IsPassable=, Tibtree.IsPassable=, Terrain.CanBeBuiltOn=,
// Tibtree.CanBeBuiltOn= (delta6terraindefaults.cpp): the defaults Delta 3's
// terrain keys take for a type that does not give IsPassable= or
// CanBeBuiltOn= (`tree`: SpawnsTiberium=yes).
void Read_Terrain_Default_Rules(CCINIClass * ini);
bool Terrain_Passable_Default(bool tree);
bool Terrain_Buildable_Default(bool tree);
bool Terrain_Defaults_Given();
void Reset_Terrain_Defaults();

// BuildingStartFacing=, .Random= ([General]) and a BuildingType's
// StartFacing=, .Random= (delta6startfacing.cpp): Building_Facing, the
// facing a newly placed building takes in place of gamemd's north
// (`facing`, kept for others).
void Read_Start_Facing_Rules(CCINIClass * ini);
void Read_Start_Facing_Techno(TechnoTypeClass * type, INIClass * ini);
DirType Building_Facing(TechnoClass const * techno, DirType facing);
void Reset_Start_Facing();

// [AircraftType] IsALoaner= (delta6loaner.cpp): Loaner, the loaner flag
// AircraftClass::Unlimbo sets (`gamemd`: its own answer, kept when the key
// is not given).
void Read_Loaner_Techno(TechnoTypeClass * type, INIClass * ini);
bool Loaner(TechnoTypeClass const * type, bool gamemd);
void Reset_Loaner();

// [General] AutoRemoveEarliestBeacon= (delta6beacons.cpp): for
// BeaconManagerClass::PlaceBeacon and CanPlaceBeacon; Beacon_Placed numbers
// each placement, Earliest_Beacon is the slot of a row's earliest (-1:
// none).
void Read_Beacon_Rules(CCINIClass * ini);
bool Auto_Remove_Beacon();
void Beacon_Placed(BeaconClass const * beacon);
int Earliest_Beacon(BeaconClass * const * row, int slots);
void Reset_Beacons();

// [Warhead] Reveal= and CreateGap= by range (delta6gap.cpp):
// Gap_Detonated, from Delta 1's detonation, uncovers the area (or the map)
// for the firer's house and covers it again for its enemies.
void Read_Gap_Warhead(WarheadTypeClass * warhead, INIClass * ini);
void Gap_Detonated(WarheadTypeClass const * warhead, Vector3D<int> const & coords, TechnoClass * firer);
void Reset_Gap();

// SetRecruitableOnLiberate= ([General] and a TeamType's own;
// delta6liberate.cpp): Read_Liberate_Team (TeamTypeClass::LoadFromINI),
// Liberated (TeamClass::LiberateMember, the member let go) sets or clears
// its recruitable flag.
void Read_Liberate_Rules(CCINIClass * ini);
void Read_Liberate_Team(TeamTypeClass const * type, INIClass * ini);
void Liberated(TeamClass const * team, FootClass * member);
void Reset_Liberate();

// [General] AllowBeaconHotKeyInSinglePlayer= and
// AllowChatBoxInSinglePlayer= (delta6single.cpp): the PlaceBeacon hotkey
// and the chat box (Game::Message_Input) in a campaign or a skirmish.
void Read_Single_Player_Rules(CCINIClass * ini);
bool Single_Player_Beacon_Hotkey();
bool Single_Player_Chat();
void Reset_Single_Player();
// [AI] AIAutoDeployMCV=, AISetBaseCenter=, AIBiasSpawnCell=,
// AIForbidConYard=, AINodeWallsOnly=, AICleanWallNode= (delta6aibase.cpp):
// MCV_Deploys (UnitClass::Mission_Hunt) false when a computer's vehicle
// that deploys into a construction yard is not to deploy by itself;
// Deployed_Base_Yard (UnitClass::TryToDeploy, a computer's new yard) the
// yard whose cell becomes the base's centre, null to leave the centre;
// Base_Yard the yard a computer's base is centred on where gamemd picks
// `chosen` (RestartBaseAtConYard, Become_Computer, SetAutoBaseBuilding);
// Yard_Refused and Wall_Refused (BuildingClass's kick-out of a base plan
// building, the cell it goes to) true when it is not put down (its node
// goes); Wall_Piece_Allowed (MapClass::BuildingToWall's pieces) false for
// a computer's wall piece outside its plan's wall nodes.
void Read_AI_Base_Rules(CCINIClass * ini);
bool MCV_Deploys(UnitClass const * unit);
BuildingClass * Deployed_Base_Yard(BuildingClass * yard);
BuildingClass * Base_Yard(HouseClass const * house, BuildingClass * chosen);
bool Yard_Refused(HouseClass const * house, BuildingTypeClass const * type);
bool Wall_Refused(HouseClass const * house, BuildingTypeClass const * type, Vector2D<short> const & cell);
bool Wall_Piece_Allowed(HouseClass const * house, BuildingTypeClass const * type, Vector2D<short> const & cell);
void Reset_AI_Base();
// [AI] AI.BasePlan.Rebuild= and a BuildingType's own (delta6rebuild.cpp,
// Phobos 0.6): Node_Rebuilds (BaseClass::NextBuildableIndex) false for a
// node placed before (BaseNodeClass::Placed) whose type is not rebuilt;
// Plain_Next_Buildable_Index: NextBuildableIndex(-1) with every node as
// gamemd sees it (the house's lost-yard check).
void Read_Rebuild_Rules(CCINIClass * ini);
void Read_Rebuild_Techno(TechnoTypeClass * type, INIClass * ini);
bool Node_Rebuilds(BaseNodeClass const & node);
int Plain_Next_Buildable_Index(BaseClass & base);
// No 128-unit limit on an order (delta6orders.cpp, Phobos 0.6):
// Orders_Unlimited (Performance::Mega_Mission_Limit's room); Out_List_Full
// (Library::Out_List_Full: a full OutList's events handed to DoList in a
// skirmish or campaign, kept waiting in a network game); Send_Waiting_Orders
// (Game::Process_Network_Events before its Send_Packets: the waiting ones
// sent first, the same frame); Waiting_Orders (tests); Reset_Orders (a new
// game's queues, Delta 6's Reset).
bool Orders_Unlimited();
// Planning mode's limits (delta6orders.cpp, Phobos 0.6): the nodes of a
// path (16 before Delta 6, Planning::AddOrder) and the planned units of a
// house with the selection's new ones (128, IsWithinPlannerMaximum), both
// 256.
int Planning_Node_Limit();
int Planner_Maximum();
// [CrateRules] HealBaseNoScatter= (delta6crate.cpp, Phobos 0.6):
// Heal_Base_Skips true for the HealBase crate's `damage` of an object at
// full strength (CellClass::CollectCrate), so it is not hit for 0.
void Read_Crate_Rules(CCINIClass * ini);
bool Heal_Base_Skips(int damage);
void Reset_Crate();
bool Out_List_Full(void const * queue);
void Send_Waiting_Orders(void * manager, char * buffer, int maxlen);
int Waiting_Orders();
void Reset_Orders();
void Reset_Rebuild();
// Blowfish.dll not needed (delta6blowfish.cpp): WinMain's cipher class
// that could not be made, after Delta 2's in-process DLL, is YR OS's own
// Blowfish (the DLL's behaviour, checked against it), registered for this
// run. True when it was (`classId` the cipher's, Delta 6 chosen).
bool Blowfish_Builtin(ClassID const & classId);
// Falling from a bridge (delta6fall.cpp): [CombatDamage]
// FallingDownDamage= (1.0) and .AllowEMP= (yes), a TechnoType's own and
// its FallingDownDamage.Water=: Fall_Damage gives the damage a landed bomb
// takes for gamemd's (its health), Fall_Survived ends a techno's bomb that
// lived through it.
void Read_Fall_Rules(CCINIClass * ini);
void Read_Fall_Techno(TechnoTypeClass * type, INIClass * ini);
int Fall_Damage(ObjectClass * object, int gamemd);
void Fall_Survived(ObjectClass * object);
// Range finding in a cylinder (delta6range.cpp): [General]
// CylinderRangefinding= (no) and a weapon's own: Cylinder_Range says
// whether TechnoClass::IsCloseEnough measures a techno not in the air at
// its target's height too (an airborne one always is).
void Read_Range_Rules(CCINIClass * ini);
void Read_Range_Weapon(WeaponTypeClass * weapon, INIClass * ini);
bool Cylinder_Range(WeaponTypeClass const * weapon);
// Extra threat (delta6threat.cpp): [General] ExtraThreat.IsThreat=,
// ExtraThreat.InRange=, ExtraThreatCoefficient.InRangeDistance=, .Facing=,
// .DistanceToLastTarget= (0.0) and a TechnoType's own, its
// AlwaysConsideredThreat= (no): Extra_Threat is what they add to
// TechnoClass::ThreatCoeffients for `target` (from `coords` when not zero;
// `range` in cells); Note_Last_Target (TechnoClass::Update) notes where
// the techno's target is.
void Read_Threat_Rules(CCINIClass * ini);
void Read_Threat_Techno(TechnoTypeClass * type, INIClass * ini);
double Extra_Threat(TechnoClass const * self, ObjectClass const * target, Vector3D<int> const * coords, int range);
void Note_Last_Target(TechnoClass const * techno);
// Taunt= (delta6taunt.cpp): Taunted (TechnoClass::ReceiveDamage, the
// techno alive, not healed) sends `techno` to attack the techno behind a
// taunting warhead's damage; true when it did (gamemd's retaliation is
// then skipped).
void Read_Taunt_Warhead(WarheadTypeClass * warhead, INIClass * ini);
bool Taunted(TechnoClass * techno, ObjectClass * attacker, WarheadTypeClass const * warhead);
// Aircraft (delta6aircraft.cpp): an AircraftType's CurleyShuffle=;
// Curley_Shuffle gives it for `aircraft` ([General]'s, `general`, when not
// given).
void Read_Aircraft_Techno(TechnoTypeClass * type, INIClass * ini);
bool Curley_Shuffle(AircraftClass const * aircraft, bool general);
// Each file's state, emptied by Reset.
void Reset_Aircraft();
void Reset_Taunt();
void Reset_Threat();
void Reset_Range();
void Reset_Fall();
void Reset_Airstrike();
void Reset_Deploy();
void Reset_Paradrop();
void Reset_Projectiles();
void Reset_Scatter();
void Reset_Speed();
void Reset_Keys();
void Reset_Targeting();
void Reset_Sink();
void Reset_Combat();
void Reset_Anims();
void Reset_Overload();

// delta6parasite.cpp: a warhead's Parasite.ParticleSystem=,
// Parasite.DisableParticleSystem= ([CombatDamage]'s), Parasite.CullingTarget=
// and Parasite.GrappleAnim= ([AudioVisual]'s).
void Read_Parasite_Rules(CCINIClass * ini);
void Read_Parasite_Warhead(WarheadTypeClass * warhead, INIClass * ini);
// The sparks a parasite's bite makes: `stock` (DefaultSparkSystem), the
// warhead's own, or none.
ParticleSystemTypeClass * Parasite_Sparks(WarheadTypeClass const * warhead, ParticleSystemTypeClass * stock);
// Whether a bite deals the victim its whole health (`gamemd`: a soldier).
bool Parasite_Culls(WarheadTypeClass const * warhead, TechnoClass const * victim, bool gamemd);
// The squid's grab animation (`stock`: SQDG).
AnimTypeClass * Grapple_Anim(WarheadTypeClass const * warhead, AnimTypeClass * stock);
// Parasite.AllowWaterExit= ([General]'s and the parasite type's):
// Parasite_Water_Exit, whether the parasite gets out as a Naval= one does
// (`naval`, gamemd's, when neither is given).
void Read_Parasite_Exit_Rules(CCINIClass * ini);
void Read_Parasite_Techno(TechnoTypeClass * type, INIClass * ini);
bool Parasite_Water_Exit(TechnoClass const * owner, bool naval);
void Reset_Parasite();

// delta6kill.cpp: a warhead's KillWeapon=, KillWeapon.OnFirer= and their
// AffectsHouse=/AffectsTarget= lists; a TechnoType's SuppressKillWeapons=
// and SuppressKillWeapons.Types=.
void Read_Kill_Warhead(WarheadTypeClass * warhead, INIClass * ini);
void Read_Kill_Techno(TechnoTypeClass * type, INIClass * ini);
// TechnoClass::ReceiveDamage's death: the kill weapons of `warhead`.
void Kill_Weapons(TechnoClass * victim, ObjectClass * attacker, WarheadTypeClass const * warhead, HouseClass * house);
// The detonation itself (a seam for the tests): Delta 3's Detonate_At.
extern void (*Kill_Detonation)(WeaponTypeClass * weapon, Vector3D<int> const & where, TechnoClass * firer,
	HouseClass * house);
void Reset_Kill();

// delta6sell.cpp: a warhead's BuildingSell=, BuildingSell.IgnoreUnsellable=
// and BuildingUndeploy=.
void Read_Sell_Warhead(WarheadTypeClass * warhead, INIClass * ini);
// ReverseEngineer= (delta6reverse.cpp; with Gamma 12 chosen): Reverse_Hit
// on each techno the per-target effects reach (Delta 2's Detonated,
// Damage_Effects) teaches the attacking house its type (Gamma 2).
void Read_Reverse_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
bool Reverses(WarheadTypeClass const * warhead);
void Reverse_Hit(WarheadTypeClass const * warhead, TechnoClass * techno, HouseClass * house);
void Reset_Reverse();
bool Sells_Buildings(WarheadTypeClass const * warhead);
// Modes_Always (Phobos 0.6; DisplayClass::SetSellMode, SetRepairMode): the
// sell and repair modes turn on without a counted building.
bool Modes_Always();
// Delta 2's Detonated: a building the effects reach sold or packed up.
void Building_Hit(WarheadTypeClass const * warhead, TechnoClass * techno);
void Reset_Sell();
// The superweapon timers in percent (delta6looks.cpp): [AudioVisual]
// SuperWeaponTimer.Percentage= and a SuperWeaponType's
// ShowTimer.Percentage=. Timer_Percent: `super`'s charge in percent with
// `left` frames to go, or -1 for its time. Set_Timer_Percent hands it to
// TacticalClass::DrawTimer for the one timer being drawn (-1 after);
// Timer_Percent_Now is what DrawTimer asks.
void Read_Looks_Super(SuperWeaponTypeClass const * type, INIClass * ini);
int Timer_Percent(SuperClass const * super, int left);
void Set_Timer_Percent(int percent);
int Timer_Percent_Now();
void Reset_Looks();

// The disk drain (delta6drain.cpp): a TechnoType's DrainMoneyFrameDelay=,
// DrainMoneyAmount=, DrainAnimationType= (Drain_Delay, Drain_Amount,
// Drain_Anim: the drainer's own, else `stock`, [CombatDamage]'s) and
// DrainMoneyDisplay.* with [AudioVisual]'s (Drained: `amount` credits
// drained by `drainer` from `target`, shown over them).
void Read_Drain_Rules(CCINIClass * ini);
void Read_Drain_Techno(TechnoTypeClass * type, INIClass * ini);
int Drain_Delay(TechnoClass const * drainer, int stock);
int Drain_Amount(TechnoClass const * drainer, int stock);
AnimTypeClass * Drain_Anim(TechnoClass const * drainer, AnimTypeClass * stock);
void Drained(TechnoClass * drainer, TechnoClass * target, int amount);
void Reset_Drain();

// The Deselect Object and Deselect 5 Objects hotkeys (delta6hotkeys.cpp):
// Add_Commands from the game's command list; Deselect_Last takes `count`
// objects out of the selection, the last selected first, and answers how
// many it took.
void Add_Commands();
int Deselect_Last(int count);

// Damage multipliers (delta6damage.cpp): [CombatDamage] and a warhead's
// DamageOwnerMultiplier=, DamageAlliesMultiplier=,
// DamageEnemiesMultiplier= (.NotAffectsEnemies=, .Berzerk=),
// DamageSourceHealthMultiplier=, DamageTargetHealthMultiplier=.
// Multiplied_Damage: `damage` (above 0) as `target` takes it from
// `attacker` or `attackingHouse` with `warhead`, before the armour; 0 or
// less, none.
void Read_Damage_Rules(CCINIClass * ini);
void Read_Damage_Warhead(WarheadTypeClass * warhead, INIClass * ini);
int Multiplied_Damage(TechnoClass const * target, int damage, WarheadTypeClass const * warhead,
	ObjectClass const * attacker, HouseClass const * attackingHouse);
void Reset_Damage();

// The combat alert (delta6alert.cpp): [AudioVisual] CombatAlert= and its
// keys, a TechnoType's CombatAlert.*, a warhead's CombatAlert.Suppress=.
// Combat_Alert after `techno` took damage that left it alive: the radar
// event and the sound; answers 0 for no alert, 1 for the event alone, 2
// the feedback voice, 3 the attack voice, 4 the EVA.
void Read_Alert_Rules(CCINIClass * ini);
void Read_Alert_Techno(TechnoTypeClass * type, INIClass * ini);
void Read_Alert_Warhead(WarheadTypeClass * warhead, INIClass * ini);
int Combat_Alert(TechnoClass * techno, WarheadTypeClass const * warhead, ObjectClass const * attacker,
	HouseClass const * attackingHouse);
void Reset_Alert();

// Return warheads (delta6return.cpp): a warhead's ReturnWarhead= and its
// .Damage=, .Chance=, .ApplyChancePerTarget= ([CombatDamage]'s),
// .FullDetonation=, .AffectsTarget=, .AffectsHouse=. Returns: the warhead
// has one that may go off; Return_Roll, the detonation's roll (true when
// each techno rolls its own); Return_From, the return from `techno` at
// `firer` (true when it went off).
void Read_Return_Rules(CCINIClass * ini);
void Read_Return_Warhead(WarheadTypeClass * warhead, INIClass * ini);
bool Returns(WarheadTypeClass const * warhead);
bool Return_Roll(WarheadTypeClass const * warhead);
bool Return_From(WarheadTypeClass const * warhead, TechnoClass * techno, TechnoClass * firer, bool rolled);
// The detonation itself (a seam for the tests): Delta 4's Detonate_Full
// at `at` when `full`, else (or when no projectile was made) Delta 3's
// Detonate_At, fired by `from` for `house`.
extern void (*Return_Detonation)(WarheadTypeClass * warhead, int damage, bool full, TechnoClass * at,
	TechnoClass * from, HouseClass * house);
void Reset_Return();

// Buildings selected by type and given waypoints (delta6select.cpp):
// [General] BuildingTypeSelectable= (with a Gamma series) and
// BuildingWaypoints=. Type_Selects_Building: `techno`, a building of a
// selected type, is taken by the type selection; Building_Waypoints:
// `techno` is a building that may be given waypoints.
void Read_Select_Rules(CCINIClass * ini);
bool Type_Selects_Building(TechnoClass const * techno);
bool Building_Waypoints(TechnoClass const * techno);
void Reset_Select();

// Jumpjet climbing (delta6climb.cpp): [General] JumpjetClimbPredictHeight=,
// JumpjetClimbWithoutCutOut=, JumpjetClimbIgnoreBuilding= and the
// TechnoType's JumpjetClimbIgnoreBuilding=. Climb_Height_Ahead
// (JumpjetLocomotionClass::Ground_Height_Ahead): true with the height to
// clear when a key changes it (5 cells ahead, a building's height 0),
// false for gamemd's. Climb_Without_Cut_Out (Movement_AI): a jumpjet low
// against its height keeps moving.
void Read_Climb_Rules(CCINIClass * ini);
void Read_Climb_Techno(TechnoTypeClass const * type, INIClass * ini);
bool Climb_Height_Ahead(JumpjetLocomotionClass const * loco, int * height);
bool Climb_Without_Cut_Out();
void Reset_Climb();

// Wakes (delta6wake.cpp): [AudioVisual] WalkLocomotorMakesWake= (no),
// HoverLocomotorMakesWake=, DriveLocomotorMakesWake=,
// ShipLocomotorMakesWake= (yes) and the TechnoType's MakesWake=.
// Makes_Wake: whether `techno` moving on water with `locomotor` (Wake*)
// leaves a wake (gamemd's answer outside Delta 6). Walk_Wake
// (WalkLocomotionClass::Process): the walk locomotor's wake when made.
enum
{
	WakeWalk = 0,
	WakeHover = 1,
	WakeDrive = 2,
	WakeShip = 3,
};
void Read_Wake_Rules(CCINIClass * ini);
void Read_Wake_Techno(TechnoTypeClass const * type, INIClass * ini);
bool Makes_Wake(TechnoClass const * techno, int locomotor);
// The wake `techno` moving on water with `locomotor` leaves: null when it
// makes none, else its Wake= (Delta 4) or [General] Wake=.
AnimTypeClass * Moving_Wake(TechnoClass const * techno, int locomotor);
void Walk_Wake(FootClass * foot, bool moving);
void Reset_Wake();

// Jumpjet keys on a locomotor warhead (delta6lift.cpp): [Warhead]
// JumpjetTurnRate=, JumpjetSpeed=, JumpjetClimb=, JumpjetCrash=,
// JumpjetHeight=, JumpjetAccel=, JumpjetWobbles=, JumpjetNoWobbles=,
// JumpjetDeviation=. Lift_Locomotor (BulletClass::Detonate, after
// ImbueLocomotor): the jumpjet locomotor `warhead` put on `victim` takes
// the warhead's values.
void Read_Lift_Warhead(WarheadTypeClass * warhead, INIClass * ini);
void Lift_Locomotor(FootClass * victim, WarheadTypeClass const * warhead);
// Jumpjet_Converted (Gamma11::Change_Type): a foot moving with its own
// jumpjet locomotor takes the new type's JumpjetSpeed= (0.5-alpha2's fix).
void Jumpjet_Converted(TechnoClass * techno, TechnoTypeClass const * to);
void Reset_Lift();

// Team recruiting (delta6recruit.cpp): [TechnoType] TeamMember.ConsideredAs=.
// Considered_As: `type` lists `as`. Considered_Entry (CanAddMember): the
// entry `foot` fills, its own type's (`index`) or a listed type's with
// room. Joined (AddMember) keeps that entry; Member_Entry (LiberateMember)
// answers it once (else `index`).
void Read_Recruit_Techno(TechnoTypeClass const * type, INIClass * ini);
bool Considered_As(TechnoTypeClass const * type, TechnoTypeClass const * as);
// Recruit_Match (Recruit's vehicle search): `foot`'s type lists the type
// of `entry`, which CanAddMember then answers for that foot.
bool Recruit_Match(TeamClass const * team, FootClass const * foot, int entry);
// Recruit_Refused (Phobos 0.6): a crashing or sinking unit is not recruited
// (TeamClass::CanAddMember, TeamTypeClass::CanRecruitUnit,
// FootClass::CanBeRecruited).
bool Recruit_Refused(FootClass const * foot);
int Considered_Entry(TeamClass const * team, FootClass const * foot, int index);
void Joined(TeamClass const * team, FootClass const * foot, int entry, bool force);
int Member_Entry(TeamClass const * team, FootClass const * member, int index);
void Reset_Recruit();

// Trigger actions (delta6actions.cpp): 511 Undeploy Building to Waypoint,
// 609 Set Radar Mode, 610 Set house's TeamDelays. Read_Action_Argument
// (TActionClass::LoadFromINI): 511's building type kept in Text.
// Trigger_Action (TActionClass::Execute's default): 1 done, 0 not carried
// out, -1 not one of them. Radar_Mode (HouseClass::UpdateRadar): `house`'s
// radar with its mode (`available`: gamemd's answer; `blackout`: a radar
// blackout runs). Team_Delay (HouseClass::AI): the frames to the next AI
// teams (`stock`: [General] TeamDelays= for its difficulty).
void Read_Action_Argument(TActionClass * action, char const * argument);
int Trigger_Action(TActionClass const * action, HouseClass * house);
bool Radar_Mode(HouseClass const * house, bool available, bool blackout);
int Team_Delay(HouseClass const * house, int stock);
void Reset_Actions();

// Penetrates damage on transporter (delta6penetrate.cpp):
// [CombatDamage], [Warhead] and [TechnoType] PenetratesTransport.*=.
// Penetrate_Transport (TechnoClass::ReceiveDamage, after the transport's
// own damage, `result`): `damage` as the hit came, on into the passengers.
void Read_Penetrate_Rules(CCINIClass * ini);
void Read_Penetrate_Warhead(WarheadTypeClass * warhead, INIClass * ini);
void Read_Penetrate_Techno(TechnoTypeClass * type, INIClass * ini);
void Penetrate_Transport(TechnoClass * transport, int damage, int distance, WarheadTypeClass const * warhead,
	ObjectClass * attacker, DamageState result);
void Reset_Penetrate();

// Updateable firing anim (delta6firinganim.cpp): [AudioVisual]
// FiringAnim.Update=, [Weapon] Anim.Update=. Firing_Anim (TechnoClass::Fire,
// once the flash is attached): noted; Update_Firing_Anim (AnimClass::
// Update): the firer's facing entry, at the muzzle; Forget_Firing_Anim
// (~AnimClass).
void Read_Firing_Anim_Rules(CCINIClass * ini);
void Read_Firing_Anim_Weapon(WeaponTypeClass * weapon, INIClass * ini);
void Firing_Anim(TechnoClass * techno, WeaponTypeClass const * weapon, int weaponIndex, AnimClass * anim);
void Update_Firing_Anim(AnimClass * anim);
void Forget_Firing_Anim(AnimClass const * anim);
void Reset_Firing_Anim();

// Extra range for chasing and pre-firing (delta6extrarange.cpp): [General]
// and [Weapon] ExtraRange.*=. Extra_Range: the leptons that hold now;
// Extra_Range_Reach (TechnoClass::GetFireError's range test): `target` in
// range with them.
void Read_Extra_Range_Rules(CCINIClass * ini);
void Read_Extra_Range_Weapon(WeaponTypeClass * weapon, INIClass * ini);
int Extra_Range(TechnoClass const * techno, AbstractClass const * target, WeaponTypeClass const * weapon);
bool Extra_Range_Reach(TechnoClass * techno, AbstractClass * target, int weaponIndex);
void Reset_Extra_Range();

// AttackFriendlies=, AttackCursorOnFriendlies= on weapons
// (delta6friendlies.cpp). Weapon_Friendlies, Weapon_Cursor_Friendlies: the
// weapon's value, else `stock` (the firer's type's); Attack_Friendlies:
// the same for the weapon the firer picks against `target`.
void Read_Friendlies_Weapon(WeaponTypeClass * weapon, INIClass * ini);
bool Weapon_Friendlies(WeaponTypeClass const * weapon, bool stock);
bool Weapon_Cursor_Friendlies(WeaponTypeClass const * weapon, bool stock);
bool Attack_Friendlies(TechnoClass const * techno, AbstractClass * target, bool stock);
void Reset_Friendlies();

// Attack non-threatening structures (delta6nothreat.cpp): [General]
// AutoTarget.NoThreatBuildings=, AutoTargetAI.NoThreatBuildings=, [Weapon]
// AttackNoThreatBuildings=. Skips_No_Threat (TechnoClass::
// CanAutoTargetObject, in place of gamemd's "a human's house"): whether
// `techno` leaves an unarmed building `target` alone.
void Read_No_Threat_Rules(CCINIClass * ini);
void Read_No_Threat_Weapon(WeaponTypeClass * weapon, INIClass * ini);
bool Skips_No_Threat(TechnoClass const * techno, AbstractClass * target, bool human);
void Reset_No_Threat();

// Per-target warhead effects timing (delta6pertarget.cpp): [CombatDamage]
// ApplyPerTargetEffectsOnDetonate= (yes), [Warhead] the same. No: Delta 2's
// Detonated leaves the per-target effects to each techno the warhead hurts
// (Effects_On_Damage); Damage_Effects (TechnoClass::ReceiveDamage, once the
// hit got through or a shield took it) applies them and answers `result`,
// or PostMortem when they killed the techno.
void Read_Per_Target_Rules(CCINIClass * ini);
void Read_Per_Target_Warhead(WarheadTypeClass * warhead, INIClass * ini);
bool Effects_On_Damage(WarheadTypeClass const * warhead);
DamageState Damage_Effects(TechnoClass * techno, WarheadTypeClass * warhead, ObjectClass * attacker, HouseClass * house,
	bool ignoreDefenses, DamageState result);
void Reset_Per_Target();

// Low priority for deploy (delta6lowdeploy.cpp): [TechnoType]
// LowDeployPriority=, RA2MD.INI [Phobos] PriorityDeployFiltering= (yes).
// Low_Deploy_Skipped (Game::DeploySelected, before a techno's Deploy
// event): whether the deploy command leaves `techno` out, another selected
// one it deploys being of normal priority.
void Read_Low_Deploy_Rules(CCINIClass * ini);

// The wall's chained damage (delta6wall.cpp; CellClass::DamageWall):
// [CombatDamage] AdjacentWallDamage= (200).
void Read_Wall_Rules(CCINIClass * ini);

// Target scanning delays (delta6scandelay.cpp; TechnoClass::
// TargetAndEstimateDamage): [General] and [TechnoType]
// AI/PlayerNormalTargetingDelay=, AI/PlayerGuardAreaTargetingDelay=,
// AI/PlayerAttackMoveTargetingDelay=; Scan_Delay: the techno's, else
// [General]'s, else `stock` (gamemd's).
// Burst.NoDelay= (delta6burst.cpp): No_Burst_Delay (TechnoClass::GetROF:
// 0 within the burst); Fire_Burst (after a vehicle's or soldier's shot:
// the rest of the burst this frame).
// VoiceWeaponNAttack=, VoiceEliteWeaponNAttack= (delta6voices.cpp;
// TechnoClass::VoiceAttack): Weapon_Attack_Voice sets `voice` for the
// weapon index (N - 1) and answers true when the type gives one.
void Read_Voices_Techno(TechnoTypeClass * type, INIClass * ini);
bool Weapon_Attack_Voice(TechnoClass const * techno, int weaponIndex, bool elite, int * voice);
void Reset_Voices();

// Turret recoil (delta6recoil.cpp): [Weapon] TurretRecoil.Suppress=
// (Recoil_Suppressed: no recoil started; TechnoClass::Fire, BuildingClass's
// missile) and Recoil_Drawn (UnitClass's voxel drawing: the type's
// TurretRecoil=, from Delta 6).
void Read_Recoil_Weapon(WeaponTypeClass const * weapon, INIClass * ini);
bool Recoil_Suppressed(WeaponTypeClass const * weapon);
bool Recoil_Drawn(TechnoClass const * techno);
void Reset_Recoil();

// UnlimboDetonate= (delta6unlimbo.cpp): Limbo_Launch (TechnoClass::Fire,
// a LimboLaunch= weapon's firer as it leaves the map: whether it was
// selected) and Unlimbo_Hit (the detonation: the firer back on the map).
void Read_Unlimbo_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
bool Unlimbos(WarheadTypeClass const * warhead);
void Limbo_Launch(TechnoClass const * firer, WeaponTypeClass const * weapon);
void Unlimbo_Hit(WarheadTypeClass const * warhead, Vector3D<int> const & coords, TechnoClass * firer, AbstractClass * target);
void Reset_Unlimbo();

// Debris (delta6debris.cpp; TechnoClass's death): [TechnoType]
// DebrisMinimums= (Debris_Count: a type's pieces from the one draw,
// `magnitude` being gamemd's positive random number) and
// DebrisTypes.Limit= (Debris_Limited: one pass over the types; unset
// Delta 2's).
void Read_Debris_Techno(TechnoTypeClass * type, INIClass * ini);
int Debris_Count(TechnoTypeClass const * type, int index, int maximum, int magnitude);
bool Debris_Limited(TechnoTypeClass const * type);
void Reset_Debris();

// Crushing (delta6crush.cpp; the drive and ship movement): [General] and
// [VehicleType] SkipCrushSlowdown= (Skip_Crush_Slowdown: no slowdown at
// all), [General] CrushSlowdownMultiplier= (the default of Delta 4's;
// Crush_Slowdown answers Delta 4's otherwise, `stock` before Delta 4).
void Read_Crush_Rules(CCINIClass * ini);
void Read_Crush_Techno(TechnoTypeClass * type, INIClass * ini);
bool Skip_Crush_Slowdown(TechnoClass const * techno);
double Crush_Slowdown(TechnoClass const * techno, double stock);
void Reset_Crush();

// Health bars (delta6healthbar.cpp): [TechnoType] HealthBar.HidePips=,
// HealthBar.Permanent=, HealthBar.Permanent.PipScale=. Permanent_Bar and
// Draw_Permanent_Bar (TechnoClass::DrawExtras, neither selected nor
// hovered); within DrawHealthBar Bar_Pips_Hidden (the health pips),
// Bar_Health_Off (the shield bar, the digits) and Bar_Scale_Off (the
// pip-scale pips and the group number).
void Read_Health_Bar_Techno(TechnoTypeClass * type, INIClass * ini);
bool Permanent_Bar(TechnoClass const * techno);
void Draw_Permanent_Bar(TechnoClass const * techno, Vector2D<int> const * location, RectangleStruct const * bounds);
bool Bar_Pips_Hidden(TechnoClass const * techno);
bool Bar_Health_Off(TechnoClass const * techno);
bool Bar_Scale_Off(TechnoClass const * techno);
void Reset_Health_Bar();

// TurretResponse= (delta6turretresponse.cpp; UnitClass's turret update):
// Turret_Stays: the idle turret is not turned back (TurretResponse=no;
// unset: the vehicle cannot move); Turret_Responds: TurretResponse=yes
// (a Speed=0 vehicle's turns back too).
void Read_Turret_Response_Techno(TechnoTypeClass * type, INIClass * ini);
bool Turret_Responds(UnitClass const * unit);
bool Turret_Stays(UnitClass const * unit);
// Phobos 0.6 (UnitClass::UpdateRotation): Turret_Returning notes a turret
// turning back; Turret_Retargets lets a target interrupt that turn;
// Turret_Aimed and Forget_Turret_Return (a techno gone) drop the note.
void Turret_Returning(UnitClass const * unit);
bool Turret_Retargets(UnitClass const * unit);
void Turret_Aimed(UnitClass const * unit);
void Forget_Turret_Return(void const * techno);
void Reset_Turret_Response();

void Read_Burst_Weapon(WeaponTypeClass const * weapon, INIClass * ini);
bool No_Burst_Delay(WeaponTypeClass const * weapon);
void Fire_Burst(TechnoClass * techno, int weaponIndex);
void Reset_Burst();

void Read_Scan_Delay_Rules(CCINIClass * ini);
void Read_Scan_Delay_Techno(TechnoTypeClass * type, INIClass * ini);
int Scan_Delay(TechnoClass const * techno, int stock);
// [General] DistributeTargetingFrame=, .AIOnly=, [TechnoType]
// DistributeTargetingFrame=: a new techno's targeting timer at 0 to 15,
// not TechnoClass's 45 (the Unit, Infantry, Building and Aircraft
// constructors).
void Distribute_Targeting(TechnoClass * techno);
void Reset_Scan_Delay();
int Adjacent_Wall_Damage();
// Wall_Gone (Phobos 0.6, CellClass::DamageWall): the technos aiming at a
// wall's cell let it go whatever knocked the wall down.
void Wall_Gone(CellClass * cell);
void Reset_Wall();
void Read_Low_Deploy_Techno(TechnoTypeClass * type, INIClass * ini);
bool Low_Type(TechnoTypeClass const * type);
bool Low_Deploy_Skipped(TechnoClass const * techno);
void Reset_Low_Deploy();

// Deployment Enhancement (delta6vehicledeploy.cpp): [VehicleType]
// Deploy.SkipPassengerUnload=, Deploy.NoPassenger=, Deploy.NoTiberium=.
// Skips_Passengers (UnitClass::Mission_Unload, the deploy cursor,
// CanDeploySlashUnload): whether a transport's deploy passes its
// passengers' unload over for its other deploy; Harvester_Deploys
// (Mission_Unload): whether a harvester deploys as its IsSimpleDeployer= or
// DeploysInto= says instead of unloading; Vehicle_Deploy_Refused
// (CanDeploySlashUnload): one that may not deploy now.
void Read_Vehicle_Deploy_Techno(TechnoTypeClass * type, INIClass * ini);

// Miners' area guard (delta6minerguard.cpp; FootClass::Mission_AreaGuard):
// [VehicleType] Harvester.CanGuardArea=, .RequireTarget=. Miner_Guards: a
// human player's such miner keeps guarding (gamemd sends harvesters to
// Harvest); Miner_Lacks_Target: its scan found nothing and it needs one.
void Read_Miner_Guard_Techno(TechnoTypeClass * type, INIClass * ini);
bool Miner_Guards(FootClass const * foot);
bool Miner_Lacks_Target(FootClass const * foot);
void Reset_Miner_Guard();
bool Skips_Passengers(UnitClass const * unit);
bool Harvester_Deploys(UnitClass const * unit);
bool Vehicle_Deploy_Refused(UnitClass const * unit);
void Reset_Vehicle_Deploy();
// Bunker_Unload_Only (Phobos 0.6, UnitClass::Mission_Unload): a vehicle out
// of a bunker does not go on to its own deploy.
bool Bunker_Unload_Only();
// Building_Unloads (Phobos 0.6, delta6buildingunload.cpp;
// TechnoClass::CanDeploySlashUnload): an absorber with passengers, or a
// Gamma 10 tunnel entrance whose network holds anyone, takes the Deploy
// key's and the command bar button's order.
bool Building_Unloads(BuildingClass const * building);

// Waves (Phobos 0.6, delta6waves.cpp): Ripple_Edge, the pixels the ripple
// drawers' pixel-by-pixel walk keeps inside the view (3; gamemd's 2);
// Upright_Wave and Flat_Run, a wave's shape with its firer over its target
// (WaveClass::Draw_NonMagnetic, Draw_Magnetic): no turn, no rise; Span_Limit
// and Span_Full (ConvexPolygonSpans, ScanPolygonEdge): an edge stops at the
// end of the rows allocated for it.
// Read_Unlisted_Tiberiums (Phobos 0.6, delta6tiberium.cpp;
// TiberiumClass::Read_All): the kinds a file does not list in [Tiberiums]
// read their sections from it too (a map's or game mode's overrides).
void Read_Unlisted_Tiberiums(INIClass * ini);

int Ripple_Edge();
bool Upright_Wave(double distance);
bool Flat_Run(int run);
void Span_Limit(PolygonSpan const * spans, int length);
bool Span_Full(PolygonSpan const * span);

// ProductionAnim for more factories (delta6productionanim.cpp):
// Builds_Production_Anim (BuildingClass::ReceiveCommand's
// RequestEndProduction, beside gamemd's construction yards): any
// Factory=BuildingType building; Infantry_Production_Anim
// (BuildingClass::KickOutUnit, once a soldier is out): a
// Factory=InfantryType building's, its IdleAnim= stopped.
bool Builds_Production_Anim(BuildingClass const * building);
void Infantry_Production_Anim(BuildingClass * building);
// (Pre)ProductionAnim power flags (BuildingTypeClass's art): artmd.ini
// <slot>Powered=, PoweredLight=, PoweredEffect=, PoweredSpecial=.
void Read_Production_Art(BuildingTypeClass * type, INIClass * art, char const * image);

// SHP turret files (delta6turretshape.cpp): Turret_Shape (UnitClass::
// DrawAsSHP): the type's <image>TUR.SHP when there is one (its turret
// frames from 0), else null (the body's, after the walking frames).
SHPStruct * Turret_Shape(UnitTypeClass const * type);
void Reset_Turret_Shape();
void Reset_Harvest();
void Reset_Force();
void Reset_Control();
// Library::Clear: all of Delta 6's state.
void Reset();

} // namespace Delta6
} // namespace Library
