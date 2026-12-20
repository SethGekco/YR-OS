#pragma once

// Library Delta 4: Phobos 0.4 and 0.4.0.1 (2025 to 2026-01), series P4
// (docs/LIBRARIES.md "Delta 4"). 0.4's changes to the keys of Delta 1 to 3
// stay with them (delta1*.cpp to delta3*.cpp by Delta_Series()); this
// header holds what they share. Read by gamemd's own files: forward
// declarations only (VC6).

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AbstractClass;
class AircraftClass;
class AircraftTrackerClass;
class AnimClass;
class AnimTypeClass;
class BuildingClass;
class BuildingTypeClass;
class BulletClass;
class BulletTypeClass;
class CCINIClass;
class CellClass;
class ConvertClass;
class ColorScheme;
class EBolt;
class EventClass;
class FootClass;
class HouseClass;
class INIClass;
class InfantryClass;
class LightConvertClass;
struct ILocomotion;
class JumpjetLocomotionClass;
class LocomotionClass;
struct Matrix3D;
struct VoxelStruct;
union VoxelIndexKey;
class ObjectClass;
enum class RadioCommand : int; // object/objectclass.h
class ObjectTypeClass;
class PlanningNodeClass;
class TerrainClass;
class TerrainTypeClass;
class ParticleSystemClass;
class ParticleSystemTypeClass;
class ParticleTypeClass;
class Randomizer;
class SpawnManagerClass;
class SuperClass;
class ScenarioClass;
class SuperWeaponTypeClass;
class Surface;
class TActionClass;
class TEventClass;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class WarheadTypeClass;
class WeaponTypeClass;
class WaveClass;

namespace Library {
namespace Delta4 {

// Delta_Series() is 4 or more.
bool In_Series();

// [Warhead] EffectsRequireVerses= (yes): Phobos' own warhead effects
// (critical hits, the shield keys, RemoveDisguise=, RemoveMindControl=)
// reach a techno only through a non-zero Verses= against its armor, its
// shield's while the shield stands and the warhead does not penetrate
// it. True outside the series.
bool Effects_Reach(WarheadTypeClass const * warhead, TechnoClass const * techno);

// CellSpread reaching a techno (0.4): a building through any cell of its
// foundation, each cell's centre at the building's height; anything else
// (and a building outside the series) through its centre, as before.
bool Spread_Reaches(TechnoClass const * techno, CoordStruct const & centre, int reach);

// Phobos' warhead effects on a damage area (0.4's fix; Area_Effects at the
// start of MapClass::DamageArea, past its early ends): from Delta 4 a
// damage area that no projectile's detonation brought applies them
// (Delta3::Warhead_Effects) at its centre, for its source, with no target.
// Effects_Applied notes a projectile's (Delta 2's Detonated with its
// bullet; its own damage area, the same warhead at the same place in the
// same frame, then applies none); Hold_Area_Effects keeps them off around
// a damage area whose caller applies them itself, and while they apply.
void Area_Effects(WarheadTypeClass * warhead, CoordStruct const & coords, TechnoClass * source, HouseClass * house);
void Effects_Applied(WarheadTypeClass const * warhead, CoordStruct const & coords);
void Hold_Area_Effects(bool hold);

// The anim's ExtraShadow= (yes): a tumbling debris or meteor animation's
// ground picture (0.4; Delta 1 asked Shadow=).
bool Extra_Shadow(AnimTypeClass const * type);
// An AltPalette=yes animation with an owner is drawn in the owner's
// colour scheme (0.4's fix, AnimClass::DrawIt): the house's shaded one,
// which the cell's light darkens; gamemd took the first scheme listed,
// the first [Colors] entry's single-shade one, which nothing darkens (so
// it showed over the dark of the shroud). One without an owner: the
// scheme [AudioVisual] AnimRemapDefaultColorScheme= names (a 0.4 key the
// 0.4.0.2 pages first document; delta4colors.cpp Anim_Default_Scheme,
// -1 without it). Null otherwise.
LightConvertClass * Alt_Palette(AnimClass const * anim);
int Anim_Default_Scheme();
// Tiled_Palette (AnimClass::DrawIt's Tiled=yes column, ANIM.PAL in
// gamemd, `stock`): the animation's [Animation] CustomPalette= (Gamma 2,
// Ares' key) from Delta 4 (Phobos 0.4).
ConvertClass * Tiled_Palette(AnimTypeClass const * type, ConvertClass * stock);

// A hovering jumpjet vehicle turns its body to its target as other units
// do: when the weapon it would fire at it is not OmniFire= (0.4, the
// [JumpjetControls] TurnToTarget= keys retired). Not a TurretSpins= one.
bool Jumpjet_Faces(UnitClass const * unit);
// A grounded jumpjet starting to move keeps its facing (0.4's fix,
// JumpjetLocomotionClass::Process): the locomotor's facing takes the
// body's before the first step; gamemd's first step gave the body the
// locomotor's old facing (bottom-right for one that never flew).
bool Grounded_Facing();
// Under EMP (0.4's fix): a vehicle's turret stands still (Emp_Turret,
// UnitClass::Update: true when it does, its turn stopped where it is and
// UpdateRotation skipped) and a jumpjet's wobble holds its phase
// (Emp_Wobble, JumpjetLocomotionClass's flight step: 0 for the step then,
// else `step`). gamemd turned and wobbled on.
bool Emp_Turret(UnitClass * unit);
double Emp_Wobble(ObjectClass const * object, double step);
// Still_Matrix (delta4.cpp; LocomotionClass::Draw_Matrix for the Teleport
// locomotor, TunnelLocomotionClass::Draw_Matrix above ground; 0.4's
// fixes): from Delta 4 a teleporting vehicle tips onto the slope it stands
// on as a driving one does (none on a bridge or off the ground), and it
// and a drill vehicle above ground are turned over by their
// AngleRotatedSideways / Forwards as other vehicles are: LocomotionClass::
// Sloped_Draw_Matrix with the cell's slope, fully tipped (upright, the
// same matrix and cache key as the drill's own). gamemd drew a teleporting
// vehicle flat and a drill one on its slope, neither turned over. True
// with `matrix` filled; `teleport` asks for the Teleport locomotor.
bool Still_Matrix(LocomotionClass * locomotor, VoxelIndexKey * key, Matrix3D * matrix, bool teleport);
// An SHP vehicle's turret frame is drawn at its TurretOffset= (0.4's fix,
// UnitClass's SHP drawing): the offset (forward, and Delta 2's lateral
// and height) turned with the body as GetFLH turns it, onto the screen;
// the turret's own picture point. gamemd drew it at the body's centre.
// Answers `centre` itself before Delta 4 or without an offset.
Point2D const * Shp_Turret_At(UnitClass const * unit, Point2D const * centre);

void Read_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini);
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);

// The damage's own warhead keys (delta4damage.cpp).
// PenetratesIronCurtain= / PenetratesForceShield=: the curtain (the force
// shield) does not stop the warhead's damage.
bool Curtain_Penetrated(TechnoClass const * techno, WarheadTypeClass const * warhead);
// RemoveParasite=: whether a hit of the warhead (`healing` a heal) makes a
// parasite leave; gamemd: a heal.
bool Removes_Parasite(WarheadTypeClass const * warhead, bool healing);
// ApplyModifiersOnNegativeDamage=: a heal through PercentAtMax= and
// Verses= (Negative_Damage, never above 0).
bool Negative_Modified(WarheadTypeClass const * warhead);
int Negative_Damage(int damage, WarheadTypeClass const * warhead, int armor, int distance);
// Nonprovocative=: no announcement, attacked events, base defence or
// retaliation.
bool Nonprovocative(WarheadTypeClass const * warhead);
// A CanC4=no building's point of damage not given: a heal, or
// CanC4.AllowZeroDamage=yes.
bool C4_Spared(BuildingClass const * building, int damage);
void Read_Damage_Keys(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Building_Damage(BuildingTypeClass const * type, INIClass * ini);
void Reset_Damage();

// The detonation's keys (delta4warheads.cpp).
// CreateAnimsOnZeroDamage=: SelectDamageAnimation's pick for no damage.
bool Zero_Damage_Anims(WarheadTypeClass const * warhead);
// Conventional.IgnoreUnits=: a hit surface ship's water splashes.
bool Ignores_Units(WarheadTypeClass const * warhead);
// AnimList.* and SplashList.* (CreateAll, CreationInterval, ScatterMin,
// ScatterMax; Crit.AnimList.CreateAll=): the bullet's animations made here
// (or none this time); false: gamemd's one.
bool Detonation_Anims(BulletClass * bullet, AnimTypeClass * picked, CoordStruct const & where);
// Critical hits: Crit.AffectsHouses=, a shield's ImmuneToCrit=,
// Crit.AnimList.CreateAll= (on the targets or in AnimList='s place),
// Crit.Warhead.FullDetonation= (true: done here), Crit.ActiveChanceAnims=.
bool Crit_House_Affected(WarheadTypeClass const * warhead, HouseClass const * firer, TechnoClass const * techno);
bool Crit_Immune_Shield(TechnoClass const * techno);
bool Crit_Creates_All(WarheadTypeClass const * warhead, bool onTargets);
bool Crit_Full_Detonation(WarheadTypeClass const * warhead, WarheadTypeClass * critWarhead, int damage,
	TechnoClass * target, TechnoClass * firer);
void Active_Chance_Anim(WarheadTypeClass const * warhead, CoordStruct const & where, TechnoClass const * firer);
// A warhead's detonation through a projectile of its own at `where` (on
// `target`, else the cell); false when none could be made.
bool Detonate_Full(WarheadTypeClass * warhead, int damage, AbstractClass * target, CoordStruct const & where,
	TechnoClass * firer, HouseClass * house);
// Debris: Debris.Conventional= (none on water), the count's top (0.4:
// MaxDebris=; gamemd MaxDebris - 1), DebrisAnims= in MetallicDebris='s
// place (Debris_Total: its count, else `stock`'s; Debris_Pick: its entry,
// else `stock`'s).
bool Debris_Skipped(WarheadTypeClass const * warhead, CoordStruct const & where);
int Debris_Most(WarheadTypeClass const * warhead);
int Debris_Total(WarheadTypeClass const * warhead, int stock);
AnimTypeClass * Debris_Pick(WarheadTypeClass const * warhead, int index, AnimTypeClass * const * stock);
// Rocker.AmplitudeOverride= and .AmplitudeMultiplier=: the rocker's
// amount (gamemd the damage).
double Rocker_Amount(WarheadTypeClass const * warhead, int damage);
// AmbientDamage.Warhead=, AmbientDamage.IgnoreTarget=; a railgun's
// ambient damage (true: dealt here; 0.4 also where the line met the
// ground).
WarheadTypeClass * Ambient_Warhead(WeaponTypeClass const * weapon);
bool Ambient_Spares(WeaponTypeClass const * weapon, ObjectClass const * object, AbstractClass const * target);
bool Railgun_Damage(TechnoClass * firer, WeaponTypeClass const * weapon, ObjectClass * const * objects, int count,
	AbstractClass const * target);
// ExtraWarheads=: after the bullet's own detonation.
void Extra_Warheads(BulletClass * bullet, CoordStruct const & where);
void Read_Detonation_Keys(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Weapon(WeaponTypeClass const * weapon, INIClass * ini);
void Read_Shield_Crit(CCINIClass * ini);
void Reset_Detonation();

// Weapon selection and firing (delta4weapons.cpp). ROF_Random_Delay:
// GetROF's random frames (ROF.RandomDelay=, the weapon's else
// [CombatDamage]'s; gamemd 0 to 2; with neither, 0 in Delta 4, 0 to 2
// from Delta 5). Kicks_Out: KickOutPassengers= of the
// weapon an aircraft fires (yes: gamemd's drop). Forced_Weapon:
// ForceWeapon.Cloaked=, ForceWeapon.Disguised= (-1: none).
int ROF_Random_Delay(WeaponTypeClass const * weapon);
bool Kicks_Out(TechnoClass * techno, int weaponIndex);
// Fire_Once_Sequence (TechnoClass::Fire, around a FireOnce= weapon's
// SetTarget(nullptr); begin true then false): with the weapon's
// FireOnce.ResetSequence=no an infantry's InfantryClass::SetTarget asks
// Keep_Sequence and leaves its firing sequence playing (the target is
// still forgotten).
void Fire_Once_Sequence(TechnoClass const * techno, WeaponTypeClass const * weapon, bool begin);
bool Keep_Sequence();
int Forced_Weapon(TechnoClass const * techno, TechnoClass const * target);
void Read_Weapon_Firing(WeaponTypeClass const * weapon, INIClass * ini);
void Read_Techno_Weapons(TechnoTypeClass const * type, INIClass * ini);
void Read_Combat(CCINIClass * ini);
void Reset_Weapons();
// Drop pods by type (delta4droppod.cpp): a TechnoType's DropPod.* keys
// (Read_Pod_Keys) in place of the rules' for its pod (Pod_Angle, Pod_Speed,
// Pod_Height, Pod_Weapon, Pod_Puff, Pod_Ground with 0 from the east and 1
// from the west, Pod_Entry: `stock` when not given), the soldier's pod
// shape (Pod_Image, POD.SHP when none), the trailer each frame it falls
// (Pod_Trailer, Gamma 6's before Delta 4), whether the weapon fires while
// falling (Pod_Falls_Firing) or once where it lands (Pod_Landing_Shot),
// and whether an object fell in a pod this frame or the last
// (Pod_Falling).
void Read_Pod_Keys(TechnoTypeClass const * type, INIClass * ini);
double Pod_Angle(TechnoClass const * techno, double stock);
int Pod_Speed(TechnoClass const * techno, int stock);
int Pod_Height(TechnoClass const * techno, int stock);
WeaponTypeClass * Pod_Weapon(TechnoClass const * techno, WeaponTypeClass * stock);
AnimTypeClass * Pod_Puff(TechnoClass const * techno, AnimTypeClass * stock);
AnimTypeClass * Pod_Ground(TechnoClass const * techno, int which, AnimTypeClass * stock);
AnimTypeClass * Pod_Entry(TechnoClass const * techno, AnimTypeClass * stock);
void * Pod_Image(TechnoClass const * techno);
void Pod_Trailer(TechnoClass * techno, CoordStruct const & where);
bool Pod_Falls_Firing(TechnoClass const * techno);
void Pod_Landing_Shot(TechnoClass * techno, CoordStruct const & landed, CoordStruct const & destination, WeaponTypeClass * weapon);
bool Pod_Falling(ObjectClass const * object);
void Reset_Pods();
// Type conversion (delta4convert.cpp; Gamma 11's Change_Type): a warhead's or
// a superweapon's ConvertN.From=, .To=, .AffectedHouses= pairs
// (Read_Warhead_Converts, Read_Super_Converts; a techno takes only the first
// pair that has it); Warhead_Converts, whether a warhead has any, and
// Warhead_Convert one techno it reaches (Delta 2's Detonated, by `house`,
// the firer's); Super_Convert every techno on launch (Super_Launched; the
// number converted); a TechnoType's Convert.HumanToComputer= and
// Convert.ComputerToHuman= (Read_Owner_Converts) on a change of hands
// (FootClass::SetOwningHouse: Owner_Changing before it, Owner_Changed after).
void Read_Warhead_Converts(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Super_Converts(SuperWeaponTypeClass const * type, INIClass * ini);
void Read_Owner_Converts(TechnoTypeClass const * type, INIClass * ini);
bool Warhead_Converts(WarheadTypeClass const * warhead);
bool Warhead_Convert(WarheadTypeClass const * warhead, HouseClass const * house, TechnoClass * techno);
int Super_Convert(SuperClass const * super);
void Owner_Changing(TechnoClass const * techno);
void Owner_Changed(TechnoClass * techno);
void Reset_Converts();
// [Weapon] Burst.FireWithinSequence= (InfantryClass::UpdateFiring): the
// frame of the firing sequence a soldier's later burst shot leaves on
// (Burst_Fire_Frame; `fireFrame` when none), and after a shot the next
// one's frame noted or the burst ended and the weapon reloading
// (Burst_Fired).
int Burst_Fire_Frame(InfantryClass const * infantry, int weaponIndex, int fireFrame);
void Burst_Fired(InfantryClass * infantry, int weaponIndex);

// SelectWeapon's choices (delta4weapons.cpp). Select_Weapon: the forced
// weapons above, AAOnly= on one of the two, a wall for a Wall=yes
// secondary (-1: none). Air_Weapon: the choice for an AA secondary against
// a target in the air (an AA primary, NoSecondaryWeaponFallback.AllowAA=;
// out of the series Delta 3's). Gattling_Weapon: an IsGattling=yes
// stage's pair (-1: gamemd's). Can_Fire_At: AAOnly= (GetFireError).
int Select_Weapon(TechnoClass const * techno, AbstractClass * target, WeaponTypeClass const * primary,
	WeaponTypeClass const * secondary);
int Air_Weapon(TechnoClass const * techno, WeaponTypeClass const * primary);
int Gattling_Weapon(TechnoClass * techno, AbstractClass * target, int stage);
bool Can_Fire_At(WeaponTypeClass const * weapon, AbstractClass const * target);
// Ground_Illegal (GetFireError, a target that is no techno) and
// Terrain_Secondary (SelectWeapon, after gamemd's cell test): from Delta 4
// (Phobos 0.4) a TerrainType object counts as its cell's ground, land or
// water (or beach): LandTargeting=1 may not fire at one on land,
// LandTargeting=2 takes the secondary against it there; NavalTargeting=6
// may not fire at a water or beach cell or a TerrainType object on one.
bool Ground_Illegal(TechnoClass const * techno, AbstractClass const * target);
bool Terrain_Secondary(TechnoClass const * techno, AbstractClass const * target);

// Scatter (delta4weapons.cpp): a Cluster= blast's distance
// (ClusterScatter.Min=, .Max=; gamemd 256 to 512 leptons) and a flak
// Inviso= shot's spread (BallisticScatter.Min=, .Max=; gamemd 0 to twice
// [CombatDamage] BallisticScatter=), both drawn from the scenario's random
// numbers as gamemd draws them.
int Cluster_Distance(BulletTypeClass const * type);
int Flak_Spread(BulletTypeClass const * type, Randomizer & random);
void Read_Projectile(BulletTypeClass const * type, INIClass * ini);
// TechnoClass::Fire's arcing throw: [Projectile]
// Arcing.AllowElevationInaccuracy=no aims at a target above exactly;
// otherwise Ballistics::FindDirection's answer.
bool Arc_Direction(BulletTypeClass const * type, bool high, int speed, int distance, int height, double gravity,
	DirStruct * direction);

// Bolt.Arcs= (delta4weapons.cpp): the bends of a weapon's electric bolt
// (8 unless set).
void Mark_Bolt_Arcs(EBolt const * bolt, WeaponTypeClass const * weapon);
int Bolt_Arcs(EBolt const * bolt);
void Forget_Bolt_Arcs(EBolt const * bolt);

// Techno sounds and toggles (delta4technos.cpp). Grinder_Silent:
// Grinding.PlayDieSound=no. Slaves_Free_Sound: the freed slave's
// SlavesFreeSound=, else [AudioVisual]'s. Created_Voice_Global: plays an
// IsVoiceCreatedGlobal=yes VoiceCreated= in place of EVA_UnitReady (false:
// none). Created_Voice: the owner's VoiceCreated= otherwise.
// Jumpjet_Spins: JumpjetRotateOnCrash=. Crash_Holds_Fire: a crashing
// jumpjet fires nothing. Spawn_Delay: Spawner.DelayFrames=
// (gamemd 9 or 20). Explodes: Explodes= but for a building built up or
// sold with Explodes.DuringBuildup=no.
bool Grinder_Silent(BuildingClass const * grinder);
int Slaves_Free_Sound(TechnoClass const * slave);
bool Created_Voice_Global(TechnoClass const * techno);
void Created_Voice(TechnoClass * techno);
bool Jumpjet_Spins(ObjectClass const * object);
// Jumpjet_Shadow_Bridge (UnitClass::DrawAsVXL): a jumpjet vehicle's shadow
// is raised onto an elevated bridge it is above, as gamemd raised only a
// carried vehicle's (60 pixels, at least a bridge's height off the ground
// over a bridge head whose neighbour along the bridge is one too); gamemd
// left a jumpjet's on the ground under the bridge.
bool Jumpjet_Shadow_Bridge(TechnoClass const * techno);
// Disguise_Removed (Delta 2's RemoveDisguise=, after the disguise is
// taken off): a vehicle does not take its disguise back for [General]
// InfantryBlinkDisguiseTime= frames.
void Disguise_Removed(TechnoClass * techno);
bool Crash_Holds_Fire(TechnoClass const * techno);
int Spawn_Delay(TechnoClass const * owner);
bool Explodes(TechnoClass const * techno);
void Read_Techno_Sounds(TechnoTypeClass const * type, INIClass * ini);
void Reset_Technos();

// Crates, crushing and Ivan bombs (delta4toggles.cpp). Crate_Cell_Allowed:
// a random crate's drawn cell (in the playable area; land with
// CrateOnlyOnLand=). Unit_Crate_Capped: UnitCrateVehicleCap= (gamemd 50).
// Free_MCV: FreeMCV= and FreeMCV.CreditsThreshold= (gamemd: money over
// 1500). Crate_Reroll: CrateGoodie.RerollChance= draws again.
// Tilts_When_Crushing: TiltsWhenCrushes.Vehicles= / .Overlays= (`stock`
// outside the series). Crush_Tilt: CrushForwardTiltPerFrame= (else
// `stock`). Crush_Overlay_Tilt: CrushOverlayExtraForwardTilt= (0.02).
// Crush_Slowdown: CrushSlowdownMultiplier= (else `stock`). Bomb_Coords and
// Bomb_Point: IvanBombAttachToCenter= (a building's centre).
bool Crate_Cell_Allowed(CellStruct const & cell);
bool Unit_Crate_Capped(HouseClass const * owner);
bool Free_MCV(HouseClass const * owner);
bool Crate_Reroll(TechnoTypeClass const * type);
bool Tilts_When_Crushing(TechnoClass const * techno, bool vehicles, bool stock);
float Crush_Tilt(TechnoClass const * techno, float stock);
float Crush_Overlay_Tilt(TechnoClass const * techno);
double Crush_Slowdown(TechnoClass const * techno, double stock);
CoordStruct Bomb_Coords(ObjectClass const * target);
void Bomb_Point(ObjectClass const * target, Point2D * point);
void Read_Crush_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Toggles(CCINIClass * ini);
void Reset_Toggles();

// Spawner.AttackImmediately= (delta4technos.cpp): the carrier's spawns
// attack as each is out.
bool Attacks_At_Once(TechnoClass const * owner);

// Factory bonuses and build area (delta4production.cpp). Plant_Cost: the
// house's factory plant cost multiplier for `type`, its plants'
// FactoryPlant.AllowTypes= and .DisallowTypes= asked (gamemd's
// HouseClass::GetFactoryPlantCostMultiplier when none has a list).
// Factory_Count: the house's factories of the kind less those with
// ExcludeFromMultipleFactoryBonus=yes. Gives_Build_Area: whether
// `neighbour` gives `placing` build area (Adjacent.Allowed=,
// .Disallowed=, NoBuildAreaOnBuildup=).
double Plant_Cost(HouseClass const * house, TechnoTypeClass const * type);
int Factory_Count(HouseClass const * house, int kind, bool naval);
bool Gives_Build_Area(BuildingTypeClass const * placing, ObjectClass const * neighbour);
// Delta 6 (Phobos 0.5) Adjacent.Disallowed.Prohibit=: whether a building
// of a disallowed type near `placing`'s footprint at `center` forbids the
// place for house `houseIndex` (delta4production.cpp).
bool Prohibits_Placement(BuildingTypeClass const * placing, int houseIndex, CellStruct const * center);
void Read_Building_Keys(TechnoTypeClass const * type, INIClass * ini);
void Reset_Production();

// Building unit repair (delta4repair.cpp). Repair_Rate: Units.RepairRate=
// (else `stock`, minutes). Repair_Step and Repair_Cost: Units.RepairStep=,
// .RepairPercent=, .UseRepairCost= of `from`, the building repairing
// (else `stock`). Airfield_Repair: an airfield's RequestRepair to `craft`
// (a RadioCommand) on the craft's own Units.RepairRate= timer.
double Repair_Rate(BuildingClass const * building, double stock);
int Repair_Step(TechnoClass const * from, int stock);
int Repair_Cost(TechnoClass const * techno, TechnoClass const * from, int stock);
int Airfield_Repair(BuildingClass * building, TechnoClass * craft);
void Forget_Repaired(TechnoClass const * techno);
void Read_Repair_Keys(TechnoTypeClass const * type, INIClass * ini);
void Reset_Repair();

// Particles and fixes (delta4particles.cpp). Fire_Follows:
// AdjustTargetCoordsOnRotation=. Gas_Drift: Gas.MaxDriftSpeed= (2).
// Skip_Natural_System: no NaturalParticleSystem= while the map is read.
// Free_Captured: an engineer's capture frees a mind-controlled building.
bool Fire_Follows(ParticleSystemTypeClass const * type);
int Gas_Drift(ParticleTypeClass const * type);
bool Skip_Natural_System();
void Free_Captured(TechnoClass * techno);
void Read_Particle_System_Keys(ParticleSystemTypeClass const * type, INIClass * ini);
void Read_Particle_Keys(ParticleTypeClass const * type, INIClass * ini);
void Reset_Particles();

// Fixes (delta4fixes.cpp). Campaign_Redeploys: [Basic] MCVRedeploys= or
// action 510 in a campaign. Undeploy_Answer: BuildingClass::CanUndeploy's
// answer (-1 gamemd's; UndeploysInto.Sellable=, the campaign's
// redeploying). Sale_Eva: EVA_StructureSold for a sold UndeploysInto
// building. Hide_Rally_Line: a factory packing up. Wet_Sequence:
// SecondaryFire/SecondaryProne in water are WetAttack. Sensors_Skip: an
// ally's building is not sensed onto the radar. Trigger_Action: action
// 510 (-1 not ours). Read_Map_Basic: the map's [Basic] and its houses'
// RepairBaseNodes=.
bool Campaign_Redeploys();
int Undeploy_Answer(BuildingClass const * building);
bool Sale_Eva(BuildingClass const * building);
bool Hide_Rally_Line(BuildingClass const * building);
int Wet_Sequence(int sequence);
bool Sensors_Skip(BuildingClass const * building);
int Trigger_Action(TActionClass const * action);
// Live_Trigger_Anim (TActionClass::PlayAnimAtWP, action 41): its third
// parameter (Param3) other than 0 leaves the animation live, not inert.
bool Live_Trigger_Anim(TActionClass const * action);
// Placed_Owner (the [Units], [Infantry], [Aircraft] and [Structures]
// readers, in place of HouseClass::FindIndexByName): the house so named,
// else on a skirmish or multiplayer map the one playing the starting slot
// <Player @ A> to <Player @ H> names; -1 for none.
int Placed_Owner(char const * name);
// Flipped_Over (TechnoClass::vt_entry_41C, the voxel tilt): tipped past a
// quarter turn either way, destroyed as gamemd destroys one past a half
// turn ("vxl units being flipped over get killed").
bool Flipped_Over(TechnoClass const * techno);
// Planning mode: Join_Members (Planning::JoinMembers) gives an order to go
// in (Enter, Capture, Eaten, Sabotage) only to its own foot and the
// others of the group a move to the same target (true: joined here);
// Own_Entering_Order (Planning::AddOrder) lets a member already joined
// take its own such order.
bool Join_Members(PlanningNodeClass * node, PlanningNodeClass const * from, EventClass const * event);
void Own_Entering_Order(PlanningNodeClass * node, TechnoClass const * techno, EventClass const * event);
void Read_Map_Basic(INIClass * map);
void Read_Fix_Keys(TechnoTypeClass const * type, INIClass * ini);
void Reset_Fixes();
// Drop_Orders (FootClass::SetOwningHouse, once the owner changed): the
// old owner's orders go (attack-move, the waypoint queue, an overriding
// mission), and an order mission gives way to Guard at once.
void Drop_Orders(FootClass * foot);
// Off_Map (ScenarioClass::Center_Views, HouseClass::RecalcCenter): the
// object stands outside the map's diamond and counts for neither the
// starting view nor the AI's base centre.
bool Off_Map(ObjectClass const * object);
// Header_Points (ScenarioClass::Read_Basic, 0.4's fix): from Delta 4 a
// campaign map's [Header] start points are not read (none: 0); else the
// count given. gamemd read Waypoint1..N of any map, its key printed into
// a 12-byte buffer and the points past the eighth stored past the array
// (the crashes 0.4 met on Linux).
int Header_Points(int count);
// Erased_Slave (TemporalClass, erasing a foot): a slave leaves its
// master's slave manager first (gamemd leaves the node pointing at it).
void Erased_Slave(TechnoClass * techno);
// Cloaked_Fire (TechnoClass::IsReadyToCloak): the weapon it would fire
// (at its target, else the primary) has DecloakToFire=no, so neither
// targeting nor reloading keeps it from cloaking.
bool Cloaked_Fire(TechnoClass const * techno);
// Parasite_Lands_Nearby (ParasiteClass::TryInfect, after a miss whose
// cell is taken): the parasite comes out on a free cell near its last
// one; false (gamemd: it is gone) when there is none.
bool Parasite_Lands_Nearby(FootClass * parasite);
// Base_Node_Repair (BuildingClass::Unlimbo): in a campaign a computer
// player's building placed after the map (a base node, trigger action
// 125, a superweapon's delivery) is repaired when [Basic]
// RepairBaseNodes= (rules) or the map's house section says so for the
// difficulty. Read_Base_Node_Rules: the rules' [Basic].
void Base_Node_Repair(BuildingClass * building);
// Own_Sound (the grinder's and bio reactor's sounds): the building
// type's own EnterGrinderSound=, EnterBioReactorSound= or
// LeaveBioReactorSound= when given (not -1), else `stock` (the rules').
int const & Own_Sound(int const & own, int const & stock);
// Deploy_Voice (Game::DeploySelected, the deploy hotkey and command bar):
// the first of the selection whose deploy order went out says its
// VoiceDeploy (gamemd: only the DeploySound; `spoken`: one did already).
void Deploy_Voice(TechnoClass * techno, bool spoken);
// Spares_Flying_Self (MapClass::DamageArea's aircraft): the blast's
// source in the air is spared as on the ground, unless DamageSelf=, the
// crush warhead or Delta 3's AllowDamageOnSelf= let it be hit (gamemd
// hits a flying source whatever it says).
bool Spares_Flying_Self(TechnoClass const * flyer, TechnoClass const * source, WarheadTypeClass const * warhead,
	bool crush);
// Mouse_Fire_Error (TechnoClass::MouseOverObject's attack cursor):
// GetFireError with the range, asked again as if the rearm timer had run
// out when it answers REARM, so a reloading unit shows no attack cursor
// over what it may not fire at.
int Mouse_Fire_Error(TechnoClass * techno, ObjectClass * target, int weaponIndex);

// A pulse cannon's shot (delta4weapons.cpp; BuildingClass::Mission_Missile
// and its arc, vt_entry_2C8): Pulse_Launch, from Delta 4 (Phobos 0.4),
// is the building's FLH for its first weapon (GetFLH) where gamemd starts
// the shot at its fire point (`stock`); Pulse_Gravity is that weapon's
// projectile's (Floater='s, then Delta 3's Gravity=) where gamemd takes
// the rules' (`stock`).
CoordStruct const & Pulse_Launch(BuildingClass const * cannon, CoordStruct const & stock);
double Pulse_Gravity(BuildingClass const * cannon, double stock);

// Type_Converted (delta4technos.cpp; Gamma 11's Convert, after the type is
// set): from Delta 4 (Phobos 0.4's fixes) a transport that became (or is
// no longer) OpenTopped= lets its passengers in (or out of) the open-topped
// state as boarding (leaving) one does; a moving one's MoveSound= is
// stopped, to start again as the new type's; a soldier that is no longer a
// Deployer= is stood up from its deployed sequences.
void Type_Converted(TechnoClass * techno, TechnoTypeClass const * from, TechnoTypeClass const * to);

// Captured_Power (delta4fixes.cpp; the end of BuildingClass::SetOwningHouse):
// from Delta 4 (Phobos 0.4) a captured Powered= or PoweredSpecial=
// building's animations are set as its new owner's power has them
// (UpdatePowerState, WasOnline noted as BuildingClass::Update works it
// out); gamemd's capture switched a NeedsEngineer= one's Powered
// animations on whatever the power.
void Captured_Power(BuildingClass * building);
void Read_Base_Node_Rules(CCINIClass * ini);
// Shield_Spared (delta4fixes.cpp; TechnoClass::ReceiveDamage before the
// shield): from Delta 4 (Phobos 0.4) a blow (not healing, not ignoring
// the defenses) to an Immune= techno, or to a TypeImmune= one from its own
// type of its own house, leaves the shield alone, as gamemd leaves the
// techno.
bool Shield_Spared(TechnoClass const * techno, ObjectClass const * attacker, int damage, bool ignoreDefenses);
// Text_Hidden (delta4fixes.cpp; 0.4.0.1's fix of DisplayIncome=,
// TransactMoney.Display= and the rest): from Delta 4 no amount is shown
// over a techno hidden from the player at this computer (VisualCharacter
// 5: cloaked or Invisible= and not sensed). Modelled: asked when the
// amount is shown. Shroud: Gamma 7's text drawing skips an unmapped cell
// in every series.
bool Text_Hidden(AbstractClass const * object);
// Sort_Layers (delta4fixes.cpp; the main loop, after gamemd's sort of the
// ground layer): from Delta 4 (Phobos 0.4) the underground, surface, air
// and top layers are sorted too, each frame as the ground's (LayerClass::
// Sort, Gamma 9's full sort when chosen); gamemd only kept them in the
// order objects went in. Here with the ground's, on every computer
// whether it draws or not (0.4's desync fix of the air and top layers).
void Sort_Layers();
// Light_Kept (BuildingClass::Load, 0.4's fix): from Delta 4 a loaded
// building finds its light source again (the pointer swizzled; the light
// sources are saved), so its light can be put out or moved after a load;
// gamemd dropped the pointer, leaving the loaded light on for good and
// making a second one when the building lit up again.
bool Light_Kept();
// Teleport_Timer_Kept (delta4fixes.cpp; TeleportLocomotionClass::Load): from
// Delta 4 the saved countdown that holds a teleported unit frozen still
// (the locomotor's Timer) is kept through a load; gamemd built it afresh.
bool Teleport_Timer_Kept();
// Repair_Progress_Kept (delta4fixes.cpp; BuildingClass's loading
// constructor): from Delta 4 the saved RepairProgress, the countdown of a
// hospital healing or an armory training its passenger, is kept through a
// load; gamemd made it again with no rate, so it never stepped and the
// one inside was never let out.
bool Repair_Progress_Kept();
// Air_Mutations (delta4fixes.cpp; InfantryClass::ReceiveDamage): from
// Delta 4 an InfDeath=9 warhead hurts a soldier above the ground as any
// other; gamemd took the damage to 0 there.
bool Air_Mutations();
// Sensors_On, Sensors_Off (delta4fixes.cpp; FootClass::AddSensorsAt,
// RemoveSensorsAt): from Delta 4 a foot's sensors come off around the cell
// they went on around (kept per foot, one set on the map at a time), so a
// unit that dies or leaves the map in another cell leaves none behind and
// takes none of another's away; gamemd took them off around the cell
// given, the foot's own for the zero cell. Sensors_On makes `cell` the
// cell itself and takes off a set still on; Sensors_Off gives the kept
// cell (none kept, as after a load: `cell` as it is).
void Sensors_On(FootClass * foot, CellStruct * cell);
void Sensors_Off(FootClass const * foot, CellStruct * cell);
// Held_In_Buildup (delta4fixes.cpp; BuildingClass::KickOutUnit, a vehicle
// or soldier): from Delta 4 a factory (Factory=) still in its buildup
// (the Construction mission) answers busy, as gamemd does for an
// unloading war factory with no idle twin: a computer's product waits for
// the next try, a player's is refunded by the place event. gamemd put a
// vehicle out inside a war factory under construction, whose Unload order
// the buildup's end drops, leaving it stuck there.
bool Held_In_Buildup(BuildingClass const * building);
// Free_Unit_Speed (delta4fixes.cpp; BuildingClass::Place, the free unit's
// search for a cell near the building): from Delta 4 the unit's own
// SpeedType; gamemd searched as Wheel (2) whatever the unit.
int Free_Unit_Speed(UnitClass const * unit);
// Healer_Air (delta4fixes.cpp; TechnoClass::GreatestThreat, after the
// healers' threat), Allied_Air (there, the two aircraft scans' skip of
// allies; CanAutoTargetObject, a healing vehicle's refusal of an aircraft
// off the ground): from Delta 4 a healer with a healing weapon that may be
// fired at aircraft (its projectile AA=, either weapon) keeps the
// aircraft bit (4) in its threat, the scans weigh its allies' aircraft,
// and a vehicle takes one in the air; gamemd's healers dropped the bit and
// the scans passed over allied aircraft, so no healer took one by itself.
unsigned Healer_Air(TechnoClass * techno, unsigned threat);
bool Allied_Air(unsigned threat);
// Own_Bolt (delta4fixes.cpp; TechnoClass::FireEBolt), Bolt_Gone (EBolt's
// destructor), Drop_Bolts (UnitClass's destructor and Save): from Delta 4
// every bolt a vehicle fires starts from its firing position as it moves,
// not only the one its ElectricBolt holds: the others are owned too and
// listed here. A listed bolt that goes is taken off the list with its
// Owner cleared first, so the vehicle's ElectricBolt (another bolt) is
// left alone; the vehicle going or being saved lets go of every listed
// bolt, as gamemd lets go of its one. (gamemd's single back-pointer is
// what an owned second bolt would leave stale: the crash 0.4 fixed.)
void Own_Bolt(TechnoClass * techno, EBolt * bolt, int weaponIndex);
void Bolt_Gone(EBolt * bolt);
void Drop_Bolts(UnitClass const * unit);
// Follow_Start, Follow_Index, Follow_Made, Link_Followers (delta4fixes.cpp;
// UnitClass::ReadINI): from Delta 4 a [Units] line's follower index names
// another line of the section (its position, from 0), and only vehicles
// made from the lines are paired: each line's index and the vehicle it put
// on the map are kept, and Link_Followers pairs them (true; false before
// Delta 4, gamemd's pairing by position in UnitClass::Array, which a line
// that made no vehicle or a vehicle made as another's passenger shifts).
void Follow_Start();
void Follow_Index(int line, int index);
void Follow_Made(int line, UnitClass * unit);
bool Link_Followers();
// Wrong_Ground (delta4fixes.cpp; ScenarioClass::PlaceNear, each cell
// tried): from Delta 4 a naval vehicle (Naval=yes) is not put on a cell
// its SpeedType cannot move on (CellClass::IsClearToMove, nothing else
// asked), so starting ships stay on water; gamemd unlimboed it on any free
// cell, land too.
bool Wrong_Ground(ObjectClass const * object, CellStruct const & cell);
// Suicide_Damage (delta4fixes.cpp; TechnoClass::Fire, Suicide=yes): the
// blow the firer deals itself with the C4 warhead: its type's Strength
// (gamemd's), from Delta 4 its health instead when that is more, so a
// firer with more health than its type's Strength (a type changed to a
// weaker one, a library's health raise) still dies.
int Suicide_Damage(TechnoClass const * techno, int strength);
// May_Stand (delta4fixes.cpp; InfantryClass::UpdatePosition): whether a
// soldier standing still on water or rock (`land`, the cell's LandType)
// may stay alive there: from
// Delta 4 when its type's SpeedType moves on that ground (Winged always,
// otherwise the ground's cost for it is not 0), so amphibious or hovering
// infantry paradropped, chronoshifted or teleported there live; before
// Delta 4 never (gamemd spared only C4=yes and bridge-head soldiers).
bool May_Stand(InfantryClass const * infantry, int land);
// The computer's naval vehicles (delta4fixes.cpp): gamemd's computer house
// has one vehicle choice (HouseClass::ProducingUnitTypeIndex) for its war
// factories and shipyards alike, so while it waits on a ship no tank is
// built and the other way round. From Delta 4 each house keeps a second
// choice for Naval=yes vehicles (Naval_Pick, -1 none) beside it, picked
// in HouseClass::AI_VehicleConstructionUpdate from the teams' wants among
// the naval types only (Pick_Mode 1) while the first is picked among the
// others (Pick_Mode 0; Pick_Skips, asked for each type in the pick).
// BuildingClass::UpdateFactory gives a shipyard the naval choice
// (Naval_Producing); when a naval vehicle is done or given up
// (BuildingClass::KickOutUnit, FactoryClass::AbandonProduction) the naval
// choice is cleared instead of the first (Naval_Done); AI_RaiseMoney
// clears both (Set_Naval_Pick), and a naval choice no factory can make
// counts as stuck in HouseClass::Update (Naval_Stuck). Naval_Apart says
// whether the house keeps the two apart (from Delta 4).
bool Naval_Apart(HouseClass const * house);
int Naval_Pick(HouseClass const * house);
void Set_Naval_Pick(HouseClass const * house, int index);
void Pick_Mode(int mode);
bool Pick_Skips(TechnoTypeClass const * type);
TechnoTypeClass * Naval_Producing(HouseClass const * house, BuildingClass const * factory, TechnoTypeClass * type);
// Parallel_Type_Forbidden (BuildingClass's factory update, beside Delta
// 3's Parallel_Forbidden): [TechnoType] ForbidParallelAIQueues=yes, and
// the computer's factory waits to start `type` while another of its
// owner's of the same kind (Factory=, Naval=) is producing.
// Read_Parallel_Keys: the key.
bool Parallel_Type_Forbidden(BuildingClass const * factory, TechnoTypeClass const * type);
void Read_Parallel_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Naval_Done(HouseClass const * house, ObjectClass const * object);
bool Naval_Stuck(HouseClass * house);
// Undeploy_Speed, Undeploy_Zone (delta4fixes.cpp; BuildingClass::
// SetRallypoint): the SpeedType and MovementZone the cell a building's
// rally point (where the vehicle it undeploys into moves) is looked for
// with: gamemd's (`speedType`, `zone`: Foot and Normal, Amphibious and
// AmphibiousCrusher for a naval factory, Winged and Fly for an aircraft
// factory), from Delta 4 the UndeploysInto vehicle's own for a WaterBound
// building, so a ship's destination is found on water rather than land.
// Team_Boarded (delta4fixes.cpp; Reinforcements::CreateGroup): a Full
// team's transport made with its passengers already inside (trigger
// actions 7, 80 and 107) is, from Delta 4, set up as if they had boarded:
// each passenger's Transporter is the transport, an OpenTopped one has
// each entered (TechnoClass::EnteredOpenTopped), and a Gunner one takes
// the passenger aboard longest (the last in the list) as its gunner.
// gamemd left them with no Transporter, outside the open-topped logic,
// and the IFV on its own weapon.
void Team_Boarded(FootClass * transport);
// Bib_Hidden (delta4fixes.cpp; BuildingClass::DrawIt): from Delta 4 the
// BibShape is not drawn while the building shows its build-up shape
// (BuildingClass::GetImage: the build-up until ActuallyPlacedOnMap);
// gamemd drew it whenever the state animation was not construction, so
// from the building's making (BState -1) until its construction mission
// first ran, the bib showed under the build-up.
bool Bib_Hidden(BuildingClass const * building);
// Observer_Watching, Observer_House, Campaign_Allies (delta4fixes.cpp):
// from Delta 4 the player watching as the observer (HouseClass::Observer)
// sees cloaked objects (TechnoClass::VisualCharacter, BuildingClass::
// VisualCharacter: shadowy, as an ally's) and disguised ones as they are
// (InfantryClass and UnitClass GetDisguise, GetDisguiseHouse: the true
// type and owner, as for an ally; IsDisguisedAs: not to the observer's
// house), and a mission's player sees its allies' cloaked objects as a
// multiplayer game's does (VisualCharacter: gamemd hid them in a
// campaign). Observer_Watching: the current player is the observer;
// Observer_House: `house` is the observer's; Campaign_Allies: from Delta 4.
// Airburst_Weapon (delta4fixes.cpp; BulletClass::Detonate's airburst,
// Gamma 6's splits): from Delta 4 each bomblet made from AirburstWeapon
// keeps that weapon (BulletClass::WeaponType), so its detonation applies
// what the weapon carries (RadLevel radiation and the like); gamemd made
// them with none.
void Airburst_Weapon(BulletClass * bomblet, WeaponTypeClass * weapon);
// Airburst and splits reimplemented (delta4airburst.cpp; Library::
// Read_Bullet_Type; BulletClass::Detonate's end, ahead of Gamma 6's):
// Burst answers whether the projectile's Delta 4 keys (Splits=,
// RetargetAccuracy=, RetargetSelf=, RetargetSelf.Probability=,
// Splits.TargetingDistance=, Splits.TargetCellRange=,
// Splits.UseWeaponTargeting=, AirburstSpread=, Airburst.UseCluster=,
// Airburst.RandomClusters=, AroundTarget=,
// AirburstWeapon.ApplyFirepowerMult=) made the burst, so gamemd's own is
// skipped. Airburst_Visuals (after each bomblet's launch): the
// AirburstWeapon's laser, bolt, rad beam and particle system from the
// burst point to the bomblet's target.
void Read_Burst_Keys(BulletTypeClass const * type, INIClass * ini);
bool Burst(BulletClass * bullet);
void Airburst_Visuals(BulletClass * bursting, BulletClass * made, WeaponTypeClass * weapon);
void Reset_Bursts();
// Warp_Reach (delta4fixes.cpp; TemporalClass::Update): from Delta 4 the
// distance an open-topped passenger's temporal weapon holds a building at
// (`limit`, leptons) grows by a quarter cell for each cell of the
// building's foundation height and width, as the weapon's range does
// (TechnoClass::InRange); gamemd measured to its centre against the bare
// distance, so a big building in range was let go at once.
int Warp_Reach(TechnoClass const * target, int limit);
// No_Disarm (delta4fixes.cpp; InfantryClass::MouseOverObject): from
// Delta 4 an engineer shows the disarm cursor at a bomb only when one of
// its weapons (primary, secondary) has a BombDisarm=yes warhead, the one
// that takes the bomb off; gamemd showed it for any engineer. True: no
// cursor.
bool No_Disarm(TechnoClass const * engineer);
// Passengers_Let_Go (delta4fixes.cpp; TemporalClass::Fire): from Delta 4
// an open-topped object a temporal weapon starts to warp has its
// passengers' temporal weapons let go too, as gamemd did for its own;
// gamemd left them warping from inside the frozen transport.
void Passengers_Let_Go(TechnoClass * target);
// Keeps_Occupants (delta4fixes.cpp; BuildingClass::EjectOccupants): from
// Delta 4 a standing garrison (health above 0) with no open cell around
// it keeps its occupants inside when told to unload unforced (the deploy
// command, a trigger, a civilian building in the red); gamemd killed
// them, and still does for a building being destroyed.
bool Keeps_Occupants(BuildingClass const * building);
// Cloak_Stays (delta4fixes.cpp; TechnoClass::UpdateCloak): from Delta 4
// a computer player's vehicle that has just cloaked stays where it is;
// gamemd scattered it.
bool Cloak_Stays();
// Firer_Lets_Go (delta4fixes.cpp; TechnoClass::SetTarget), Warped_Lets_Go
// (TemporalClass::Fire): from Delta 4 a firer other than a vehicle that
// takes another target or none lets go of the object its IsLocomotor=
// warhead holds, as a vehicle does going idle (UnitClass::EnterIdleMode),
// and any holder lets go as a temporal weapon starts to warp it; gamemd
// kept the hold on until the victim was freed some other way.
void Firer_Lets_Go(TechnoClass * firer, AbstractClass const * target);
void Warped_Lets_Go(TechnoClass * warped);
// Engineer_Enters (delta4fixes.cpp; InfantryClass::MouseOverObject): from
// Delta 4 an engineer at an allied building that takes it in (QueryCanEnter
// answered positive) gets the Enter cursor where gamemd gave No Repair (the
// building needs no repair; repairs false), or where gamemd gave Repair
// while Force Move is held (repairs true; not with ignoreForce).
bool Engineer_Enters(TechnoClass const * engineer, BuildingClass const * building, bool repairs, bool ignoreForce);
// Friendly_Kept (delta4fixes.cpp; TechnoClass::Update): from Delta 4 a
// computer player's AttackFriendlies= object keeps an allied target;
// gamemd dropped it every frame.
bool Friendly_Kept(TechnoClass * techno);
// Bridge_Wreck (delta4fixes.cpp; UnitClass::ReceiveDamage's death): from
// Delta 4 a heavy Naval= vehicle (a hover one too) destroyed on a bridge
// explodes there; gamemd sank it, the bridge's cell being water below.
bool Bridge_Wreck(FootClass const * foot);
// Mid_Buildup (delta4fixes.cpp; BuildingClass::SetOwningHouse): from Delta
// 4 a building that changes hands during its buildup (its Construction
// mission, not placed yet) is not placed as captured, and the counts only a
// placed building holds (ore purifiers, docks, self-healing) are neither
// taken from the old owner nor given to the new one; the buildup's own
// Place gives them once. gamemd placed it at once, ending the buildup, and
// counted it twice for the new owner.
bool Mid_Buildup(BuildingClass * building);
// Aircraft_Level (delta4fixes.cpp; AircraftClass::DrawIt): from Delta 4 an
// aircraft's ambient level is the Psychic Dominator's while it runs and the
// nuclear flash's while it fades in (with Alpha 2's clone and Gamma 2's
// Light.* lighting), as the vehicles' and infantry's are; gamemd took only
// the ion storm's or the normal one (`level`, kept otherwise).
int Aircraft_Level(int level);
// Docked_Damaged (delta4fixes.cpp; BuildingClass::Mission_Guard): from
// Delta 4 a UnitReload= dock also starts its round (Repair) for a docked
// craft that is damaged and sits still (QueryMoving answered positive),
// not only for the first one short of ammunition; gamemd repaired a craft
// already on the dock only after it landed again.
bool Docked_Damaged(BuildingClass * dock);
// AA_Over_Bridge (delta4fixes.cpp; TechnoClass::GetFireError): from Delta 4
// an AA= projectile may be fired from a bridge at a target in the air over
// it; gamemd took a target off the bridge (OnBridge differing) above two
// bridge heads for one under the bridge and refused the shot.
bool AA_Over_Bridge(BulletTypeClass const * projectile, ObjectClass const * target);
// Lifted_Unload (delta4fixes.cpp; TechnoClass::ImbueLocomotor): from Delta
// 4 a harvester an IsLocomotor= warhead lifts stops unloading (Unloading
// cleared, as leaving the dock clears it); gamemd left it set, the
// unloading going on and the next dock skipping its start.
void Lifted_Unload(FootClass * target);
// Unreachable (delta4fixes.cpp; FootClass::EnterGrinder, EnterBioReactor,
// EnterTankBunker, EnterBattleBunker): from Delta 4 the buildings an object
// looks for on its own are only those it can reach: the building's cell in
// the zone of the cell it is heading for, for its movement zone, as gamemd
// asks of a dock (FindCloserDockBuilding); not asked of an aircraft. gamemd
// took the nearest wherever it stood, and the object got stuck.
bool Unreachable(FootClass const * foot, BuildingClass * building);
// Upgrade_Anim_Slot (delta4fixes.cpp; BuildingClass::Unlimbo): from Delta
// 4 an upgrade with PowersUpToLevel= 1 to 3 names the target's PowerUpN
// animation of that level (N = the level), its position and other settings
// with it, when the target takes that many Upgrades=; otherwise, and in
// gamemd, the one of the target's current level (`level`).
int Upgrade_Anim_Slot(BuildingTypeClass const * upgrade, BuildingTypeClass const * target, int level);
// Tunnel_Speed, Tunnel_Arrival, Tunnel_Depth (delta4fixes.cpp;
// TunnelLocomotionClass::Process, ProcessDugIn, ProcessDigging): from
// Delta 4 [General] SubterraneanSpeed= (19.0) and SubterraneanHeight=
// (-256), each overridden per TechnoType (a SubterraneanSpeed= below 0, or
// no SubterraneanHeight=, takes the general one; Read_Tunnel_Rules and
// Read_Tunnel_Keys); and the speed underground takes the object's speed
// multipliers as GetCurrentSpeed does: its country's, SpeedMultiplier
// (the crate's), the attached effects', VeteranSpeed for the FASTER
// ability and half for a carried flag. Tunnel_Arrival: how near the
// destination arrives, 20 or more than one step, so a step longer than 20
// cannot pass over it and back. gamemd: 19 leptons a frame at -256, under
// any multiplier, arriving within 20.
double Tunnel_Speed(FootClass const * foot);
int Tunnel_Arrival(FootClass const * foot);
int Tunnel_Depth(FootClass const * foot);
void Read_Tunnel_Rules(CCINIClass * ini);
void Read_Tunnel_Keys(TechnoTypeClass const * type, INIClass * ini);
// Curtain_Tinted, Curtain_Color (delta4fixes.cpp; UnitClass::DrawAsVXL,
// BuildingClass's two drawings, AnimClass::Draw_It for a building's
// animation, InfantryClass::Draw_It): from Delta 4 an object under the Iron
// Curtain is tinted IronCurtainColor and one under a force shield
// ForceShieldColor, whatever it is. gamemd tinted a voxel vehicle
// IronCurtainColor under either, a building (and its animations)
// ForceShieldColor under a force shield and nothing under the Iron
// Curtain, and a soldier nothing. Curtain_Color answers `color` before
// Delta 4.
bool Curtain_Tinted(TechnoClass const * techno);
int Curtain_Color(TechnoClass const * techno, int color);
// Effect_Tint, Effect_Light (delta4fixes.cpp; UnitClass::DrawAsSHP,
// AircraftClass::DrawIt), Anim_Building (AnimClass::Draw_It; 0.4's fix):
// from Delta 4 an SHP vehicle and an aircraft take the tints a voxel
// vehicle takes: the Iron Curtain's light and colour (the force shield's
// colour under one), and BerserkColor; or'd into `tint`, the light from
// `light`. gamemd drew them untinted at their own light. A building's
// animation takes the tint of the building whose animation it is, wherever
// it stands; gamemd that of the building on the animation's cell, none
// off the building. Anim_Building answers `found` (the cell's) before
// Delta 4 or when no building has the animation.
int Effect_Tint(TechnoClass const * techno, int tint);
int Effect_Light(TechnoClass const * techno, int light);
// Pack_Tint (delta4fixes.cpp): a tint's red, green and blue in the
// [ColorAdd] scale (0-31, 0-63, 0-31) packed for the screen's colour mode,
// as the drawing code packs a [ColorAdd] entry.
unsigned Pack_Tint(unsigned red, unsigned green, unsigned blue);
// Custom tint (delta4tint.cpp): a TechnoType's or a shield type's
// Tint.Color=, Tint.Intensity=, Tint.VisibleToHouses= (Read_Tint: false
// when none is given; Read_Tint_Keys a TechnoType's). Type_Tint or's the
// colours into a tint word, Type_Light adds the intensities (times 1000)
// to a light, for the houses that see them (UnitClass::DrawAsVXL; Effect_Tint
// and Effect_Light); Shape_Tint, Shape_Light the same but for a vehicle,
// lit when put on the screen (TechnoClass::DrawObject).
bool Read_Tint(INIClass * ini, char const * section, int * color, double * intensity, int * houses);
void Read_Tint_Keys(TechnoTypeClass const * type, INIClass * ini);
int Type_Tint(TechnoClass const * techno, int tint);
int Type_Light(TechnoClass const * techno, int light);
int Shape_Tint(TechnoClass const * techno, int tint);
int Shape_Light(TechnoClass const * techno, int light);
void Reset_Tints();
// Debris and meteor impacts (delta4impact.cpp): an animation's (artmd.ini)
// or a voxel animation's (rulesmd.ini) ExplodeOnWater=, Warhead.Detonate=,
// WakeAnim=, SplashAnims=, SplashAnims.PickRandom= (Read_Impact_Keys, by
// the type's address and section). On water (AnimClass::Update,
// VoxelAnimClass::Update): Water_Impact true when Delta 4 takes the
// landing (it explodes as on land, or Delta 4 made the wake and the
// splash, `up` leptons over `where`), Splash_Only true for the second
// (no explosion then). Impact_Detonated: Warhead.Detonate='s full
// detonation in place of the damage area; Flash_Warhead then answers no
// warhead for the combat flash (the detonation made its own).
void Read_Impact_Keys(void const * type, char const * section, INIClass * ini);
bool Water_Impact(void const * type, bool meteor, CoordStruct const & where, int up);
bool Splash_Only(void const * type, bool onWater);
bool Impact_Detonated(void const * piece, void const * type, WarheadTypeClass * warhead, int damage,
	CoordStruct const & where, HouseClass * house);
WarheadTypeClass * Flash_Warhead(void const * piece, WarheadTypeClass * warhead);
void Reset_Impacts();
ObjectClass * Anim_Building(AnimClass const * anim, ObjectClass * found);
// Lunar_Fixes (delta4fixes.cpp; IsometricTileTypeClass::LoadTiles): from
// Delta 4 lunarmd.ini's [General] ApplyLunarFixes=yes keeps the
// ShorePieces, WaterSet, CliffSet, WaterCliffs, WaterBridge, BridgeSet and
// WoodBridgeSet the theater INI gives; gamemd (and no) clears them for the
// lunar theater. `ini` is the theater INI.
bool Lunar_Fixes(CCINIClass * ini);
// Infantry_Anim_Light (delta4fixes.cpp; AnimClass::Draw_It): from Delta 4
// a MakeInfantry= animation drawn in its house's palette (UseNormalLight=
// no) takes its cell's light as it is now, as the other animations do;
// gamemd kept the light it was given (`light`, its TintColor; 1000 for a
// mutation).
int Infantry_Anim_Light(AnimClass const * anim, int light);
// Warp_Died (delta4fixes.cpp; TeleportLocomotionClass::Clear_Landing):
// from Delta 4 an object the Chronosphere killed as it landed (on an Iron
// Curtained or uncrushable object) does not mark the cells it left as its
// own again; gamemd marked them after the kill, an invisible wall there.
bool Warp_Died(FootClass const * foot);
// Tracker_Square (delta4fixes.cpp; AircraftTrackerClass::FillCurrentVector,
// which target scans and CellSpread= detonations ask for the objects in
// the air): from Delta 4 every list of the square `range` cells around
// `centre` spans, row by row; true when it filled them. gamemd walks the
// four arms, the diagonals as long as the shorter arm and two knight's
// moves, which past two lists out leaves lists of the square out, and the
// aircraft in them.
bool Tracker_Square(AircraftTrackerClass * tracker, CellStruct centre, int range);
// Jumpjet_Ground_Tilt (delta4fixes.cpp; JumpjetLocomotionClass::Draw_Matrix):
// from Delta 4 a jumpjet standing on the ground (Grounded) is drawn tipped
// by its AngleRotatedSideways / Forwards whatever its TiltCrashJumpjet=;
// gamemd tipped only a TiltCrashJumpjet= type, in the air or not.
bool Jumpjet_Ground_Tilt(JumpjetLocomotionClass const * locomotor);
// Trailer_Height (delta4fixes.cpp; VoxelAnimClass::Update): from Delta 4 a
// VoxelAnim's TrailerAnim= is made at the piece's own height, its tumble's
// `z` truncated; gamemd scaled the height by about 6.97 (`stock`), the
// trailer far above the piece.
int Trailer_Height(float z, int stock);
// Sonic_Checked, Sonic_Size (delta4fixes.cpp; WaveClass::ShadeSonicPixel):
// from Delta 4 the size of a sonic wave's ripple at (x, y) of row `row` is
// looked up only inside the distance (300 by 300) and sine (500) tables
// and worked out the tables' way beyond them, 0 to 12; gamemd read on past
// both tables (and RadiusTable and ColorData with what it found) once the
// wave was long enough, and crashed. Sonic_Checked says whether to ask
// Sonic_Size (in the series).
bool Sonic_Checked();
int Sonic_Size(WaveClass const * wave, int x, int y, int row);
// Speed_Read (delta4fixes.cpp; TechnoTypeClass::LoadFromINI): the type's
// Speed= as the internal speed, `speed` when the key is missing or -1.
// From Delta 4 the value may have decimals: at most 100, negatives 0,
// times 256 / 100, truncated, at most 255 (Speed=4.5 is 11); gamemd read a
// whole number (4.5 as 4, 10).
int Speed_Read(INIClass * ini, char const * section, int speed);

// INI include files and section inheritance (delta4ini.cpp), each on with
// its command-line switch. Read_Switches (Select_From_Command_Line):
// -Include, -Inheritance. Set_Ini_Switches: the same for the tests.
// Includes_On: [$Include] is read (Gamma 1's [#include] then not).
// Ini_Loaded (INIClass::Load, after a load): the files [$Include] lists
// read in, depth first; the sections with $Inherits= noted. Inherited_Entry
// (INIClass's entry lookup, for an entry a section lacks): the INIEntry
// its parents give, or null. Ini_Sections_Freed (INIClass::Clear): a
// section freed (`section`), or all of `ini`'s (null). The sections and
// entries are passed as void pointers (INIClass's nested classes).
void Read_Switches(int argc, char const * const * argv);
void Set_Ini_Switches(bool include, bool inherit);
bool Includes_On();
void Ini_Loaded(INIClass * ini);
void * Inherited_Entry(void * section, char const * key);
void Ini_Sections_Freed(INIClass const * ini, void const * section);
// Spawn_Removed (delta4fixes.cpp; TechnoClass::PointerExpired): from
// Delta 4 a carrier's spawn deleted while it still has health (removed
// from the game, not killed: `removed` set) is lost like a dead one: its
// node empties and respawns after RegenRate frames. gamemd's
// SpawnManagerClass::UnlinkPointer keeps a spawn with health (so a docked
// one going into limbo stays), and kept the deleted one's pointer.
void Spawn_Removed(SpawnManagerClass * manager, AbstractClass * object, bool removed);
// Keeps_Firer (delta4fixes.cpp; BulletClass::PointerExpired's Owner,
// TechnoClass::PointerExpired's SpawnOwner, AbstractClass::
// AnnounceExpiredPointer's call of BombListClass::PointerGotInvalid): from
// Delta 4 an object announced without `removed` (cloaking, boarding) is
// kept as its projectiles' firer, its spawns' carrier and its C4's planter.
bool Keeps_Firer(AbstractClass const * object, bool removed);
// Removed_Building, Drop_Removed (delta4fixes.cpp): from Delta 4 a
// building taken off the map without dying (in limbo) cannot be occupied
// or stormed (BuildingClass::CanBeOccupiedBy), and a foot on its way to
// capture, garrison or enter one gives it up as target and destination
// (FootClass::Mission_Capture); gamemd went on toward it, which could
// crash the game as the soldier was about to go in.
bool Removed_Building(BuildingClass const * building);
void Drop_Removed(FootClass * foot);
// Absorber_Full (delta4fixes.cpp; BuildingClass::ReceiveCommand's
// RequestLoading and RequestCompleteEnter): from Delta 4 an InfantryAbsorb
// building turns a soldier away on its way in and at the door when it
// has no room left (Passengers=) or the soldier is bigger than SizeLimit=,
// as it does when the order is given (QueryCanEnter); gamemd asked only
// then, so soldiers sent together filled it past Passengers=.
bool Absorber_Full(BuildingClass const * building, TechnoClass const * visitor);
// Occupants_Out (delta4fixes.cpp; the end of BuildingClass::EjectOccupants):
// from Delta 4 a building its occupants have left is marked changed and
// redrawn (its occupant pips with it); gamemd left the deploy command's
// unload undrawn until something else redrew the building.
void Occupants_Out(BuildingClass * building);
bool Observer_Watching();
bool Observer_House(HouseClass const * house);
bool Campaign_Allies();
int Undeploy_Speed(BuildingClass const * building, int speedType);
int Undeploy_Zone(BuildingClass const * building, int zone);
// Cursor_Lift (delta4fixes.cpp; UnitClass::MouseOverObject's deploy
// cursor, around gamemd's lift of the vehicle): from Delta 4 the objects
// of the vehicle's cell keep their order, `before` true noting it and
// false putting it back. gamemd took the vehicle off the map to ask
// whether its building fits and put it down at the front of its cell's
// list, on the one computer whose mouse was over it (0.4's desync fix).
void Cursor_Lift(UnitClass * unit, bool before);
// Cursor_Marks (the same lift; 0.4's fix for MCVs moving with the
// Teleport locomotor): from Delta 4 the occupation bits (ground and
// bridge) of the vehicle's cell and of its locomotor's head-to cell are
// noted before the lift (`before` true) and put back after it. The lift
// calls the locomotor's Mark_All_Occupation_Bits Up and Down;
// TeleportLocomotionClass's Up clears the bits at its head-to point (the
// destination it reserved in Find_Destination) and its Down does nothing,
// so a teleport MCV moving under one player's mouse lost its reservation
// on that computer only, and the games went apart (the reconnection
// error). Other locomotors mark Up and Down alike; the bits come back the
// same.
void Cursor_Marks(UnitClass * unit, bool before);
// Unpiggybacked (delta4fixes.cpp; the Drive, Jumpjet, Ship and Teleport
// End_Piggyback): from Delta 4 the locomotor handed back to `object` is
// powered on, unless the object is deactivated (EMP and the like) or it
// is ion sensitive while its owner's are offline (as FootClass::Unlimbo
// asks); gamemd left it as it was, unpowered when it never had been.
void Unpiggybacked(ObjectClass * object, ILocomotion * restored);
// Hover_Off (the warp early-outs of UnitClass, InfantryClass,
// AircraftClass and BuildingClass::Update, 0.4's fix): from Delta 4 a
// techno being warped out or in drops the mouse's hover, as
// TechnoClass::Update (which the early-out skips) would; gamemd left the
// hover's health bar on for the whole warp.
void Hover_Off(TechnoClass * techno);
// Deploy_Here (0.4's DeployToFire fixes; UnitClass::GetFireError,
// FootClass's approach): whether a DeployToFire vehicle could deploy
// standing at `at`. From Delta 4, for a DeploysInto= type, the building's
// own placement rules (CanPlaceHere at the foundation's corner, the
// vehicle lifted off its cells, as UnitClass's deploy asks): a WaterBound
// building on water. So one on land that cannot deploy there looks for
// another spot. Otherwise, or before Delta 4, gamemd's: the cell under
// `at` is buildable ground.
bool Deploy_Here(UnitClass * unit, CoordStruct const & at);
// Emerges_First (UnitClass::Mission_Unload; 0.4's fix): from Delta 4, a
// subterranean vehicle below the ground or digging in or out (its Tunnel
// locomotor moving) waits (answer 10, as a transport does) before a
// DeployFire shot or an IsSimpleDeployer's deploy. Before: false.
bool Emerges_First(UnitClass * unit);
// Fly_Docks (UnitClass::MouseOverObject; 0.4's fix): from Delta 4 a
// harvester whose MovementZone is Fly gets Enter (3), not NoEnter, over
// an allied refinery that would take it. Before, or another building or
// vehicle: false.
bool Fly_Docks(UnitClass const * unit, ObjectClass const * object);

// Both_Levels (MapClass::DamageArea; 0.4's fix): from Delta 4 a blast
// takes the objects of both levels of each cell it reaches, those on a
// bridge and those on the ground, each at its own distance. gamemd takes
// one level for the whole blast (the bridge's when the blast is on a
// bridge cell more than half a bridge height up, else the ground's).
// Before Delta 4: false.
bool Both_Levels();

// Waits_As_Itself (UnitClass::Mission_Harvest; 0.4's fix): from Delta 4
// true for a harvester whose MovementZone is AmphibiousDestroyer,
// AmphibiousCrusher or Amphibious that waits for a WaterBound refinery:
// its waiting place near the queueing cell is looked for with its own
// SpeedType and MovementZone. gamemd looks as a wheeled unit in the
// Normal zone (a land cell, perhaps out of the refinery's reach). Else
// false.
bool Waits_As_Itself(UnitClass const * unit, BuildingClass const * dock);
// Mines_On_Leaving (UnitClass::Receive_Notice, notice 0x117B; 0.4's
// fix): from Delta 4 true for a Harvester= or Weeder= vehicle: a jumpjet
// one that has told its war factory it is out (while climbing out) is
// given Harvest, as a driving one is at the factory's exit
// (UnitClass::UpdatePosition). gamemd heads for the ArchiveTarget or
// scatters, and a player's harvester then guards. Else false.
bool Mines_On_Leaving(UnitClass const * unit);
// Step_Within (WalkLocomotionClass and MechLocomotionClass::Movement_AI;
// 0.4's fix for locomotors stuck when too fast): from Delta 4 a step of
// `speed` leptons toward a place `distance` leptons away is cut to the
// distance, so the walker lands on it. gamemd steps the whole speed and
// can pass over the place each frame, back and forth. Before: `speed`.
int Step_Within(int speed, int distance);
// Lifted_Off_Bridge (JumpjetLocomotionClass::Movement_AI, climbing;
// 0.4's fix for hover units lifted by IsLocomotor=yes on a bridge): from
// Delta 4 true for a foot a locomotor warhead holds (IsAttackedByLocomotor)
// that is still OnBridge: it leaves the deck as one at height 0 does (its
// occupation bits given up, OnBridge cleared). gamemd asks height 0 only,
// which a hover (HoverHeight= over the deck) never has, so it kept
// OnBridge wherever it was carried and, set down off the bridge, stayed in
// the cell's bridge-level list: no click or blast there finds it. Else
// false.
bool Lifted_Off_Bridge(FootClass const * foot);
// Lifted_Shadow (UnitClass::DrawAsVXL; 0.4's fix for the shadow of a
// hover lifted by IsLocomotor=yes): from Delta 4 true for a vehicle a
// locomotor warhead holds or has let go (IsAttackedByLocomotor or
// IsLetGoByLocomotor): its shadow in the air, when its key carries the
// height bits (not BalloonHover, tracked or wheeled), is not cached. Such
// a key does not tell the air's whole shadow from the ground's picture
// with the body cut out (drawn against the canvas), so the two were taken
// for each other at heights 32 pixels apart. Else false.
bool Lifted_Shadow(FootClass const * foot);
// Land_Asks (FootClass::IsLandZoneClear; 0.4's fix for aircraft and
// surfaces): from Delta 4 `speedType` and `zone` become the foot's type's
// SpeedType and MovementZone, so a cell is clear to land on or head for
// as the type moves (a Winged one anywhere free). gamemd asks every
// aircraft as a tracked unit in the Normal zone, so a move onto water was
// turned to the nearest shore. Before: left as they are (1, Normal).
void Land_Asks(FootClass const * foot, int & speedType, int & zone);
// Deck_Occupant (FootClass::IsLandZoneClear, AircraftClass::
// Is_Landing_Spot_Free; 0.4's fix for carriers on a bridge): from Delta 4,
// when `ground` (the techno nearest the cell's corner in its ground list)
// is null and the cell is a bridge head, the one in its bridge list, so a
// spawn going home to a carrier on the deck finds it there. gamemd looks
// at the ground list only, found no one, asked the deck's occupation (the
// carrier's own) and sent the spawn to a free cell beside it. Else
// `ground`.
ObjectClass * Deck_Occupant(CellClass const * cell, ObjectClass * ground);
// Deck_Under (FlyLocomotionClass::Fly_Toward, climbing near the
// destination; 0.4's fix for carriers on a bridge): from Delta 4 the
// bridge's height when `destination` is on a bridge head cell at or above
// its deck, else 0, taken off the flight level. gamemd's level is the
// destination's height over the ground (416 for the deck), which
// Update_Flight then counts from the deck over a bridge head: the craft
// held 416 over the deck and never came within 20 leptons of the
// carrier. Before: 0.
int Deck_Under(CoordStruct const & destination);
// Launches_In_Air (TechnoClass::GetFireError, a Spawner= weapon; 0.4's fix
// for carriers in the air near bridges): from Delta 4 true for a techno in
// the air (ObjectClass::IsInAir), whose spawns are not kept in by a deck.
// gamemd answers CANT for any carrier not on a bridge whose cell, or the
// next one along a bridge, is a bridge head (TechnoClass::IsAtBridgeHead),
// a flying one too. Else false.
bool Launches_In_Air(TechnoClass const * techno);
// Spawner_Under_Bridge (FootClass::ApproachTarget; 0.4's fix for carriers
// under bridges): from Delta 4 true for a foot on the ground whose weapon
// `weaponIndex` is a Spawner= one and which stands at a bridge head
// (IsAtBridgeHead, so GetFireError answers CANT): it looks for a spot in
// range even when close enough, and takes none that is at a bridge head
// (Bridge_Spot). gamemd's close enough foot stays, its spawns held in for
// good. Else false.
bool Spawner_Under_Bridge(FootClass * foot, int weaponIndex);
// Bridge_Spot: whether a techno off the deck standing at `spot` would be
// at a bridge head as TechnoClass::IsAtBridgeHead judges it (its cell a
// bridge head, or the one north or south along a BridgeDir bridge, or
// west or east along another). Before Delta 4: false.
bool Bridge_Spot(CoordStruct const & spot);
// Docks_Not_Placed (AircraftClass::EnterIdleMode, an AirportBound aircraft
// finding no dock; 0.4.0.1's fix for preplaced aircraft flagged as
// crashing): from Delta 4 true while the scenario's objects are being
// placed (Unsorted::ScenarioInit). The map reader places aircraft before
// buildings, and TechnoClass::Unlimbo enters idle mode; one placed outside
// the usable area is put at its flight level, so it looked for a dock
// none of which existed yet and crashed: IsCrashing set and Health 0,
// which AircraftClass::ReadINI then put back, a living aircraft flagged as
// crashing. It now keeps its guard mission and asks again in the game.
// Before: false.
bool Docks_Not_Placed();
// Transport_Coming (FootClass::Mission_Enter, the answer to RequestLoading;
// 0.4's fix for the first passenger to call a transport ship): from Delta 4
// true for AnswerLoading, which UnitClass::ReceiveCommand gives when it
// sets out for the passenger (no destination yet, and the passenger in
// another movement zone or the transport on water). gamemd's Mission_Enter
// takes any answer but AnswerPositive as a refusal: the first vehicle to
// call the ship unlinked and went idle while the ship came for it, and
// the ones after it (asked while it was coming: AnswerPositive) boarded.
// InfantryClass::SetDestination already waits on AnswerLoading. The
// passenger now stays linked and asks again. Before: false.
bool Transport_Coming(RadioCommand answer);
// Leave_Deck (InfantryClass::UpdatePosition and UnitClass::UpdatePosition,
// entering a transport or building; 0.4's fix for teleport units boarding
// on a bridge): from Delta 4 a foot on the map and OnBridge is marked Up
// before the enter branch clears OnBridge. FootClass::Mark takes an object
// out of the cell list its OnBridge names (CellClass::RemoveContent), and
// the branch cleared OnBridge before Limbo's Mark(Up), so a foot listed on
// the deck (AltObject) stayed there, in limbo inside its transport: a
// barrier on the bridge and a dangling pointer once it was gone.
// TeleportLocomotionClass::Process marks the arriving foot Down on the
// deck and then calls UpdatePosition(2), so a teleporter (the Chrono
// Legionnaire) boarding on a bridge always hit it. Limbo's own Mark(Up)
// then does nothing (IsOnMap is off). Before: nothing.
void Leave_Deck(FootClass * foot);
// Dock_Holds (BuildingClass::ReceiveCommand RequestLoading, a refinery's
// or weeder's dock; 0.4's fix for jumpjet harvesters entering refineries
// by hand): from Delta 4 true for a foot on the Jumpjet locomotor (its
// type's JumpJet= or Locomotor=) that the dock is not linked to (all its
// links taken), which then answers AnswerNegative; a harvester or weeder
// among them drops its destination and gets the Harvest mission, whose
// own return waits for a free dock. gamemd sent any caller that said it
// need not move onto the dock cell, linked or not, and tethered it there;
// a ground harvester is held off that cell by the one unloading on it,
// but a jumpjet under Enter lands where it is sent
// (JumpjetLocomotionClass::Process_Descending skips its landing checks
// for Enter): two harvesters in one dock, and the crash. Else false.
bool Dock_Holds(BuildingClass * dock, TechnoClass * from);
// Elite_Asks (CellClass::ScatterContent; 0.4's fix for elite technos
// scattered by aircraft attacks and crush warnings): from Delta 4 false,
// so each object of the cell is asked to scatter on its own reasons
// (forced, PlayerScatter, the Scatter ability, the owner's IQ). gamemd
// asked everyone on a cell holding an elite techno when the move was not
// forced: AircraftClass::Mission_Attack's ScatterAtTarget and
// UnitClass::TryCrushCell's warning pass ignoreMission, so an elite
// tank, and the soldiers beside it, of any owner and without the
// ability, were moved off on every attack pass or crusher's step. An
// elite with Scatter in EliteAbilities still scatters through the
// ability. Before: `elite`. Modelled: Delta 4 ends the rule for those two
// only (0.4's note names them); an infantryman's warning of a slow shot
// (InfantryClass::Update, inside Fire_Warning(true) ... (false)) keeps it
// until Delta 5 (0.4.0.2: "elite technos no longer scatter by default").
bool Elite_Asks(bool elite);
void Fire_Warning(bool on);
// Tips_Last (TacticalClass::DrawObjects; 0.4's fix for the position and
// layer of the info tip and the revealed production cameo): from Delta 4
// true: the buildings' DrawInfoTipAndSpiedSelection runs after every
// layer and every techno's DrawExtras, at the building's centre
// (GetCoords). gamemd ran it right after the ground layer, so aircraft,
// the top layer and the health bars and pips of anything near painted
// over it, and at GetRenderCoords, the foundation's north corner (128
// leptons up and left of Location), so the cameo and the power tip sat
// at the top of a big building. Modelled: the centre, DrawExtras' own
// point.
bool Tips_Last();
// Palette_Count (ScenarioClass::RecalcLighting, UpdateHashPalLighting;
// 0.4's fix): from Delta 4 a Palette= scheme list is retinted whole (its
// `listed` schemes, two to a colour); gamemd stopped at the count of
// colours (`colours`), leaving the second half of [Colors] untinted.
int Palette_Count(int colours, int listed);
// Disguise_Remap (TechnoClass::GetRemapColour, 0.4's fixes for disguised
// infantry and units): from Delta 4 a techno seen as its disguise, a
// techno type, is drawn with the disguise's Palette= (else the house
// colours) in the disguise house's colour, when it or the disguise has a
// palette of its own; null otherwise (gamemd's, which took the techno's
// own palette whatever the disguise).
LightConvertClass * Disguise_Remap(TechnoClass const * techno);

// The Iron Curtain and Force Shield on organics, shrapnel aiming
// (delta4curtain.cpp). Curtain_Effect: infantry's and Organic=yes
// units' effect (-1 gamemd's; 0 kill, 1 invulnerable, 2 ignore).
// Curtain_Warhead: the kill warhead (else `stock`). Shrapnel_Hits:
// whether a shrapnel fragment goes for `object` (gamemd: not an ally;
// Shrapnel.UseWeaponTargeting=: LegalTarget=, Verses, CanTarget=).
int Curtain_Effect(TechnoClass const * techno, bool forceShield);
WarheadTypeClass * Curtain_Warhead(TechnoClass const * techno, bool forceShield, WarheadTypeClass * stock);
bool Shrapnel_Hits(BulletClass const * bullet, WeaponTypeClass const * weapon, ObjectClass * object);
// ForceShield.KeptOnDeploy= of the type (else [CombatDamage]'s, no).
bool Force_Shield_Kept(TechnoTypeClass const * type);
void Read_Curtain_Rules(CCINIClass * ini);
void Read_Curtain_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Shrapnel_Keys(BulletTypeClass const * type, INIClass * ini);
void Reset_Curtain();

// Projectiles blocked by land or water (delta4obstacles.cpp).
// Surface_Keys: SubjectToLand=yes or SubjectToWater=yes.
// Surface_Blocks (TrajectoryHelper::GetObstacle): `cell`, neither the
// source's nor the target's, is of a blocking surface. Surface_Detonates
// (BulletClass::ShouldExplode): over such a cell with .Detonate=yes.
// Level_Land_Set: SubjectToLand= given (gamemd's Level=yes land test
// gives way).
bool Surface_Keys(BulletTypeClass const * type);
bool Surface_Blocks(BulletTypeClass const * type, CellClass const * cell, CellClass const * source, CellClass const * target);
bool Surface_Detonates(BulletClass const * bullet, CellClass const * cell);
bool Level_Land_Set(BulletTypeClass const * type);
void Read_Surface_Keys(BulletTypeClass const * type, INIClass * ini);
void Reset_Surface();

// The revenge weapon (delta4revenge.cpp). Revenge_Weapon: the dead
// techno's RevengeWeapon= for this killing blow (nullptr: none).
// Revenge (TechnoClass::ReceiveDamage, the techno dead): it goes off on
// the killer.
WeaponTypeClass * Revenge_Weapon(TechnoClass const * victim, ObjectClass * attacker, WarheadTypeClass const * warhead);
void Revenge(TechnoClass * victim, ObjectClass * attacker, WarheadTypeClass const * warhead);
void Read_Revenge_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Revenge_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
void Reset_Revenge();

// Kill Object Automatically's 0.4 keys (delta4autodeath.cpp), asked by
// Delta 3's AutoDeath. Technos_Due: AutoDeath.TechnosExist= or
// .TechnosDontExist= says it dies. Vanish_Anim: AutoDeath.VanishAnimation=
// where a vanishing object stood.
bool Technos_Due(TechnoClass const * techno);
void Vanish_Anim(TechnoClass const * techno);
void Read_Death_Keys(TechnoTypeClass const * type, INIClass * ini);
void Reset_Death();

// Buildup, selling, sounds, the selection flash and the timer's blink
// (delta4looks.cpp). ZShape_On_Buildup (BuildingClass::DrawIt):
// ZShapePointMove.OnBuildup=. Sell_Length (BuildingClass::Animation_AI):
// SellBuildupLength= (23). Detached_Report (AnimClass::Start):
// DetachedReport=. Selection_Flash (TechnoClass::Select):
// [AudioVisual] SelectionFlashDuration=. Timer_Blink
// (TacticalClass::DrawTimer): TimerBlinkColorScheme= (else `stock`).
bool ZShape_On_Buildup(BuildingTypeClass const * type);
int Sell_Length(BuildingTypeClass const * type);
void Detached_Report(AnimClass const * anim);
void Selection_Flash(TechnoClass * techno);
ColorScheme * Timer_Blink(ColorScheme * stock);
void Read_Building_Art(BuildingTypeClass const * type, INIClass * art, char const * image);
// Read_Power_Up_Art (BuildingTypeClass::LoadFromINI, after the PowerUpN
// keys): artmd.ini PowerUpNPowered=, PowerUpNPoweredLight=,
// PowerUpNPoweredEffect=, PowerUpNPoweredSpecial= into the upgrade
// animations' slots, as ActiveAnimPowered= and the rest are read.
void Read_Power_Up_Art(BuildingTypeClass * type, INIClass * art, char const * image);
void Read_Looks_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Anim_Sounds(AnimTypeClass const * type, INIClass * ini);
void Read_Looks_Rules(CCINIClass * ini);
// Voxel_Light (delta4looks.cpp, by Read_Looks_Rules): [AudioVisual]
// VoxelLightSource= as a direction in the world, turned into the voxel
// camera's frame as gamemd's light is (false for no direction or before
// Delta 4); Reset_Looks puts gamemd's back.
bool Voxel_Light(double x, double y, double z);
// Retint_Fix (Delta 3's Retint_Cells): [AudioVisual] UseRetintFix= (yes);
// false skips Delta 3's light-source rebuild after a map retint.
bool Retint_Fix();
// Show_Harvester_Counter (Delta 2's Harvesters), Show_Power_Delta (Delta
// 3's Power_Delta): RA2MD.INI [Phobos] ShowHarvesterCounter=,
// ShowPowerDelta= (yes); no hides the counter. Read_User_Toggles: the two
// keys (Read_Looks_Rules).
bool Show_Harvester_Counter();
bool Show_Power_Delta();
void Read_User_Toggles();
// Center_Pause_Background (OwnerDraw::LayoutSideArt): uimd.ini [Sidebar]
// CenterPauseMenuBackground=yes moves the pause menu background's corner
// (*x, *y; `width` by `height`) to centre it in the space (`spaceWidth`
// by `spaceHeight`) left of the credits column. Read_Pause_Keys: the key
// (read from UIMD.INI once otherwise).
void Center_Pause_Background(int * x, int * y, int width, int height, int spaceWidth, int spaceHeight);
void Read_Pause_Keys(INIClass * ui);
// Extra_Tint_Intensity (TechnoClass::GetEffectTintIntensity, on the Iron
// Curtain's pulse): [AudioVisual] IronCurtain.ExtraTintIntensity= or, under
// a force shield, ForceShield.ExtraTintIntensity= (x 1000) added, kept
// within 0 to 2000.
int Extra_Tint_Intensity(TechnoClass const * techno, int intensity);
// Aircraft_Lift (AircraftClass::DrawIt): an aircraft's height share of
// its brightness, `lift`, times [AudioVisual] AircraftLevelLightMultiplier=
// (1.0). Jumpjet_Lift (UnitClass::DrawIt, InfantryClass::DrawIt, where
// gamemd adds no share): a jumpjet in the air, not on a bridge, takes the
// share times JumpjetLevelLightMultiplier= (0.0) on top of its cell's.
int Aircraft_Lift(int lift);
// Air_Shadow_Scale (TechnoClass::RenderVoxelShadow, a ConsideredAircraft=
// type): [AudioVisual] AirShadowBaseScale= (0.5; `stock` out of the
// series), with HeightShadowScaling=yes to the power of the height over
// ShadowSizeCharacteristicHeight=, at least HeightShadowScaling.MinScale=.
// Shadow_Uncached (TechnoClass::DrawVoxelShadow): such a shadow is not
// cached. Shadow_Height (AircraftClass::DrawIt): the aircraft's height
// while its shadow is drawn on the ground (null after).
// Planning_Shown (Planning::DrawUnderlays, DrawOverlays, beside gamemd's
// houses allied with the player's): a house the player controls, or with
// [GlobalControls] DebugPlanningPaths=yes any in a campaign or skirmish.
bool Planning_Shown(HouseClass const * house);
// The income display (delta4income.cpp): Income_Start before a building
// takes credits in (Delta 3's Grind_Start, a harvester's dump, a slave's
// delivery), Income_Shown after (Delta 3's Grinded and the same places):
// the credits rise over it by DisplayIncome= ([BuildingType], else
// [AudioVisual]), .Houses=, .Offset=, .AllowAI=. Sale_Start, Sale_Shown
// (FootClass::Sell): a unit sold on a repair bay, by [AudioVisual]'s keys.
void Read_Income_Rules(CCINIClass * ini);
void Read_Income_Keys(TechnoTypeClass const * type, INIClass * ini);
void Income_Start(TechnoClass const * receiver);
// Income_Place: the houses (a Delta 3 mask) that see `receiver`'s income
// and its offset, by its DisplayIncome.Houses= and .Offset= (else
// [AudioVisual]'s and none) (Delta 6's drained credits on the target).
int Income_Place(TechnoClass const * receiver, int * offsetX, int * offsetY);
void Income_Shown(TechnoClass * receiver);
void Sale_Start(TechnoClass const * unit);
void Sale_Shown(TechnoClass * unit);
// Spy_Income (BuildingClass's infiltration): `amount` a spy of `spyHouse`
// stole from `building`, by the building's keys.
void Spy_Income(TechnoClass * building, HouseClass const * spyHouse, int amount);
// Designator and inhibitor ranges (delta4ranges.cpp): circles while the
// player aims a super weapon (Draw_Designator_Ranges, TacticalClass::
// DrawRadialIndicators), by [AudioVisual] and [SuperWeaponType]
// ShowDesignatorRange= and RA2MD.INI [Phobos] ShowDesignatorRange=, the
// last flipped by the Toggle Designator Range hotkey (Add_Commands, with
// the library's other hotkeys).
void Read_Designator_Rules(CCINIClass * ini);
// The digital display (delta4digits.cpp): Read_Digit_Rules ([DigitalDisplayTypes],
// [AudioVisual] *.DefaultDigitalDisplayTypes=, RA2MD.INI [Phobos]
// DigitalDisplay.Enable=), Read_Digit_Keys (DigitalDisplay.Disable=,
// DigitalDisplayTypes=), Add_Digit_Command (the "Toggle Digital Display"
// hotkey), Draw_Digits (TechnoClass::DrawHealthBar, after the bar: each
// type's number in text or a shape's digits).
void Read_Digit_Rules(CCINIClass * ini);
void Read_Digit_Keys(TechnoTypeClass const * type, INIClass * ini);
void Add_Digit_Command();
void Draw_Digits(TechnoClass const * techno, Point2D const * location, RectangleStruct const * bounds);
void Reset_Digits();
// PipScale pips (delta4pips.cpp; TechnoClass::DrawPipScalePips): Pip_Size
// ([AudioVisual] Pips.Generic.(Buildings.)Size=, after gamemd's steps),
// Draw_Spawn_Pips (ShowSpawnsPips=, SpawnsPip*=), Draw_Ammo_Pips
// (Pips.Ammo.(Buildings.)Size=, AmmoPip*=, EmptyAmmoPipFrame=) and
// Draw_Tiberium_Pips (Pips.Tiberiums.*=) each answer whether they drew the
// row in gamemd's place.
void Read_Pip_Rules(CCINIClass * ini);
void Read_Pip_Keys(TechnoTypeClass const * type, INIClass * ini);
void Pip_Size(TechnoClass const * techno, int * stepX, int * stepY);
bool Draw_Spawn_Pips(TechnoClass const * techno, Point2D const & start, RectangleStruct const * bounds);
bool Draw_Ammo_Pips(TechnoClass const * techno, Point2D const & start, int filled, int pips, RectangleStruct const * bounds);
bool Draw_Tiberium_Pips(TechnoClass const * techno, Point2D const & start, Point2D const & step, int pips,
	RectangleStruct const * bounds);
void Reset_Pips();
// Voxel shadows (delta4shadows.cpp): Section_Shadows (UnitClass::DrawAsVXL,
// AircraftClass's drawing: ShadowIndices= in place of the one shadow;
// false to draw gamemd's), Shadow_Frame (TechnoClass::RenderVoxelShadow:
// the motion frame, ShadowIndex.Frame= and ShadowIndices.Frame=; 0
// gamemd's), Frame_Uncached (ShadowIndex.Frame=-1 kept out of the
// cache), Turret_Shadowed (DrawTurretShadow=, TurretShadow=).
void Read_Shadow_Rules(CCINIClass * ini);
void Read_Shadow_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Section_Shadows(FootClass * foot, TechnoTypeClass * art, RectangleStruct const * bounds, Point2D const * at,
	Matrix3D const * matrix, Surface * target, Point2D point);
int Shadow_Frame(TechnoClass const * techno, VoxelStruct const * voxel, int section);
bool Frame_Uncached(TechnoClass const * techno);
bool Turret_Shadowed(TechnoTypeClass const * art);
void Reset_Shadows();
// Unlimited skirmish colours (delta4colors.cpp): Skirmish_Scheme
// (PlayerColorToColorScheme, before Ares' dropdown colours: a [Colors]
// index's scheme; false for gamemd's).
void Read_Color_Rules(CCINIClass * ini);
bool Skirmish_Scheme(int color, int * scheme);
void Reset_Colors();
// Campaign missions (delta4missions.cpp): Mission_Entry (Read_Scenario,
// after the map's MISSIONMD.INI entry: the [Defaults] loading screen, the
// Ranking.* keys kept), Mission_Ranking (ScenarioClass::Read_Basic, after
// [Ranking]: the kept keys put in).
void Mission_Entry(ScenarioClass * scenario, INIClass * mission);
void Mission_Ranking(ScenarioClass * scenario);
// The main loop's first campaign frame: false when RA2MD.INI
// SaveGameOnScenarioStart=no skips gamemd's save.
bool Start_Save();
void Reset_Missions();
// The startup briefing (delta4briefing.cpp): Read_Briefing_Map (with
// Read_Map_Basic), Read_Briefing_Mission (with Mission_Entry),
// Startup_Briefing (Start_Scenario: gamemd's briefing dialog shown when
// ShowBriefing= asks; true when shown), Briefing_Labels
// (RestateDialog::Procedure on 0x497), Briefing_Tooltip
// (OwnerDraw::GetTooltipStringLabel: null for gamemd's).
void Read_Briefing_Map(INIClass * map);
void Read_Briefing_Mission(INIClass * mission, char const * section);
bool Startup_Briefing();
void Briefing_Labels(void * dialog);
char const * Briefing_Tooltip(int dialog, int control);
void Reset_Briefing();
// The veinhole monster and weeds (delta4weeds.cpp): Update_Veinholes
// (LogicClass::Update), Draw_Veinholes (TacticalClass::Render),
// Veinhole_Theater (DisplayClass::Read_INI), Vein_Attack
// (AnimClass::Middle: VeinDamage with VeinholeWarhead), Harvest_Cell
// (UnitClass::Harvesting: whether the unit may take from the cell; a
// weeder a weeds cell), Weeder_Docks (the harvest mission: a weeder full
// heads for a dock), Weeder_Teleport (a teleporting weeder stops heading
// off), Weeds_Changed and Draw_Weeds_Counter (the sidebar's credits).
void Read_Weed_Rules(CCINIClass * ini);
void Update_Veinholes();
void Draw_Veinholes();
void Veinhole_Theater(int theater);
void Vein_Attack(AnimClass * anim);
bool Harvest_Cell(UnitClass * unit, CellClass const * cell);
bool Weeder_Docks(UnitClass const * unit);
void Weeder_Teleport(UnitClass * unit);
bool Weeds_Changed();
void Draw_Weeds_Counter(unsigned normalColor);
void Reset_Weeds();
// Weed superweapons (delta4weeds.cpp): UseWeeds=, UseWeeds.Amount=,
// UseWeeds.StorageTimer=, UseWeeds.ReadinessAnimationPercentage=.
// Weeds_Charge (SuperClass::HasChargeProgressed): -1 to go on as gamemd
// (not a weed weapon, or the weeds were just taken and the timer run
// out), 0 nothing changed, 1 the cameo's charge picture changed;
// Weeds_Stage (SuperClass::AnimStage): the cameo stage, -1 for gamemd's;
// Weeds_Far and Weeds_Near (the building's charged animation, and when
// placed): the readiness picture by the weeds held, else the time's
// answer passed in.
void Read_Weed_Super_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
int Weeds_Charge(SuperClass * super);
int Weeds_Stage(SuperClass const * super);
bool Weeds_Far(SuperClass const * super, bool far);
bool Weeds_Near(SuperClass const * super, bool near);
// Attached effects (delta4effects.cpp). Read_Effect_Types ([AttachEffectTypes],
// Read_General), Read_Effect_Techno, Read_Effect_Warhead, Read_Effect_Weapon.
// Warhead_Effects: whether the warhead attaches or removes any;
// Warhead_Effect_Hit (Delta 2's Detonated, each techno reached).
// Update_Attached (TechnoClass::Update), Attached_Entered (TechnoClass::
// Limbo), Attached_Fired (TechnoClass::Fire), Attached_Died (the techno
// dead in TechnoClass::ReceiveDamage), Forget_Attached (~TechnoClass),
// Forget_Attached_Anim (~AnimClass). The products at work:
// Attached_Firepower, Attached_Speed, Attached_Rof (in Gamma 4's
// Effect_Firepower, Effect_Speed, Effect_Rof), Attached_Armor (the armour
// divisions, by the warhead); Attached_Range (TechnoClass::GetWeaponRange:
// `range` for the weapon), Attached_Crit (Delta 3's crit roll: `chance` for
// the firer's warhead), Attached_Decloaks (the cloak check),
// Attached_Disables and Attached_Allows (TechnoClass::GetFireError; Delta
// 3's Pick_Weapon, while Attached_Filters_Any), Attached_Revenge (the
// index-th RevengeWeapon= at work, its houses; null past the last),
// Reflect_Damage (TechnoClass::ReceiveDamage, the damage taken),
// Attached_Tint (the index-th tint at work; false past the last).
// Attached_Count, Attached_Left and Attached_Anim answer the tests.
void Read_Effect_Types(CCINIClass * ini);
void Read_Effect_Techno(TechnoTypeClass const * type, INIClass * ini);
void Read_Effect_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Effect_Weapon(WeaponTypeClass const * weapon, INIClass * ini);
bool Warhead_Effects(WarheadTypeClass const * warhead);
void Warhead_Effect_Hit(WarheadTypeClass const * warhead, TechnoClass * firer, HouseClass * house, TechnoClass * techno);
void Update_Attached(TechnoClass * techno);
void Attached_Entered(TechnoClass * techno);
void Attached_Fired(TechnoClass * techno);
void Attached_Died(TechnoClass * techno);
void Forget_Attached(TechnoClass const * techno);
void Forget_Attached_Anim(AnimClass const * anim);
double Attached_Firepower(TechnoClass const * techno);
double Attached_Speed(TechnoClass const * techno);
double Attached_Rof(TechnoClass const * techno);
double Attached_Armor(TechnoClass const * techno, WarheadTypeClass const * warhead);
int Attached_Range(TechnoClass const * techno, WeaponTypeClass const * weapon, int range);
double Attached_Crit(TechnoClass const * firer, WarheadTypeClass const * warhead, double chance);
bool Attached_Decloaks(TechnoClass const * techno);
bool Attached_Disables(TechnoClass const * techno);
bool Attached_Filters_Any();
bool Attached_Allows(TechnoClass const * firer, WeaponTypeClass const * weapon, AbstractClass * target);
WeaponTypeClass * Attached_Revenge(TechnoClass const * victim, int index, int * houses);
void Reflect_Damage(TechnoClass * victim, int damage, WarheadTypeClass const * warhead, ObjectClass * attacker);
bool Attached_Tint(TechnoClass const * techno, int index, int * color, double * intensity, int * houses);
int Attached_Count(TechnoClass const * techno, char const * name);
int Attached_Left(TechnoClass const * techno, char const * name);
AnimClass * Attached_Anim(TechnoClass const * techno, char const * name);
void Reset_Attached();
// [SuperWeaponType] TabIndex= (delta4supers.cpp; 0 to 3, default 1): the
// sidebar tab of the weapon's cameo (Super_Tab, by the weapon's index, in
// SidebarClass's tab choices).
void Read_Super_Tab(SuperWeaponTypeClass const * type, INIClass * ini);
int Super_Tab(int index);
void Read_Designator_Shown(SuperWeaponTypeClass const * type, INIClass * ini);
void Draw_Designator_Ranges();
void Add_Commands();
bool Designator_Range_Shown();
void Reset_Designators();
// Saving the scenario's variables (delta4variables.cpp): the Save
// Variables hotkey (Add_Variable_Commands, from Add_Commands; with
// DebugKeysEnabled=) and, with [General] SaveVariablesOnScenarioEnd=yes,
// Scenario_Ended (Do_Win, Do_Lose) write locals.ini and globals.ini;
// Fill_Variables the scenario's section of one of them.
void Read_Variable_Rules(CCINIClass * ini);
void Variables_Section(char * section, unsigned size);
void Fill_Variables(CCINIClass * ini, bool locals);
void Scenario_Ended();
void Add_Variable_Commands();
void Reset_Variables();
void Reset_Income();
// Overlay_ZAdjust (CellClass::DrawOverlay): artmd.ini ZAdjust= of the
// overlay type's image (0), added to its picture's depth.
int Overlay_ZAdjust(ObjectTypeClass const * type);
// Wall_Palette (CellClass::DrawOverlay, a wall in colour scheme `scheme`,
// `stock` its LightConvert): the art Palette='s scheme for that colour.
ConvertClass * Wall_Palette(ObjectTypeClass const * type, int scheme, ConvertClass * stock);
// The same for any object type: its art Palette='s scheme `scheme`, else
// `stock` (Wall_Palette, Terrain_Palette).
ConvertClass * Object_Palette(ObjectTypeClass const * type, int scheme, ConvertClass * stock);
// TerrainType frames and palettes (delta4terrain.cpp): HasDamagedFrames=,
// HasCrumblingFrames=, CrumblingSound=, AnimationLength=, [AudioVisual]
// ConditionYellow.Terrain=, art Palette=. Terrain_Frame (TerrainClass::
// DrawIt, DrawAgain with `again`), Terrain_Anim_Length (where an animated
// tree stands still, TerrainClass::Update), Terrain_Crumbles (TerrainClass::
// ReceiveDamage's kill: true when it stays to crumble), Crumbled
// (TerrainClass::Update's crumbling step: true when ours, gone at its
// end), Terrain_Palette (DrawIt, DrawAgain).
void Read_Terrain_Rules(CCINIClass * ini);
void Read_Terrain_Keys(TerrainTypeClass const * type, INIClass * ini);
int Terrain_Frame(TerrainClass const * terrain, int stock, bool again);
int Terrain_Anim_Length(TerrainTypeClass const * type, int stock);
bool Terrain_Crumbles(TerrainClass * terrain);
// Terrain_Stays (ObjectClass::ReceiveDamage's kill): a tree that will
// crumble is not taken off the map yet.
bool Terrain_Stays(ObjectClass const * object);
bool Crumbled(TerrainClass * terrain);
ConvertClass * Terrain_Palette(TerrainTypeClass const * type, ConvertClass * stock);
void Reset_Terrain_Looks();
// Veterancy insignias (delta4insignia.cpp): [TechnoType] Insignia=,
// .Rookie=, .Veteran=, .Elite=, InsigniaFrame=, InsigniaFrames=,
// InsigniaFrame.Rookie= and the rest, the same per Gunner= weapon mode
// (.WeaponN), Insignia.ShowEnemy=; [General] EnemyInsignia=;
// [AudioVisual] DrawInsignia.OnlyOnSelected=, DrawInsignia.AdjustPos.*=.
// Draw_Insignia (TechnoClass::DrawVeterancyPips): true when Delta 4 drew
// it or hid it, over Gamma's.
void Read_Insignia_Rules(CCINIClass * ini);
void Read_Insignia_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Draw_Insignia(TechnoClass const * techno, Point2D const * location, RectangleStruct const * bounds);
void Reset_Insignias();
// Disguise logic additions (delta4disguise.cpp): [General]
// DisguiseBlinkingVisibility=, [TechnoType] UseDisguiseMovementSpeed=.
// Disguise_Blinks (TechnoClass::IsClearlyVisibleTo, FootClass::GetImage:
// whether the player sees the techno's disguise blink; out of the series
// gamemd's IsControlledByCurrentPlayer), Disguise_Speed (TechnoClass::
// GetDefaultSpeed), Disguise_Insignia (TechnoClass::DrawExtras: insignias
// also under a disguise the player sees), Insignia_Disguise (true with
// the disguise's type, null for no techno, and house when the player sees
// the disguise).
void Read_Disguise_Rules(CCINIClass * ini);
void Read_Disguise_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Disguise_Blinks(TechnoClass const * techno);
int Disguise_Speed(TechnoClass const * techno, int stock);
bool Disguise_Insignia(TechnoClass const * techno);
bool Insignia_Disguise(TechnoClass const * techno, TechnoTypeClass const ** type, HouseClass const ** house);
void Reset_Disguise();
// Chrono sparkles (delta4sparkles.cpp): [General]
// ChronoSparkleDisplayDelay=, ChronoSparkleBuildingDisplayPositions=.
// Sparkle_Delay (the frames between a warped techno's sparkles; 24 out of
// the series), Sparkles_Own (BuildingClass::Update leaves its sparkles to
// Building_Sparkles).
void Read_Sparkle_Rules(CCINIClass * ini);
int Sparkle_Delay();
bool Sparkles_Own();
void Building_Sparkles(BuildingClass * building);
void Reset_Sparkles();
// Combat lights (delta4lights.cpp): [AudioVisual] CombatLightDetailLevel=,
// [Warhead] CombatLightDetailLevel=, CombatLightChance=, CLIsBlack=.
// Light_Skipped (MapClass::FlashbangWarheadAt: no light), Light_Flags (the
// spotlight's flags).
void Read_Light_Rules(CCINIClass * ini);
void Read_Light_Keys(WarheadTypeClass const * warhead, INIClass * ini);
// `flags`: the spotlight's disable flags; a coloured light (any of the
// low four) is checked against the detail level only before Delta 6 (0.4's
// bug) or with CombatLightDetailLevel.CheckColored=yes (0.5).
bool Light_Skipped(WarheadTypeClass const * warhead, unsigned flags);
unsigned Light_Flags(WarheadTypeClass const * warhead, unsigned flags);
void Reset_Lights();
// Scorch= and Flamer= fires (delta4fires.cpp): artmd.ini
// ConstrainFireAnimsToCellSpots=, FireAnimDisallowedLandTypes=,
// AttachFireAnimsToParent=, SmallFire*= and LargeFire*= (Count, Anims,
// Chances, Distances). Expired_Fires (AnimClass::Update's end): true when
// Delta 4 made them (or none), in Gamma 6's place.
void Read_Fire_Keys(AnimTypeClass const * type, INIClass * ini);
bool Expired_Fires(AnimClass * anim);
void Reset_Fires();
// Animation visibility (delta4animvis.cpp): artmd.ini VisibleTo=,
// VisibleTo.ConsiderInvokerAsOwner=, RestrictVisibilityIfCloaked=,
// DetachOnCloak=. Anim_Hidden (top of AnimClass::DrawIt): not drawn for
// this player. Stays_On_Cloak (AnimClass::PointerExpired): kept on a
// techno that cloaks. Trailer_Made (AircraftClass::Update): a Trailer=
// follows its aircraft's cloak.
void Read_Anim_Visibility(AnimTypeClass const * type, INIClass * ini);
bool Anim_Hidden(AnimClass const * anim);
bool Stays_On_Cloak(AnimClass const * anim, AbstractClass const * object, bool removed);
void Trailer_Made(AnimClass const * trailer, TechnoClass const * aircraft);
void Forget_Anim_Visibility(AnimClass const * anim);
void Forget_Trailers(TechnoClass const * techno);
void Reset_Anim_Visibility();
// An animation's particle system (delta4animsystem.cpp): artmd.ini
// AttachedSystem= (a smoke system). Anim_System (end of AnimClass's
// constructor, a Next= type in AnimClass::Update) makes or swaps it;
// Forget_Anim_System (the destructor) ends it.
void Read_Anim_System(AnimTypeClass const * type, INIClass * ini);
void Anim_System(AnimClass * anim);
ParticleSystemClass * Anim_System_Of(AnimClass const * anim);
void Forget_Anim_System(AnimClass const * anim);
void Reset_Anim_Systems();
// Charge turret delays (delta4charge.cpp): [Weapon] ChargeTurret.Delays=.
// Charge_Fired (TechnoClass::Fire, before the burst count goes on) starts
// the shot's delay; Charge_Turret (TechnoClass::Update) the turret over it,
// else `stock`.
void Read_Charge_Delays(WeaponTypeClass const * weapon, INIClass * ini);
void Charge_Fired(TechnoClass const * techno, WeaponTypeClass const * weapon);
int Charge_Turret(TechnoClass const * techno, int stock);
void Forget_Charge(TechnoClass const * techno);
void Reset_Charge();
// Strafing (delta4strafe.cpp): [Weapon] Strafing=, Strafing.UseAmmoPerShot=,
// Strafing.EndDelay=; Delta 2's Strafing.Shots= past 5. Strafe_Override
// (top of AircraftClass::Is_Strafe; -1 gamemd's). Strafe_First_Shot (step
// 4) and Strafe_Shot (steps 6 to 9) of AircraftClass::Mission_Attack: 0
// gamemd's, 1 on to step 6, 2 the run is over (step 3 after
// Strafe_End_Delay). Strafe_Count: the shots fired this run (Delta 2's
// SimulateBurst=). Picture_Allowed: a spy plane's pictures.
void Read_Strafe_Keys(WeaponTypeClass const * weapon, INIClass * ini);
int Strafe_Override(AircraftClass * aircraft);
int Strafe_First_Shot(AircraftClass * aircraft);
int Strafe_Shot(AircraftClass * aircraft);
int Strafe_Count(AircraftClass const * aircraft);
int Strafe_End_Delay(AircraftClass * aircraft);
bool Picture_Allowed(AircraftClass * aircraft);
void Forget_Strafe(TechnoClass const * techno);
void Reset_Strafe();
// Warheads' crates (delta4spawncrate.cpp): [Warhead] SpawnsCrateN.Type=,
// SpawnsCrateN.Weight= (SpawnsCrate.Type=, .Weight= for N 0). Crate_Pick:
// a powerup by weight (-1 none). Crate_Detonated (BulletClass::Detonate):
// the crate placed as trigger action 108 places one.
void Read_Crate_Keys(WarheadTypeClass const * warhead, INIClass * ini);
int Crate_Pick(WarheadTypeClass const * warhead, Randomizer & random);
bool Crate_Detonated(WarheadTypeClass const * warhead, CoordStruct const & coords);
void Reset_Crate_Keys();
// Map zones (delta4zones.cpp): [TechnoType] TargetZoneScanType= same, any,
// inrange. Zone_Allows (TechnoClass::CanAutoTargetObject's zone test): a
// target in another zone kept. Script_Zone_Allows (Delta 3's attack
// actions): the leader's zone test, then Zone_Allows.
void Read_Zone_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Zone_Allows(TechnoClass * techno, TechnoClass * target);
bool Script_Zone_Allows(FootClass * leader, TechnoClass * target);
void Reset_Zone_Keys();
// The return weapon (delta4return.cpp): [Projectile] ReturnWeapon=.
// Return_Weapon (BulletClass::Detonate): the weapon's projectile sent from
// `coords` straight back at a living firer.
void Read_Return_Keys(BulletTypeClass const * type, INIClass * ini);
bool Return_Weapon(BulletClass * bullet, CoordStruct const & coords);
void Reset_Return_Keys();
float Air_Shadow_Scale(TechnoClass const * techno, float stock);
bool Shadow_Uncached(TechnoClass const * techno);
void Shadow_Height(TechnoClass const * techno, int height);
int Jumpjet_Lift(FootClass const * foot);
// Land_Sequence (InfantryClass::PlayAnim, after the water's substitution):
// an infantry whose art says OnlyUseLandSequences=yes plays the sequence
// asked for (`asked`) instead of the water's (`sequence`).
int Land_Sequence(TechnoClass const * techno, int sequence, int asked);
// ColorAdd_Bytes (RulesClass::Read_ColorAdd): [AudioVisual]
// ColorAddUse8BitRGB=yes takes an entry's 8-bit red, green and blue down
// to gamemd's 5, 6 and 5 bits.
void ColorAdd_Bytes(CCINIClass * ini, unsigned char * bytes);
// delta4speed.cpp. Timer_Seconds (TacticalClass's countdowns: the
// mission timer, the superweapons' and the blackouts'): the seconds
// `frames` show as. gamemd divides by 15; with RA2MD.INI [Phobos]
// RealTimeTimers=yes by the frame rate the main loop paces the game at
// (60 ticks a second over GameSpeed, a network game's requested rate), or
// with RealTimeTimers.Adaptive=yes (always at the unlimited speed 0 and
// with a custom speed) by the frames counted in the last second.
int Timer_Seconds(int frames);
// Campaign_Speed (the main loop and SessionClass::Resume, a campaign
// without -SPEEDCONTROL): the options' GameSpeed it is held at; gamemd 2,
// RA2MD.INI [Phobos] CampaignDefaultGameSpeed= (4) as 6 less it.
int Campaign_Speed();
// Frame_Ticks (the main loop's frame timer): the ticks a frame at the
// options' GameSpeed `speed` waits; `speed` unless rules [General]
// CustomGS=yes gives that speed's CustomGSN.ChangeInterval= in a campaign
// or skirmish (then CustomGSN.ChangeDelay='s ticks on the frames it
// divides, CustomGSN.DefaultDelay='s on the others).
int Frame_Ticks(int speed);
// Read_Speed_Options: the RA2MD.INI keys; Read_Speed_Rules: those and
// the rules' (Read_General).
void Read_Speed_Options();
void Read_Speed_Rules(CCINIClass * ini);
void Reset_Speed();
// Sort_Timers (SuperClass::Grant, as a weapon joins ShowTimers):
// ShowTimer.Priority= orders them.
void Sort_Timers();
void Read_Super_Keys(SuperWeaponTypeClass const * type, INIClass * ini);

// Superweapons launching others (SW.Next=) and Detonate.*= at the target
// (delta4supers.cpp). Super_Launched: SuperClass::Launch, after Delta 3's.
void Super_Launched(SuperClass * super, CellStruct const & cell);
void Read_Super_Launch_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
// AI_Chrono_Super (TeamClass's chronoshift steps; Delta 3's 10104): the
// house's weapon of kind 3 (ChronoSphere) or 4 (ChronoWarp) the AI uses,
// [General] AIChronoSphereSW=, AIChronoWarpSW=; AI_Fire_Index: the index
// HouseClass::Fire_SW is handed for it (a reference, for gamemd's lvalue).
SuperClass * AI_Chrono_Super(HouseClass * house, int kind);
int const & AI_Fire_Index(SuperClass const * super);
void Read_AI_Chrono_Rules(CCINIClass * ini);
// Chrono_Sphere_Delay, Chrono_Pre_Wait (TeleportLocomotionClass's
// Process, a unit held by a chronosphere at State 0): ChronoSphereDelay=
// (the TechnoType's, else [General]'s, 60) replaces the 60 frames it shows
// as warped out before the jump (`stock` out of the series);
// Chrono_Pre_Wait is true while ChronoSpherePreDelay= (0) frames go by
// first. Read_Chrono_Sphere_Keys: the TechnoType's (Read_AI_Chrono_Rules
// reads [General]'s).
int Chrono_Sphere_Delay(FootClass * foot, int stock);
bool Chrono_Pre_Wait(FootClass * foot);
void Read_Chrono_Sphere_Keys(TechnoTypeClass const * type, INIClass * ini);
void Reset_Super_Launch();
void Reset_Looks();

// The airstrike's and spy plane's spawn (delta4spawns.cpp). Spawn_At:
// where an aircraft of `type` for `target` (or `destination`) starts
// (`edge`, gamemd's place, or a buffer the next call overwrites).
// Spawn_Height: SpawnHeight= once placed.
CoordStruct const & Spawn_At(TechnoTypeClass const * type, AbstractClass * target, AbstractClass * destination,
	CoordStruct const & edge);
void Spawn_Height(TechnoClass * aircraft);
void Read_Spawn_Keys(TechnoTypeClass const * type, INIClass * ini);
void Reset_Spawns();

// The landing direction (delta4landing.cpp). Landing_Facing
// (FlyLocomotionClass::Fly_Toward): the direction word an aircraft lands
// at; `eighths` its Landing_Direction (gamemd's, shifted by 13). A
// spawned aircraft coming down on its spawner faces as the spawner does
// (0.4's fix).
int Landing_Facing(TechnoClass * techno, int eighths);
void Read_Landing_Keys(TechnoTypeClass const * type, INIClass * ini);
// Delta 6 (Phobos 0.5): [AudioVisual] PoseDir.Field= (the field's
// default, 256ths; 32 times PoseDir=) and AircraftDockingDir.
// DefaultToPoseDir= (yes; a building's own over it: no lands as gamemd
// does, the building's facing).
void Read_Landing_Rules(CCINIClass * ini);
void Reset_Landing();

// The techno's wake, the promotion animation and the carryall's pickup
// voice (delta4anims.cpp).
// Wake_Of: the wake `techno` leaves (`stock`: [General] Wake=), of a
// kind below. Promote_Anim (TechnoClass::Update's promotion): the rank
// `was` to `now` (2 rookie, 1 veteran, 0 elite; -1 none yet).
int const WakeMoving = 0;
int const WakeSinking = 1;
int const WakeGrapple = 2;
AnimTypeClass * Wake_Of(TechnoClass const * techno, AnimTypeClass * stock, int kind);
void Promote_Anim(TechnoClass * techno, int was, int now);
// Voice_Pickup (TechnoClass::ClickedMission, `mission` a Mission):
// true when it gave a carryall's VoicePickup= for lifting `target`.
bool Voice_Pickup(TechnoClass * techno, int mission, AbstractClass * target);
void Read_Wake_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Promote_Rules(CCINIClass * ini);
void Reset_Anims();

// Building type keys (delta4buildingkeys.cpp). Considered_Vehicle
// (BuildingTypeClass::IsVehicle): ConsideredVehicle= (1 yes, 0 no, -1
// gamemd's answer).
int Considered_Vehicle(BuildingTypeClass const * type);
// Target_Vehicle (0.4's fix, the Affected Target lists of Crit.Affects=,
// DetonateOnAllMapObjects.AffectTargets= and CanTarget=): a building whose
// type counts as a vehicle (IsVehicle: ConsideredVehicle=, else gamemd's
// UndeploysInto= with a 1x1 foundation) is a unit there.
bool Target_Vehicle(TechnoClass const * techno);
// Fires_At_Air (BuildingClass::MouseOverObject, 0.4's fix): from Delta 4 a
// building whose first weapon is AG=no keeps the attack cursor over an
// object in the air when that weapon is AA=yes (not an EMPulseCannon=);
// gamemd took it away for any AG=no first weapon.
bool Fires_At_Air(BuildingClass const * building, ObjectClass const * object);
// Allows_Airstrike (TechnoClass's weapon choice, InfantryClass's cursor):
// AllowAirstrike=, else the type's CanC4= (a reference, for gamemd's
// lvalue). Spy_Supers (BuildingClass::Infiltrate): SpyEffect.Custom=
// with .VictimSuperWeapon= and .InfiltratorSuperWeapon=.
bool const & Allows_Airstrike(BuildingTypeClass const * type);
void Spy_Supers(BuildingClass * building, HouseClass * spyHouse);
// Upgrade_SpySat (HouseClass::UpdateSpySat): an upgrade on the building
// with SpySat=yes (0.4's fix).
bool Upgrade_SpySat(BuildingClass const * building);
// Quiet_Capture (BuildingClass's change of owner): no EVA_BuildingCaptured
// for a building counted as a vehicle. Map_Placing (BuildingClass::Place):
// the map is placing it (no SuperAnimThree= then).
bool Quiet_Capture(BuildingTypeClass const * type);
bool Map_Placing();

// A transport's alternate FLHs (delta4flh.cpp). Alternate_FLH
// (TechnoClass::GetFLH): AlternateFLH5= on for a place past the fifth
// (weaponIndex -6 on). Vehicle_Place (TechnoClass::GetFLH): the place
// (1 on) of a vehicle riding in an open-topped transport with
// AlternateFLH.ApplyVehicle=yes, else 0.
bool Alternate_FLH(TechnoTypeClass const * type, int weaponIndex, CoordStruct * flh);
int Vehicle_Place(TechnoClass const * techno);
// Passenger_Side (TechnoClass::GetFLH, 0.4's fix): from Delta 4 a place's
// alternate FLH (weaponIndex below 0, a passenger firing out of an open-
// topped transport) is not mirrored on the transport's own burst index.
bool Passenger_Side(int weaponIndex);
void Read_Flh_Keys(TechnoTypeClass const * type, INIClass * ini);
void Reset_Flh();

// Build limit groups (delta4buildlimit.cpp). Group_Limit_Reached
// (HouseClass::CanBuild, before gamemd's BuildLimit=): the type's
// BuildLimitGroup.*= reached for the house.
bool Group_Limit_Reached(HouseClass * house, TechnoTypeClass const * type, bool allowIfInProduction);
void Read_Build_Limit_Keys(TechnoTypeClass const * type, INIClass * ini);
void Reset_Build_Limits();

// The skirmish AI's hardcoded behaviour (delta4skirmish.cpp). Last_Legs
// (HouseClass::AI_Think's sale with no factory left): AIFireSale=,
// AIFireSaleDelay=, AIAllToHunt=; false out of the series (gamemd's).
// No_MCV_Gather (UnitClass's deploy): GatherWhenMCVDeploy=no.
bool Last_Legs(HouseClass * house);
bool No_MCV_Gather();
// AI_Super_Delay_Set (HouseClass::AI_Think): [General] AISuperWeaponDelay=
// given; AI_Think then leaves the superweapons to AI_Super_Weapons
// (HouseClass::Update), which looks at a computer house's on a timer of
// that many frames (0 or less: every frame); true when it looked.
bool AI_Super_Delay_Set();
bool AI_Super_Weapons(HouseClass * house);
// Power_Surplus (the computer's base plan, Become_Computer): the power a
// computer house keeps spare; [AI] EnablePowerSurplus=yes: [AI]
// PowerSurplus=, else the house's own (gamemd).
int Power_Surplus(HouseClass const * house);
void Read_Skirmish_Rules(CCINIClass * ini);
void Reset_Skirmish();
void Read_Building_Type_Keys(TechnoTypeClass const * type, INIClass * ini);
void Reset_Building_Type_Keys();

// Buildings as destroyable path-finding obstacles (delta4destroyable.cpp),
// [BuildingType] IsDestroyableObstacle=. Obstacle_Cell
// (CellClass::RecalcPassability): a cell the building blocks, Destroyable
// to the zones. Obstacle_Blocks (UnitClass's and InfantryClass's
// IsCellOccupied): such a cell, and the foot's movement zone does not
// cross walls (MapClass::MovementAdjustArray). Obstacle_Moved
// (BuildingClass::Mark, put down: `placed`, and lifted): the cells' zones
// worked out again in the game.
bool Obstacle_Cell(BuildingClass const * building, CellClass const * cell);
bool Obstacle_Blocks(FootClass const * foot, BuildingClass const * building, CellClass const * cell);
void Obstacle_Moved(BuildingClass * building, bool placed);
void Read_Obstacle_Keys(TechnoTypeClass const * type, INIClass * ini);
void Reset_Obstacles();

// The simple deployer's ammo and reloading inside a transport
// (delta4deployammo.cpp). Deploy_Locked
// (TechnoClass::CanDeploySlashUnload): Ammo.DeployUnlock*Amount= keeps it
// from deploying. Auto_Deploy (TechnoClass::Update): Ammo.AutoDeploy*=.
// Deploy_Ammo (UnitClass::Deploy, the deploy's end): Ammo.AddOnDeploy=.
bool Deploy_Locked(UnitClass const * unit);
void Auto_Deploy(TechnoClass * techno);
void Deploy_Ammo(UnitClass * unit);
// Reload_Passengers (TechnoClass::Update): ReloadInTransport=.
void Reload_Passengers(TechnoClass * transport);
void Read_Deploy_Ammo_Keys(TechnoTypeClass const * type, INIClass * ini);
void Reset_Deploy_Ammo();

// Trigger events 601, 602, 604 and 605 (delta4events.cpp), from
// TEventClass::GetAttachType and HasOccured (-1: not one of them).
unsigned Event_Attach(int kind);
int Event_Occured(TEventClass * event, int raised, HouseClass * house, ObjectClass * object, bool * persistent);

// Forgets the keys read (Library::Clear).
void Reset();

} // namespace Delta4
} // namespace Library
