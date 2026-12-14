#pragma once

// Not game functions: library Gamma 11, Ares 2.0 and 2.0p1 (series A11;
// docs/LIBRARIES.md, "Gamma 11"; the survey
// re/survey/ares-2.0-2.0p1-changes.md). Gamma 11 carries Gamma 10 to 1:
// what 2.0 and 2.0p1 changed asks for the series here (In_Series:
// Library::Gamma_Series() >= 11). Sources src/library/gamma11*.cpp.

#include "runtime/structures.h"

class AnimClass;
class AnimTypeClass;
class BuildingClass;
class BulletClass;
class CCINIClass;
class FootClass;
class HouseClass;
class INIClass;
class IonBlastClass;
class ObjectClass;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class WarheadTypeClass;

namespace Library {
namespace Gamma11 {

bool In_Series();

// The chosen libraries' readers hand each kind's section here.
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
void Read_General(CCINIClass * ini);
void Reset();

// Warheads (gamma11warheads.cpp; Read_Warhead_Keys and Read_Type_Keys
// from the readers below; a later read without a key keeps it).
// Ion Cannon warheads: [Warhead] IonCannon= (no) makes Ion_Cannon
// (BulletClass::Detonate, beside Gamma 1's ripple) start an ion blast at
// the impact whose first frame (IonBlastClass::Update asks Ion_Strike)
// strikes as the executable's does with the warhead's IonCannon.Blast=
// ([General] IonBlast), .Beam= (IonBeam), .Warhead= ([CombatDamage]
// IonCannonWarhead) and .Damage= (IonCannonDamage); none (or empty) for
// an animation or the warhead leaves it out. IonCannon.Rock= (yes): no
// voxel unit is tilted by its ripple without it (Ion_Rocks, in the
// blast's shove). IonCannon.Ripple= (frames, 0 to 79; 79 with
// IonCannon=yes, else 0) ends the blast's ripple at that frame
// (Ripple_Done); a warhead that is no Ion Cannon draws the ripple only
// (Gamma 1's Ripple.Radius=, which the series no longer reads: Gamma1::
// Make_Ripple does nothing). BridgeAbsoluteDestroyer= (yes for the
// rules' IonCannonWarhead, else no): Bridge_Absolute answers MapClass::
// DamageArea's bridge test (a Wall=yes warhead; a hit always counts and
// tries three times more). AffectsOwner= (AffectsAllies=): Affects_House
// is the AffectsAllies= answer the hit of the firer's own house asks
// (TechnoClass::ReceiveDamage through Affects_Allies, Gamma 4's owned
// animations, Gamma 9's drivers, Gamma 10's durations).
// EffectsRequireDamage= (no) and EffectsRequireVerses= (yes):
// Effect_Applies decides KillDriver, Sonar.Duration=, Flash.Duration=
// and DisableWeapons.Duration= in the series: never for healing, with
// Verses above 0% only when required, and with the damage after Verses
// at least 1 only when required. AllowZeroDamage= (no): a damage of 0
// still reaches what is in range (Allow_Zero_Damage, MapClass::
// DamageArea's first test). KillDriver.RemoveVeterancy= (no): a vehicle
// whose driver is killed becomes a rookie (Removes_Veterancy, Gamma 2's
// Kill_Driver; it always changes owner there). PreImpactAnim.Moves= (no):
// a projectile waiting for its pre-impact animation follows it, and
// targets its cell (Follow_Pre_Impact, BulletClass::Update), so it goes
// off where the animation ended. [TechnoType] ImmuneToBerserk= (unset):
// Berserk_Immune answers a Psychedelic= warhead's test (the hit and the
// fire error) when given, else the psionic immunity's answer.
// CanBeDriven= (yes): no: Can_Be_Driven refuses a driver's reclaim
// (Gamma 2's Hijackable and Reclaim). Modelled: the Ion Cannon's damage
// counts for the firer's house (no firing unit); its splash on water
// stays with IonCannon.Blast=none; a ripple above 79 is 79; an Ion Cannon
// with IonCannon.Ripple=0 strikes at once; RequireDamage measures the
// damage at the centre (distance 0).
void Read_Warhead_Keys(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Type_Keys(TechnoTypeClass const * type, INIClass * ini);
void Ion_Cannon(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass const * firer);
bool Ion_Strike(IonBlastClass const * blast);
bool Ion_Rocks(IonBlastClass const * blast);
bool Ripple_Done(IonBlastClass const * blast);
void Forget_Blast(IonBlastClass const * blast);
bool Bridge_Absolute(WarheadTypeClass const * warhead, bool stock);
bool Affects_House(WarheadTypeClass const * warhead, HouseClass const * attacker, HouseClass const * victim);
bool Affects_Allies(WarheadTypeClass const * warhead, ObjectClass const * attacker, HouseClass const * victim);
bool Effect_Applies(WarheadTypeClass const * warhead, int damage, int armor);
bool Allow_Zero_Damage(WarheadTypeClass const * warhead);
bool Berserk_Immune(TechnoClass const * techno, bool stock);
bool Removes_Veterancy(WarheadTypeClass const * warhead);
bool Can_Be_Driven(TechnoClass const * vehicle);
void Follow_Pre_Impact(BulletClass * bullet);
void Reset_Warheads();

// Spies, plans, abductors, engineers and bounties (gamma11spy.cpp;
// Read_Spy_Keys with the techno types, Read_Country_Keys with
// Read_General). [BuildingType] SpyEffect.InfantryVeterancy= and
// .VehicleVeterancy= (no) replace Gamma 1's SpyEffect.UnitVeterancy=,
// which the series no longer reads: infiltrating the building sets
// gamemd's BarracksInfiltrated (Trainable= infantry start veteran) or
// WarFactoryInfiltrated (Trainable= vehicles that are not Naval=, and
// buildings that undeploy into one) for the spy's house; .NavalVeterancy=,
// .AircraftVeterancy= and .BuildingVeterancy= (no) note naval vehicles,
// aircraft or buildings for it (Spy_Veterancy, from Gamma 1's
// Spy_Effects, which then rechecks the tech tree and announces the theft
// as for the old key). Spied_Veteran (Gamma 6's Academy, as every
// techno is made) and Spied_Builds_Veteran (Gamma 1's veteran cameo)
// answer for those kinds, Trainable= types only. [BuildingType]
// EngineerRepairable= (Repairable=): no makes an engineer at the
// player's or an ally's building act as at full health (the grinder or
// no repair; InfantryClass::MouseOverObject), and leave it when it gets
// there (InfantryClass::UpdatePosition) (Engineer_Repairable). [Country]
// GivesBounty= (yes): no means Gamma 8's Give_Bounty pays nothing for
// the country's units and buildings (Gives_Bounty). Gamma 6's
// FactoryOwners.HaveAllPlans= is read as FactoryOwners.Permanent= in the
// series, and also holds on a captured building's upgrades;
// [BuildingType] FactoryOwners.HasAllPlans= (no): while the house has
// the building, its first owner's country counts for every type's
// FactoryOwners= (Gamma6::Factory_Owners_Met). Gamma 2's
// Abductor.ChangeOwner= spares PSIONICSIMMUNE as ImmuneToPsionics=, and
// [Weapon] Abductor.MaxHealth= (0: none) refuses a victim with more
// hitpoints. Modelled: any building with the keys grants them (not only
// factories); the noted kinds are not saved; EngineerRepairable=yes does
// not open a Repairable=no building; Abductor.MaxHealth= and
// AbductBelowPercent= must both pass, on the current hitpoints.
void Read_Spy_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Country_Keys(CCINIClass * ini);
bool Spy_Veterancy(BuildingClass const * building, HouseClass * spyHouse);
bool Spied_Builds_Veteran(HouseClass const * player, TechnoTypeClass const * type);
void Spied_Veteran(TechnoClass * techno);
bool Engineer_Repairable(TechnoTypeClass const * type);
bool Gives_Bounty(TechnoClass const * victim);
void Spies_Cleared();
void Reset_Spies();

// Type conversion (gamma11convert.cpp; Read_Convert_Keys with the techno
// types). Convert turns a vehicle, soldier or aircraft into another type
// of its own kind (never a building): its passengers must fit the new
// type and it the transport it is in, and the new type may not need a
// mind control, temporal or parasite part the object was not made with
// (false then). Health keeps its share of Strength, Ammo is cut to the
// new type's, Cloakable is the new type's and the facings take its ROT=
// and TurretROT=; the owner's counts move as Alpha 6's NextStage moves
// them. [TechnoType] Promote.VeteranType= and .EliteType= (none) convert
// on promotion (Promoted, TechnoClass::Update beside Alpha 6's; straight
// to elite only the elite key), then add Promote.VeteranExperience= or
// .EliteExperience= (0; -1 one rank) to the veterancy, not below 0; the
// new type's keys wait for its own next promotion. Convert.Deploy= (none):
// a simple deployer converts once deployed (Deploy_Converted, UnitClass::
// Deploy) and stays movable (Deployed cleared). Convert.Water= and
// Convert.Land= (none): a foot on a water or beach cell, or on another
// cell, converts (Convert_On_Cell, each frame of FootClass::Update, not
// in the air). DeployDir= (0 to 7, north 0 turning clockwise;
// [AudioVisual] DeployDir): Deploy_Dir is the facing a deployer turns
// to; Turns_To_Deploy: in the series only one with a DeployingAnim= turns
// as a jumpjet lands (migration), and Turning_To_Deploy turns one with a
// DeployingAnim= on the ground first (UnitClass::Deploy waits, the
// deploy under way). Modelled: the locomotor is kept; health as the same
// share; spotlights, attached effects and the 2.0 deploying in the air or
// on hover locomotors are not changed.
bool Convert(TechnoClass * techno, TechnoTypeClass * to);
void Read_Convert_Keys(TechnoTypeClass const * type, INIClass * ini);
void Promoted(TechnoClass * techno, int was, int now);
bool Deploy_Converted(UnitClass * unit);
void Convert_On_Cell(FootClass * foot);
bool Turns_To_Deploy(UnitClass const * unit);
int Deploy_Dir(TechnoClass const * techno, int stock);
bool Turning_To_Deploy(UnitClass * unit, int stock);
void Reset_Converts();

// Build time (gamma11build.cpp; Read_Build_Keys with the techno types).
// [TechnoType] BuildTime.Speed= (minutes for 1,000 credits; [General]
// BuildSpeed) and BuildTime.Cost= (credits; Cost=): Build_Speed answers
// TechnoTypeClass::GetBuildSpeed by gamemd's own formula (cost times
// speed times 0.9) when either is set; with BuildTime.Speed= set it is
// final (Build_Time_Final): no WallBuildSpeedCoefficient (TimeToBuild,
// the sidebar's network check). BuildTime.LowPowerPenalty=,
// BuildTime.MinLowPower=, BuildTime.MaxLowPower= and
// BuildTime.MultipleFactory= stand for the [General] keys in
// TechnoClass::TimeToBuild (Low_Power_Penalty, Min_Low_Power,
// Max_Low_Power, Multiple_Factory; floats as gamemd's). Modelled: the
// power lack is gamemd's (1 - power share) and MultipleFactory compounds
// per factory past the first as gamemd's does; the country's and the
// type's multipliers apply after the base as before.
void Read_Build_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Build_Speed(TechnoTypeClass const * type, int * speed);
bool Build_Time_Final(TechnoTypeClass const * type);
float Low_Power_Penalty(TechnoTypeClass const * type, float stock);
float Min_Low_Power(TechnoTypeClass const * type, float stock);
float Max_Low_Power(TechnoTypeClass const * type, float stock);
float Multiple_Factory(TechnoTypeClass const * type, float stock);

// [Animation] Weapon= (none) and Damage.Delay= (animation frames; 0)
// (gamma11build.cpp; Read_Anim_Type). Anim_Weapon deals an animation's
// damage as a projectile of the weapon (its Projectile=, Warhead= and
// Bright=, the animation's damage) detonated where the animation is and
// owned by no one (no house for AffectsAllies=), at once; false without
// one (the warhead's damage then). The weapon is looked up when first
// used. Delayed_Damage: with Damage.Delay= above 0 and Damage= at least
// 1, the whole Damage= (five times on a tree) is dealt on the first
// animation frame, then once every Damage.Delay= frames; nothing
// gathers between (AnimClass::Update skips gamemd's then). Modelled: the
// first application at once, every Damage.Delay= frames (1: each frame);
// the tumble's landing damage takes the weapon too.
void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini);
bool Anim_Weapon(AnimClass * anim, int damage, CoordStruct const & where);
bool Delayed_Damage(AnimClass * anim);
void Forget_Anim(AnimClass const * anim);
void Reset_Builds();

// What goes with the scenario (GameClass's clear): the noted kinds.
void Scenario_Cleared();

} // namespace Gamma11
} // namespace Library
