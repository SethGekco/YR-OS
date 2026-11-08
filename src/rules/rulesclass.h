#pragma once

class BuildingTypeClass;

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

	// [Radiation], read at 0x66CF70.
	int RadDurationMultiple = 0;   // +0x1804  frames a radiation site lasts per level
	int RadLevelMax = 0;           // +0x180C  the level a cell reports at most
};
