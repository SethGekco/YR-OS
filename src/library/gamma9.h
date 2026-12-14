#pragma once

// Not game functions: library Gamma 9, Ares 0.D and 0.Dp1 (series A9;
// docs/LIBRARIES.md, "Gamma 9"; the survey re/survey/ares-0.D-changes.md).
// Gamma 9 carries Gamma 8 to 1: what 0.D changed asks for the series here
// (In_Series: Library::Gamma_Series() >= 9). 0.Dp1 changed no document;
// its one fix (AIBuildCounts= in the 0.D build) is the series' behaviour
// from the start. Sources src/library/gamma9*.cpp.

template<class T> class DynamicVectorClass;

class AnimTypeClass;
class BuildingClass;
class BuildingTypeClass;
class HouseClass;
class HouseTypeClass;
class InfantryTypeClass;
class MPGameModeClass;
class TechnoClass;
class UnitTypeClass;
class CCINIClass;
class INIClass;
class ObjectClass;
class TechnoTypeClass;
class WarheadTypeClass;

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

} // namespace Gamma9
} // namespace Library
