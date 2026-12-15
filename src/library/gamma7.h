#pragma once
// Not game functions: library Gamma 7, Ares 0.9 (2015-02-14), 0.A
// (2016-01-01) and 0.B (2016-03-29), series A7, from the releases'
// documentation each diffed against the one before (docs/LIBRARIES.md,
// "Gamma 7"). Gamma 7 carries Gamma 6 to 1: `Gamma6::In_Series()` and the
// earlier ones hold for it, and what 0.9 to 0.B changed asks for the
// series here.

#include "core/basicstructures.h"
#include "runtime/structures.h"

#include <vector>

class AbstractClass;
class AudioIDXData;
struct AudioIDXEntry;
struct AudioSampleData;
class FileClass;
class AircraftClass;
class AircraftTypeClass;
class BuildingClass;
class BulletClass;
class BulletTypeClass;
class AnimClass;
class AnimTypeClass;
class BuildingTypeClass;
class CCINIClass;
class HouseClass;
class HouseTypeClass;
class InfantryClass;
class INIClass;
class ObjectClass;
class SuperClass;
class Surface;
class SuperWeaponTypeClass;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class UnitTypeClass;
class WarheadTypeClass;
class WaveClass;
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

// Fixes and changes to the game's logic (0.9, 0.A; gamma7fixes.cpp).
// - Occupant_Trains (TechnoClass's kill score, a garrison's firing
//   occupant): only a Trainable= one gains experience (gamemd trained any).
// - Note_Hijacker (Gamma2::Hijacked) and Hijacker_Returns (UnitClass::
//   ReceiveDamage, after the survivor's health): a hijacker leaving its
//   destroyed vehicle has 1 to half the health it went in with, and its
//   rank.
// Modelled: at least 1 hit point; noted by the vehicle's UniqueID.
// - Keep_Initial_Owner (BuildingClass's undeploy, UnitClass::TryToDeploy,
//   as the new object is made): it takes the old one's first owner
//   (InitialOwner, which FactoryOwners= asks for) (0.9).
// - Threat_Cell_Skipped (HouseClass::AdjustThreatPosed; FIX
//   HouseThreatPosedBound in builds with the fixes): a cell of the 3x3
//   block outside the threat grid is left alone (0.9, Type 1).
// - Hidden_Target (HouseClass::Fire_PsyDom and Fire_GenMutator, counting
//   what a cell would catch): a cloaked techno or a fully faded building
//   counts for nothing, as Gamma 1 passes them over for the lightning
//   storm and the nuke (0.9, Type 1).
// - Temporal_Lent (TechnoClass::GetFireError, in an open-topped
//   transport): ILLEGAL for a Temporal= weapon whose device is lent to a
//   Gunner= vehicle (BulletClass::Detonate would use the missing device)
//   (0.9, Type 2).
// - Glancing (Gamma2::Abduct, Gamma2::Kill_Driver, Gamma1::Pass_Through):
//   Abductor=, KillDriver= and the urban combat occupant damage only on a
//   direct hit (0.9): the projectile's target, burst within half a cell
//   (128 leptons, across the ground) of it, a building on one of its
//   cells. Without a projectile, none. Modelled: the projectile's
//   Location as the point; the other warhead effects already take the
//   detonation point (BulletClass::Detonate's coordinates).
// - Support_Extra (Gamma2's support beam): a supporter that others feed
//   (links behind it) draws its beam thicker by the negated
//   PrismForwarding.Intensity= when that is negative, as the supported
//   firing beam (0.9); `extra` is what Gamma 2 adds otherwise. The
//   "PrismSupportModifier related bug" the same release names is not
//   described: nothing changed for it.
bool Occupant_Trains(InfantryClass const * occupant);
int Support_Extra(int intensity, int chains, int extra);
bool Glancing(BulletClass const * bullet, ObjectClass const * object);
bool Temporal_Lent(TechnoClass const * techno, WeaponTypeClass const * weapon);
bool Threat_Cell_Skipped(int at, int total);
bool Hidden_Target(ObjectClass const * object);
void Keep_Initial_Owner(TechnoClass const * from, TechnoClass * to);
void Note_Hijacker(InfantryClass const * thief, TechnoClass const * vehicle);
void Hijacker_Returns(TechnoClass const * vehicle, InfantryClass * survivor);
void Reset_Fixes();

// Aircraft reloading (0.B; gamma7reload.cpp): [AircraftType] ReloadRate=
// (minutes; default [General] ReloadRate). At a UnitReload= building
// (BuildingClass::Mission_Repair) each aircraft has its own timer:
// Craft_Due before its reload or repair request (a new arrival waits a
// whole interval), Craft_Left as it is sent on, Airfield_Delay for the
// mission's next pass (the nearest due aircraft).
// Modelled: with its rounds full, its repair steps each [General]
// ReloadRate; an aircraft unseen for an interval and 60 frames starts
// over.
void Read_Reload_Rate(TechnoTypeClass const * type, INIClass * ini);
bool Craft_Due(BuildingClass const * airfield, TechnoClass const * craft);
void Craft_Left(TechnoClass const * craft);
int Airfield_Delay(BuildingClass const * airfield, int fallback);
void Reset_Reload();

// Initial payload (0.A; gamma7payload.cpp): [TechnoType]
// InitialPayload.Types= (infantry and vehicle types; no type with a
// payload of its own), InitialPayload.Nums= (the last repeats; 1 each by
// default); not for infantry. Fill_Payload (FootClass::Unlimbo,
// BuildingClass::Unlimbo; the first time only): a CanBeOccupied= building
// is garrisoned up to MaxNumberOccupants, an InfantryAbsorb= one absorbs
// and a vehicle or aircraft carries up to Passengers (buildings: infantry
// only). Payload_Plan: the types it gets, in order.
// Modelled: on the first placement (factory or map); counted, not sized
// (Size/SizeLimit are the modder's); no boarding sounds.
void Read_Payload_Keys(TechnoTypeClass const * type, INIClass * ini);
std::vector<TechnoTypeClass *> Payload_Plan(TechnoClass const * techno);
void Fill_Payload(TechnoClass * techno);
void Reset_Payload();

// Saboteurs (0.A; gamma7saboteur.cpp): [InfantryType] Saboteur= (with
// Infiltrate=yes), [BuildingType] ImmuneToSaboteurs= (default yes for
// CanC4=no, and for TechLevel=-1 CanBeOccupied=yes). Infiltrator_Target
// (InfantryClass's mouse action and SetTarget, in place of "not an agent
// and Capturable"): a saboteur's target is an enemy building it may
// sabotage. Sabotage (InfantryClass's entry, where an infiltrator that is
// neither engineer nor agent came out): the building gets a C4 charge and
// the saboteur is gone.
// Modelled: the [CombatDamage] C4Delay fuse and flash of a C4 charge (a
// running fuse kept; none while sold or iron-curtained); no kill credit
// (the saboteur is gone); no temporary cloak (not in Ares either).
void Read_Saboteur_Keys(TechnoTypeClass const * type, INIClass * ini);
bool May_Sabotage(InfantryClass const * soldier, BuildingClass const * building);
bool Infiltrator_Target(InfantryClass const * soldier, BuildingClass const * building);
bool Sabotage(InfantryClass * soldier, BuildingClass * building);
void Reset_Saboteurs();

// Fakes and enemy names (0.B; gamma7names.cpp): [BuildingType] Fake=,
// EnemyUIName= (a CSF label). Note_Infiltrated (BuildingClass::Infiltrate,
// after Gamma 4's refusal): the infiltrating house, by the building's
// UniqueID. Shown_Name (DisplayClass's tooltip): an EnemyUIName= building's
// name for a player neither observer, allied nor its infiltrator.
// Extra_Label (TechnoClass::DrawExtraInfo, for whoever it draws: allies and
// DisplayProductionTo): TXT_FAKE over a selected Fake=yes building, in
// place of the power and primary labels (null: those).
void Read_Name_Keys(TechnoTypeClass const * type, INIClass * ini);
void Note_Infiltrated(BuildingClass const * building, HouseClass const * spyHouse);
bool Was_Infiltrated(BuildingClass const * building, HouseClass const * house);
WideChar const * Shown_Name(TechnoClass const * techno, WideChar const * name);
WideChar const * Extra_Label(TechnoClass const * techno);
void Reset_Names();

// Cash production (0.9, 0.B; gamma7cash.cpp). Cash_Update
// (BuildingClass::Update, for gamemd's "timer at 1" test; outside the
// series that test): the building's type and each upgrade pay
// ProduceCashAmount= each ProduceCashDelay= on their own timers (started
// as the type shows up, with or without a startup; the full delay,
// restarted whenever it runs out). Cash_Captured (BuildingClass's capture,
// for gamemd's "taken from a neutral house with a startup" test): each
// one's ProduceCashStartup= to a capturer that is not neutral (a negative
// one takes what there is), the timers started over. [BuildingType]
// ProduceCashDisplay= (the main type's) and [AudioVisual]
// DisplayCreditsDelay= (0.02): Draw_Cash_Texts (the map's overlays) draws
// what was made since the last text, "+N" green or "-N" red, rising.
// Modelled: no startup when placed; texts at the building's centre where
// the player's map is revealed, 45 frames, a pixel up each third.
void Read_Cash_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Cash_General(CCINIClass * ini);
bool Cash_Update(BuildingClass * building);
bool Cash_Captured(BuildingClass * building, HouseClass * house);
void Draw_Cash_Texts(Surface * surface);
int Cash_Texts();
// A rising "+N"/"-N" text at a place (Gamma 8's bounty), as the cash's.
void Add_Cash_Text(int x, int y, int z, int amount);
// The same for Delta 3's TransactMoney.Display= (without Gamma 7), moved
// by an offset in pixels.
void Add_Shown_Text(int x, int y, int z, int amount, int offsetX, int offsetY);
// The same, added to a text at that place and offset still rising (Delta
// 3's Grinding.DisplayRefund=), or begun less than `window` frames ago
// when one is given (Delta 4's DisplayIncome=).
void Merge_Shown_Text(int x, int y, int z, int amount, int offsetX, int offsetY, int window = -1);
// A rising number without a sign in a colour of its own (Delta 3's Display
// Damage Numbers).
void Add_Number_Text(int x, int y, int z, int amount, int red, int green, int blue);
// The newest text's amount and colour (0 for a "+N"/"-N" text) (tests).
bool Last_Shown_Text(int * amount, unsigned * color);
void Reset_Cash();

// Spy effects (0.B; gamma7spy.cpp), with SpyEffect.Custom=yes
// (Gamma1::Spy_Effects): SpyEffect.SuperWeapon= (Spy_Super: granted as
// the map actions grant one, a one-time one charged or with
// SpyEffect.SuperWeaponPermanent=yes a permanent one uncharged and never
// held), SpyEffect.StolenTechIndex= as a list (Stolen_Techs). Spied_Mask
// (BuildingClass::DrawInfoTipAndSpiedSelection, for DisplayProductionTo):
// an observer sees every building's. Money_Label (Extra_Label): a
// Storage= building without Power= shows its owner's money
// (TXT_MONEY_FORMAT_1).
void Read_Spy_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Stolen_Techs(BuildingTypeClass const * type, std::vector<int> & indexes);
int Spy_Super_Index(BuildingTypeClass const * type);
bool Spy_Super(BuildingClass const * building, HouseClass * spyHouse);
unsigned Spied_Mask(BuildingClass const * building, HouseClass const * player);
WideChar const * Money_Label(BuildingClass const * building);
void Reset_Spy();

// Alternate prerequisites (0.B; gamma7prereq.cpp): [General]
// Prerequisite<X>Alternate= (X a generic group, POWER .. PROC or a
// [GenericPrerequisites] one; PrerequisiteProcAlternate= a list too):
// an active infantry, vehicle or aircraft of a listed type meets group X
// (Alternate_Met, in Gamma 1's group check; building types are not
// taken). With any given, Gamma 1's check answers every Prerequisite=
// list (Has_Alternates).
void Read_Alternates(CCINIClass * ini);
bool Has_Alternates();
bool Alternate_Met(HouseClass const * house, char const * group);
void Reset_Alternates();

// Super weapons granted and withheld (0.9; gamma7supers.cpp):
// [BuildingType] SuperWeapons= (a list besides SuperWeapon= and
// SuperWeapon2=; Read_Super_Buildings, with [TechnoType] InhibitorRange=,
// default Sight=); [SuperWeapon] SW.RequiredHouses= (countries; default
// all), SW.ForbiddenHouses=, SW.AuxBuildings= (one of them working),
// SW.NegBuildings= (none of them working), SW.Inhibitors=,
// SW.AnyInhibitor= (Read_Super_Keys, from Library::Read_Super_Weapon_Type).
// - Super_Given (HouseClass::AISupers, UpdateSuperWeaponsUnavailable,
//   after gamemd's own scan of the house's buildings): the weapon is the
//   house's when one of its buildings grants it (SuperWeapon=,
//   SuperWeapon2=, an upgrade's when the weapon's AuxBuilding= works too,
//   or the list) and Super_Allowed (the country, auxiliary and negative
//   buildings); powered when one of those buildings has power. An upgrade
//   no longer stands in for an AuxBuilding= (Upgrade_Aux_Counts, in
//   Gamma 1's test).
// - Detected_Super (BuildingClass::Place's EVA): SuperWeapon= when the
//   owner may have it, else the first listed one it may have, else none.
// - Anim_Super (the building's charge animations): SuperWeapon=, or
//   without it the first listed one the owner may have that no auxiliary
//   or negative building decides.
// - Listed_Super (Gamma 6's launch sites too); Inhibited (Gamma 6's range
//   check, NoCursor): an enemy (not allied) techno of a listed type
//   (SW.AnyInhibitor=: any) within its InhibitorRange= cells of the
//   target cell, a building only when powered or overpowered and with its
//   NeedsEngineer= engineer.
// Modelled: buildings counted working as gamemd's AuxBuilding test counts
// them (ActiveBuildingTypes); the cell under the inhibitor's centre;
// SuperWeapon= and SuperWeapon2= keep their own special cases (the AI's
// building choices, the sidebar, spies, EMP immunity).
void Read_Super_Buildings(TechnoTypeClass const * type, INIClass * ini);
void Read_Super_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
bool Listed_Super(BuildingTypeClass const * type, int index);
bool Super_Allowed(HouseClass const * house, int index);
bool Super_Given(HouseClass const * house, int index, bool given, bool * powered);
bool Upgrade_Aux_Counts();
int Detected_Super(BuildingClass const * building, int index);
int Anim_Super(BuildingClass const * building);
int Inhibitor_Range(TechnoTypeClass const * type);
bool Inhibited(SuperWeaponTypeClass const * type, HouseClass const * firer, CellStruct const & cell);
// Whether `kind` inhibits the weapon (SW.Inhibitors= lists it, or
// SW.AnyInhibitor=yes; Delta 4's range circles).
bool Inhibits(SuperWeaponTypeClass const * type, TechnoTypeClass const * kind);
void Reset_Supers();

// The AI's super weapon targeting (0.9; gamma7superai.cpp): [SuperWeapon]
// SW.AIRequiresTarget= (none, land, water, empty, infantry, units,
// buildings, all), SW.AIRequiresHouse= (owner, allies, team, enemies,
// others, all) and the modes SW.AITargeting=MultiMissile, HunterSeeker
// and EnemyBase (Read_AI_Keys; AI_Mode answers Gamma 2's AI_Targeting
// first; a hunter seeker's default mode is HunterSeeker). The AI keys
// default by the mode (Nuke, LightningStorm, Offensive, Stealth: infantry,
// units, buildings of enemies (a sonar pulse: water); PsychicDominator:
// infantry, units of all; GeneticMutator: infantry of all; MultiMissile:
// buildings, of enemies (modelled: the table's "none" as never the
// firer's side); the rest none). They filter, for the AI and for
// SW.AutoFire= weapons:
// - AI_Holds (Gamma 2's AI_Fire): Nuke, LightningStorm, PsychicDominator,
//   Offensive, MultiMissile, HunterSeeker and EnemyBase wait for a
//   favourite enemy.
// - AI_Begin and AI_End (around Gamma 2's AI_Fire) note the weapon;
//   AI_Skips (HouseClass::PickIonCannonTarget, Fire_PsyDom,
//   Fire_GenMutator, Gamma 2's Stealth, MultiMissile) passes over a
//   candidate the AI keys refuse or the ranges, designators and
//   inhibitors (Gamma 6's Out_Of_Range; not when map action 35 set a
//   preferred target type); AI_Refuses (HouseClass::Fire_SW) refuses the
//   noted weapon's cell so, the preferred cells of map actions 135 and
//   140 excepted.
// - AI_Cell (Gamma 2's AI_Target): HunterSeeker at no target,
//   EnemyBase at the favourite enemy's base centre, MultiMissile at the
//   preferred target cell, else the candidate with the most threat in
//   the firer's estimates over the 3x3 regions around it (a cloaked one:
//   0 to 100 at random).
// - Targets_Named: SW.RequiresTarget= and SW.AffectsTarget= take `none`
//   (no restriction).
// Modelled: Stealth's first cloaked candidate, as before.
enum { Targeting_MultiMissile = 12, Targeting_HunterSeeker = 13, Targeting_EnemyBase = 14 };
int Targets_Named();
void Read_AI_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
int AI_Mode(SuperWeaponTypeClass const * type);
int AI_Requires_Target(SuperWeaponTypeClass const * type, int fallback);
int AI_Requires_House(SuperWeaponTypeClass const * type, int fallback);
bool AI_Holds(HouseClass const * house, SuperClass const * super);
void AI_Begin(HouseClass const * house, SuperClass const * super);
void AI_End();
bool AI_Skips(HouseClass const * house, ObjectClass const * object, CellStruct const * cell);
int AI_Cell(HouseClass const * house, SuperClass const * super, CellStruct & cell);
bool AI_Refuses(HouseClass const * house, int index, CellStruct const & cell);
void Reset_AI();

// The super weapon kinds (0.9; gamma7kinds.cpp):
// - Type=HunterSeeker: SW.MaxCount= (Read_Hunter_Count; Hunter_Count: 1,
//   negative every one) of the house's launch sites, each drawn among
//   those left by the scenario's generator, launch one hunter each (Gamma
//   6's Launch_Hunter_Seeker; modelled: which sites when more qualify).
// - Type=PsychicReveal with a negative SW.Range= (Whole_Map_Reveal; the
//   page names -1, read as any negative as the sonar's) reveals the whole
//   map and is fired from its cameo (Reveal_Action, after the keys: Action
//   0, the earlier one back when a later read narrows it); Gamma 2's
//   Psychic_Reveal takes the cameo's cell (0, 0).
// - Type=SonarPulse: water is SW.RequiresTarget='s default (Sonar_Water_Only:
//   Gamma 1's Cannot_Aim keeps it only without the key; Gamma 2's
//   Cannot_Fire_At asks the key).
void Read_Hunter_Count(SuperWeaponTypeClass const * type, INIClass * ini);
int Hunter_Count(SuperWeaponTypeClass const * type);
bool Whole_Map_Reveal(SuperWeaponTypeClass const * type);
void Reveal_Action(SuperWeaponTypeClass * type);
bool Sonar_Water_Only(SuperWeaponTypeClass const * type);
void Reset_Kinds();

// Secret Labs (0.9; gamma7labs.cpp): a lab's boon is drawn only for a
// MultiplayPassive=no owner (Lab_Draws: Gamma 1's New_Secret_Lab and
// Assign_Secret_Labs), the first such owner's capture once
// (Lab_Redraws: Gamma 1's Captured_Secret_Lab, `again` its
// SecretLab.GenerateOnCapture=: every such owner's). Modelled: a lab whose
// draw found nothing open draws again at the next such capture.
bool Lab_Draws(BuildingClass const * lab);
bool Lab_Redraws(BuildingClass const * lab, bool again);

// More facings (0.9; gamma7facings.cpp). A count past 8 is taken as the
// largest power of two not above it (the page: powers of two from 8;
// modelled for the others), the facing as the nearest of them an eighth
// turn on, as gamemd's eight.
// - [VehicleType] Facings= (the art section, gamemd's own key, which
//   gamemd draws only at 8): Shape_Facing (UnitClass::DrawAsSHP, not
//   disguised) the body's facing; Shape_Facings (8 otherwise) the walking
//   blocks the turret's 32 frames follow (modelled: the page does not say).
// - A weapon's Anim= of 9 or more (Facing_Flash, TechnoClass::Fire): the
//   muzzle flash by the firing facing among the first power of two of
//   them (gamemd: 8 by facing, any other count the first).
// - [Projectile] AnimLength= (Read_Projectile_Keys; 1): a Rotates=yes
//   projectile's frames are AnimLength= a facing, facing after facing
//   (Rotating_Frame, BulletClass::GetAnimFrame), one every AnimRate=
//   frames by the game's clock (modelled: the page says only "not
//   necessarily from the first"; an AnimRate= of 0, Ares's division by
//   zero, holds the first).
int Shape_Facing(UnitClass * unit, int fallback);
int Shape_Facings(UnitTypeClass const * type);
AnimTypeClass * Facing_Flash(TechnoClass const * techno, WeaponTypeClass const * weapon, AnimTypeClass * fallback);
void Read_Projectile_Keys(BulletTypeClass const * type, INIClass * ini);
int Rotating_Frame(BulletClass const * bullet, int frame);
void Reset_Facings();

// 0.A's fixes (gamma7sale.cpp):
// - Selling exploits (Type 1): Sale_Kept (EventClass's Archive event): a
//   re-deployable building being sold (selling, current or queued, without
//   a pack-up destination) takes no destination, so a sale is not turned
//   into a pack-up; Crew_Out (BuildingClass::EjectSurvivors): a building
//   destroyed after its sale put out the crew (Mission_Selling past its
//   second step) puts out no more; Drop_Unplaced (Mission_Selling's
//   pack-up): the vehicle that cannot be put down is deleted, not kept in
//   limbo (modelled: no other place is tried; the refund gamemd's).
// - Visual effects at slow speeds (Type 1): Speed_Min_Frame_Rate
//   (Detail::GetMinFrameRate) takes gamemd's DetailMinFrameRate and buffer
//   zone in proportion to the rate the main loop asks for (the game
//   speed's 60 / ticks, an Internet game's RequestedFPS) when that is
//   under 60 (modelled: the page says only that the speed is taken into
//   account).
// - AirportBound aircraft (Type 2): Airport_Build_Limit
//   (HouseClass::IsAtBuildLimit): BuildLimit= counts as for other aircraft
//   besides the docks.
bool Sale_Kept(TechnoClass const * techno);
bool Crew_Out(BuildingClass const * building);
void Drop_Unplaced(UnitClass * unit);
bool Speed_Min_Frame_Rate(unsigned & answer);
bool Airport_Build_Limit();

// More of 0.A's fixes (gamma7fixesa.cpp):
// - Aircraft docked by hand (Type 1): Dock_Cursor
//   (AircraftClass::MouseOverObject): the player's aircraft over one of
//   its own buildings gets the enter or no-enter cursor for any building
//   of its Dock= list, the select cursor for the rest (gamemd: only
//   UnitRepair= buildings, no-enter unless in Dock=); the click enters as
//   gamemd's enter (modelled: the page says the dock is chosen so).
// - Behind animations (Type 1): No_Behind_Mark (TechnoClass::Update): a
//   passenger of an open-topped transport gets no Behind= mark under a
//   building, and loses one it has.
// - Player @ X in map events (Type 2): Event_House (TEventClass, for the
//   country lookups) and Event_House_Index (AttackedByHouse) read 4475 to
//   4482 as the house playing that multiplayer slot, none for an empty
//   slot or a defeated house; Event_Without_House: then the house events
//   that fire without such a house do not.
bool Dock_Cursor(AircraftTypeClass const * type, BuildingTypeClass const * building, bool fallback);
bool No_Behind_Mark(TechnoClass const * techno);
HouseClass * Event_House(int value);
int Event_House_Index(int value);
bool Event_Without_House(int value);

// The Solid Buildings rework (0.A; gamma7solid.cpp), on Gamma 1's
// SubjectToBuildings and art SolidHeight:
// - [BuildingType] SolidHeight (Read_Solid_Keys, with Read_Techno_Type):
//   Solid_Height answers it before the art's key (both read: a mod for
//   either works), the art's outside the series.
// - [BuildingType] SolidLevel (1), [Projectile] SolidLevel (0;
//   Read_Solid_Projectile): Line_Blocked (TechnoClass::IsCloseEnough and
//   the spots of FootClass::ApproachTarget): a firer's line to its target
//   is blocked by an enemy's (not an ally's) closed solid building above
//   the projectile's level, lower than the solid top there (the height
//   above the ground running straight between the two ends'); the firer
//   is then not close enough and seeks a spot whose line is clear.
//   Arcing projectiles are not asked (their flight decides).
// - Open gates are never solid; [CombatDamage] AlliedSolidTransparency
//   (no; Read_Solid_General): projectiles of a house pass its own and its
//   allies' buildings (Passes_Solid, in Gamma1::Hits_Solid_Building).
// - Invisible projectiles (Inviso_Stop, BulletClass::MoveTo): put at the
//   first solid building on their line that does not let them by (not
//   the one that fired, not the target), the explosion there.
void Read_Solid_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Solid_Projectile(BulletTypeClass const * type, INIClass * ini);
void Read_Solid_General(CCINIClass * ini);
int Solid_Height(BuildingTypeClass const * type, int art);
bool Any_Solid();
bool Passes_Solid(BulletClass const * bullet, BuildingClass const * building);
bool Line_Blocked(TechnoClass const * firer, CoordStruct const & from, AbstractClass * target, WeaponTypeClass const * weapon);
bool Inviso_Stop(BulletClass const * bullet, CoordStruct const & from, CoordStruct const & to, CoordStruct * stop);
void Reset_Solid();

// The Firestorm Wall's 0.A keys (gamma7firestorm.cpp), on Gamma 1's
// firestorm (gamma1type3f.cpp):
// - [CombatDamage] FirestormWarhead (Firestorm_Warhead; not none, default
//   C4Warhead) kills what touches a burning section; [AudioVisual]
//   FirestormGroundAnim, FirestormAirAnim, FirestormIdleAnim
//   (Firestorm_Anim, for Gamma 1's FSGRND, FSAIR, FSIDLE; "none": no
//   animation); Read_Firestorm_General.
// - FirestormActiveAnim (GAFSDF_A): a burning section without its
//   animation takes the active or the idle one at random (modelled: one
//   draw of the scenario's generator each time), drawn in the building's
//   palette (Firestorm_Section_Anim, Firestorm_Palette).
// - [TechnoType] IgnoresFirestorm (Read_Firestorm_Keys,
//   Firestorm_Ignores): such an object is not burned. Gamma 1's burn
//   already lets no crew or passengers out (defences ignored, escape
//   prevented).
// - [General] DamageToFirestormDamageCoefficient (0.0; Firestorm_Absorbs,
//   BuildingClass::ReceiveDamage): a burning section takes no damage
//   (unless defences are ignored); the damage times the coefficient, as
//   frames, comes off the house's first draining firestorm weapon.
// - Map actions 92 and 93 (Firestorm_Action, TActionClass::Execute):
//   switch the trigger house's firestorm on without draining, or off
//   (draining weapons back to charging as a second click does); a
//   computer's house only. Firestorm_Forced (Gamma1::Firestorm_Update):
//   on while a firestorm weapon of the house stands and is not on hold
//   (power failure holds a powered one), forgotten after.
void Read_Firestorm_General(CCINIClass * ini);
void Read_Firestorm_Keys(TechnoTypeClass const * type, INIClass * ini);
char const * Firestorm_Anim(char const * stock);
WarheadTypeClass * Firestorm_Warhead(WarheadTypeClass * stock);
bool Firestorm_Ignores(ObjectClass const * object);
AnimTypeClass * Firestorm_Section_Anim(AnimTypeClass * idle);
void Firestorm_Palette(BuildingClass * wall, AnimClass * anim);
bool Firestorm_Absorbs(BuildingClass * wall, int * damage);
bool Firestorm_Forced(HouseClass const * house);
void Firestorm_Action(HouseClass * house, bool on);
void Reset_Firestorm();

// Trivial Structure Damage (0.A; gamma7degrade.cpp): [General]
// Degrade.Enabled (no), Degrade.Percentage (ConditionYellow),
// Degrade.AmountNormal (0), Degrade.AmountConsumer (1)
// (Read_Degrade_General); [BuildingType] Degrade.Percentage,
// Degrade.Amount (Read_Degrade_Keys; the amount by the type's net power:
// below 0 the consumer's); [Country] Degrades (Read_Degrade_Country, from
// Gamma4::Read_Country; default: not for MultiplayPassive) and the map's
// [House] Degrades in a mission (Read_Map_Degrades, from
// Gamma6::Read_Map_Theme; sections named by the country). Degrade_Update
// (HouseClass::Update): each time the house's DamageDelayTimer (gamemd
// starts it, DamageDelay minutes, and never reads it) runs out it starts
// again, and under low power (GetPowerPercentage below 1) each of the
// house's buildings above its percentage takes its amount with
// C4Warhead (the last step may go below; modelled).
void Read_Degrade_General(CCINIClass * ini);
void Read_Degrade_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Degrade_Country(HouseTypeClass const * country, INIClass * ini);
void Read_Map_Degrades(INIClass * map);
bool Degrades(HouseClass const * house);
int Degrade_Amount(BuildingTypeClass const * type);
double Degrade_Percentage(BuildingTypeClass const * type);
void Degrade_Update(HouseClass * house);
void Reset_Degrade();

// Sounds (0.A; gamma7audio.cpp):
// - audio01.idx to audio99.idx with their .bag files, after audio.idx
//   (Add_Extra_Bags, from Gamma1::Add_Loose_Samples as the sound index is
//   made; CCFileClass finds them loose or in the MIX files): Merge_Extra
//   puts each bag's entries into the index, a name already there
//   replaced (a later bag over an earlier one), the rest added; Sample_Bag
//   (AudioIDXData::StartSample) names the bag such a sample is read from.
//   Loose WAV files still come before any bag (StartSample's own path).
// - Loose WAV files of any format the game plays (Wav_Format, in
//   StartSample's and Gamma 1's descriptions): an IMA ADPCM file is
//   flagged as such (16-bit, its block alignment as the chunk size), not
//   read as PCM.
void Merge_Extra(AudioIDXData * index, AudioIDXData const * extra);
void Add_Extra_Bags(AudioIDXData * index);
FileClass * Sample_Bag(char const * name);
void Wav_Format(AudioSampleData const & format, AudioIDXEntry & entry);

// Language-neutral string tables (0.A; gamma7tables.cpp): Table_Loads
// (Alpha 7's Merge, stringtable00.csf to 99 and RockPatch's strtbl*.csf):
// a table whose header language (0x14, version 2 and up) is -1 always
// loads; one of another language than ra2md.csf's does not (modelled: the
// page implies the check; before the series every extra table loads).
// ares.csf in every language: the rebuild's Ares strings
// (Gamma1::Default_String) already answer in every language.
bool Table_Loads(int language, int loaded);

// The wave fixes (0.B; gamma7waves.cpp): Wave_Lost (WaveClass::
// Update_Wave, over gamemd's answer): a magnetron wave (which gamemd
// kept) and a sonic wave (gamemd: six cell diagonals) end when the
// target is farther from the owner than the range of the weapon that
// made the wave (GetWeaponRange; gamemd's measure); the other kinds keep
// gamemd's answer. Laser_Every_Detail (WaveClass::DrawLaser): IsLaser and
// IsBigLaser waves draw below the high detail level too.
bool Wave_Lost(WaveClass const * wave, bool lost);
bool Laser_Every_Detail();

// The campaign list's size and summary (0.9, extends Gamma 2's list;
// gamma7list.cpp): uimd.ini's [UISettings] CampaignListSize (7; 3 to 14
// with the summary, 18 without) and ShowSummary (yes), read with Gamma 2's
// keys (Read_List_Keys, from Gamma2::Read_Campaign_Buttons). List_Rows:
// the list's rows (7 before the series); List_Summary: whether the summary
// shows. Gamma 2's List_Place lays the menu out from them.
void Read_List_Keys(INIClass * ui);
int List_Rows();
bool List_Summary();
void Reset_List();

} // namespace Gamma7
} // namespace Library
