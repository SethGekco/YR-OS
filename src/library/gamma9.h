#pragma once

// Not game functions: library Gamma 9, Ares 0.D and 0.Dp1 (series A9;
// docs/LIBRARIES.md, "Gamma 9"; the survey re/survey/ares-0.D-changes.md).
// Gamma 9 carries Gamma 8 to 1: what 0.D changed asks for the series here
// (In_Series: Library::Gamma_Series() >= 9). 0.Dp1 changed no document;
// its one fix (AIBuildCounts= in the 0.D build) is the series' behaviour
// from the start. Sources src/library/gamma9*.cpp.

#include "runtime/structures.h"

template<class T> class DynamicVectorClass;

class AbstractClass;
class AircraftClass;
class AnimTypeClass;
class BuildingClass;
class BuildingTypeClass;
class CCINIClass;
class CellClass;
class FootClass;
class HouseClass;
class HouseTypeClass;
class INIClass;
class InfantryTypeClass;
class MPGameModeClass;
class ObjectClass;
class SuperWeaponTypeClass;
class TechnoClass;
class TechnoTypeClass;
class UnitTypeClass;
class WarheadTypeClass;
class WeaponTypeClass;

namespace Library {
namespace Gamma9 {

bool In_Series();

// The readers, from library.cpp's dispatch for the series: the techno
// types' keys, the warheads' and rules' general sections (every INI read,
// the map's too).
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
void Read_General(CCINIClass * ini);
void Reset();

// Units (gamma9units.cpp).
// - [TechnoType] TurretROT= (0 to 127, a value outside taken to the
//   nearer end; ROT): Turret_ROT (UnitClass's and AircraftClass's
//   SecondaryFacing ROT, set with the type). Modelled: buildings keep
//   theirs (their ROT turns the turret already).
// - [TechnoType] FallRate.Parachute=, FallRate.NoParachute= (the
//   acceleration a frame, 1), FallRate.ParachuteMax=,
//   FallRate.NoParachuteMax= (below 0; [General] ParachuteMaxFallRate=,
//   NoParachuteMaxFallRate=): Fall_Rate (ObjectClass's falling update,
//   after gamemd's step from `before`): a techno whose type gives any of
//   them falls by its own. Modelled: without FallRate.NoParachute= the
//   unparachuted step stays gamemd's 1.4 (the docs' default 1); a maximum
//   of 0 or more is not read.
// - [TechnoType] DigIn=, DigOut= (animations; [AudioVisual] Dig=),
//   DigInSound=, DigOutSound= (sounds; DigSound=): Dig_Anim, Dig_Sound
//   (TunnelLocomotionClass's dig effects: going down, its end, coming up).
int Turret_ROT(TechnoTypeClass const * type, int rot);
void Fall_Rate(ObjectClass const * object, bool parachute, int before, int * rate, int * limit);
AnimTypeClass * Dig_Anim(ObjectClass const * object, bool out, AnimTypeClass * stock);
int Dig_Sound(ObjectClass const * object, bool out, int stock);
void Read_Unit_Keys(TechnoTypeClass const * type, INIClass * ini);
void Reset_Units();

// Buildings (gamma9buildings.cpp).
// - [BuildingType] BuildupTime= (minutes; [General] BuildupTime=):
//   Buildup_Time (BuildingTypeClass's buildup loads, the frame's
//   duration); Buildup_Duration: at least a frame each, so a long make
//   animation raises the time instead of skipping frames.
// - [BuildingType] SellTime= (minutes; the buildup's): Buildup_Rate
//   (BuildingClass::BeginMode, the buildup state while selling).
// - [BuildingType] AIBuildCounts= (hard to easy, each 1 or more; 1,1,1),
//   AIExtraCounts= (each 0 or more; 0,0,0): Add_Build_Counts
//   (HouseClass::GenerateBaseNodes, after gamemd's extra refineries):
//   the count less one plus a random 0 to the extra more of the type,
//   each after a random entry from its first on (mixed with the later
//   plan). 0.Dp1's fix (0.D's build ignored them) is the series' own.
//   Modelled: on top of gamemd's own extras (refineries, power, the
//   defence gaps).
// - [General] RepairStopOnInsufficientFunds= (yes): Repair_Pauses
//   (BuildingClass::Update's repair step short of money): a human
//   player's repair keeps its wrench and goes on when money comes.
void Read_Building_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Building_General(CCINIClass * ini);
double Buildup_Time(TechnoTypeClass const * type, double stock);
int Buildup_Duration(int duration);
int Buildup_Rate(BuildingClass const * building, int rate);
void Add_Build_Counts(HouseClass const * house, DynamicVectorClass<BuildingTypeClass *> & order);
bool Repair_Pauses(HouseClass const * house);
void Reset_Buildings();

// Countries (gamma9countries.cpp; read from Read_General).
// - [Country] StartInMultiplayer.Types= (InfantryTypes and VehicleTypes;
//   <none> for none): Start_Types (MPGameModeClass::GenerateStartingUnits,
//   in place of the AllowedToStartInMultiplayer= types the country may
//   build). In the series no types or no infantry is no crash: the money
//   left is given (gamemd fails the start, or faults).
// - [General] StartInMultiplayerUnitCost= (credits): Start_Budget
//   (MPGameModeClass::CreateUnits): the unit count times it; not given,
//   gamemd's average, written to the log.
// - [Country] StartInMultiplayer.WithConst= (no): Start_With_Yard
//   (MPGameModeClass::SpawnBaseUnits): the first buildable of
//   [General] BuildConst= at the base centre in place of the base unit.
// - [Country] AIRandomSelectionWeight= (RandomSelectionWeight=):
//   Random_AI_Country (SessionClass::Process_Random_Assignments, a random
//   computer player's country).
// - [Country] CanBeDriven= (MultiplayPassive=): Drivable (Gamma 2's
//   Hijackable and Reclaim: a CanDrive= soldier takes a vehicle of such a
//   country, neutralised or not; none else). Driver_Spared (Gamma 2's
//   Kill_Driver): a KillDriver= warhead without AffectsAllies= spares an
//   ally's driver, one with AffectsEnemies=no an enemy's.
// Modelled: the average counts gamemd's types, not the Types= lists; the
// listed types are taken as they are (no owner or tech level asked); the
// yard is placed only in the plain modes' SpawnBaseUnits (Unholy
// Alliance's keeps its units), gamemd's unit when it cannot be; the
// cooperative modes' campaign houses keep their draw; the firer is the
// attacker's house.
void Read_Country_Keys(CCINIClass * ini);
bool Start_Types(HouseClass const * house, DynamicVectorClass<UnitTypeClass *> & units,
	DynamicVectorClass<InfantryTypeClass *> & infantry);
int Start_Budget(int average, int count, int stock);
bool Starts_With_Yard(HouseTypeClass const * country);
bool Start_With_Yard(HouseClass * house);
int Random_AI_Country(MPGameModeClass * mode);
bool Drivable(TechnoClass const * vehicle);
bool Driver_Spared(WarheadTypeClass const * warhead, HouseClass const * firer, HouseClass const * victim);
void Reset_Countries();

// Named mouse cursors (gamma9cursors.cpp; the data in gamma9cursor.h).
// - [MouseCursors] Name=Frame,Count,Interval,MiniFrame,MiniCount,HotSpotX,
//   HotSpotY (Read_Mouse_Cursors, from Read_General; fewer values: 0, 1,
//   0, -1, -1, Left, Top; Gamma 1's Cursor_Line reads the line): a new
//   cursor (FirstNamedCursor on), or one of gamemd's 71 named cursors
//   (Ares' MouseCursors.txt names; Disallowed, 60) redefined (not
//   Default), or Ares' own: Tote, EngineerDamage, NoTogglePower,
//   InfantryHeal, UnitRepair, TakeVehicle, Sabotage (TogglePower is
//   gamemd's), and in Gamma 12 RepairTrench (Repair's frames). Cursor_Of:
//   a name's cursor, -1 for none.
// - [TechnoType] Cursor.Move=, Cursor.NoMove=, Cursor.Deploy=,
//   Cursor.NoDeploy= (the first selected techno's type), Cursor.Enter=,
//   Cursor.NoEnter= (the type of the one the mouse is over),
//   [BuildingType] Cursor.Spy= (a spy's capture action at it), [Weapon]
//   Cursor.Attack=, Cursor.AttackOutOfRange= (the weapon the first
//   selected techno picks for the target; in range by gamemd's rule): a
//   name each (Read_Type_Cursors, Read_Weapon_Cursors), not given:
//   gamemd's cursor. Action_Cursor (DisplayClass::ConvertAction, after
//   the earlier series'): the cursor for the action, -1 for gamemd's;
//   Ares' own for a heal of infantry (27, InfantryHeal), a repair of a
//   vehicle or aircraft (0x1D, UnitRepair), the tote (0x11, Tote), a
//   saboteur's (Gamma 7) and a thief's or driver's (Gamma 2) capture
//   action (Sabotage, TakeVehicle); Gamma 12: a soldier's repair of rubble
//   it rebuilds (0x1D, Gamma 1's Rubble_Repairable; RepairTrench).
// - [SuperWeapon] Cursor=, NoCursor= (Read_Super_Cursors): names (the
//   split .Frame ... .HotSpot keys no longer count); NoCursor= not given:
//   Disallowed (gamma9cursor.h's Cursor_Data); Super_Mini_Off (Gamma 1's
//   Cursor_Mini_Frame_Off): the named cursor's MiniFrame of -1.
// Modelled: gamemd's data (not Gamma 2's animated forms) under a name
// asked for by another; a name not defined anywhere gives gamemd's
// cursor; under shroud gamemd's cursors; SW Cursor= not given keeps
// Gamma 1's default (the attack cursor's frames).
int const FirstNamedCursor = 0x800;
int Cursor_Of(char const * name);
void Read_Mouse_Cursors(CCINIClass * ini);
void Read_Type_Cursors(TechnoTypeClass const * type, INIClass * ini);
void Read_Weapon_Cursors(WeaponTypeClass const * weapon, INIClass * ini);
void Read_Super_Cursors(SuperWeaponTypeClass const * type, INIClass * ini);
int Action_Cursor(int action, ObjectClass * object, AbstractClass * under, bool shrouded);
bool Super_Mini_Off(SuperWeaponTypeClass const * type, bool stock);
void Reset_Cursors();

// Warheads and weapons (gamma9weapons.cpp; Read_Warhead_Type,
// Read_General).
// - [AudioVisual] IronCurtainFlash= (yes), [Warhead] IronCurtain.Flash=
//   (IronCurtainFlash=): Curtain_Flash (TechnoClass::ReceiveDamage, a hit
//   on an Iron-Curtained or force-shielded object): whether the black or
//   blue flash shows.
// - [Warhead] Temporal.HealthFactor= (0.0 to 1.0, 0.0): Warp_Remaining
//   (TemporalClass::Fire, the warp a new target starts with): gamemd's
//   Strength x 10 less the factor's share for the health lost (the
//   warhead of the owner's weapon at work, as TemporalClass::Update
//   steps it).
// - [Weapon] Abductor.Temporal= (no): Gamma 2's Temporal_Abduct and Abduct
//   (gamma2abductor.cpp).
// - [Weapon] IvanBomb.DeathBomb=, IvanBomb.DeathBombOnAllies= (no),
//   IvanBomb.CanDetonateDeathBomb= ([CombatDamage]
//   CanDetonateDeathBomb), IvanBomb.DetonateOnSell= (yes): Gamma 1's bomb
//   keys (gamma1bombs.cpp; Arm_Bomb, Bomb_Can_Detonate_Death,
//   Bomb_Detonates_On_Sell) and Gamma 2's Sold_Bomb.
void Read_Warhead_Keys(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Warhead_General(CCINIClass * ini);
bool Curtain_Flash(WarheadTypeClass const * warhead);
int Warp_Remaining(TechnoClass * owner, TechnoClass const * target, int warp);
void Reset_Weapons();

// Mechanics and ambulances (gamma9mechanics.cpp; Ares 0.D lifts gamemd's
// rule that soldiers heal only soldiers and vehicles repair only
// vehicles). May_Heal: -1 outside the series (gamemd's rule), else
// whether `healer`'s weapon against `target` has a warhead whose Verses
// against the target's armor is not 0 (a techno of any kind). Heal_Kind
// (InfantryClass and UnitClass::MouseOverObject, in place of "a soldier"
// and IsStrange) and Fire_Kind (their GetFireError): `stock` outside the
// series, else May_Heal (Heal_Kind: the healer itself too, as gamemd's
// own kind). Force_Move (the keys, unless ignored): the heal answer passed
// over, so a healer may enter a hurt transport. Guards: a vehicle
// healer's Guard Area (0x1A) at an object it cannot mend stays one (gamemd
// makes it Select). Healer_Threat (TechnoClass::GreatestThreat): a
// healer's threat (0x4000) asks for soldiers and vehicles both (8, 0x10).
// Modelled: vehicles still leave aircraft on a helipad (gamemd's rule,
// the mouse and TechnoClass::Update); soldiers do not (as the
// documentation says); buildings are healed by order only (no threat
// bit), when the Verses reach.
int May_Heal(TechnoClass const * healer, AbstractClass const * target);
bool Heal_Kind(TechnoClass const * healer, ObjectClass const * object, bool stock);
bool Fire_Kind(TechnoClass const * healer, AbstractClass const * target, bool stock);
bool Force_Move(bool ignoreForce);
bool Guards(int action);
unsigned Healer_Threat(unsigned threat);

// Superweapons and teams (gamma9supers.cpp).
// - Team_Drop_Plane (Reinforcements::Send, a Droppod= team a map action
//   sends): [Country] and [Side] ParaDrop.Aircraft= (Gamma 1's
//   Drop_Plane) for `plane`, the PDPLANE.
// - Hunter_Skips (Gamma 6's Hunter_Target and Hunter_Update): an
//   Iron-Curtained target, or one being warped out (BeingWarpedOut, or a
//   temporal weapon at it), is not picked, and one picked turns into
//   another in flight. Modelled: with no other to take, the hunter keeps
//   its target (gamemd's own rule destroys a hunter with none).
// - Unit Delivery (Gamma 1's Deliver_One): buildups always played
//   (Deliver.Buildups= no longer asked), a human's units area-guard (0.C:
//   guard), units placed on ore (before 0.D they were not: the 0.D note's
//   reading, modelled).
int Team_Drop_Plane(HouseClass const * house, int plane);
bool Hunter_Skips(TechnoClass const * techno);

// The 0.D bug fixes (gamma9fixes.cpp).
// - Tunnel_Nowhere (TunnelLocomotionClass::Move_To; "Subterranean Units
//   Leaving the Map", Type 2): a zero destination is ignored (gamemd turns
//   to the top-left corner, burrows toward it, leaves the map and is
//   destroyed); the course before it is kept.
// - Promote_Occupant (TechnoClass::RegisterDestruction's garrison
//   occupant; Type 1, extends Gamma 7's Trainable= occupants): the rank
//   taken at once (CurrentRanking), silently, so leaving shows no
//   promotion. gamemd's occupy weapon already asks the veterancy itself.
// - Dock_Distance (FootClass::FindCloserDockBuilding, the refinery,
//   airport and Service Depot search; Type 1): the squared distance
//   saturates at the largest int (gamemd's wraps past 46,340 leptons and
//   prefers a far building).
// - Bars_Enemy (UnitClass::IsCellOccupied; Type 1): a refinery's or war
//   factory's cell that does not block (BlocksCell) is impassable (No) to
//   a vehicle not allied with its owner. Modelled: vehicles only (the
//   soldiers' cell test is left as it is).
// - Skips_Ambient (TechnoClass's railgun; Type 2): AmbientDamage=0 hits
//   nothing (no 0 damage, no attack noted, no building's last point).
// - Drop_Facing and Restore_Cargo (AircraftClass::Drop_Off_Cargo; Type
//   2, extends Gamma 2's carryalls): the cargo set down facing the
//   carryall's way (gamemd: north), with its own rates of turn again
//   (gamemd leaves the carryall's, copied while carried; the turret's
//   Turret_ROT).
// - Sort_Layer (LayerClass::Sort; Type 3): a full stable sort, each
//   object's key asked once (gamemd's single bubble pass a frame asks
//   both keys at every step); true when it sorted.
// - [ArmorTypes] parsing (extends Gamma 1): Gamma 1's reading is the
//   fixed one in every series (a base that is no armor 100%, a later read
//   keeping what it does not give); the earlier versions' resets are not
//   reproduced.
bool Tunnel_Nowhere(CoordStruct const & to);
void Promote_Occupant(TechnoClass * occupant);
int Dock_Distance(AbstractClass const * self, AbstractClass * building, int stock);
bool Bars_Enemy(BuildingClass const * building, CellClass const * cell, HouseClass const * owner);
bool Skips_Ambient(int damage);
int Drop_Facing(AircraftClass const * carryall, int stock);
void Restore_Cargo(FootClass * cargo);
bool Sort_Layer(ObjectClass ** items, int count);

} // namespace Gamma9
} // namespace Library
