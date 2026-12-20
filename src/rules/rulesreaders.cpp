#include "rules/rulesclass.h"

#include "convert/colorscheme.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "ground/groundtype.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/beta4.h"
#include "library/delta4.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "rules/powerups.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "bullettype/bullettypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "particle/particlesystemtypeclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particletypeclass.h"
#include "smudge/smudgetypeclass.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"
#include "voxelanim/voxelanimtypeclass.h"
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

namespace {

// Read_ColorAdd's entries past the sixteen: the executable stores entry i
// at +0x1874 + 3 * i, so entries 16 to 23 land in the fields that follow
// the table in its 0x18C0-byte object (+0x18A4 LaserTargetColor through
// +0x18B8 FallBackCoefficient, byte by byte); entry 24's bytes fall in
// the object's last four, which nothing reads, and later ones in the heap
// behind it, which this layout cannot reproduce (dropped).
void SpillColorAdd(RulesClass & rules, int index, unsigned char const * rgb)
{
	unsigned char tail[0x18];
	auto put = [&tail](int at, auto const & field) { std::memcpy(tail + at, &field, 4); };
	auto get = [&tail](int at, auto & field) { std::memcpy(&field, tail + at, 4); };
	static_assert(sizeof(rules.LaserTargetColor) == 4 && sizeof(rules.DirectRockingCoefficient) == 4
		&& sizeof(rules.FallBackCoefficient) == 4);
	put(0x00, rules.LaserTargetColor);         // +0x18A4
	put(0x04, rules.IronCurtainColor);         // +0x18A8
	put(0x08, rules.BerserkColor);             // +0x18AC
	put(0x0C, rules.ForceShieldColor);         // +0x18B0
	put(0x10, rules.DirectRockingCoefficient); // +0x18B4
	put(0x14, rules.FallBackCoefficient);      // +0x18B8
	for (int k = 0; k < 3; ++k) {
		long const at = 0x1874L + 3L * index + k - 0x18A4L;
		if (at >= 0 && at < static_cast<long>(sizeof(tail))) {
			tail[at] = rgb[k];
		}
	}
	get(0x00, rules.LaserTargetColor);
	get(0x04, rules.IronCurtainColor);
	get(0x08, rules.BerserkColor);
	get(0x0C, rules.ForceShieldColor);
	get(0x10, rules.DirectRockingCoefficient);
	get(0x14, rules.FallBackCoefficient);
}

} // namespace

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
		if (i < 16) {
			if constexpr (Library::Points) {
				// LIBRARY Delta4 ColorAddUse8BitRGB= (Phobos 0.4).
				Library::Delta4::ColorAdd_Bytes(ini, bytes);
			}
			ColorAdd[i].R = bytes[0]; // +0x1874 + i * 3
			ColorAdd[i].G = bytes[1];
			ColorAdd[i].B = bytes[2];
		} else {
			// FIX ColorAddPastTable: the executable writes the entries past
			// the sixteen behind the table, over LaserTargetColor and the
			// fields after it (SpillColorAdd), then into the heap; this
			// drops them.
			if constexpr (!Fixes::Enabled) {
				SpillColorAdd(*this, i, bytes);
			}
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
			// atof (0x7C9D66) is the host's here (FPU::Atof); for the
			// numbers rules files hold both round the decimal correctly.
			// With a '%' the text is not trimmed (atof skips the leading
			// blanks itself) and the product is taken on the x87 then
			// stored as a double; here in double.
			if (std::strchr(argument, '%') != nullptr) { // 0x7CAF30
				Powerups::Arguments[i] = FPU::Atof(argument) * 0.01; // 0x7E3808
			} else {
				strtrim(argument);
				Powerups::Arguments[i] = FPU::Atof(argument); // 0x89EC28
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

// gamemd 0x672280 RulesClass::Read_InfantryTypes(CCINIClass*)
bool RulesClass::Read_InfantryTypes(CCINIClass * ini)
{
	static char const Section[] = "InfantryTypes";
	// The section name through the pointer at 0x7F0CA8, read anew for each
	// call.
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		// The default is the empty string at 0x889F64.
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) { // 0x526CC0; 0x528A10
			InfantryTypeClass::FindOrAllocate(name); // 0x524CB0
		}
	}
	return count > 0;
}

// gamemd 0x6722F0 RulesClass::Read_Countries(CCINIClass*)
bool RulesClass::Read_Countries(CCINIClass * ini)
{
	static char const Section[] = "Countries";
	// The section name through the pointer at 0x7F0CAC, read anew for each
	// call.
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		// The default is the empty string at 0x889F64.
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) { // 0x526CC0; 0x528A10
			HouseTypeClass::FindOrAllocate(name); // 0x512680
		}
	}
	return count > 0;
}

// gamemd 0x6725F0 RulesClass::Read_SuperWeaponTypes(CCINIClass*)
bool RulesClass::Read_SuperWeaponTypes(CCINIClass * ini)
{
	static char const Section[] = "SuperWeaponTypes";
	// The section name through the pointer at 0x7F0CBC, read anew for each
	// call.
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		// The default is the empty string at 0x889F64.
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) { // 0x526CC0; 0x528A10
			SuperWeaponTypeClass::FindOrAllocate(name); // 0x6CEEF0
		}
	}
	return count > 0;
}

// gamemd 0x672660 RulesClass::Read_BuildingTypes(CCINIClass*)
bool RulesClass::Read_BuildingTypes(CCINIClass * ini)
{
	static char const Section[] = "BuildingTypes";
	// The section name through the pointer at 0x7F0CC0, read anew for each
	// call.
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		// The default is the empty string at 0x889F64.
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) { // 0x526CC0; 0x528A10
			BuildingTypeClass::FindOrAllocate(name); // 0x4653C0
		}
	}
	return count > 0;
}

// gamemd 0x672840 RulesClass::Read_OverlayTypes(CCINIClass*)
bool RulesClass::Read_OverlayTypes(CCINIClass * ini)
{
	static char const Section[] = "OverlayTypes";
	// The section name through the pointer at 0x7F0CD0, read anew for each
	// call.
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		// The default is the empty string at 0x889F64.
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) { // 0x526CC0; 0x528A10
			OverlayTypeClass::FindOrAllocate(name); // 0x5FEC70
		}
	}
	return count > 0;
}

// gamemd 0x6728B0 RulesClass::Read_Animations(CCINIClass*)
bool RulesClass::Read_Animations(CCINIClass * ini)
{
	static char const Section[] = "Animations";
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		// The default is the empty string at 0x889F64.
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) { // 0x526CC0; 0x528A10
			AnimTypeClass::FindOrAllocate(name); // 0x428B80
		}
	}
	return count > 0;
}

// gamemd 0x672920 RulesClass::Read_VoxelAnims(CCINIClass*)
bool RulesClass::Read_VoxelAnims(CCINIClass * ini)
{
	static char const Section[] = "VoxelAnims";
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		// The default is the empty string at 0x889F64.
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) { // 0x526CC0; 0x528A10
			VoxelAnimTypeClass::FindOrAllocate(name); // 0x74B960
		}
	}
	return count > 0;
}

// gamemd 0x672990 RulesClass::Read_Warheads(CCINIClass*)
bool RulesClass::Read_Warheads(CCINIClass * ini)
{
	static char const Section[] = "Warheads";
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		// The default is the empty string at 0x889F64.
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) { // 0x526CC0; 0x528A10
			WarheadTypeClass::FindOrAllocate(name); // 0x75E3B0
		}
	}
	return count > 0;
}

// gamemd 0x672A00 RulesClass::Read_Particles(CCINIClass*)
bool RulesClass::Read_Particles(CCINIClass * ini)
{
	static char const Section[] = "Particles";
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		// The default is the empty string at 0x889F64.
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) { // 0x526CC0; 0x528A10
			ParticleTypeClass::FindOrMake(name); // 0x645820
		}
	}
	return count > 0;
}

// gamemd 0x672A70 RulesClass::Read_ParticleSystems(CCINIClass*)
bool RulesClass::Read_ParticleSystems(CCINIClass * ini)
{
	static char const Section[] = "ParticleSystems";
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		// The default is the empty string at 0x889F64.
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) { // 0x526CC0; 0x528A10
			ParticleSystemTypeClass::FindOrAllocate(name); // 0x644890
		}
	}
	return count > 0;
}

// gamemd 0x668FB0 RulesClass::Read_SpecialWeapons(CCINIClass*)
bool RulesClass::Read_SpecialWeapons(CCINIClass * ini)
{
	static char const Section[] = "SpecialWeapons";
	if (ini->GetSection(Section) == nullptr) { // 0x526810
		return false;
	}
	char name[0x80];
	// Each value read into the one buffer (default the empty string at
	// 0x889F64); an empty one leaves the field. A name of no type ("none")
	// clears it.
	auto const warhead = [&](char const * key, WarheadTypeClass *& field) {
		if (ini->ReadString(Section, key, "", name, sizeof(name)) != 0) {
			field = WarheadTypeClass::FindOrAllocate(name); // 0x75E3B0
		}
	};
	auto const projectile = [&](char const * key, BulletTypeClass *& field) {
		if (ini->ReadString(Section, key, "", name, sizeof(name)) != 0) {
			field = BulletTypeClass::FindOrAllocate(name); // 0x46C790
		}
	};
	warhead("NukeWarhead", NukeWarhead);                       // +0xF8C
	projectile("NukeProjectile", NukeProjectile);              // +0xF90
	projectile("NukeDown", NukeDown);                          // +0xF94
	warhead("MutateWarhead", MutateWarhead);                   // +0xF98
	warhead("MutateExplosionWarhead", MutateExplosionWarhead); // +0xF9C
	warhead("EMPulseWarhead", EMPulseWarhead);                 // +0xFA0
	projectile("EMPulseProjectile", EMPulseProjectile);        // +0xFA4
	// Every warhead then reads its own section; the count read anew each
	// time.
	for (int i = 0; i < WarheadTypeClass::Array.Count; ++i) { // 0x8874D0; 0x8874C4
		WarheadTypeClass::Array.Items[i]->LoadFromINI(ini); // slot 25 (+0x64)
	}
	return true;
}

// gamemd 0x66CF70 RulesClass::Read_Radiation(CCINIClass*)
bool RulesClass::Read_Radiation(CCINIClass * ini)
{
	static char const Section[] = "Radiation";
	if (ini->GetSection(Section) == nullptr) { // 0x526810
		return false;
	}
	RadDurationMultiple = ini->ReadInteger(Section, "RadDurationMultiple", RadDurationMultiple); // +0x1804
	RadApplicationDelay = ini->ReadInteger(Section, "RadApplicationDelay", RadApplicationDelay); // +0x1808
	RadLevelMax = ini->ReadInteger(Section, "RadLevelMax", RadLevelMax);                         // +0x180C
	RadLevelDelay = ini->ReadInteger(Section, "RadLevelDelay", RadLevelDelay);                   // +0x1810
	RadLightDelay = ini->ReadInteger(Section, "RadLightDelay", RadLightDelay);                   // +0x1814
	RadLevelFactor = ini->ReadDouble(Section, "RadLevelFactor", RadLevelFactor);                 // +0x1818
	RadLightFactor = ini->ReadDouble(Section, "RadLightFactor", RadLightFactor);                 // +0x1820
	RadTintFactor = ini->ReadDouble(Section, "RadTintFactor", RadTintFactor);                    // +0x1828
	unsigned char color[3];
	ini->Read3Bytes(color, Section, "RadColor", reinterpret_cast<unsigned char const *>(&RadColor)); // 0x474B50
	std::memcpy(&RadColor, color, 3); // +0x1830
	char name[0x80];
	if (ini->ReadString(Section, "RadSiteWarhead", "", name, sizeof(name)) != 0) {
		RadSiteWarhead = WarheadTypeClass::FindOrAllocate(name); // +0x1834; 0x75E3B0
	}
	return true;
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

#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/weapontypeclass.h"

namespace {

// Each type of a list reads its own section (slot 25, +0x64). The count
// and the items are read again for every entry, as in the original: a
// type that adds another to its own list has the new one read too.
template<class Type>
void ReadEach(DynamicVectorClass<Type *> const & array, INIClass * ini)
{
	for (int i = 0; i < array.Count; ++i) {
		array.Items[i]->LoadFromINI(ini);
	}
}

} // namespace

// gamemd 0x679A10 RulesClass::LoadTypesFromINI(CCINIClass*)
bool RulesClass::LoadTypesFromINI(CCINIClass * ini)
{
	ReadEach(HouseTypeClass::Array, ini);                 // 0xA83C98
	ReadEach(SuperWeaponTypeClass::Array, ini);           // 0xA8E330
	ReadEach(AnimTypeClass::Array, &CCINIClass::INI_Art); // 0x8B4150; 0x887180
	ReadEach(BuildingTypeClass::Array, ini);              // 0xA83C68
	ReadEach(AircraftTypeClass::Array, ini);              // 0xA8B218
	ReadEach(UnitTypeClass::Array, ini);                  // 0xA83CE0
	ReadEach(InfantryTypeClass::Array, ini);              // 0xA8E348
	ReadEach(WeaponTypeClass::Array, ini);                // 0x887568
	ReadEach(BulletTypeClass::Array, ini);                // 0xA83C80
	ReadEach(WarheadTypeClass::Array, ini);               // 0x8874C0
	for (int i = 0; i < WeaponTypeClass::Array.Count; ++i) {
		WeaponTypeClass::Array.Items[i]->CalculateSpeed(); // 0x7729F0
	}
	// Each building type is passed (in ECX) to 0x465CB0, whose body is a
	// lone `ret`: nothing happens.
	ReadEach(TerrainTypeClass::Array, ini);        // 0xA8E318
	ReadEach(SmudgeTypeClass::Array, ini);         // 0xA8EC18
	ReadEach(OverlayTypeClass::Array, ini);        // 0xA83D80
	ReadEach(ParticleTypeClass::Array, ini);       // 0xA83D98
	ReadEach(ParticleSystemTypeClass::Array, ini); // 0xA83D68
	ReadEach(VoxelAnimTypeClass::Array, ini);      // 0xA8EB28
	for (int i = 0; i < MissionControlClass::Count; ++i) {
		MissionControlClass & control = MissionControlClass::Array[i]; // 0xA8E3A8, 0x20 bytes each
		control.ArrayIndex = i; // +0x00
		control.LoadFromINI(ini); // 0x5B3760
	}
	return true;
}

#include "audio/vocclass.h"

#include <cstring>

// gamemd 0x6691E0 RulesClass::Read_AudioVisual(CCINIClass*)
bool RulesClass::Read_AudioVisual(CCINIClass * ini)
{
	// The section name is read through the pointer at 0x7F0C7C each time
	// (0x839EA8).
	static char const Section[] = "AudioVisual";
	if (ini->GetSection(Section) == nullptr) { // 0x526810
		return false;
	}
	char name[0x80];
	// A sound: the index of the sound named (VocClass::FindIndex,
	// 0x7514D0); an empty value (default the empty string at 0x889F64) or
	// a name of no sound (-1) leaves the field.
	auto const sound = [&](char const * key, int & field) {
		int value = field;
		if (ini->ReadString(Section, key, "", name, sizeof(name)) != 0) { // 0x528A10
			int const index = VocClass::FindIndex(name);
			if (index != -1) {
				value = index;
			}
		}
		field = value;
	};
	// An animation: the type named so (made when there is none; null for
	// "none"); an empty value leaves the field.
	auto const anim = [&](char const * key, AnimTypeClass *& field) {
		if (ini->ReadString(Section, key, "", name, sizeof(name)) != 0) {
			field = AnimTypeClass::FindOrAllocate(name); // 0x428B80
		}
	};
	// A list of animations: every comma-separated name read (strtok,
	// 0x7C9CC2) that gives a type, in order, into a new list (0x525250,
	// 0x5253B0) the field is assigned from; with an empty value the field
	// is assigned a copy of itself (0x5255F0). TreeFire is assigned with
	// VectorClass's operator (0x525060) and the counts, OnFire with
	// DynamicVectorClass's (0x524F20): the same. The TypeList's word at
	// +0x18, copied from the copy's (never set), stays zero here.
	auto const animList = [&](char const * key, DynamicVectorClass<AnimTypeClass *> & field) {
		if (ini->ReadString(Section, key, "", name, sizeof(name)) == 0) {
			field = DynamicVectorClass<AnimTypeClass *>(field);
			return;
		}
		DynamicVectorClass<AnimTypeClass *> list(0, nullptr);
		for (char * token = std::strtok(name, ","); token != nullptr && *token != '\0';
			token = std::strtok(nullptr, ",")) {
			AnimTypeClass * type = AnimTypeClass::FindOrAllocate(token);
			if (type != nullptr) {
				list.AddItem(type);
			}
		}
		field = DynamicVectorClass<AnimTypeClass *>(list);
	};
	// A list of sounds: read by the INI's TypeList<int> reader
	// (INIClass::ReadSoundList, 0x525430), the field's copy (0x477B60 and
	// the counts) given as the default, then assigned from the answer
	// (0x478720 and the counts). The TypeList's word at +0x18, copied from
	// the answer, which 0x525430 leaves unset, stays zero here.
	auto const soundList = [&](char const * key, TypeList<int> & field) {
		TypeList<int> const defaults(field);
		TypeList<int> list;
		field = *ini->ReadSoundList(&list, Section, key, defaults);
	};
	// An extra light: read as a fraction (the default the field / 1000,
	// divided toward zero), kept in thousandths (times 1000.0 at
	// 0x7E4658, _ftol).
	auto const light = [&](char const * key, int & field) {
		double const value = ini->ReadDouble(Section, key, static_cast<double>(field / 1000));
		field = FPU::Ftol(FPU::Chop_Multiply(value, 1000.0));
	};
	// A colour: three bytes (CCINIClass::Read3Bytes, 0x474B50), the field
	// the default.
	auto const color = [&](char const * key, ColorStruct & field) {
		unsigned char bytes[3];
		ini->Read3Bytes(bytes, Section, key, reinterpret_cast<unsigned char const *>(&field));
		field.R = bytes[0];
		field.G = bytes[1];
		field.B = bytes[2];
	};

	DetailMinFrameRateNormal = ini->ReadInteger(Section, "DetailMinFrameRateNormal", DetailMinFrameRateNormal); // +0x0
	DetailMinFrameRateMovie = ini->ReadInteger(Section, "DetailMinFrameRateMovie", DetailMinFrameRateMovie); // +0x4
	DetailBufferZoneWidth = ini->ReadInteger(Section, "DetailBufferZoneWidth", DetailBufferZoneWidth); // +0x8
	PoseDir = ini->ReadInteger(Section, "PoseDir", PoseDir);             // +0x44
	// +0x48: read as one of 8 facings, kept as one of 256 (sar 5, shl 5).
	DeployDir = ini->ReadInteger(Section, "DeployDir", DeployDir >> 5) << 5;
	anim("DropPodPuff", DropPodPuff);                                    // +0x4C
	WaypointAnimationSpeed = ini->ReadInteger(Section, "WaypointAnimationSpeed", WaypointAnimationSpeed); // +0x50
	anim("VeinAttack", VeinAttack);                                      // +0xE8
	sound("DigSound", DigSound);                                         // +0x174
	sound("GUIMainButtonSound", GUIMainButtonSound);                     // +0x188
	sound("GUIBuildSound", GUIBuildSound);                               // +0x18C
	sound("GUITabSound", GUITabSound);                                   // +0x190
	sound("GUIOpenSound", GUIOpenSound);                                 // +0x194
	sound("GUICloseSound", GUICloseSound);                               // +0x198
	sound("GUIMoveOutSound", GUIMoveOutSound);                           // +0x19C
	sound("GUIMoveInSound", GUIMoveInSound);                             // +0x1A0
	sound("GUIComboOpenSound", GUIComboOpenSound);                       // +0x1A4
	sound("GUIComboCloseSound", GUIComboCloseSound);                     // +0x1A8
	sound("GUICheckboxSound", GUICheckboxSound);                         // +0x1AC
	sound("ScoreAnimSound", ScoreAnimSound);                             // +0x1B0
	sound("CheerSound", CheerSound);                                     // +0x1C8
	sound("DefaultChronoSound", DefaultChronoSound);                     // +0x1D0
	sound("StartPlanningModeSound", StartPlanningModeSound);             // +0x1D4
	sound("EndPlanningModeSound", EndPlanningModeSound);                 // +0x1E0
	sound("CrateMoneySound", CrateMoneySound);                           // +0x1E4
	sound("CrateRevealSound", CrateRevealSound);                         // +0x1E8
	sound("CrateFireSound", CrateFireSound);                             // +0x1EC
	sound("CrateArmourSound", CrateArmourSound);                         // +0x1F0
	sound("CrateSpeedSound", CrateSpeedSound);                           // +0x1F4
	sound("CrateUnitSound", CrateUnitSound);                             // +0x1F8
	sound("CratePromoteSound", CratePromoteSound);                       // +0x1FC
	sound("ImpactWaterSound", ImpactWaterSound);                         // +0x200
	sound("ImpactLandSound", ImpactLandSound);                           // +0x204
	sound("SinkingSound", SinkingSound);                                 // +0x208
	sound("ChronoInSound", ChronoInSound);                               // +0x218
	sound("ChronoOutSound", ChronoOutSound);                             // +0x21C
	sound("BombTickingSound", BombTickingSound);                         // +0x20C
	sound("BombAttachSound", BombAttachSound);                           // +0x210
	sound("YuriMindControlSound", YuriMindControlSound);                 // +0x214
	sound("AddPlanningModeCommandSound", AddPlanningModeCommandSound);   // +0x1D8
	sound("ExecutePlanSound", ExecutePlanSound);                         // +0x1DC
	sound("PlaceBeaconSound", PlaceBeaconSound);                         // +0x1CC
	sound("BuildingGarrisonedSound", BuildingGarrisonedSound);           // +0x1BC
	sound("BuildingAbandonedSound", BuildingAbandonedSound);             // +0x1C0
	sound("BuildingRepairedSound", BuildingRepairedSound);               // +0x1C4
	sound("BaseUnderAttackSound", BaseUnderAttackSound);                 // +0x184
	sound("UpgradeVeteranSound", UpgradeVeteranSound);                   // +0x228
	sound("UpgradeEliteSound", UpgradeEliteSound);                       // +0x22C
	sound("VoiceIFVRepair", VoiceIFVRepair);                             // +0x230
	sound("SlavesFreeSound", SlavesFreeSound);                           // +0x234
	sound("SlaveMinerDeploySound", SlaveMinerDeploySound);               // +0x238
	sound("SlaveMinerUndeploySound", SlaveMinerUndeploySound);           // +0x23C
	sound("BunkerWallsUpSound", BunkerWallsUpSound);                     // +0x240
	sound("BunkerWallsDownSound", BunkerWallsDownSound);                 // +0x244
	sound("RepairBridgeSound", RepairBridgeSound);                       // +0x248
	sound("PsychicDominatorActivateSound", PsychicDominatorActivateSound); // +0x24C
	sound("GeneticMutatorActivateSound", GeneticMutatorActivateSound);   // +0x250
	sound("PsychicRevealActivateSound", PsychicRevealActivateSound);     // +0x254
	sound("MasterMindOverloadDeathSound", MasterMindOverloadDeathSound); // +0x258
	sound("AirstrikeAbortSound", AirstrikeAbortSound);                   // +0x25C
	sound("AirstrikeAttackVoice", AirstrikeAttackVoice);                 // +0x260
	sound("MindClearedSound", MindClearedSound);                         // +0x264
	sound("EnterGrinderSound", EnterGrinderSound);                       // +0x268
	// LIBRARY Beta4 (NPatch Extended): no longer read (slots it reuses).
	if (!(Library::Points && Library::Beta4::Withdrawn())) {
		sound("LeaveGrinderSound", LeaveGrinderSound); // +0x26C
	}
	sound("EnterBioReactorSound", EnterBioReactorSound);                 // +0x270
	sound("LeaveBioReactorSound", LeaveBioReactorSound);                 // +0x274
	sound("ActivateSound", ActivateSound);                               // +0x278
	sound("DeactivateSound", DeactivateSound);                           // +0x27C
	sound("SpyPlaneCamera", SpyPlaneCamera);                             // +0x280
	sound("LetsDoTheTimeWarpOutAgain", LetsDoTheTimeWarpOutAgain);       // +0x284
	sound("LetsDoTheTimeWarpInAgain", LetsDoTheTimeWarpInAgain);         // +0x288
	sound("DiskLaserChargeUp", DiskLaserChargeUp);                       // +0x28C
	SpyPlaneCameraFrames = ini->ReadInteger(Section, "SpyPlaneCameraFrames", SpyPlaneCameraFrames); // +0x290
	sound("CreateUnitSound", CreateUnitSound);                           // +0x178
	sound("CreateInfantrySound", CreateInfantrySound);                   // +0x17C
	sound("CreateAircraftSound", CreateAircraftSound);                   // +0x180
	sound("IFVTransformSound", IFVTransformSound);                       // +0x1B4
	sound("PsychicSensorDetectSound", PsychicSensorDetectSound);         // +0x1B8
	sound("SpySatActivationSound", SpySatActivationSound);               // +0x220
	sound("SpySatDeactivationSound", SpySatDeactivationSound);           // +0x224
	anim("Dig", Dig);                                                    // +0x294
	anim("AtmosphereEntry", AtmosphereEntry);                            // +0x354
	sound("GateUp", GateUp);                                             // +0x404
	sound("GateDown", GateDown);                                         // +0x408
	ShroudGrow = ini->ReadBool(Section, "ShroudGrow", ShroudGrow);       // +0x17F0
	ScrollMultiplier = ini->ReadDouble(Section, "ScrollMultiplier", ScrollMultiplier); // +0x5B8
	ShakeScreen = ini->ReadInteger(Section, "ShakeScreen", ShakeScreen); // +0x5C8
	sound("CloakSound", CloakSound);                                     // +0x6A0
	sound("SellSound", SellSound);                                       // +0x6A4
	sound("GameClosed", GameClosed);                                     // +0x6A8
	sound("IncomingMessage", IncomingMessage);                           // +0x6AC
	sound("MessageCharTyped", MessageCharTyped);                         // +0x6C4
	sound("SystemError", SystemError);                                   // +0x6B0
	sound("OptionsChanged", OptionsChanged);                             // +0x6B4
	sound("GameForming", GameForming);                                   // +0x6B8
	sound("PlayerLeft", PlayerLeft);                                     // +0x6BC
	sound("PlayerJoined", PlayerJoined);                                 // +0x6C0
	sound("Construction", Construction);                                 // +0x6C8
	soundList("CreditTicks", CreditTicks);                               // +0x6CC
	sound("BuildingDieSound", BuildingDieSound);                         // +0x6E8
	sound("BuildingSlam", BuildingSlam);                                 // +0x6EC
	sound("RadarOn", RadarOn);                                           // +0x6F0
	sound("RadarOff", RadarOff);                                         // +0x6F4
	sound("MovieOn", MovieOn);                                           // +0x6F8
	sound("MovieOff", MovieOff);                                         // +0x6FC
	sound("ScoldSound", ScoldSound);                                     // +0x700
	sound("TeslaCharge", TeslaCharge);                                   // +0x704
	sound("TeslaZap", TeslaZap);                                         // +0x708
	sound("BuildingDamageSound", BuildingDamageSound);                   // +0x714
	sound("ChuteSound", ChuteSound);                                     // +0x71C
	sound("GenericClick", GenericClick);                                 // +0x70C
	sound("GenericBeep", GenericBeep);                                   // +0x710
	sound("BuildingDrop", BuildingDrop);                                 // +0x7C0
	sound("StopSound", StopSound);                                       // +0x720
	sound("GuardSound", GuardSound);                                     // +0x724
	sound("ScatterSound", ScatterSound);                                 // +0x728
	sound("StormSound", StormSound);                                     // +0x730
	soundList("LightningSounds", LightningSounds);                       // +0x734
	sound("ShellButtonSlideSound", ShellButtonSlideSound);               // +0x750
	animList("TreeFire", TreeFire);                                      // +0xB90
	animList("OnFire", OnFire);                                          // +0xB74
	anim("Smoke", Smoke);                                                // +0xBAC
	anim("Smoke", Smoke_);                                               // +0xBB0; the key "Smoke" again
	EliteFlashTimer = ini->ReadInteger(Section, "EliteFlashTimer", EliteFlashTimer); // +0xBE8
	anim("SmallFire", SmallFire);                                        // +0xBDC
	anim("LargeFire", LargeFire);                                        // +0xBE0
	AllyReveal = ini->ReadBool(Section, "AllyReveal", AllyReveal);       // +0x17E7
	unknown_double_16F8 = 1.0;                                           // +0x16F8, set before the conditions are read
	ConditionRed = ini->ReadDouble(Section, "ConditionRed", ConditionRed); // +0x1708
	ConditionYellow = ini->ReadDouble(Section, "ConditionYellow", ConditionYellow); // +0x1700
	DropZoneRadius = ini->ReadLeptons(Section, "DropZoneRadius", DropZoneRadius); // +0x14BC; 0x474620
	EnemyHealth = ini->ReadBool(Section, "EnemyHealth", EnemyHealth);    // +0x17E6
	Gravity = ini->ReadInteger(Section, "Gravity", Gravity);             // +0x16B8
	IdleActionFrequency = ini->ReadDouble(Section, "IdleActionFrequency", IdleActionFrequency); // +0x1710
	MessageDelay = ini->ReadDouble(Section, "MessageDelay", MessageDelay); // +0x14C0
	MovieTime = ini->ReadDouble(Section, "MovieTime", MovieTime);        // +0x1770
	NamedCivilians = ini->ReadBool(Section, "NamedCivilians", NamedCivilians); // +0x17EA
	SavourDelay = ini->ReadDouble(Section, "SavourDelay", SavourDelay);  // +0x14C8
	ShroudRate = ini->ReadDouble(Section, "ShroudRate", ShroudRate);     // +0x1640
	FogRate = ini->ReadDouble(Section, "FogRate", FogRate);              // +0x1648
	VeinGrowthRate = ini->ReadDouble(Section, "VeinGrowthRate", VeinGrowthRate); // +0x1658
	IceGrowthRate = ini->ReadDouble(Section, "IceGrowthRate", IceGrowthRate); // +0x1650
	IceSolidifyFrameTime = ini->ReadInteger(Section, "IceSolidifyFrameTime", IceSolidifyFrameTime); // +0x1660
	// IceCrackSounds is emptied first (slot 3, Clear), so its default is
	// the empty list.
	IceCrackSounds.Clear();
	soundList("IceCrackSounds", IceCrackSounds);                         // +0x648
	AmbientChangeRate = ini->ReadDouble(Section, "AmbientChangeRate", AmbientChangeRate); // +0x1668
	AmbientChangeStep = ini->ReadDouble(Section, "AmbientChangeStep", AmbientChangeStep); // +0x1670
	SpeakDelay = ini->ReadDouble(Section, "SpeakDelay", SpeakDelay);     // +0x16A8
	TimerWarning = ini->ReadDouble(Section, "TimerWarning", TimerWarning); // +0x1680
	light("ExtraUnitLight", ExtraUnitLight);                             // +0x17D4
	light("ExtraInfantryLight", ExtraInfantryLight);                     // +0x17D8
	light("ExtraAircraftLight", ExtraAircraftLight);                     // +0x17DC
	color("LocalRadarColor", LocalRadarColor);                           // +0x1860
	color("LineTrailColorOverride", LineTrailColorOverride);             // +0x1863
	color("ChronoBeamColor", ChronoBeamColor);                           // +0x1866
	color("MagnaBeamColor", MagnaBeamColor);                             // +0x1869
	OreTwinkleChance = ini->ReadInteger(Section, "OreTwinkleChance", OreTwinkleChance); // +0x186C
	LaserTargetColor = ini->ReadInteger(Section, "LaserTargetColor", LaserTargetColor); // +0x18A4
	IronCurtainColor = ini->ReadInteger(Section, "IronCurtainColor", IronCurtainColor); // +0x18A8
	BerserkColor = ini->ReadInteger(Section, "BerserkColor", BerserkColor); // +0x18AC
	ForceShieldColor = ini->ReadInteger(Section, "ForceShieldColor", ForceShieldColor); // +0x18B0
	// The rocking coefficients are floats (fld, fstp DWORD).
	DirectRockingCoefficient = FPU::Chop_To_Float(
		ini->ReadDouble(Section, "DirectRockingCoefficient", DirectRockingCoefficient)); // +0x18B4
	FallBackCoefficient = FPU::Chop_To_Float(ini->ReadDouble(Section, "FallBackCoefficient", FallBackCoefficient)); // +0x18B8
	return true;
}
