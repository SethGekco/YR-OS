#pragma once
// Not game functions: library Gamma 7, Ares 0.9 (2015-02-14), 0.A
// (2016-01-01) and 0.B (2016-03-29), series A7, from the releases'
// documentation each diffed against the one before (docs/LIBRARIES.md,
// "Gamma 7"). Gamma 7 carries Gamma 6 to 1: `Gamma6::In_Series()` and the
// earlier ones hold for it, and what 0.9 to 0.B changed asks for the
// series here.

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AircraftClass;
class AnimTypeClass;
class BuildingTypeClass;
class CCINIClass;
class HouseClass;
class INIClass;
class ObjectClass;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class WarheadTypeClass;
class WeaponTypeClass;

namespace Library {
namespace Gamma7 {

// Whether the series chosen is Gamma 7 or a later one.
bool In_Series();

// The keys of every Gamma 7 feature: a techno type's
// (Library::Read_Techno_Type), a warhead's (Read_Warhead_Type), the
// General ones (Read_General).
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini);
void Read_General(CCINIClass * ini);

// Forgets every key read and everything kept for the game.
void Reset();

// Manual control (0.A, 0.B; gamma7manual.cpp): [TechnoType]
// NoManualFire=, NoManualEnter=, [VehicleType] NoManualUnload=,
// [InfantryType] NoSelfGuardArea=, [BuildingType] MassSelectable=.
// Manual_Object_Action and Manual_Cell_Action (DisplayClass::DecideAction
// for the cursor and OrderSelection for the order, in place of the
// selected object's MouseOverObject and MouseOverCell): a NoManualFire
// object's Attack, AreaAttack and IvanBomb become no action (auto
// targeting and retaliation stay); a NoManualUnload transport's Deploy
// and NoDeploy over itself (a vehicle with passengers that deploys into
// nothing) become Select; Enter and NoEnter over a NoManualEnter object
// become Select, as over no transport (scripts and the AI still load
// it). No_Self_Guard_Area (InfantryClass::MouseOverObject over itself): a
// healer with the key gets the answer it had before the healer's
// GuardArea, so a deploy cursor can show. Mass_Selectable (the band
// selection, TacticalClass): the key when given, else gamemd's answer (a
// 1x1 building that undeploys). Modelled: no action for a hidden attack,
// IvanBomb counted as attacking.
void Read_Manual_Keys(TechnoTypeClass const * type, INIClass * ini);
int Manual_Object_Action(ObjectClass * doer, ObjectClass * object);
int Manual_Cell_Action(ObjectClass * doer, CellStruct const * cell, bool checkFog);
bool No_Self_Guard_Area(ObjectClass const * soldier);
bool Mass_Selectable(BuildingTypeClass const * type, bool fallback);
void Reset_Manual();

// Small tags (0.9, 0.A; gamma7tags.cpp).
// - [Warhead] KillDriver.Owner= (civilian, special, neutral; default
//   special; Gamma2::Kill_Driver): Driver_Owner gives the house a
//   driverless vehicle goes to (Gamma1::Delivery_Owner's houses; the
//   Special house when the one named is missing). Driver_Owner_Kind: 1
//   neutral, 2 special, 3 civilian.
// - [General] Message.SilosNeeded= (CSF label; Gamma5::Silos_Needed):
//   printed with the EVA warning; a blank value leaves it (the
//   documentation: it cannot be unset).
// - [BuildingType] LostEvaEvent= (default EVA_TechBuildingLost),
//   Message.Capture=, Message.Lost= (BuildingClass's capture speech, so a
//   NeedsEngineer= building's): Lost_Eva for the speech; Tech_Messages
//   prints Message.Lost= to the player who lost it, Message.Capture= to
//   the one who took it.
// - [VehicleType], [AircraftType] Passengers.Allowed=,
//   Passengers.Disallowed= (UnitClass's and AircraftClass's loading and
//   QueryCanEnter answers, so the enter cursor too): Passenger_Allowed.
//   A non-empty Allowed= lets only those in (a BuildingType's name in it
//   keeps everyone out).
// - uimd.ini's [UISettings] QuickExit= (Select_Game's quit question):
//   Quick_Exit, uimd.ini read once.
// Modelled: messages in the player's colour for the message delay; the
// names compared as written, case-blind (a name of no type counts as an
// entry).
void Read_Tag_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Tag_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Tag_General(CCINIClass * ini);
int Driver_Owner_Kind(WarheadTypeClass const * warhead);
HouseClass * Driver_Owner(WarheadTypeClass const * warhead, HouseClass * special);
void Silos_Message();
char const * Silos_Label();
char const * Lost_Eva(BuildingTypeClass const * type, char const * fallback);
char const * Tech_Label(BuildingTypeClass const * type, bool captured);
void Tech_Messages(BuildingTypeClass const * type, HouseClass * loser, HouseClass * taker);
bool Passenger_Allowed(TechnoTypeClass const * transport, TechnoClass const * passenger);
void Read_UI_Settings(INIClass * ui);
bool Quick_Exit();
void Reset_Tags();

// Unit tags (0.A, 0.B; gamma7units.cpp).
// - [TechnoType] ProtectedDriver.MinHealth= (Gamma2::Kill_Driver):
//   Driver_Min_Health, the health share at or below which the driver may
//   be killed (default 0 for ProtectedDriver=yes, else 1); with
//   KillDriver.KillBelowPercent= the lower of the two holds.
// - [Warhead] DeathWeapon.Suppress= (types), .SuppressVehicles=,
//   .SuppressInfantry=: Set_Killing_Warhead around the death weapon of
//   TechnoClass::ReceiveDamage (the killing blow); Death_Weapon_Suppressed
//   at FireDeathWeapon's top (nothing fires).
// - [TechnoType] SelfHealing.Rate= (minutes; ShouldSelfHealOneStep's
//   interval: Self_Heal_Rate), SelfHealing.Max=, .RookieMax=,
//   .VeteranMax=, .EliteMax= (share of Strength), SelfHealing.Amount=,
//   .RookieAmount=, .VeteranAmount=, .EliteAmount= (hit points, 0 at the
//   least): Self_Healed, the health after a step (TechnoClass::Update).
// Modelled: a base key sets the three ranks, a rank's key read after it
// (the documentation: the base overrides, the ranks default to it); the
// cap chopped to whole hit points, no more than Strength; the step stops
// at the cap; vehicles are UnitClass objects.
void Read_Unit_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Unit_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
double Driver_Min_Health(TechnoTypeClass const * type, bool shielded);
void Set_Killing_Warhead(WarheadTypeClass const * warhead);
bool Death_Weapon_Suppressed(TechnoClass const * techno);
double Self_Heal_Rate(TechnoClass const * techno, double fallback);
int Self_Healed(TechnoClass const * techno, int fallback);
void Reset_Units();

// Ammunition (0.B; gamma7ammo.cpp), neither for aircraft.
// - [Weapon] Ammo= (rounds to fire, default 1; 0 uses none and leaves the
//   reload timer): Out_Of_Ammo in TechnoClass::GetFireError, Use_Ammo in
//   place of TechnoClass::Fire's DecreaseAmmo, No_Ammo_Used before
//   UnitClass::Fire's reload timer and Gamma 1's reload.
// - [TechnoType] ReloadAmount= (default 1, negative allowed),
//   EmptyReloadAmount= (at no ammunition; default ReloadAmount=, 0 or
//   less: no reload): Reloaded, the rounds after TechnoClass::Reload's
//   step.
// Modelled: the rounds held from 0 to the type's Ammo=; a negative Ammo=
// read as 0.
void Read_Ammo_Weapon(WeaponTypeClass const * weapon, INIClass * ini);
void Read_Reload_Keys(TechnoTypeClass const * type, INIClass * ini);
int Weapon_Rounds(WeaponTypeClass const * weapon);
bool Out_Of_Ammo(TechnoClass const * techno, WeaponTypeClass const * weapon);
void Use_Ammo(TechnoClass * techno, WeaponTypeClass const * weapon);
bool No_Ammo_Used(WeaponTypeClass const * weapon);
int Reloaded(TechnoClass const * techno, int fallback);
void Reset_Ammo();

// Damaging airborne units (0.B; gamma7damage.cpp): [Warhead]
// DamageAirThreshold= (leptons, default 0), [General]
// DamageAirConsiderBridges= (default no). Damages_Air (MapClass::
// DamageArea's aircraft test): the blast's height above the cell's ground
// more than the threshold; with the General key, on a bridge (a blast
// above half a bridge height there, as the bridge's own test) the height
// is counted from the deck.
void Read_Air_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Air_General(CCINIClass * ini);
bool Damages_Air(WarheadTypeClass const * warhead, int height, bool onBridge, int bridgeHeight);
void Reset_Air();

// Crushing (0.A; gamma7crush.cpp).
// - [TechnoType] CrushDamage=, CrushDamage.Rookie=, .Veteran=, .Elite=
//   (hit points, default 0), CrushDamage.Warhead= (default [General]
//   C4Warhead): the crushed object's damage to its crusher, by the crushed
//   object's rank. UnitClass::TryCrushCell notes each crush (Note_Crush)
//   and deals them as it ends (Crush_Hurt), the crusher still alive.
// - [TechnoType] OmniCrusher.Aggressive= (default yes): no, an
//   OmniCrusher= unit does not drive at its target to crush it
//   (Omni_Aggressive in UnitClass::ApproachTarget).
// Modelled: the damage with the crushed object's house as the source and
// no attacker, armour counted; the base key resets the ranks, a rank's
// key read after it (the documentation's note).
void Read_Crush_Keys(TechnoTypeClass const * type, INIClass * ini);
int Crush_Damage(TechnoClass const * crushed);
void Note_Crush(ObjectClass * crushed);
void Crush_Hurt(TechnoClass * crusher);
bool Omni_Aggressive(UnitClass const * unit);
void Reset_Crush();

// Custom missiles' weapons (0.A; gamma7missile.cpp): [AircraftType]
// Missile.Weapon=, Missile.EliteWeapon= (an elite missile does not fall
// back to Missile.Weapon=). RocketLocomotionClass::Explode asks
// Missile_Weapon_Explode first: the weapon's projectile, damage, warhead
// and Bright detonate at the nose at once (as a death weapon), in place of
// the damage, warhead, explosion and flash of the missile's keys.
// Modelled: the missile itself the bullet's target and owner.
void Read_Missile_Keys(TechnoTypeClass const * type, INIClass * ini);
WeaponTypeClass * Missile_Weapon(TechnoTypeClass const * type, bool elite);
bool Missile_Weapon_Explode(AircraftClass * missile, CoordStruct const & where, bool elite);
void Reset_Missiles();

// EMP sparkles (0.A; gamma7emp.cpp): [TechnoType] EMP.Sparkles= (default
// [General] EMPulseSparkles, none for no animation), [Warhead]
// EMP.Sparkles= (over the type's, for an object not sparkling yet). Gamma
// 1's Paralyse (Gamma1::Apply_EMP) plays Emp_Sparkle over a vehicle,
// soldier or structure as the effect starts, looping; Wake ends the loop
// (Emp_Sparkle_End), the animation finishing its round.
// Modelled: Gamma 1's start of 0 to 25 frames late; 255 rounds at the
// most (an animation's loop count).
void Read_Emp_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Emp_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
AnimTypeClass * Emp_Sparkles_Type(TechnoClass const * techno, WarheadTypeClass const * warhead);
void Emp_Sparkle(TechnoClass * techno, WarheadTypeClass const * warhead);
void Emp_Sparkle_End(TechnoClass const * techno);
void Reset_Emp();

// [Side] LoadingTheme= (0.A; gamma7theme.cpp): read with Gamma 6's
// [Country] LoadingTheme= (Read_Side_Themes); Side_Theme gives Gamma 6's
// Loading_Theme the theme of a country without its own, by its side
// (none when the side has no key: gamemd's LOADING).
void Read_Side_Themes(CCINIClass * ini);
char const * Side_Theme(int country);
void Reset_Side_Themes();

// Disk lasers (0.A; gamma7disk.cpp): [AudioVisual] DiskLaserAnimEnabled=
// (default no). Disk_Laser_Struck, after DiskLaserClass's strike: the
// warhead's AnimList animation by the damage with the key, and the
// weapon's Bright= flash always (Ares respects it unasked).
// Modelled: the animation and flash as a rocket's explosion makes them.
void Read_Disk_General(CCINIClass * ini);
bool Disk_Anims();
void Disk_Laser_Struck(WeaponTypeClass const * weapon, int damage, CoordStruct const & where);
void Reset_Disk();

// Holding fire (0.A; gamma7passive.cpp): [TechnoType]
// CanPassiveAquire.Guard=, CanPassiveAquire.Cloak= (default yes; not for
// buildings). Holds_Fire (TechnoClass::CanPassiveAcquireTargets, after
// CanPassiveAquire=): a human player's unit in Guard (not Area_Guard)
// picks no target of its own with Guard=no, or with Cloak=no while
// cloakable (the type's Cloakable=, a crate's cloak or a rank's CLOAK; not
// a cloak generator's).
void Read_Passive_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Holds_Fire(TechnoClass const * techno);
void Reset_Passive();

// Assaulter.Level= (0.A; gamma7assault.cpp; default 0): May_Assault in
// BuildingClass::CanBeOccupiedBy's assaulter test, an Assaulter= soldier
// clearing only a building of its level or lower, never one below 0.
void Read_Assault_Keys(TechnoTypeClass const * type, INIClass * ini);
bool May_Assault(TechnoTypeClass const * building, TechnoTypeClass const * soldier);
void Reset_Assault();

} // namespace Gamma7
} // namespace Library
