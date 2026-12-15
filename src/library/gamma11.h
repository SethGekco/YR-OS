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
class EBolt;
class FootClass;
class HouseClass;
class INIClass;
class IonBlastClass;
class ObjectClass;
class SuperClass;
class SuperWeaponTypeClass;
class TechnoClass;
class TeamClass;
class TechnoTypeClass;
class UnitClass;
class WarheadTypeClass;
class WaveClass;
class WeaponTypeClass;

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
// Change_Type: Convert's work whatever the series is (Delta 4's
// conversions, which need no Ares).
bool Change_Type(TechnoClass * techno, TechnoTypeClass * to);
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

// The AI's and the super weapons' keys (gamma11ai.cpp; Read_Super_Keys
// with the super weapon types, Read_AI_General with [General], Read_Fake_
// Keys with the techno types).
// - SW.AITargeting=IronCurtain (AI_Mode, asked first by Gamma 2's
//   AI_Targeting) and the Iron Curtain's new default (Default_Mode, for
//   Type=IronCurtain; 1.0p1: none): the AI never fires it on its own
//   (Gamma 2's AI_Fire passes) but team script 55 does. SW.Group= (0):
//   Super_Group.
// - Script 55 (TeamClass::Step_IronCurtainMe): Curtain_Pick looks at all
//   the house's present weapons of mode IronCurtain whose SW.Group= is the
//   script's argument; the first ready one fires (gamemd's test: ready
//   and the house's power full; at gamemd's cell, by its own index, not
//   the kind), else the team waits while any is almost charged (gamemd's
//   AIMinorSuperReadyPercent test), else the step ends.
// - Scripts 53 and 54 (Step_GatherAtEnemyBase, Step_RegroupAtBase):
//   Gather_For notes the step and its argument, Gather_Cells answers the
//   distance in cells: 53 [General] AISafeDistance plus the argument, 54
//   [General] AIFriendlyDistance= (AISafeDistance) plus it; not below 0.
// - SW.TimerVisibility= (none, owner, allies, team, enemies, all; all):
//   Timer_Visible (TacticalClass's timers) for the current player;
//   observers count as allied to everyone; allies excludes the owner,
//   team includes it, enemies is neither.
// - [AudioVisual] StealthSpeakDelay= and SubterraneanSpeakDelay= (minutes,
//   900 frames each as SpeakDelay; 0): Detection_Speaks spaces Gamma 5's
//   detection warnings; the times go with the scenario.
// - [TechnoType] FakeOf= (none): Shown_Cost, the price the selection
//   message's "worth" adds up (the health and veterancy navigation): the
//   named type's (any kind, looked up when first asked).
// Modelled: argument 0 is group 0; 53's and 54's argument in cells; the
// speak delays in game frames; the type-value navigation's sums keep
// each type's own price.
enum { Targeting_IronCurtain = 15 };
enum { Timer_None, Timer_Owner, Timer_Allies, Timer_Team, Timer_Enemies, Timer_All };
enum { Curtain_Fire, Curtain_Waits, Curtain_Fails };
void Read_Super_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
int AI_Mode(SuperWeaponTypeClass const * type);
int Default_Mode(SuperWeaponTypeClass const * type, int stock);
int Super_Group(SuperWeaponTypeClass const * type);
bool Timer_Visible(SuperClass const * super);
void Read_AI_General(CCINIClass * ini);
void Gather_For(bool own, int argument);
int Gather_Cells(int stock);
int Curtain_Pick(HouseClass * house, int group, SuperClass ** fire);
bool Detection_Speaks(int detection);
void Read_Fake_Keys(TechnoTypeClass const * type, INIClass * ini);
TechnoTypeClass * Fake_Of(TechnoTypeClass const * type);
int Shown_Cost(ObjectClass * object, HouseClass * owner);
void AI_Cleared();
void Reset_AI();

// Techno type keys (gamma11techno.cpp; Read_Techno_Keys with the techno
// types).
// - SelfHealing.CombatDelay= (frames; 0): Damaged notes when a techno
//   took damage (TechnoClass::ReceiveDamage, after ObjectClass's: above
//   0 and not unaffected, so healing never counts), Heal_Paused stops
//   Gamma 7's self-healing step (Self_Healed) that long after it.
// - InsigniaFrame.Rookie=, .Veteran=, .Elite= (-1): Insignia_Frame for
//   Gamma 1's Draw_Insignia: the frame of the type's Insignia.*= shape,
//   or of pips.shp when it names none (-1: frame 0 of a shape, gamemd's
//   14 and 15 of pips.shp, nothing for a rookie).
// - [UnitType] Passengers.BySize= (yes): no counts every passenger as
//   one seat (Passenger_Load, Passenger_Size in UnitClass's passenger
//   answers); SizeLimit= still holds.
// - [InfantryOrVehicle] ReversedAs= (none: itself): Reversed_As, the
//   type Gamma 2's reverse engineering teaches (any kind; looked up when
//   first asked); CanBeReversed= is the victim's.
// Gamma 7's [TechnoType] NoManualUnload= and Passengers.Allowed=,
// .Disallowed= are read on aircraft too and (the lists) on any techno
// type in the series: buildings' absorbing (Bio Reactor) and garrison
// answers ask them. Modelled: the delay counted from the last damage
// dealt; tunnels and bunkers do not ask the lists.
void Read_Techno_Keys(TechnoTypeClass const * type, INIClass * ini);
void Damaged(TechnoClass const * techno, int damage, bool affected);
bool Heal_Paused(TechnoClass const * techno);
void Forget_Techno(TechnoClass const * techno);
int Insignia_Frame(TechnoTypeClass const * type, int level);
int Passenger_Load(TechnoTypeClass const * type, int count, int size);
double Passenger_Size(TechnoTypeClass const * type, double size);
TechnoTypeClass * Reversed_As(TechnoTypeClass * type);
void Techno_Cleared();
void Reset_Technos();

// Weapon keys (gamma11weapons.cpp; Read_Weapon_Type from the library's
// weapon reader, Read_Weapons_General with [General]).
// - [Weapon] Bolt.ParticleSystem= ([CombatDamage] DefaultSparkSystem;
//   none for no sparks): Bolt_Weapon (TechnoClass::CreateEBolt, Gamma 2's
//   prism) notes the weapon of the bolt being made, Bolt_Sparks
//   (EBolt::Fire) makes its system at the far end instead of gamemd's,
//   true when it did (or made none). Modelled: per bolt.
// - [Weapon] Wave.Color= and Wave.Intensity= (three integers, a sign and
//   an h for hexadecimal allowed; the colour by the wave's type gamemd's,
//   the lasers 64,0,96 and the ripples 0,0,0, the house's with
//   Wave.IsHouseColor=yes; the intensity 0,0,0 when not given): Wave_Shade
//   (Gamma 1's Drawing_Wave) sets the wave being drawn, false for gamemd's
//   shading (its sonic 0,256,256 and magnetic 128,0,1024 intensities)
//   without either key; Shade_Pixel (Gamma 1's Tint_Ripple and Tint_Laser)
//   makes each channel c + colour * x / 256 + c * intensity * x / 65536,
//   cut to 0..255, x the ripple's raise or the laser's strength (0..255).
// - [Projectile] RetargetSelf= (yes, Gamma 6's Read_Split_Keys): with it
//   Split_Candidate answers Gamma 6's Splits retargeting: what the
//   AirburstWeapon's warhead can affect (a Verses above 0%, an ally or
//   the firer's own only with AffectsAllies=yes), in the air only with
//   that weapon's projectile AA=yes, the firer only with RetargetSelf=.
// - [CombatDamage] TiberiumExplosiveAnim= (none): Tiberium_Anim (Gamma
//   5's Tiberium_Explodes) plays it where a unit carrying ore explodes,
//   with TiberiumExplosive=yes and no harvester truce, with or without
//   TiberiumExplosiveWarhead=.
// Modelled: the retargeting pool; the shading arithmetic in integers.
void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini);
void Read_Weapons_General(CCINIClass * ini);
void Bolt_Weapon(EBolt const * bolt, WeaponTypeClass const * weapon);
bool Bolt_Sparks(EBolt const * bolt, CoordStruct const & at);
bool Wave_Shade(WaveClass const * wave, WeaponTypeClass const * weapon, ColorStruct const * house);
void Shade_Pixel(int amount, int & red, int & green, int & blue);
bool Split_Candidate(BulletClass const * bullet, WeaponTypeClass const * weapon, TechnoClass const * techno,
	bool retargetSelf);
bool Tiberium_Anim(UnitClass * unit);
void Reset_Weapons();

// Unit rules (gamma11units.cpp; Read_Units_General with [General]).
// - [CombatDamage] EMPAIRecoverMission= (Hunt; a name gamemd does not
//   know: none): Emp_Recovered (TechnoClass::Update as the EMP runs out,
//   Gamma 1's Wake) gives it to a foot of a house no human controls; a
//   harvester (Harvester= or Weeder=) goes back to Harvest (modelled).
// - Magnet_Held (Gamma 2's Emp_Destroys): a foot a magnetron holds or has
//   let go is not in the air for EMP.Threshold=inair.
// - A Carryall's cargo (Type 2): Cargo_Picked (the pickup in
//   AircraftClass's Carryall mission) notes its team, Cargo_Released
//   (Drop_Off_Cargo once it is down) gives it Guard and puts it back in
//   that team when the team is still there and it is in none; a cargo
//   that cannot be put down goes back aboard (gamemd's own).
// - -AFFINITY:N (Start_Up): the processors the game runs on, one bit
//   each, 1 (the first) when not given, 0 leaves them
//   (Platform::Set_Process_Affinity); Affinity_Mask reads it.
void Read_Units_General(CCINIClass * ini);
void Emp_Recovered(FootClass * foot);
bool Magnet_Held(TechnoClass const * techno);
void Cargo_Picked(FootClass * cargo);
void Cargo_Released(FootClass * cargo);
unsigned Affinity_Mask(int argc, char const * const * argv);
void Start_Up(int argc, char const * const * argv);
void Units_Cleared();
void Reset_Units();

// What goes with the scenario (GameClass's clear): the noted kinds.
void Scenario_Cleared();

} // namespace Gamma11
} // namespace Library
