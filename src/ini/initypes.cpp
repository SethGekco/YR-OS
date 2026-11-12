// INIClass: the readers and the writer of game-type names (countries,
// sides, colour schemes) (wave 12b, middle range).

#include "ini/iniclass.h"

#include "convert/colorscheme.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "side/sideclass.h"
#include "text/stricmp.h"

#include <cstring>

namespace {

// The empty default string the readers pass (the zero byte at 0x889F64).
char const EmptyDefault[] = "";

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
