// INIClass's integer-list reader and its class-id reader (wave 15a).

#include "ini/iniclass.h"

#include "library/gamma1.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/vectorclass.h"
#include "text/strtrim.h"

#include <cstdlib>
#include <cstring>

// gamemd 0x475D70 INIClass::ReadIntegerList(char const *, char const *, TypeList<int>) (?)
TypeList<int> * INIClass::ReadIntegerList(TypeList<int> * result, char const * section,
	char const * key, TypeList<int> const & defaults)
{
	// LIBRARY Gamma1 list lengths (0.1): up to 2,047 characters.
	char buffer[Library::Points ? 0x800 : 512];
	int size = 512;
	if constexpr (Library::Points) {
		size = Library::Gamma1::List_Size(size);
	}
	if (ReadString(section, key, "", buffer, size) == 0) { // 0x889F64; 0x528A10
		// A vector made empty (no storage, initialized), given the
		// defaults' storage by VectorClass's assignment (0x478720), then
		// their Count and CapacityIncrement.
		*result = defaults;
		return result;
	}
	// A local list (VectorClass(0, null), 0x477BE0; growth 10), filled
	// with AddItem in line.
	DynamicVectorClass<int> list(0, nullptr);
	list.CapacityIncrement = 10;
	// The C runtime's strtok (0x7C9CC2) with "," (0x817F70) and atoi
	// (0x7C9BFD).
	for (char * piece = std::strtok(buffer, ","); piece != nullptr && *piece != '\0'; piece = std::strtok(nullptr, ",")) {
		list.AddItem(std::atoi(piece));
	}
	// The answer is a copy of the list (0x477B60 and the two counts); the
	// list is freed.
	*result = list;
	return result;
}

namespace {

// The value of one hexadecimal digit, or -1.
int HexDigit(char c)
{
	if (c >= '0' && c <= '9') {
		return c - '0';
	}
	if (c >= 'a' && c <= 'f') {
		return c - 'a' + 10;
	}
	if (c >= 'A' && c <= 'F') {
		return c - 'A' + 10;
	}
	return -1;
}

// `count` hexadecimal digits of `text` as a number; false at any other
// character.
bool ReadHex(char const * text, int count, unsigned int & value)
{
	value = 0;
	for (int i = 0; i < count; ++i) {
		int const digit = HexDigit(text[i]);
		if (digit < 0) {
			return false;
		}
		value = (value << 4) | static_cast<unsigned int>(digit);
	}
	return true;
}

// Not a game function: ole32's CLSIDFromString as the game calls it (after
// MultiByteToWideChar with code page 0 and MB_PRECOMPOSED). Only the
// registry form converts here: exactly 38 characters, "{", 8 digits, "-",
// 4, "-", 4, "-", 4, "-", 12, "}". Modelling: any other text is a ProgID
// to Windows, looked up in the registry (CLSIDFromProgID); there is no
// registry here, so it fails like an unknown ProgID.
bool ClassIdFromString(char const * text, ClassID & id)
{
	if (std::strlen(text) != 38 || text[0] != '{' || text[9] != '-' || text[14] != '-' || text[19] != '-'
		|| text[24] != '-' || text[37] != '}') {
		return false;
	}
	unsigned int data1 = 0;
	unsigned int data2 = 0;
	unsigned int data3 = 0;
	if (!ReadHex(text + 1, 8, data1) || !ReadHex(text + 10, 4, data2) || !ReadHex(text + 15, 4, data3)) {
		return false;
	}
	// Data4: two bytes before the fourth dash, six after it.
	static int const at[8] = {20, 22, 25, 27, 29, 31, 33, 35};
	unsigned char data4[8];
	for (int i = 0; i < 8; ++i) {
		unsigned int byte = 0;
		if (!ReadHex(text + at[i], 2, byte)) {
			return false;
		}
		data4[i] = static_cast<unsigned char>(byte);
	}
	id.Data1 = data1;
	id.Data2 = static_cast<unsigned short>(data2);
	id.Data3 = static_cast<unsigned short>(data3);
	std::memcpy(id.Data4, data4, sizeof data4);
	return true;
}

} // namespace

// gamemd 0x527920 INIClass::ReadClassID(char const *, char const *, CLSID) (?)
ClassID INIClass::ReadClassID(char const * section, char const * key, ClassID defaultValue)
{
	if (section == nullptr || key == nullptr) {
		return defaultValue;
	}
	// The value, as ReadString's lookup finds it (the cached section, then
	// the key's CRC); the empty string at 0x889F64 when there is none.
	char const * value = "";
	if (INISection * const found = FindSection(section)) {
		INIEntry * const entry = FindEntry(found, key);
		if (entry != nullptr && entry->Value != nullptr) {
			value = entry->Value;
		}
	}
	char buffer[128];
	std::strncpy(buffer, value, 0x80);
	buffer[127] = '\0';
	strtrim(buffer); // 0x727CF0
	if (buffer[0] != '\0') {
		ClassID id{};
		if (ClassIdFromString(buffer, id)) {
			return id;
		}
	}
	return defaultValue;
}

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "rules/movies.h"
#include "rules/powerups.h"
#include "side/sideclass.h"

// gamemd 0x4759F0 INIClass::ReadPowerup(const char*, const char*, int)
int INIClass::ReadPowerup(char const * section, char const * key, int defaultValue)
{
	char buffer[0x80];
	if (ReadString(section, key, "", buffer, sizeof(buffer)) != 0) { // 0x889F64
		return Powerups::FindIndex(buffer); // 0x48DE70
	}
	return defaultValue;
}

// gamemd 0x4757D0 INIClass::ReadMovie(const char*, const char*, int)
int INIClass::ReadMovie(char const * section, char const * key, int defaultValue)
{
	char buffer[0x80];
	if (ReadString(section, key, "", buffer, sizeof(buffer)) != 0) { // 0x889F64
		int const index = Movies::FindIndex(buffer); // 0x48DF30
		if (index != -1) {
			return index;
		}
	}
	return defaultValue;
}

// gamemd 0x475260 INIClass::ReadHousesList(const char*, const char*, int)
unsigned int INIClass::ReadHousesList(char const * section, char const * key, unsigned int defaultValue)
{
	// LIBRARY Gamma1 list lengths (0.1): up to 2,047 characters.
	char buffer[Library::Points ? 0x800 : 0x80];
	int size = 0x80;
	if constexpr (Library::Points) {
		size = Library::Gamma1::List_Size(size);
	}
	if (ReadString(section, key, "", buffer, size) == 0) { // 0x889F64
		return defaultValue;
	}
	unsigned int houses = 0;
	// Unlike the list readers, an empty piece does not end the loop (only
	// strtok's null does; strtok never answers an empty piece).
	for (char * piece = std::strtok(buffer, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		// The index's low byte, masked to the shift's five bits.
		unsigned char const index = static_cast<unsigned char>(HouseClass::FindIndexByName(piece)); // 0x50C170
		houses |= 1u << (index & 0x1F);
	}
	return houses;
}

// gamemd 0x4767C0 INIClass::ReadHouseTypeList(char const *, char const *, TypeList<int>) (?)
TypeList<int> * INIClass::ReadHouseTypeList(TypeList<int> * result, char const * section,
	char const * key, TypeList<int> const & defaults)
{
	// LIBRARY Gamma1 list lengths (0.1): up to 2,047 characters.
	char buffer[Library::Points ? 0x800 : 128];
	int size = 128;
	if constexpr (Library::Points) {
		size = Library::Gamma1::List_Size(size);
	}
	if (ReadString(section, key, "", buffer, size) == 0) { // 0x889F64; 0x528A10
		// A copy of the defaults (0x477B60 and their Count and
		// CapacityIncrement).
		*result = defaults;
		return result;
	}
	// A local list (VectorClass(0, null), 0x477BE0; growth 10), filled
	// with AddItem in line.
	DynamicVectorClass<int> list(0, nullptr);
	list.CapacityIncrement = 10;
	for (char * piece = std::strtok(buffer, ","); piece != nullptr && *piece != '\0'; piece = std::strtok(nullptr, ",")) {
		int const country = HouseTypeClass::FindIndexOfName(piece); // 0x5117D0
		if (country != -1) {
			list.AddItem(country);
			continue;
		}
		int const side = SideClass::FindIndex(piece); // 0x6A46D0
		if (side != -1) {
			// SideClass::Array's items (0x8B4124) read unchecked; the side's
			// house types (Items +0x9C, Count +0xA8) appended in order.
			SideClass const * const found = SideClass::Array.Items[side];
			for (int i = 0; i < found->HouseTypes.Count; ++i) {
				list.AddItem(found->HouseTypes.Items[i]);
			}
		}
	}
	// The answer is a copy of the list (0x477B60 and the two counts); the
	// list is freed.
	*result = list;
	return result;
}

#include "runtime/fpu.h"

// gamemd 0x476340 INIClass::Read3Floats(char const *, char const *, float const *) (?)
float * INIClass::Read3Floats(float * result, char const * section, char const * key, float const * defaultValue)
{
	char buffer[512];
	if (ReadString(section, key, "", buffer, sizeof buffer) == 0) { // 0x889F64
		result[0] = defaultValue[0];
		result[1] = defaultValue[1];
		result[2] = defaultValue[2];
		return result;
	}
	// strtok (0x7C9CC2) with "," and the host's atof (0x7C9D66, see
	// ledger/library.tsv), each stored with fstp DWORD under the game's
	// chopping. A missing piece (fewer than three) is handed to atof as
	// null.
	auto const next = [](char * from) -> double {
		char const * const piece = std::strtok(from, ",");
		if constexpr (Fixes::Enabled) {
			// FIX ReadThreeFloatsMissingPiece: the executable hands atof a
			// null piece when there are fewer than three (a fault); this
			// reads 0 for it.
			if (piece == nullptr) {
				return 0.0;
			}
		}
		return FPU::Atof(piece);
	};
	double const x = next(buffer);
	double const y = next(nullptr);
	double const z = next(nullptr);
	result[0] = FPU::Chop_To_Float(x);
	result[1] = FPU::Chop_To_Float(y);
	result[2] = FPU::Chop_To_Float(z);
	return result;
}

// gamemd 0x474810 INIClass::ReadPercent256(char const *, char const *, int) (?)
int INIClass::ReadPercent256(char const * section, char const * key, int defaultValue)
{
	int percent = ReadInteger(section, key, -1); // 0x5276D0
	if (percent == -1) {
		return defaultValue;
	}
	if (percent >= 100) {
		percent = 100;
	}
	if (percent <= 0) {
		percent = 0;
	}
	int const value = (percent << 8) / 100; // signed division, truncated
	return value >= 255 ? 255 : value;
}

#include "buildingtype/buildingtypeclass.h"
#include "platform/stricmp.h"

// gamemd 0x4770E0 INIClass::GetPrerequisites(TypeList<int>*, INIClass*, const char*, const char*, TypeList<int>)
TypeList<int> * INIClass::GetPrerequisites(TypeList<int> * result, INIClass * ini,
	char const * section, char const * key, TypeList<int> const & defaults)
{
	// LIBRARY Gamma1 list lengths (0.1): up to 2,047 characters.
	char buffer[Library::Points ? 0x800 : 0x80];
	int size = 0x80;
	if constexpr (Library::Points) {
		size = Library::Gamma1::List_Size(size);
	}
	if (ini->ReadString(section, key, "", buffer, size) == 0) { // 0x889F64; 0x528A10
		// A copy of the defaults (0x4777B0); the by-value defaults are freed.
		*result = defaults;
		return result;
	}
	// A local list (0x477DB0 with 0 and null, growth 10, the TypeList's
	// vtable), filled with AddItem in line but for the building indices
	// (0x477EC0).
	DynamicVectorClass<int> list(0, nullptr);
	for (char * piece = std::strtok(buffer, ","); piece != nullptr && *piece != '\0'; piece = std::strtok(nullptr, ",")) {
		// The generic names (_stricmp, 0x7C8D20; the strings at 0x81C030,
		// 0x81C028, 0x81C01C, 0x81C014, 0x81C1C8 and 0x81C1C0), each tested
		// in turn. A building name is looked up only when none matched;
		// PROC's own test is what that lookup hangs on (its else).
		bool generic = false;
		if (Platform_Stricmp(piece, "POWER") == 0) {
			list.AddItem(-1);
			generic = true;
		}
		if (Platform_Stricmp(piece, "FACTORY") == 0) {
			list.AddItem(-2);
			generic = true;
		}
		if (Platform_Stricmp(piece, "BARRACKS") == 0) {
			list.AddItem(-3);
			generic = true;
		}
		if (Platform_Stricmp(piece, "RADAR") == 0) {
			list.AddItem(-4);
			generic = true;
		}
		if (Platform_Stricmp(piece, "TECH") == 0) {
			list.AddItem(-5);
			generic = true;
		}
		if (Platform_Stricmp(piece, "PROC") == 0) {
			list.AddItem(-6);
		} else if (!generic) {
			int const index = BuildingTypeClass::FindIndex(piece); // 0x45E7B0
			if (index != -1) {
				list.AddItem(index);
			}
		}
	}
	// The answer is a copy of the list (0x4779E0, then the TypeList's
	// vtable); the list and the by-value defaults are freed.
	*result = list;
	return result;
}

#include "types/technotypeclass.h"

// gamemd 0x4764F0 INIClass::ReadTechnoTypeList(TypeList<TechnoTypeClass*>*, const char*, const char*, TypeList<TechnoTypeClass*>) (?)
TypeList<TechnoTypeClass *> * INIClass::ReadTechnoTypeList(TypeList<TechnoTypeClass *> * result,
	char const * section, char const * key, TypeList<TechnoTypeClass *> const & defaults)
{
	// LIBRARY Gamma1 list lengths (0.1): up to 2,047 characters.
	char buffer[Library::Points ? 0x800 : 0x200];
	int size = 0x200;
	if constexpr (Library::Points) {
		size = Library::Gamma1::List_Size(size);
	}
	if (ReadString(section, key, "", buffer, size) == 0) { // 0x889F64; 0x528A10
		// An empty vector given a copy of the defaults (0x4787E0) and their
		// Count and CapacityIncrement; the by-value defaults are freed.
		*result = defaults;
		return result;
	}
	// A local list (0x478790 with 0 and null, growth 10), filled with
	// AddItem in line.
	DynamicVectorClass<TechnoTypeClass *> list(0, nullptr);
	list.CapacityIncrement = 10;
	for (char * piece = std::strtok(buffer, ","); piece != nullptr && *piece != '\0'; piece = std::strtok(nullptr, ",")) { // 0x7C9CC2
		// TechnoTypeClass::Array (Items 0xA8EB04, Count 0xA8EB10, read
		// again on every step): the first type whose ID (+0x24) matches.
		for (int i = 0; i < TechnoTypeClass::Array.Count; ++i) {
			if (Platform_Stricmp(piece, TechnoTypeClass::Array.Items[i]->ID) == 0) { // 0x7C8D20
				list.AddItem(TechnoTypeClass::Array.Items[i]);
				break;
			}
		}
	}
	// The answer is a copy of the list (0x477F40 and the two counts); the
	// list and the by-value defaults are freed.
	*result = list;
	return result;
}

#include "particle/particletypeclass.h" // the colour vectors' specializations

// gamemd 0x476B20 INIClass::ReadColorList(TypeList<RGBClass>*, const char*, const char*, TypeList<RGBClass>) (?)
TypeList<ColorStruct> * INIClass::ReadColorList(TypeList<ColorStruct> * result,
	char const * section, char const * key, TypeList<ColorStruct> const & defaults)
{
	// LIBRARY Gamma1 list lengths (0.1): up to 2,047 characters.
	char buffer[Library::Points ? 0x800 : 0x200];
	int size = 0x200;
	if constexpr (Library::Points) {
		size = Library::Gamma1::List_Size(size);
	}
	if (ReadString(section, key, "", buffer, size) == 0) { // 0x889F64; 0x528A10
		// An empty vector given a copy of the defaults (0x4788E0) and their
		// Count and CapacityIncrement; the by-value defaults are freed.
		*result = defaults;
		return result;
	}
	// A local list (0x478850 with 0 and null, growth 10), filled with
	// AddItem in line.
	DynamicVectorClass<ColorStruct> list(0, nullptr);
	list.CapacityIncrement = 10;
	char * piece = std::strtok(buffer, ","); // 0x7C9CC2
	while (piece != nullptr && *piece != '\0') {
		// The first piece past its first character ("(r"); the low bytes of
		// the numbers (atoi, 0x7C9BFD).
		ColorStruct color{0, 0, 0};
		color.R = static_cast<unsigned char>(std::atoi(piece + 1));
		bool complete = true;
		piece = std::strtok(nullptr, ",");
		if (piece == nullptr || *piece == '\0') {
			complete = false;
		} else {
			color.G = static_cast<unsigned char>(std::atoi(piece));
		}
		piece = std::strtok(nullptr, ",");
		if (piece != nullptr && *piece != '\0') {
			// The last character ("b)") is cut first.
			piece[std::strlen(piece) - 1] = '\0';
			color.B = static_cast<unsigned char>(std::atoi(piece));
			if (complete) {
				list.AddItem(color);
			}
		}
		piece = std::strtok(nullptr, ",");
	}
	// The answer is a copy of the list (0x478220 and the two counts); the
	// list and the by-value defaults are freed.
	*result = list;
	return result;
}
