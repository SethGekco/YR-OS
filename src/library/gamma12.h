#pragma once

// Not game functions: library Gamma 12, Ares 3.0 and 3.0p1 (series A12;
// docs/LIBRARIES.md, "Gamma 12"; the survey
// re/survey/ares-3.0-3.0p1-changes.md). Gamma 12 carries Gamma 11 to 1:
// what 3.0 and 3.0p1 changed asks for the series here (In_Series:
// Library::Gamma_Series() >= 12). Sources src/library/gamma12*.cpp.

#include "runtime/structures.h"

class AbstractClass;
class AircraftClass;
class BuildingClass;
class BuildingTypeClass;
class CCINIClass;
class FootClass;
class HouseClass;
class INIClass;
class ObjectClass;
class ObjectTypeClass;
class SuperClass;
class SuperWeaponTypeClass;
class TActionClass;
class TEventClass;
class TeamClass;
class TechnoClass;
class TechnoTypeClass;
class TerrainClass;
class TriggerClass;
class UnitClass;
class UnitTypeClass;
class WarheadTypeClass;
class WeaponTypeClass;
struct ScriptActionNode;
struct VoxelStruct;
enum class DamageState : int;

namespace Library {
namespace Gamma12 {

bool In_Series();

// Warheads (gamma12warheads.cpp; new/warheads/culling, diesound,
// relativedamage):
// - Culling.RookieBelowHealth=, .VeteranBelowHealth= (0), .EliteBelowHealth=
//   (-1): the line a victim must be below, by the firer's rank (a firer
//   that is no techno is a rookie): 1 to 100 a percentage of Strength
//   (strictly below), 0 the red, -1 the yellow or red, -2 any health.
//   Culling.Chance= (100) sets the three ranks' chances,
//   Culling.RookieChance=, .VeteranChance=, .EliteChance= one each (given
//   after Culling.Chance, they win); a chance of 100 or more draws no
//   random number. Culls answers both for gamemd's Culling=yes parasite
//   (ParasiteClass's bite, in place of its red, or yellow for an elite
//   owner) and for any other hit: Cull (TechnoClass::ReceiveDamage after
//   ObjectClass's) finishes a vehicle, soldier or aircraft a Culling=yes
//   warhead hurt (Unchanged, NowYellow or NowRed) and left below the line,
//   the rest of its health dealt without defences on the attacker's
//   account; not a building, and not the victim of the parasite inside it
//   (the parasite decides). The answer is the damage state to go on with.
// - DieSound.Override=, VoiceDie.Override= (soundmd entries; <none> or an
//   unknown name: silence): Die_Override for TechnoClass::ReceiveDamage's
//   death, the sound in place of a type's own DieSound= (VoiceDie=); a type
//   with none plays none. NoOverride: not given.
// - RelativeDamage.Terrain= (0, -100 to 100; Gamma 10's reader):
//   Relative_Terrain for TerrainClass::ReceiveDamage, after the Wood= and
//   Immune= test, a share of the tree's Strength (positive) or health
//   (negative); true when the share is 0 (no damage).
int const NoOverride = -2;
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
bool Culls(TechnoClass const * victim, WarheadTypeClass const * warhead, ObjectClass const * firer);
DamageState Cull(TechnoClass * victim, int * damage, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool preventPassengerEscape, HouseClass * attackingHouse, DamageState result);
int Die_Override(WarheadTypeClass const * warhead, bool voice);
bool Relative_Terrain(TerrainClass const * terrain, WarheadTypeClass const * warhead, int * damage);
void Reset_Warheads();

// Buildings (gamma12buildings.cpp):
// - SpyEffect.RevealProduction= (3.0p1, new/spyeffects): Production_Shown,
//   for BuildingClass::DrawInfoTipAndSpiedSelection, is true while the
//   player sees the selected building's production (the spied mask and a
//   product); the power and money tip is not drawn then.
// - EVA.Lost= on structures (3.0, new/losteva): Structure_Lost, for
//   BuildingClass::Destroyed (the player's building, a killer), says the
//   given line; none by default, nor for DontScore=yes, Insignificant=yes
//   or Spawned=yes types.
bool Production_Shown(BuildingClass const * building, HouseClass const * player);
void Structure_Lost(BuildingClass const * building);

// Units (gamma12techno.cpp):
// - [InfantryOrVehicle] ClonedAs= (3.0, new/cloning): Clone_Type, for
//   Gamma 2's cloning, the type a clone of `type` is made as: the
//   InfantryType (for infantry) or VehicleType (for a vehicle) named, else
//   `type` itself (none, an unknown name or one of the other kind).
// - Operator= (3.0, new/operator; Gamma 1's reader takes the list in this
//   series: InfantryTypes, VehicleTypes and _ANY_, any passenger for
//   _ANY_): Unoperated, for TechnoClass::UpdateCloak, keeps a techno
//   that needs an operator and has none from cloaking itself (a cloak
//   generator's field still cloaks it).
// - [InfantryType] IsDesolator= (3.0, new/desolator): the deployed ground
//   fire InfantryClass::Guard_Deployer gives an ImmuneToRadiation=yes
//   soldier (by its cell's radiation and its secondary weapon's RadLevel)
//   follows Gamma 1's Is_Desolator (the key, else gamemd's [DESO] name)
//   in place of ImmuneToRadiation=.
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
TechnoTypeClass * Clone_Type(TechnoTypeClass * type);

// Harvesters and selling at docks (gamma12harvest.cpp; read with
// Read_Techno_Type and Read_General; new/harvesters, new/sellunits):
// - [TechnoType] Harvester.LongScan=, .ShortScan= (cells): Long_Scan and
//   Short_Scan answer the techno's key or the cells given (gamemd's
//   TiberiumLongScan=, TiberiumShortScan= for UnitClass::Mission_Harvest,
//   weeders too; SlaveMinerLongScan=, SlaveMinerShortScan= for the Slave
//   Miner's SlaveManagerClass, the miner's own type, vehicle or deployed
//   building; SlaveMinerSlaveScan= for a slave, the slave's type).
// - [VehicleType] Harvester.TooFarDistance= (cells): Too_Far, a vehicle's
//   reach to the dock it would reserve (HarvesterTooFarDistance=, a chrono
//   miner's ChronoHarvTooFarDistance=).
// - [BuildingType] Harvester.ScanCorrection= (cells): Scan_Correction, the
//   deployed Slave Miner building's (SlaveMinerScanCorrection=).
// - [VehicleType] Harvester.KickDelay= (frames; -1 never of itself):
//   Kick_Due, whether the delay since `since` has passed for the Slave
//   Miner vehicle (SlaveMinerKickFrameDelay=; the building the rule's).
// - [BuildingType] UnitSell= (its UnitRepair=), [TechnoType] Unsellable=
//   on a vehicle or aircraft ([General] UnitsUnsellable=, no):
//   Docked_Sellable, for FootClass::CanBeSold, -1 out of the series,
//   else 1 when the vehicle or aircraft is linked to a UnitSell= building
//   and stands still on one of its cells, 0 otherwise (gamemd's 0x80
//   leptons from the centre no longer asked).
void Read_Harvest_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Harvest_General(CCINIClass * ini);
int Long_Scan(TechnoClass const * techno, int cells);
int Short_Scan(TechnoClass const * techno, int cells);
int Too_Far(TechnoClass const * techno, int cells);
int Scan_Correction(TechnoClass const * owner, int cells);
bool Kick_Due(TechnoClass const * owner, int since);
int Docked_Sellable(FootClass const * foot);
void Reset_Harvests();

// The AI's base and the refinery's dock (gamma12base.cpp; read with
// Read_Techno_Type; new/aibasenormal, new/aiinnerbase, new/dockunload):
// - [BuildingType] AIBaseNormal=: AI_Base_Normal, whether the building
//   marks base space for the AI (BuildingClass's MarkBaseSpacing and
//   UnmarkBaseSpacing); gamemd's, out of the series or without the key:
//   any but an ore gatherer that undeploys (a deployed Slave Miner).
// - [BuildingType] AIInnerBase=: AI_Inner_Base, whether the AI places it
//   nearest its base centre (HouseClass's base planner); CloakGenerator=
//   without the key, as gamemd.
// - The art's [BuildingImage] DockUnloadCell= (x,y; 3,1) and
//   DockUnloadFacing= (facing32; 8, east): Dock_Cell moves gamemd's dock
//   cell (the building's cell plus 3,1, given) to the building's cell
//   plus the key; Dock_Of answers the docker's first link when that is a
//   building whose dock the key moved (nullptr otherwise: gamemd's
//   neighbour to the west); Dock_Facing the dock's facing as a raw
//   16-bit direction (the raw given without the key).
void Read_Base_Keys(TechnoTypeClass const * type, INIClass * ini);
bool AI_Base_Normal(BuildingTypeClass const * type);
bool AI_Inner_Base(BuildingTypeClass const * type);
CellStruct Dock_Cell(BuildingClass const * building, CellStruct cell);
BuildingClass * Dock_Of(TechnoClass * docker);
unsigned Dock_Facing(TechnoClass const * dock, unsigned raw);
void Reset_Bases();

// [Weapon] IsDetachedRailgun= (gamma12weapons.cpp; from
// Library::Read_Weapon_Type; new/detachedrailgun): Detached_Railgun,
// whether TechnoClass::Fire draws the railgun's line and particle system
// (TechnoClass::FireRailgun, the weapon's AttachedParticleSystem=) on
// every shot without keeping it as the techno's railgun system, so the
// next shot does not wait for it.
void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini);
bool Detached_Railgun(WeaponTypeClass const * weapon);
void Reset_Weapons();

// Shift + left click on a cameo (UI; SidebarClass's cameo click):
// Shift_Queue, how many of the type one click queues: five with Shift for
// anything but a building, else one.
int Shift_Queue(TechnoTypeClass const * type, bool shift);

// [TechnoType] RadialIndicatorRadius= (cells; gamma12ui.cpp, read with
// Read_Techno_Type; new/radialindicator), with HasRadialIndicator=yes:
// Radial_Radius, a building type's ring (-1: the game's, from
// BuildingClass::GetRadialIndicatorRange: psychic detection, gap, sensor
// or cloak radius, else the turret weapon's reach); below 0 the game's
// again. Units' rings (TacticalClass::DrawRadialIndicators, for each
// selected object with HasRadialIndicator=yes): Draw_Unit_Radial draws a
// plain ring, darkened in the owner's colour and not sweeping, around a
// vehicle, soldier or aircraft of the current player's, of
// Unit_Radial_Radius cells: the key, else its primary weapon's reach in
// whole cells (0: none drawn).
void Read_Radial_Keys(TechnoTypeClass const * type, INIClass * ini);
int Radial_Radius(BuildingTypeClass const * type);
int Unit_Radial_Radius(ObjectClass const * object);
void Draw_Unit_Radial(ObjectClass * object);
void Reset_Radials();

// The fixes (gamma12fixes.cpp; bugfixes/type1, type2):
// - "Gap Generator Radius above 127 cells": Read_Fix_Keys keeps a type's
//   GapRadiusInCells= and SuperGapRadiusInCells= as read (gamemd keeps a
//   signed byte); Gap_Radius answers it (`super`: the super radius), the
//   byte given without the key (TechnoClass's CreateGap and DestroyGap,
//   BuildingClass's power and Mission_Unload switches, the radial ring).
// - "Burst Abuse": Keeps_Burst, TechnoClass::SetTarget keeps the burst
//   count when the target goes.
// - "Units in Guard Mission Will not Chase Aircraft": Guard_Drops, a foot
//   on a Guard mission (not Area Guard) out of reach of an aircraft in the
//   air drops it (FootClass::ApproachTarget).
// - "MultiplayPassive=yes Houses Anger Players": Passive_House, a
//   MultiplayPassive=yes country is never the favourite enemy
//   (HouseClass::UpdateAngerNodes).
// - "Parasites Gaining Experience From Killing Allies": Ally_Kill, a
//   parasite culling a victim of its own house or an ally gains nothing.
// - Parasite_Ally_Kill: the same for a kill by a parasite's damage
//   (TechnoClass::RegisterDestruction), the parasite eating that victim.
// - "NoSpawnAlt and Temporal Warheads": Warp_Begins (TemporalClass::Fire,
//   before the warp kills the docked spawns) keeps how many were docked;
//   Frozen_Docked answers that while the spawner stays warped (UnitClass's
//   voxel drawing), so a frozen spawner keeps the body it had.
// - 3.0p1 "player-controlled infantry as one owner in campaigns":
//   Campaign_Occupier, in a campaign an occupiable building of a house
//   the player controls takes the infantry of another such house allied
//   with it (BuildingClass::CanBeOccupiedBy).
// - "Free Unit Initial Mission": Free_Unit_Harvests, whether a building's
//   FreeUnit= starts harvesting (a harvester or weeder) or area guards.
// - "Paradropping from Player-Loaded Aircraft": Dropped, a paradropped
//   passenger leaves the aircraft as a ground unload leaves its passenger
//   (out of an open-topped one, no transporter).
// - "Sonic Waves Respect Wall=no": Wave_Walls, whether a wave's warhead
//   damages walls (Wall=yes).
// - "Warning When a Too Long ID is Used": Long_Id, a box naming each type
//   ID longer than 24 characters once (AbstractTypeClass's constructor).
// - "NoSpawnAlt and Turret": Load_Spawn_Alt (ObjectTypeClass::LoadVoxel)
//   loads a turreted NoSpawnAlt=yes VehicleType's "%sWO" pair beside the
//   type (gamemd loads it in the turret's place, for a type without
//   Turret= only); a missing pair is no failure. Spawn_Alt_Voxel answers
//   the alternate body drawn (UnitClass's voxel drawing): the pair, the
//   main body without one, `given` for a type without Turret=.
// - 3.0p1 "Aircraft Partitioner Crash": Forget_Techno, a techno going
//   (TechnoClass's destructor) leaves the aircraft tracker's lists.
void Read_Fix_Keys(TechnoTypeClass const * type, INIClass * ini);
int Gap_Radius(TechnoTypeClass const * type, int radius, bool super);
bool Keeps_Burst();
bool Guard_Drops(FootClass const * foot, AbstractClass const * target);
bool Passive_House(HouseClass const * house);
bool Ally_Kill(TechnoClass const * killer, TechnoClass const * victim);
bool Parasite_Ally_Kill(TechnoClass const * victim, TechnoClass const * destroyer);
void Warp_Begins(TechnoClass * target);
bool Frozen_Docked(TechnoClass const * spawner, bool docked);
bool Campaign_Occupier(BuildingClass const * building, TechnoClass const * infantry);
bool Free_Unit_Harvests(UnitClass const * unit);
void Dropped(AircraftClass * aircraft, FootClass * trooper);
bool Wave_Walls(WarheadTypeClass const * warhead);
void Long_Id(char const * id);
bool Load_Spawn_Alt(ObjectTypeClass const * type, char const * imageFile);
VoxelStruct const * Spawn_Alt_Voxel(TechnoTypeClass const * art, VoxelStruct const * given);
void Forget_Techno(TechnoClass * techno);
void Reset_Fixes();
bool Unoperated(TechnoClass const * techno);

// The super weapons' availability and charging (gamma12supers.cpp;
// new/superweapons/availability, general). Read_Super_Keys (from
// Library::Read_Super_Weapon_Type) reads [SuperWeapon]:
// - SW.AllowPlayer= and SW.AllowAI= (yes): Super_Permitted (in Gamma 7's
//   Super_Allowed) refuses the weapon to a house controlled by a human
//   (HouseClass::IsControlledByHuman), or by the computer.
// - SW.Shots= (-1, unlimited): Shot (SuperClass::ClickFire, after a
//   launch; not for UseChargeDrain=yes) counts the house's shots, one-time
//   grants' too; at the limit Super_Permitted refuses it and the house
//   rechecks at once, so it is taken away (its cameo goes).
// - SW.AlwaysGranted= (no): Always_Granted (in Gamma 7's Super_Given) gives
//   it without a building to every house not defeated and not
//   MultiplayPassive=yes; the restrictions still apply.
// - SW.InitialReady= (no): the first time a house is granted the weapon
//   (Before_Grant and Granted around SuperClass::Grant in
//   HouseClass::AISupers) it is charged at once.
// - SW.VirtualCharge= (no; not for UseChargeDrain=yes): Losing (before
//   SuperClass::Lose in HouseClass::UpdateSuperWeaponsUnavailable) notes
//   the frames left; granted again, Granted takes off the frames passed
//   (charged when none are left).
// - Anim_Unrestricted: from Gamma 12 a building's Super animation follows
//   its listed weapon whatever restricts it (Gamma 7's Anim_Super).
// Modelled: per house and weapon, kept for the game (not saved); the
// background charge ignores power and holds; 0 shots means none.
void Read_Super_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
bool Super_Permitted(HouseClass const * house, int index);
// Shots_Of: for a weapon with SW.Shots= (not UseChargeDrain=yes), the
// shots `house` has left of it (none below 0) and SW.Shots=; false for
// one without, or out of the series.
bool Shots_Of(HouseClass const * house, int index, int * left, int * total);
bool Always_Granted(HouseClass const * house, int index);
bool Anim_Unrestricted();
void Shot(SuperClass * super);
void Before_Grant(SuperClass const * super);
void Granted(SuperClass * super, bool announce);
void Losing(SuperClass const * super);
void Reset_Supers();

// The super weapons' AI targeting (gamma12superai.cpp;
// new/superweapons/targeting). Read_AI_Keys reads [SuperWeapon]:
// - SW.AITargeting= DropPod, LightningRandom, Attack, LowPower and
//   LowPowerAttack (AI_Mode, asked first by Gamma 2's AI_Targeting,
//   whose default for Type=DropPod becomes DropPod). AI_Cell (first in Gamma 2's
//   AI_Target): DropPod a land cell 8 to 14 cells north, east, south or
//   west of the base centre (a random sector, 16 tries); LightningRandom a
//   random cell of the playable area the ranges, designators and
//   inhibitors allow (Gamma 6's Out_Of_Range; 32 tries); Attack,
//   LowPower, LowPowerAttack fire at no target (0, 0) while a building of
//   the house was attacked in the last 900 frames (gamemd's own AI's
//   "recent"), while its power output is below its drain, or both; Gamma
//   7's refusals treat them as NoTarget (No_Target_Like).
// - SW.AITargeting.Constraints= (Enemy, Offensive_Cell_Set/_Clear,
//   Defensive_Cell_Set/_Clear, LightningStorm_Inactive, Dominator_Inactive,
//   Attacked, LowPower; None) and its defaults by the mode (Nuke, Offensive,
//   MultiMissile, HunterSeeker, EnemyBase, DropPod: Enemy; LightningStorm
//   adds LightningStorm_Inactive; PsychicDominator Enemy,
//   Dominator_Inactive, Offensive_Cell_Clear; GeneticMutator
//   Offensive_Cell_Clear; the rest none): AI_Holds (Gamma 2's AI_Fire, in
//   place of Gamma 7's enemy test) holds the weapon while one is not met;
//   the last four do not bind a player's fire (SW.UseAITargeting=).
// - SW.AITargeting.Preference= (None, Offensive, Defensive; Offensive for
//   Nuke, LightningStorm, ParaDrop and MultiMissile, Defensive for
//   ForceShield): Preferred_Cell (Gamma 2's AI_Fire) fires at the
//   offensive (map action 135) or defensive (140) cell while it is set.
//   Modelled: gamemd's own picks (Nuke, LightningStorm, PsychicDominator,
//   GeneticMutator, ParaDrop, ForceShield) keep their built-in preferences
//   unless the key is given.
// - SW.UseAITargeting= (no) and Message.CannotFire= (MSG:CannotFire): a
//   click on the cameo (SidebarClass's) queues the launch event with the
//   cell -1, -1; when it runs (EventClass's execution, on every computer)
//   AI_Aimed runs Gamma 2's AI_Fire with the house's Fire_SW only noting
//   the cell (Aim_Taken), then fires there, or shows the owner
//   Message.CannotFire= (Gamma 2's Print_Message). Cameo_Held greys the
//   ready cameo while its constraints are not met (StripClass's drawing).
enum {
	Targeting_DropPod = 16,
	Targeting_LightningRandom = 17,
	Targeting_Attack = 18,
	Targeting_LowPower = 19,
	Targeting_LowPowerAttack = 20
};
enum {
	Constraint_Enemy = 1,
	Constraint_Offensive_Set = 2,
	Constraint_Offensive_Clear = 4,
	Constraint_Defensive_Set = 8,
	Constraint_Defensive_Clear = 16,
	Constraint_Storm_Inactive = 32,
	Constraint_Dominator_Inactive = 64,
	Constraint_Attacked = 128,
	Constraint_Low_Power = 256
};
enum { Preference_None = 0, Preference_Offensive = 1, Preference_Defensive = 2 };
void Read_AI_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
int AI_Mode(SuperWeaponTypeClass const * type);
int Constraints_Of(SuperWeaponTypeClass const * type);
int Preference_Of(SuperWeaponTypeClass const * type);
bool Constraints_Met(HouseClass const * house, SuperWeaponTypeClass const * type, bool manual);
bool AI_Holds(HouseClass const * house, SuperClass const * super);
bool Preferred_Cell(HouseClass const * house, SuperClass const * super, CellStruct & cell);
int AI_Cell(HouseClass const * house, SuperClass const * super, CellStruct & cell);
bool No_Target_Like(int mode);
bool Uses_AI_Targeting(SuperWeaponTypeClass const * type);
bool Aim_Taken(HouseClass const * house, CellStruct const & cell);
bool AI_Aimed(HouseClass * house, int index, CellStruct const & cell);
bool Cameo_Held(SuperClass const * super);
void Reset_Super_AI();

// Type=Battery and the houses' auxiliary power (gamma12battery.cpp;
// new/superweapons/types/battery, new/triggeractions, new/scripts).
// - Read_Battery_Keys: Type=Battery (no kind of gamemd's; UseChargeDrain=
//   forced on, Action= off: one click), Battery.Power= (0),
//   Battery.Overpower= and Battery.KeepOnline= (BuildingType lists, none).
//   Gamma 2's AI targeting defaults it to LowPower (Is_Battery).
// - Launch_Battery (SuperClass::Launch, after Gamma 1's firestorm): the
//   computer's launch switches it on as ClickFire switches the player's
//   (the drain from the charge, Gamma 2's SW.ChargeToDrainRatio=);
//   ClickFire's computer branch, which launches a charge/drain weapon only
//   while the house's firestorm is off, launches a battery anyway.
// - Battery_Update (HouseClass::Update, after Gamma 1's): the house's
//   present batteries draining (state 2) give their power and lists; a
//   change asks for the power (RecheckPower) and radar again.
// - Add_Auxiliary_Power (HouseClass::UpdatePower, before the library's
//   clamp and the blackout): the batteries' power plus trigger action 146
//   (146,11,<house>,0,0,0,0,<power>: Value through FindHouseByIndex,
//   Value2) and team script 65 (65,<power>: the team's house), summed;
//   a positive total is output, a negative one drain. Modelled: the
//   negative total as drain.
// - Kept_Online (BuildingClass::IsPowerOnline): a building of a
//   Battery.KeepOnline= type passes the low-power test and the
//   PoweredSpecial blackout and drain test (not its own switch, EMP,
//   engineer or mission tests).
// - Battery_Overpower (BuildingClass::Update, after gamemd's
//   UpdateOverpowered): a building of a Battery.Overpower= type is
//   overpowered (its secondary weapon); one not Overpowerable= is
//   released when the battery stops.
// - Trigger_Action (TActionClass::Execute, kinds above 0x91; -1 not ours):
//   146. Script_Step (TeamClass's script, actions above 64; true when
//   taken): 65, its step completed.
void Read_Battery_Keys(SuperWeaponTypeClass * type, INIClass * ini);
bool Is_Battery(SuperWeaponTypeClass const * type);
bool Launch_Battery(SuperClass * super);
void Battery_Update(HouseClass * house);
void Add_Auxiliary_Power(HouseClass const * house, int & output, int & drain);
int Auxiliary_Power(HouseClass const * house);
void Give_Auxiliary_Power(HouseClass * house, int power);
bool Kept_Online(BuildingClass const * building);
void Battery_Overpower(BuildingClass * building);
int Trigger_Action(TActionClass const * action, TriggerClass * trigger, ObjectClass * object);
bool Script_Step(TeamClass * team, ScriptActionNode const & node);
void Reset_Battery();

// The super weapon kinds' 3.0 keys (gamma12superkinds.cpp; read by
// Read_Kind_Keys):
// - Chronosphere.KillCargo= (no; on the chronosphere, Gamma 2's
//   Warp_Sphere): Kill_Cargo kills the passengers (TechnoClass::
//   KillPassengers) of every foot the warp moves (SuperClass's warp, after
//   its curtain, immobile, warping and factory tests) and the passengers
//   and garrison (BuildingClass::KillOccupants) of every building it moves
//   (Gamma 2's Chrono_Shift_Buildings). Modelled: nobody is credited.
// - Deliver.BaseNormal= (yes): with no, the buildings a delivery places
//   (Gamma 1's deliveries: Delivery_Begins and _Ends around them,
//   Delivered for each building placed) give no base space: Base_Normal
//   (DisplayClass's adjacency test, for the house's own and an ally's
//   buildings). Forget_Delivered (Forget_Techno) drops a destroyed one.
// - Type=HunterSeeker: a Harvester=yes unit released (Gamma 6's
//   Release_Hunter) goes harvesting (Release_Harvester: Mission::Harvest)
//   and is not hunted for (Hunter_Harvests ends Gamma 6's Hunter_Update:
//   no target, no self-destruction).
void Read_Kind_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
void Kill_Cargo(SuperClass const * warp, TechnoClass * techno);
void Delivery_Begins(char const * weapon);
void Delivery_Ends();
void Delivered(ObjectClass const * building);
bool Base_Normal(ObjectClass const * building);
void Forget_Delivered(ObjectClass const * object);
bool Hunter_Harvests(UnitTypeClass const * type);
bool Release_Harvester(UnitClass * unit);
void Reset_Kinds();

// Trigger events 62 to 88 and KeepAlive= (gamma12events.cpp;
// new/triggerevents, new/keepalive).
// - Event_Attach (TEventClass::GetAttachType): 75, 76, 78, 81, 82, 87, 88
//   the house's (8: its tags hear event 8 every 8 frames), 77 and 86 the
//   logic's (0x10: every frame), the rest from 62 to 85 the object's (2).
// - Event_Occured (TEventClass::HasOccured, first; -1 not ours). The
//   situational ones: 78 while the trigger's house has reverse engineered
//   the type named (Gamma 2's Reverse_Engineered); 81 and 82 while the
//   trigger's house has at least / fewer than Value of the type named, 86
//   while all houses have no more than Value (counted as Tech Type Exists
//   counts: the whole techno array); 87 and 88 (persistent) once the house
//   Value names (Gamma 7's Event_House: Player @ X too) has no KeepAlive
//   object / building. The incidental ones are true only for their own
//   raise and never in the Armageddon mode; the by-house ones (63, 65, 68,
//   70, 72, 74, 84, 85) when the raise's house is the one Value names;
//   67 to 70, 75 to 77, 79, 80 and 85 persistent.
// - The raises, by-house kind first: Raise_Emp (Gamma 1's EMP, after its
//   loop, for those still in the techno array: 63/62 disabled, 65/64 a
//   healing EMP's waking; the firer's house); Raise_Spotlight
//   (BuildingLightClass's sweep, after Enemy In Spotlight); Raise_Driver_
//   Killed (Gamma 2's Kill_Driver: 68/67, the killer's house);
//   Raise_Vehicle_Taken (70/69: InfantryClass's hijack before Entered By,
//   UnitClass's run-over hijack, Gamma 2's Reclaim by a driver);
//   Raise_Abduction (Gamma 2's abduction, after the taking: 72/71 on the
//   victim by the abductor's house, 74/73 on the abductor by the victim's
//   first house); Raise_Reversed (Gamma 2's reverse engineering: 80 for
//   the type put in, then 79); Raise_Attacked (ObjectClass::ReceiveDamage,
//   a hit that does not kill: 84/83, the attacker's house, else the
//   attacking house); Raise_Death (TechnoClass::RegisterDestruction and
//   RegisterKill, before gamemd's death events: 84/83, then 85);
//   Super_Launched (SuperClass::Launch: 75 to the owner's tags, 77 to the
//   logic's, near the waypoint as Comes Near Waypoint: 0x500 leptons,
//   Modelled from the cell's centre on the ground plane); Super_
//   Deactivated (SuperClass::ClickFire, a draining weapon switched off:
//   76). Modelled: a drain running out is no deactivation.
// - [TechnoType] KeepAlive= (Read_Event_Keys; Keeps_Alive: given, else yes
//   for a building neither Insignificant= nor DontScore=): once any type
//   gives it (Keep_Alive_Given), a short game's house is beaten
//   (HouseClass::Update) when it has no KeepAlive object (Kept_Alive) and
//   none of the BaseUnit= vehicles, instead of no building. Kept_Alive
//   remembers the object it found (Forget_Keeper drops a destroyed one).
unsigned Event_Attach(int kind);
int Event_Occured(TEventClass * event, int raised, HouseClass * house, bool * persistent);
void Read_Event_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Keeps_Alive(TechnoTypeClass const * type);
bool Keep_Alive_Given();
bool Kept_Alive(HouseClass const * house, bool buildings);
void Forget_Keeper(TechnoClass const * techno);
void Raise_Emp(TechnoClass * techno, bool on, HouseClass const * by);
void Raise_Spotlight(BuildingClass * building);
void Raise_Driver_Killed(TechnoClass * vehicle, HouseClass const * by);
void Raise_Vehicle_Taken(TechnoClass * vehicle, HouseClass const * by);
void Raise_Abduction(TechnoClass * abductor, TechnoClass * victim, HouseClass const * victimHouse);
void Raise_Reversed(BuildingClass * building, TechnoTypeClass const * type);
void Raise_Attacked(ObjectClass * object, TechnoClass * attacker, HouseClass const * by);
void Raise_Death(TechnoClass * techno, TechnoClass * destroyer, HouseClass const * by);
void Super_Launched(SuperClass const * super, CellStruct const & cell);
void Super_Deactivated(SuperClass const * super);
void Reset_Events();

// Trigger actions 147 to 149, team scripts 66 to 70 and Convert.Script=
// (gamma12actions.cpp; new/triggeractions, new/scripts,
// new/typeconversion), from Trigger_Action's and Script_Step's defaults:
// - Map_Action: 147,0,<house>,..: Gamma 2's Remove_Driver on every
//   vehicle whose tag holds the trigger, to the house (TActionClass's
//   FindHouseByIndex; -1 the Special house; no such house, nothing); 148,
//   0,<eva>,..: Eva_Voice, the voice Gamma 4's Eva_Type answers from then
//   on (-1 none: -2; -3 never set); 149,0,<group>,..: the Group of the
//   techno that set the trigger off.
// - Team_Script: 66,0 Remove_Driver on the team's vehicles (to the Special
//   house); 67,0 each CanDrive= or VehicleThief= soldier (Gamma 2's
//   Steals) is sent (Capture, the vehicle its destination) to the closest
//   vehicle it may hijack or drive (Gamma 2's Hijackable, no train) and
//   leaves the team; Taking_Vehicle (the top of FootClass::Mission_
//   Capture) keeps it on the way, sends it to the next closest once that
//   one is gone or no longer to be taken, and stops it (Guard) when there
//   is none; one sent elsewhere since is no longer followed (Forget_Taker
//   at its death); 68,0 Gamma 11's Convert into each member's
//   [TechnoType] Convert.Script= (none: unaffected; Read_Action_Keys, a
//   type of the member's kind); 69,<frames> and 70,<frames>: Gamma 10's
//   Script_Hold (no cloaking, no firing; 0 ends it).
// Modelled: the soldiers' distance is straight (no path asked); 148's
// voice is every player's (the action runs on every computer); the voice
// and the takers are not saved; 3.0's restated conversion rules are Gamma
// 11's (spotlights and attached effects unchanged).
int Map_Action(TActionClass const * action, TriggerClass * trigger, ObjectClass * object);
bool Team_Script(TeamClass * team, ScriptActionNode const & node);
void Read_Action_Keys(TechnoTypeClass const * type, INIClass * ini);
TechnoTypeClass * Script_Type(TechnoTypeClass const * type);
int Eva_Voice();
bool Taking_Vehicle(FootClass * foot);
void Forget_Taker(TechnoClass const * techno);
// After hijacking (3.0's hijackers page; gamma12actions.cpp): After_Taking
// (the end of Gamma 2's Hijacked and Reclaim) puts a human's vehicle on
// Guard and a computer's on Hunt (gamemd leaves both on Guard). Modelled:
// as new in 3.0 (the page's marker is 0.2's).
void After_Taking(TechnoClass * vehicle);
// Lone player and single-team skirmish (3.0; ui-features/
// loneplayerskirmish): Single_Team, in the skirmish dialog's start, lets
// every computer player stand on the player's team (Gamma 1's lone
// skirmish then also covers "no AI opponent"); the match ends, as
// HouseClass::AcceptDefeat has it, once a computer teammate is defeated
// (all left allied).
bool Single_Team();
void Reset_Actions();
void Reset_Technos();

// The series' [General] keys (from Library::Read_General).
void Read_General(CCINIClass * ini);

// Forgets the series' state.
void Reset();

} // namespace Gamma12
} // namespace Library
