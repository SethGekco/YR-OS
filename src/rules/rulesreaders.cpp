#include "rules/rulesclass.h"

#include "ini/cciniclass.h"
#include "smudge/smudgetypeclass.h"

// gamemd 0x66D150 RulesClass::Read_ElevationModel(CCINIClass*)
bool RulesClass::Read_ElevationModel(CCINIClass * ini)
{
	static char const Section[] = "ElevationModel";
	if (ini->GetSection(Section) == nullptr) { // 0x526810
		return false;
	}
	ElevationIncrement = ini->ReadInteger(Section, "ElevationIncrement", ElevationIncrement);           // +0x1838; 0x5276D0
	ElevationIncrementBonus = ini->ReadDouble(Section, "ElevationIncrementBonus", ElevationIncrementBonus); // +0x1840; 0x5283D0
	ElevationBonusCap = ini->ReadDouble(Section, "ElevationBonusCap", ElevationBonusCap);               // +0x1848
	return true;
}

// gamemd 0x66D1F0 RulesClass::Read_WallModel(CCINIClass*)
bool RulesClass::Read_WallModel(CCINIClass * ini)
{
	static char const Section[] = "WallModel";
	if (ini->GetSection(Section) == nullptr) {
		return false;
	}
	AlliedWallTransparency = ini->ReadBool(Section, "AlliedWallTransparency", AlliedWallTransparency);       // +0x1850; 0x5295F0
	WallPenetratorThreshold = ini->ReadDouble(Section, "WallPenetratorThreshold", WallPenetratorThreshold); // +0x1858
	return true;
}

// gamemd 0x672230 RulesClass::Read_Maximums(CCINIClass*)
bool RulesClass::Read_Maximums(CCINIClass * ini)
{
	static char const Section[] = "Maximums";
	if (ini->GetSection(Section) != nullptr) {
		Players = ini->ReadInteger(Section, "Players", Players); // +0x14D0
	}
	return true;
}

// gamemd 0x66D480 RulesClass::Read_ColorAdd(CCINIClass*)
bool RulesClass::Read_ColorAdd(CCINIClass * ini)
{
	static char const Section[] = "ColorAdd";
	if (ini->GetSection(Section) == nullptr) {
		return false;
	}
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char const * const key = ini->GetKeyName(Section, i); // 0x526CC0
		unsigned char const none[3] = {0, 0, 0};
		unsigned char bytes[3];
		ini->Read3Bytes(bytes, Section, key, none); // 0x474B50
		// See the header: entries past the table's sixteen are dropped
		// (the original writes them behind the table).
		if (i < 16) {
			ColorAdd[i].R = bytes[0]; // +0x1874 + i * 3
			ColorAdd[i].G = bytes[1];
			ColorAdd[i].B = bytes[2];
		}
	}
	return true;
}

// gamemd 0x6727D0 RulesClass::Read_SmudgeTypes(CCINIClass*)
bool RulesClass::Read_SmudgeTypes(CCINIClass * ini)
{
	static char const Section[] = "SmudgeTypes";
	int const count = ini->GetKeyCount(Section);
	for (int i = 0; i < count; ++i) {
		char name[32];
		// The default is the empty string at 0x889F64.
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) { // 0x528A10
			SmudgeTypeClass::FindOrAllocate(name); // 0x6B5910
		}
	}
	return count > 0;
}

// gamemd 0x674240 RulesClass::Read_IQ(CCINIClass*)
bool RulesClass::Read_IQ(CCINIClass * ini)
{
	static char const Section[] = "IQ";
	if (ini->GetSection(Section) == nullptr) {
		return false;
	}
	MaxIQLevels = ini->ReadInteger(Section, "MaxIQLevels", MaxIQLevels);       // +0x1434
	IQSuperWeapons = ini->ReadInteger(Section, "SuperWeapons", IQSuperWeapons); // +0x1438
	IQProduction = ini->ReadInteger(Section, "Production", IQProduction);     // +0x143C
	IQGuardArea = ini->ReadInteger(Section, "GuardArea", IQGuardArea);        // +0x1440
	IQRepairSell = ini->ReadInteger(Section, "RepairSell", IQRepairSell);     // +0x1444
	AutoCrush = ini->ReadInteger(Section, "AutoCrush", AutoCrush);            // +0x1448
	IQScatter = ini->ReadInteger(Section, "Scatter", IQScatter);              // +0x144C
	IQContentScan = ini->ReadInteger(Section, "ContentScan", IQContentScan);  // +0x1450
	IQAircraft = ini->ReadInteger(Section, "Aircraft", IQAircraft);           // +0x1454
	IQHarvester = ini->ReadInteger(Section, "Harvester", IQHarvester);        // +0x1458
	IQSellBack = ini->ReadInteger(Section, "SellBack", IQSellBack);           // +0x145C
	return true;
}

// gamemd 0x6743D0 RulesClass::Read_JumpjetControls(CCINIClass*)
bool RulesClass::Read_JumpjetControls(CCINIClass * ini)
{
	static char const Section[] = "JumpjetControls";
	if (ini->GetSection(Section) == nullptr) {
		return false;
	}
	TurnRate = ini->ReadInteger(Section, "TurnRate", TurnRate);                                   // +0x40C
	JumpjetSpeed = ini->ReadInteger(Section, "Speed", JumpjetSpeed);                              // +0x410
	JumpjetClimb = ini->ReadDouble(Section, "Climb", JumpjetClimb);                               // +0x418
	JumpjetCruiseHeight = ini->ReadInteger(Section, "CruiseHeight", JumpjetCruiseHeight);         // +0x420
	JumpjetAcceleration = ini->ReadDouble(Section, "Acceleration", JumpjetAcceleration);          // +0x428
	JumpjetWobblesPerSecond = ini->ReadDouble(Section, "WobblesPerSecond", JumpjetWobblesPerSecond); // +0x430
	JumpjetWobbleDeviation = ini->ReadInteger(Section, "WobbleDeviation", JumpjetWobbleDeviation); // +0x438
	return true;
}

// gamemd 0x66D270 RulesClass::Read_Difficulty(CCINIClass*, DifficultyStruct*, const char*) (?)
void RulesClass::Read_Difficulty(CCINIClass * ini, DifficultyStruct * difficulty, char const * section)
{
	if (ini->GetSection(section) == nullptr) {
		return;
	}
	difficulty->FirepowerBias = ini->ReadDouble(section, "FirePower", 1.0);     // +0x00
	difficulty->GroundspeedBias = ini->ReadDouble(section, "Groundspeed", 1.0); // +0x08
	difficulty->AirspeedBias = ini->ReadDouble(section, "Airspeed", 1.0);       // +0x10
	difficulty->ArmorBias = ini->ReadDouble(section, "Armor", 1.0);             // +0x18
	difficulty->ROFBias = ini->ReadDouble(section, "ROF", 1.0);                 // +0x20
	difficulty->CostBias = ini->ReadDouble(section, "Cost", 1.0);               // +0x28
	difficulty->RepairDelay = ini->ReadDouble(section, "RepairDelay", 0x1.47ae147ae147bp-6); // +0x38; 0.02
	difficulty->BuildDelay = ini->ReadDouble(section, "BuildDelay", 0x1.eb851eb851eb8p-6);   // +0x40; 0.03
	difficulty->BuildSlowdown = ini->ReadBool(section, "BuildSlowdown", false); // +0x48
	difficulty->BuildTimeBias = ini->ReadDouble(section, "BuildTime", 1.0);     // +0x30
	difficulty->DestroyWalls = ini->ReadBool(section, "DestroyWalls", true);    // +0x49
	difficulty->ContentScan = ini->ReadBool(section, "ContentScan", false);     // +0x4A
}
