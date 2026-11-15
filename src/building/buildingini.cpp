// BuildingClass's scenario writer (wave 18b): the [Structures] section.
#include "building/buildingclass.h"

#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "runtime/fpu.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"

#include <cstdio>
#include <cstring>

namespace {

char const Section[] = "Structures"; // 0x7E3E88 -> 0x818CE8

} // namespace

// gamemd 0x44FE60 BuildingClass::WriteINI(CCINIClass*)
void BuildingClass::WriteINI(CCINIClass * ini)
{
	ini->Clear(Section, nullptr); // 0x5257C0
	for (int i = 0; i < Array.Count; ++i) { // 0xA8EB50, the count re-read each pass
		BuildingClass * const building = Array.Items[i]; // 0xA8EB44
		if (building->InLimbo || building->Type->LaserFence) { // +0x81; +0x520, +0x16BF
			continue;
		}
		building->WriteINILine(ini);
	}
}

// gamemd 0x44FEC0 BuildingClass::WriteINILine(CCINIClass*) (?)
void BuildingClass::WriteINILine(CCINIClass * ini)
{
	char key[12];
	// The id through the IRTTITypeInfo interface (its slot 4, Fetch_ID).
	std::snprintf(key, sizeof(key), "%d", Fetch_ID()); // 0x7C8EF4; 0x817F6C
	int const spotlight = Spotlight != nullptr ? static_cast<int>(Spotlight->BehaviourMode) : 0; // +0x600; +0xDC
	char const * tag = "None"; // 0x817F64
	// The tag type's name (+0x24 of the tag, +0x24 of its type); a tag
	// without a type writes "None" as well.
	if (AttachedTag != nullptr && AttachedTag->Type != nullptr) { // +0x34
		tag = AttachedTag->Type->ID;
	}
	// The facing in 256 steps, rounded (the word read as a dword; the mask
	// drops what the high half adds).
	unsigned const raw = PrimaryFacing.Current().Raw; // +0x388; 0x4C93D0
	int const facing = static_cast<int>((((raw >> 7) + 1) >> 1) & 0xFF);
	CellStruct where;
	short const y = GetMapCoords(&where)->Y; // slot 110
	short const x = GetMapCoords(&where)->X;
	// fmul 256 (0x7E1710), fadd 0.5 (0x7E1738), _ftol.
	int const health = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(GetHealthPercentage(), 256.0), 0.5)); // 0x5F5C60
	// The executable's sprintf calls have no size: 128 bytes hold every
	// line with names of their lengths; here each piece is cut at the end
	// of the buffer instead.
	char value[0x80];
	std::snprintf(value, sizeof(value), "%s,%s,%d,%d,%d,%d,%s,%d,%d,%d,%d,%d", // 0x8190E4
		Owner->PlainName, Type->ID, health, x, y, facing, tag, // +0x21C, +0x15FF4; +0x520, +0x24
		AI_Sellable, BeingProduced, HasPower, static_cast<signed char>(UpgradeLevel), spotlight); // +0x6DC, +0x6CA, +0x660, +0x702
	for (int i = 0; i < 3; ++i) {
		std::size_t const used = std::strlen(value);
		std::snprintf(value + used, sizeof(value) - used, ",%s", Upgrades[i] != nullptr ? Upgrades[i]->ID : "None"); // +0x5EC; 0x8190E0
	}
	std::size_t used = std::strlen(value);
	std::snprintf(value + used, sizeof(value) - used, ",%d", ShouldRebuild ? 1 : 0); // +0x6CB; 0x8190DC
	used = std::strlen(value);
	std::snprintf(value + used, sizeof(value) - used, ",%d", ShowRealName ? 1 : 0); // +0x6C9
	ini->WriteString(Section, key, value); // 0x528660
}
