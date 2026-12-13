// INIClass: the readers and the writer of game-type names (countries,
// sides, colour schemes) (wave 12b, middle range).

#include "ini/iniclass.h"

#include "abstract/abstractclass.h"
#include "convert/colorscheme.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "rules/powerups.h"
#include "side/sideclass.h"
#include "library/alpha8.h"
#include "library/library.h"
#include "text/stricmp.h"
#include "types/warheadtypeclass.h"

#include <cstring>

namespace {

// The empty default string the readers pass (the zero byte at 0x889F64).
char const EmptyDefault[] = "";

// The armor names by armor type (the pointer table at 0x7E5210).
char const * const ArmorTypeNames[11] = {
	"none", "flak", "plate", "light", "medium", "heavy", "wood", "steel", "concrete", "special_1", "special_2",
};

} // namespace

// gamemd 0x475540 INIClass::ReadHouseType(const char*, const char*, int)
int INIClass::ReadHouseType(char const * section, char const * key, int defaultValue)
{
	char buffer[0x80];
	if (ReadString(section, key, EmptyDefault, buffer, sizeof(buffer)) == 0) { // 0x528A10
		return defaultValue;
	}
	int const slot = HouseClass::GetPlayerAtFromString(buffer); // 0x510FB0
	if (HouseClass::Index_IsMP(slot)) {                         // 0x510F60
		return slot;
	}
	int const index = HouseTypeClass::FindIndexOfName(buffer); // 0x5117D0
	if (index != -1) {
		return index;
	}
	// A country of that ID is made (0x1B0 bytes, 0x5113F0); a failed
	// allocation is searched for as null.
	HouseTypeClass * const made = GameNew<HouseTypeClass>(buffer);
	for (int i = 0; i < HouseTypeClass::Array.Count; ++i) {
		if (HouseTypeClass::Array.Items[i] == made) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x475610 INIClass::WriteHouseType(const char*, const char*, int)
void INIClass::WriteHouseType(char const * section, char const * key, int value)
{
	// The buffer starts as "<none>" (0x817474), which an index outside
	// the array (or -1) writes.
	char buffer[0x80];
	std::strcpy(buffer, "<none>");
	if (HouseClass::Index_IsMP(value)) { // 0x510F60
		HouseClass::GetPlayerAtName(value, buffer, 0x80); // 0x510E10
	} else if (value == -2 || value == -3) {
		std::strcpy(buffer, "<random>"); // 0x81C008
	} else if (value != -1 && value >= 0 && value < HouseTypeClass::Array.Count) {
		// The country's ID (+0x24), at most 24 characters and a terminator.
		std::strcpy(buffer, HouseTypeClass::Array.Items[value]->ID);
	}
	WriteString(section, key, buffer); // 0x528660
}

// gamemd 0x4756F0 INIClass::ReadSide(const char*, const char*, int)
int INIClass::ReadSide(char const * section, char const * key, int defaultValue)
{
	char buffer[0x80];
	if (ReadString(section, key, EmptyDefault, buffer, sizeof(buffer)) == 0) { // 0x528A10
		return defaultValue;
	}
	int const index = SideClass::FindIndex(buffer); // 0x6A46D0
	if (index != -1) {
		return index;
	}
	// A side of that ID is made (0xB4 bytes, 0x6A4550); a failed
	// allocation is searched for as null.
	SideClass * const made = GameNew<SideClass>(buffer);
	for (int i = 0; i < SideClass::Array.Count; ++i) {
		if (SideClass::Array.Items[i] == made) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x474A90 INIClass::ReadColorString(const char*, const char*, int)
int INIClass::ReadColorString(char const * section, char const * key, int defaultValue)
{
	char const * defaultName = EmptyDefault;
	if (defaultValue >= 0 && defaultValue < ColorScheme::Array.Count) {
		defaultName = ColorScheme::Array.Items[defaultValue]->ID; // +0x304
	}
	char buffer[0x20];
	ReadString(section, key, defaultName, buffer, sizeof(buffer)); // 0x528A10
	for (int i = 0; i < ColorScheme::Array.Count; ++i) {
		ColorScheme const * const scheme = ColorScheme::Array.Items[i];
		if (Game_stricmp(scheme->ID, buffer) == 0 && scheme->ShadeCount != 1) { // 0x7C8D20; +0x310
			return i;
		}
	}
	return defaultValue;
}

// gamemd 0x474620 INIClass::ReadLeptons(const char*, const char*, int) (?)
int INIClass::ReadLeptons(char const * section, char const * key, int defaultValue)
{
	double const cells = ReadDouble(section, key, -1.0); // 0x5283D0
	if (cells == -1.0) { // fcom with the double -1 at 0x7E4900
		return defaultValue;
	}
	// Times the double 256 at 0x7E1710 (exact), then _ftol's truncation.
	return FPU::Ftol(cells * 256.0);
}

// gamemd 0x4753F0 INIClass::ReadArmorType(const char*, const char*, int)
int INIClass::ReadArmorType(char const * section, char const * key, int defaultValue)
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha8 [ArmorTypes] (1.10): a custom armor as the
		// default kept by its name.
		if (char const * const custom = Library::Alpha8::Armor_Name(defaultValue)) {
			char buffer[0x80];
			ReadString(section, key, custom, buffer, sizeof(buffer));
			return ArmorType_FindIndex(buffer);
		}
	}
	// The table is indexed with the default unchecked; an index outside
	// the eleven names reads past the table there and gives the empty
	// default text here.
	char const * const defaultName = defaultValue >= 0 && defaultValue < 11 ? ArmorTypeNames[defaultValue] : EmptyDefault;
	char buffer[0x80];
	ReadString(section, key, defaultName, buffer, sizeof(buffer)); // 0x528A10
	return ArmorType_FindIndex(buffer); // 0x772A50
}

// gamemd 0x474FF0 INIClass::ReadRTTIName(const char*, const char*, AbstractType)
AbstractType INIClass::ReadRTTIName(char const * section, char const * key, AbstractType defaultValue)
{
	// YRpp: ReadFactory. GetRTTIName takes the kind in ECX alone; the two
	// words pushed before that call are ReadString's buffer and size.
	char buffer[0x20];
	ReadString(section, key, AbstractClass::GetRTTIName(defaultValue), buffer, sizeof(buffer)); // 0x40DCB0, 0x528A10
	return AbstractClass::GetRTTIType(buffer); // 0x40DCE0
}

// gamemd 0x475440 INIClass::WriteArmorType(char const *, char const *, int) (?)
bool INIClass::WriteArmorType(char const * section, char const * key, int value)
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha8 [ArmorTypes] (1.10): a custom armor by its name.
		if (char const * const custom = Library::Alpha8::Armor_Name(value)) {
			return WriteString(section, key, custom);
		}
	}
	if constexpr (Fixes::Enabled) {
		// FIX ini-armor-write-bound: the executable reads the armor names
		// (0x7E5210) at `value` unchecked, the powerup names after them
		// (0x7E523C) for 11 and on, garbage further; this writes nothing
		// (false) for a value outside the eleven armor types.
		if (value < 0 || value >= 11) {
			return false;
		}
	}
	// The table at 0x7E5210 and the one that follows it (Powerups::Effects
	// at 0x7E523C); outside both the executable takes whatever word lies
	// there as the name (null here).
	char const * name = nullptr;
	if (value >= 0 && value < 11) {
		name = ArmorTypeNames[value];
	} else if (value >= 11 && value < 11 + Powerups::Count) {
		name = Powerups::Effects[value - 11];
	}
	return WriteString(section, key, name); // 0x528660
}
