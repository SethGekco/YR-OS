#pragma once

// Library Delta 4: Phobos 0.4 and 0.4.0.1 (2025 to 2026-01), series P4
// (docs/LIBRARIES.md "Delta 4"). 0.4's changes to the keys of Delta 1 to 3
// stay with them (delta1*.cpp to delta3*.cpp by Delta_Series()); this
// header holds what they share. Read by gamemd's own files: forward
// declarations only (VC6).

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AbstractClass;
class AnimTypeClass;
class BuildingClass;
class BuildingTypeClass;
class BulletClass;
class BulletTypeClass;
class CCINIClass;
class EBolt;
class HouseClass;
class INIClass;
class ObjectClass;
class ParticleSystemTypeClass;
class ParticleTypeClass;
class Randomizer;
class TActionClass;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class WarheadTypeClass;
class WeaponTypeClass;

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

// The anim's ExtraShadow= (yes): a tumbling debris or meteor animation's
// ground picture (0.4; Delta 1 asked Shadow=).
bool Extra_Shadow(AnimTypeClass const * type);

// A hovering jumpjet vehicle turns its body to its target as other units
// do: when the weapon it would fire at it is not OmniFire= (0.4, the
// [JumpjetControls] TurnToTarget= keys retired). Not a TurretSpins= one.
bool Jumpjet_Faces(UnitClass const * unit);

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
// [CombatDamage]'s; gamemd 0 to 2). Kicks_Out: KickOutPassengers= of the
// weapon an aircraft fires (yes: gamemd's drop). Forced_Weapon:
// ForceWeapon.Cloaked=, ForceWeapon.Disguised= (-1: none).
int ROF_Random_Delay(WeaponTypeClass const * weapon);
bool Kicks_Out(TechnoClass * techno, int weaponIndex);
int Forced_Weapon(TechnoClass const * techno, TechnoClass const * target);
void Read_Weapon_Firing(WeaponTypeClass const * weapon, INIClass * ini);
void Read_Techno_Weapons(TechnoTypeClass const * type, INIClass * ini);
void Read_Combat(CCINIClass * ini);
void Reset_Weapons();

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

// Scatter (delta4weapons.cpp): a Cluster= blast's distance
// (ClusterScatter.Min=, .Max=; gamemd 256 to 512 leptons) and a flak
// Inviso= shot's spread (BallisticScatter.Min=, .Max=; gamemd 0 to twice
// [CombatDamage] BallisticScatter=), both drawn from the scenario's random
// numbers as gamemd draws them.
int Cluster_Distance(BulletTypeClass const * type);
int Flak_Spread(BulletTypeClass const * type, Randomizer & random);
void Read_Projectile(BulletTypeClass const * type, INIClass * ini);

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
// Jumpjet_Spins: JumpjetRotateOnCrash=. Spawn_Delay: Spawner.DelayFrames=
// (gamemd 9 or 20). Explodes: Explodes= but for a building built up or
// sold with Explodes.DuringBuildup=no.
bool Grinder_Silent(BuildingClass const * grinder);
int Slaves_Free_Sound(TechnoClass const * slave);
bool Created_Voice_Global(TechnoClass const * techno);
void Created_Voice(TechnoClass * techno);
bool Jumpjet_Spins(ObjectClass const * object);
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
// 510 (-1 not ours). Read_Map_Basic: the map's [Basic].
bool Campaign_Redeploys();
int Undeploy_Answer(BuildingClass const * building);
bool Sale_Eva(BuildingClass const * building);
bool Hide_Rally_Line(BuildingClass const * building);
int Wet_Sequence(int sequence);
bool Sensors_Skip(BuildingClass const * building);
int Trigger_Action(TActionClass const * action);
void Read_Map_Basic(INIClass * map);
void Read_Fix_Keys(TechnoTypeClass const * type, INIClass * ini);
void Reset_Fixes();

// Forgets the keys read (Library::Clear).
void Reset();

} // namespace Delta4
} // namespace Library
