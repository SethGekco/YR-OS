#pragma once

#include "runtime/vectorclass.h"

class BuildingTypeClass;
class TerrainTypeClass;
class WarheadTypeClass;
class UnitTypeClass;

// One of the [Easy]/[Normal]/[Difficult] sections (YRpp DifficultyStruct),
// 0x50 bytes; read at 0x66D270 in this order.
struct DifficultyStruct
{
	double FirepowerBias;    // +0x00
	double GroundspeedBias;  // +0x08
	double AirspeedBias;     // +0x10
	double ArmorBias;        // +0x18
	double ROFBias;          // +0x20
	double CostBias;         // +0x28
	double BuildTimeBias;    // +0x30
	double RepairDelay;      // +0x38
	double BuildDelay;       // +0x40
	bool BuildSlowdown;      // +0x48
	bool DestroyWalls;       // +0x49
	bool ContentScan;        // +0x4A
};
static_assert(sizeof(DifficultyStruct) == 0x50);

// The game rules read from rulesmd.ini. Only the fields the converted
// functions read are declared, each named from YRpp's RulesClass.h and
// checked against the offset the INI reader stores the key at (the reader
// address is given); the global instance pointer is YRpp's
// RulesClass::Instance. MERGE: the AbstractTypeClass base and the hundreds
// of other keys are later conversions.
class RulesClass
{
public:
	static RulesClass * Instance;  // 0x8871E0

	// [General] self-healing, read at 0x66D530.
	int SelfHealInfantryAmount = 0;  // +0x34
	int SelfHealUnitAmount = 0;      // +0x3C

	// [General] the building type indices that satisfy a generic
	// prerequisite (POWER, FACTORY, BARRACKS, RADAR, TECH, PROC: the codes
	// -1 to -6 in a type's Prerequisite list), each a TypeList<int> of 0x1C
	// bytes, and the vehicle that also counts as a refinery; read at
	// 0x66D530.
	DynamicVectorClass<int> PrerequisitePower;     // +0x358
	DynamicVectorClass<int> PrerequisiteFactory;   // +0x374
	DynamicVectorClass<int> PrerequisiteBarracks;  // +0x390
	DynamicVectorClass<int> PrerequisiteRadar;     // +0x3AC
	DynamicVectorClass<int> PrerequisiteTech;      // +0x3C8
	DynamicVectorClass<int> PrerequisiteProc;      // +0x3E4
	UnitTypeClass * PrerequisiteProcAlternate = nullptr;  // +0x400

	// [General] MaxWaypointPathLength, read at 0x66D530.
	int MaxWaypointPathLength = 0;   // +0x90

	// [JumpjetControls] CruiseHeight, read at 0x6743D0; YRpp's name. The
	// height from which an airborne object is drawn in the Top layer.
	int JumpjetCruiseHeight = 0;     // +0x420

	// [AI] building lists the base-building AI picks from, in the order the
	// executable keeps them (each a TypeList<BuildingTypeClass*>: a
	// DynamicVectorClass followed by one more word, 0x1C bytes). The
	// offsets are those HouseClass::AllPrerequisitesAvailable (0x505360)
	// reads the generic prerequisites from.
	DynamicVectorClass<BuildingTypeClass *> BuildConst;     // +0x8AC
	DynamicVectorClass<BuildingTypeClass *> BuildPower;     // +0x8C8
	DynamicVectorClass<BuildingTypeClass *> BuildRefinery;  // +0x8E4
	DynamicVectorClass<BuildingTypeClass *> BuildBarracks;  // +0x900
	DynamicVectorClass<BuildingTypeClass *> BuildTech;      // +0x91C
	DynamicVectorClass<BuildingTypeClass *> BuildWeapons;   // +0x938
	DynamicVectorClass<BuildingTypeClass *> BuildRadar;     // +0xA34

	// [General], read at 0x66D530.
	double AITriggerSuccessWeightDelta = 0.0;      // +0xC0
	double AITriggerFailureWeightDelta = 0.0;      // +0xC8
	double AITriggerTrackRecordCoefficient = 0.0;  // +0xD0
	float AIMinorSuperReadyPercent = 0.0f;         // +0xD70
	BuildingTypeClass * GDIGateOne = nullptr;      // +0x86C
	BuildingTypeClass * GDIGateTwo = nullptr;      // +0x870
	BuildingTypeClass * NodGateOne = nullptr;      // +0x874
	BuildingTypeClass * NodGateTwo = nullptr;      // +0x878
	BuildingTypeClass * WallTower = nullptr;       // +0x87C

	// [CombatDamage], read at 0x66BBB0.
	int IvanTimedDelay = 0;        // +0xFD0  frames an Ivan bomb ticks
	int IvanIconFlickerRate = 0;   // +0xFD8  frames per half flicker of its icon

	// [AudioVisual], read at 0x6691E0.
	int Gravity = 0;               // +0x16B8
	double ConditionYellow = 0.0;  // +0x1700  health fraction at or below which an object shows yellow
	double ConditionRed = 0.0;     // +0x1708  the same for red

	// [AI] (?) the per-difficulty delays before the AI turns hostile; YRpp's
	// name, the offset from HouseClass::AssignHandicap (0x4F6EC0), which
	// indexes Items by AIDifficulty. A TypeList<int> in the executable.
	DynamicVectorClass<int> AIHateDelays;  // +0x1158

	// [General] GameSpeedBias, read at 0x66D530.
	double GameSpeedBias = 1.0;  // +0x1418

	// [General] VeteranSpeed, read at 0x66D530: the speed multiplier of a
	// veteran with the FASTER ability.
	double VeteranSpeed = 1.0;   // +0x678

	// [General] ThreatPerOccupant, read at 0x66D530: a garrisoned
	// building's threat per occupant.
	int ThreatPerOccupant = 0;   // +0xDF4

	// [General] BaseUnit (0x675210 fills it), the construction vehicles;
	// a TypeList in the executable.
	DynamicVectorClass<UnitTypeClass *> BaseUnit;  // +0xB58

	// [General] SeparateAircraft, read at 0x66D530.
	bool SeparateAircraft = false;  // +0x17E8

	// YRpp's name: a double no INI reader stores (YRpp notes 1.875);
	// ObjectClass::ReceiveCommand compares the health fraction with it.
	double unknown_double_16F8 = 0.0;  // +0x16F8

	// [WallModel] AlliedWallTransparency, read at 0x66D1F0: allies' walls
	// do not stop shots.
	bool AlliedWallTransparency = false;  // +0x1850

	// [Easy], [Normal], [Difficult] in that order (Read_Difficulties,
	// 0x674500); HouseClass::AssignHandicap indexes them by AIDifficulty.
	DifficultyStruct Difficulties[3] = {};  // +0x1538

	// [General] WeedCapacity, read at 0x66D530.
	int WeedCapacity = 0;  // +0x17D0

	// [Radiation], read at 0x66CF70.
	int RadDurationMultiple = 0;   // +0x1804  frames a radiation site lasts per level
	int RadLevelMax = 0;           // +0x180C  the level a cell reports at most

	// [CombatDamage] C4Warhead, read at 0x66BBB0.
	WarheadTypeClass * C4Warhead = nullptr;  // +0xFA8

	// [General] VeinholeTypeClass (a terrain type), read at 0x66D530.
	TerrainTypeClass * VeinholeTypeClass = nullptr;  // +0xFF4

	// [General], read at 0x66D530: the repair of a building (health per
	// step, and the fraction of the cost a full repair takes), what a
	// sale refunds, and the minutes a 1000-credit item takes to build.
	int RepairStep = 0;          // +0x16CC
	double RepairPercent = 0.0;  // +0x16D0
	double RefundPercent = 0.0;  // +0x1738
	double BuildSpeed = 0.0;     // +0x1748
};
