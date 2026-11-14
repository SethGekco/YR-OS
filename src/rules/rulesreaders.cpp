#include "rules/rulesclass.h"

#include "convert/colorscheme.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "ground/groundtype.h"
#include "ini/cciniclass.h"
#include "platform/stricmp.h"
#include "rules/powerups.h"
#include "runtime/fpu.h"
#include "smudge/smudgetypeclass.h"
#include "team/teamtypeclass.h"
#include "text/strtrim.h"
#include "unittype/unittypeclass.h"

#include <cstdlib>
#include <cstring>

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

// gamemd 0x674500 RulesClass::Read_Difficulties(CCINIClass*)
bool RulesClass::Read_Difficulties(CCINIClass * ini)
{
	Read_Difficulty(ini, &Difficulties[0], "Easy");      // +0x1538
	Read_Difficulty(ini, &Difficulties[1], "Normal");    // +0x1588
	Read_Difficulty(ini, &Difficulties[2], "Difficult"); // +0x15D8
	return true;
}

// gamemd 0x66D3A0 RulesClass::Read_Colors(CCINIClass*)
bool RulesClass::Read_Colors(CCINIClass * ini)
{
	char const * const section = "Colors"; // the pointer at 0x7F0C94
	if (ini->GetSection(section) == nullptr) { // 0x526810
		return false;
	}
	int const count = ini->GetKeyCount(section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char const * const name = ini->GetKeyName(section, i); // 0x526CC0
		ColorStruct const black{0, 0, 0};
		ColorStruct color;
		ini->ReadColor(&color, section, name, black); // 0x474C70
		// The three bytes are hue, saturation and value.
		HSVColor const hsv{color.R, color.G, color.B};
		ColorScheme::AddPaletteColor(name, &hsv); // 0x626AB0
		ColorScheme::FindByName(name, color, FileSystem::UnitPalette, FileSystem::TEMPERAT_PAL, 1);  // 0x68C9C0; 0x886380, 0x885780
		ColorScheme::FindByName(name, color, FileSystem::UnitPalette, FileSystem::TEMPERAT_PAL, 53);
	}
	return true;
}

// gamemd 0x673E80 RulesClass::Read_Powerups(CCINIClass*)
bool RulesClass::Read_Powerups(CCINIClass * ini)
{
	char const * const section = "Powerups"; // the pointer at 0x7F0CD8
	if (ini->GetSection(section) == nullptr) { // 0x526810
		return false;
	}
	for (int i = 0; i < Powerups::Count; ++i) {
		char line[0x80];
		if (ini->ReadString(section, Powerups::Effects[i], "0,NONE", line, sizeof line) == 0) { // 0x528A10; 0x7E523C, 0x83D4AC
			continue;
		}
		// strtok (0x7C9CC2) over ",", the separator at 0x817F70.
		if (char * const weight = std::strtok(line, ",")) {
			strtrim(weight);                       // 0x727CF0
			Powerups::Weights[i] = std::atoi(weight); // 0x7C9BFD; 0x81DA8C
		}
		if (char * const anim = std::strtok(nullptr, ",")) {
			strtrim(anim);
			Powerups::Anims[i] = AnimTypeClass::FindIndexUnlessNone(anim); // 0x422B20; 0x81DAD8
		}
		if (char * const naval = std::strtok(nullptr, ",")) {
			strtrim(naval);
			if (Platform_Stricmp(naval, "yes") == 0) { // 0x7C8D20; 0x825BF8
				Powerups::Naval[i] = true;               // 0x89ECC0
			} else if (Platform_Stricmp(naval, "no") == 0) { // 0x825BF4
				Powerups::Naval[i] = false;
			}
		}
		if (char * const argument = std::strtok(nullptr, ",")) {
			// atof (0x7C9D66) is the host's here; for the numbers rules
			// files hold both round the decimal correctly. With a '%' the
			// text is not trimmed (atof skips the leading blanks itself)
			// and the product is taken on the x87 then stored as a double;
			// here in double.
			if (std::strchr(argument, '%') != nullptr) { // 0x7CAF30
				Powerups::Arguments[i] = std::atof(argument) * 0.01; // 0x7E3808
			} else {
				strtrim(argument);
				Powerups::Arguments[i] = std::atof(argument); // 0x89EC28
			}
		}
	}
	return true;
}

// gamemd 0x672360 RulesClass::Read_VehicleTypes(CCINIClass*)
bool RulesClass::Read_VehicleTypes(CCINIClass * ini)
{
	static char const Section[] = "VehicleTypes";
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		// The default is the empty string at 0x889F64.
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) { // 0x526CC0; 0x528A10
			UnitTypeClass::FindOrAllocate(name); // 0x7480D0
		}
	}
	return count > 0;
}

// gamemd 0x6723D0 RulesClass::Read_AircraftTypes(CCINIClass*)
bool RulesClass::Read_AircraftTypes(CCINIClass * ini)
{
	static char const Section[] = "AircraftTypes";
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		// The default is the empty string at 0x889F64.
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) { // 0x526CC0; 0x528A10
			AircraftTypeClass::FindOrAllocate(name); // 0x41CEF0
		}
	}
	return count > 0;
}

// gamemd 0x672740 RulesClass::Read_Teams_Obsolete(CCINIClass*)
bool RulesClass::Read_Teams_Obsolete(CCINIClass * ini)
{
	static char const Section[] = "Teams";
	int const count = ini->GetKeyCount(Section);
	for (int i = 0; i < count; ++i) {
		char name[0x80];
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) == 0) {
			// The executable calls slot 25 of a null pointer here (an
			// entry always has a value, so the list never gets here).
			continue;
		}
		TeamTypeClass::FindOrAllocate(name)->LoadFromINI(ini); // 0x6F1920; slot 25
	}
	return count > 0;
}

namespace {

// The rules' own copy of the ground names (0x839D68), in LandType order.
char const * const GroundSections[12] = {
	"Clear", "Road", "Water", "Rock", "Wall", "Tiberium", "Beach", "Rough", "Ice", "Railroad", "Tunnel", "Weeds",
};

// One speed multiplier: the value (1.0 by default) when it is below 1.0
// (or unordered), else 1.0. The executable reads the key a second time
// for the value it keeps; stored as a float (fstp, chopped).
float Ground_Speed(CCINIClass * ini, char const * section, char const * key)
{
	double value = ini->ReadDouble(section, key, 1.0); // 0x5283D0
	if (!(value >= 1.0)) { // fcomp 1.0 (0x7E1718); C0
		value = ini->ReadDouble(section, key, 1.0);
	} else {
		value = 1.0;
	}
	return FPU::Chop_To_Float(value);
}

} // namespace

// gamemd 0x674000 RulesClass::Read_LandCharacteristics(CCINIClass*)
bool RulesClass::Read_LandCharacteristics(CCINIClass * ini)
{
	for (int land = 0; land < 12; ++land) {
		char const * const section = GroundSections[land];
		if (ini->GetSection(section) == nullptr) {
			continue;
		}
		GroundType::Data & ground = GroundType::Array[land]; // 0x89EA40, 0x24 bytes each
		ground.Cost[3] = Ground_Speed(ini, section, "Hover");      // +0x0C
		ground.Cost[0] = Ground_Speed(ini, section, "Foot");       // +0x00
		ground.Cost[1] = Ground_Speed(ini, section, "Track");      // +0x04
		ground.Cost[2] = Ground_Speed(ini, section, "Wheel");      // +0x08
		ground.Cost[4] = 1.0f;                                     // +0x10  Winged
		ground.Cost[5] = Ground_Speed(ini, section, "Float");      // +0x14
		ground.Cost[6] = Ground_Speed(ini, section, "Amphibious"); // +0x18
		ground.Cost[7] = Ground_Speed(ini, section, "FloatBeach"); // +0x1C
		ground.Buildable = ini->ReadBool(section, "Buildable", false); // +0x20; 0x5295F0
	}
	return true;
}

// gamemd 0x671EA0 RulesClass::Read_MultiplayerDialogSettings(CCINIClass*)
bool RulesClass::Read_MultiplayerDialogSettings(CCINIClass * ini)
{
	static char const Section[] = "MultiplayerDialogSettings";
	if (ini->GetSection(Section) == nullptr) {
		return false;
	}
	MinMoney = ini->ReadInteger(Section, "MinMoney", MinMoney);                   // +0x1480; 0x5276D0
	Money = ini->ReadInteger(Section, "Money", Money);                            // +0x1484
	MaxMoney = ini->ReadInteger(Section, "MaxMoney", MaxMoney);                   // +0x1488
	MoneyIncrement = ini->ReadInteger(Section, "MoneyIncrement", MoneyIncrement); // +0x148C
	MinUnitCount = ini->ReadInteger(Section, "MinUnitCount", MinUnitCount);       // +0x1490
	UnitCount = ini->ReadInteger(Section, "UnitCount", UnitCount);                // +0x1494
	MaxUnitCount = ini->ReadInteger(Section, "MaxUnitCount", MaxUnitCount);       // +0x1498
	TechLevel = ini->ReadInteger(Section, "TechLevel", TechLevel);                // +0x149C
	GameSpeed = ini->ReadInteger(Section, "GameSpeed", GameSpeed);                // +0x14A0
	AIDifficulty = ini->ReadInteger(Section, "AIDifficulty", AIDifficulty);       // +0x14A4
	AIPlayers = ini->ReadInteger(Section, "AIPlayers", AIPlayers);                // +0x14A8
	BridgeDestruction = ini->ReadBool(Section, "BridgeDestruction", BridgeDestruction); // +0x14AC; 0x5295F0
	ShadowGrow = ini->ReadBool(Section, "ShadowGrow", ShadowGrow);                // +0x14AD
	Shroud = ini->ReadBool(Section, "Shroud", Shroud);                            // +0x14AE
	Bases = ini->ReadBool(Section, "Bases", Bases);                               // +0x14AF
	TiberiumGrows = ini->ReadBool(Section, "TiberiumGrows", TiberiumGrows);       // +0x14B0
	Crates = ini->ReadBool(Section, "Crates", Crates);                            // +0x14B1
	CaptureTheFlag = ini->ReadBool(Section, "CaptureTheFlag", CaptureTheFlag);    // +0x14B2
	HarvesterTruce = ini->ReadBool(Section, "HarvesterTruce", HarvesterTruce);    // +0x14B3
	MultiEngineer = ini->ReadBool(Section, "MultiEngineer", MultiEngineer);       // +0x14B4
	AlliesAllowed = ini->ReadBool(Section, "AlliesAllowed", AlliesAllowed);       // +0x14B5
	AllyChangeAllowed = ini->ReadBool(Section, "AllyChangeAllowed", AllyChangeAllowed); // +0x14BB
	ShortGame = ini->ReadBool(Section, "ShortGame", ShortGame);                   // +0x14B6
	SuperWeaponsAllowed = ini->ReadBool(Section, "SuperWeaponsAllowed", SuperWeaponsAllowed); // +0x14B9
	BuildOffAlly = ini->ReadBool(Section, "BuildOffAlly", BuildOffAlly);          // +0x14BA
	FogOfWar = ini->ReadBool(Section, "FogOfWar", FogOfWar);                      // +0x14B7
	MCVRedeploys = ini->ReadBool(Section, "MCVRedeploys", MCVRedeploys);          // +0x14B8
	return true;
}
