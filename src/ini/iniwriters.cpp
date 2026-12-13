// INIClass: the writers of game-type names and lists, and the readers
// that pair with them (wave 15a, 0x474B20-0x477510 and 0x679F40).

#include "ini/iniclass.h"

#include "abstract/abstractclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "movie/movie.h"
#include "runtime/fixes.h"
#include "runtime/vectorclass.h"
#include "target/targetclass.h"
#include "theater/theater.h"
#include "theme/themeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

// The empty default string the readers pass (the zero byte at 0x889F64).
char const EmptyDefault[] = ""; // 0x889F64

// "<none>" (0x817474).
char const NoneText[] = "<none>"; // 0x817474

// The list separator (0x817F70).
char const Separator[] = ",";

// The edge names (the pointer table at 0x7E1B60; its sixth entry is null).
char const * const EdgeNames[6] = {"North", "East", "South", "West", "Air", nullptr}; // 0x7E1B60

} // namespace

// gamemd 0x474B20 INIClass::WriteColorString(const char*, const char*, int) (?)
void INIClass::WriteColorString(char const * section, char const * key, int index)
{
	// The scheme's ID (+0x304) is read without a bounds check: outside the
	// array the executable reads past it.
	if constexpr (Fixes::Enabled) {
		// FIX IniWriteColorBound: the executable reads the scheme of an
		// index outside ColorScheme::Array unchecked (past the list's
		// block); this writes the empty text (the key removed) then.
		if (index < 0 || index >= ColorScheme::Array.Count) {
			WriteString(section, key, EmptyDefault); // 0x528660
			return;
		}
	}
	WriteString(section, key, ColorScheme::Array.Items[index]->ID); // 0xB054D4; 0x528660
}

// gamemd 0x474FA0 INIClass::ReadVoxName(const char*, const char*, int)
int INIClass::ReadVoxName(char const * section, char const * key, int defaultValue)
{
	char buffer[100];
	ReadString(section, key, EmptyDefault, buffer, sizeof(buffer)); // 0x528A10; its answer is not looked at
	if (std::strlen(buffer) == 0) {
		return defaultValue;
	}
	return VoxClass::FindIndex(buffer); // 0x753250
}

// gamemd 0x4752E0 INIClass::WriteHousesList(const char*, const char*, unsigned int) (?)
bool INIClass::WriteHousesList(char const * section, char const * key, unsigned houses)
{
	// The executable joins the names in a 128-byte stack buffer with
	// strcat and no bound: more names than fit run on past it.
	if constexpr (Fixes::Enabled) {
		// FIX IniWriteHousesBound: the executable strcat's the house
		// names into a 128-byte stack buffer unbounded (many or long
		// names run past it); this keeps the text whole.
		std::string text;
		if (houses != 0) {
			for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238
				HouseClass const * const house = HouseClass::ArrayItems[i]; // 0xA8022C
				if ((houses & (1u << (house->ArrayIndex & 0x1F))) != 0) { // +0x30
					if (!text.empty()) {
						text += Separator;
					}
					text += house->PlainName; // +0x15FF4
				}
			}
			if (!text.empty()) {
				return WriteString(section, key, text.c_str()); // 0x528660
			}
		}
		return true;
	}
	char text[128]; // the executable's stack buffer
	text[0] = '\0';
	if (houses != 0) {
		for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238
			HouseClass const * const house = HouseClass::ArrayItems[i]; // 0xA8022C
			if ((houses & (1u << (house->ArrayIndex & 0x1F))) != 0) { // +0x30
				if (text[0] != '\0') {
					std::strcat(text, Separator);
				}
				std::strcat(text, house->PlainName); // +0x15FF4
			}
		}
		if (text[0] != '\0') {
			return WriteString(section, key, text); // 0x528660
		}
	}
	return true;
}

// gamemd 0x475820 INIClass::WriteMovie(const char*, const char*, unsigned int) (?)
void INIClass::WriteMovie(char const * section, char const * key, unsigned index)
{
	if (index >= static_cast<unsigned>(MovieInfo::Array.Count)) { // 0xABF3A0
		WriteString(section, key, NoneText); // 0x528660
		return;
	}
	WriteString(section, key, MovieInfo::Array.Items[index]); // 0xABF394
}

// gamemd 0x4758C0 INIClass::WriteTheater(const char*, const char*, int) (?)
void INIClass::WriteTheater(char const * section, char const * key, int index)
{
	// The table entry (0x70 bytes each from 0x7E1B78) is not checked: an
	// index outside the six theaters reads the ID past the table.
	if constexpr (Fixes::Enabled) {
		// FIX IniWriteTheaterBound: the executable writes the ID of an
		// entry outside the six theaters unchecked (the bytes past the
		// table); this writes the empty text (the key removed) then.
		if (index < 0 || index >= 6) {
			WriteString(section, key, EmptyDefault); // 0x528660
			return;
		}
	}
	WriteString(section, key, Theater::Array[index].ID); // 0x528660
}

// gamemd 0x4758F0 INIClass::ReadTheme(const char*, const char*, int)
int INIClass::ReadTheme(char const * section, char const * key, int defaultValue)
{
	char buffer[0x80];
	if (ReadString(section, key, EmptyDefault, buffer, sizeof(buffer)) != 0) { // 0x528A10
		return ThemeClass::Instance.FindIndex(buffer); // 0x721210 on 0xA83D10
	}
	return defaultValue;
}

// gamemd 0x475950 INIClass::WriteTheme(const char*, const char*, int) (?)
void INIClass::WriteTheme(char const * section, char const * key, int index)
{
	WriteString(section, key, ThemeClass::Instance.GetName(static_cast<unsigned>(index))); // 0x720940; 0x528660
}

// gamemd 0x4759D0 INIClass::WriteEdge(const char*, const char*, int) (?)
void INIClass::WriteEdge(char const * section, char const * key, int index)
{
	// The table is indexed unchecked. Its sixth entry is null, which
	// WriteString takes as an empty value (the key is removed); an index
	// outside the table reads the words around it.
	if constexpr (Fixes::Enabled) {
		// FIX IniWriteEdgeBound: the executable reads the name of an
		// index outside the six-entry table unchecked (the words around
		// it at 0x7E1B60); this writes the empty value (the key removed)
		// then.
		if (index < 0 || index >= 6) {
			WriteString(section, key, nullptr); // 0x528660
			return;
		}
	}
	WriteString(section, key, EdgeNames[index]); // 0x528660
}

// gamemd 0x475F30 INIClass::WriteIntegerList(const char*, const char*, DynamicVectorClass<int> const &) (?)
void INIClass::WriteIntegerList(char const * section, char const * key, DynamicVectorClass<int> const & list)
{
	// A 512-byte stack buffer, cleared, joined with strcat and no bound in
	// the executable: a long list runs on past it.
	if constexpr (Fixes::Enabled) {
		// FIX IniWriteIntegerListBound: the executable strcat's the
		// numbers into a 512-byte stack buffer unbounded (a long list
		// runs past it); this keeps the text whole.
		std::string text;
		for (int i = 0; i < list.Count; ++i) { // +0x10, read again on every pass
			if (!text.empty()) {
				text += Separator;
			}
			char number[12];
			std::sprintf(number, "%d", list.Items[i]); // 0x7C8EF4; 0x817F6C
			text += number;
		}
		WriteString(section, key, text.c_str()); // 0x528660
		return;
	}
	char text[512] = {}; // the executable's stack buffer
	for (int i = 0; i < list.Count; ++i) { // +0x10, read again on every pass
		if (text[0] != '\0') {
			std::strcat(text, Separator);
		}
		char number[12];
		std::sprintf(number, "%d", list.Items[i]); // 0x7C8EF4; 0x817F6C
		std::strcat(text, number);
	}
	WriteString(section, key, text); // 0x528660
}

// gamemd 0x476EB0 INIClass::GetTechnoType(const char*, const char*)
TechnoTypeClass * INIClass::GetTechnoType(char const * section, char const * key)
{
	char buffer[0x80];
	ReadString(section, key, NoneText, buffer, sizeof(buffer)); // 0x528A10
	int index = InfantryTypeClass::FindIndex(buffer); // 0x523C90
	if (index != -1) {
		return InfantryTypeClass::Array.Items[index]; // 0xA8E34C
	}
	index = UnitTypeClass::FindIndex(buffer); // 0x747370
	if (index != -1) {
		return UnitTypeClass::Array.Items[index]; // 0xA83CE4
	}
	index = AircraftTypeClass::FindIndex(buffer); // 0x41CAA0
	if (index != -1) {
		return AircraftTypeClass::Array.Items[index]; // 0xA8B21C
	}
	index = BuildingTypeClass::FindIndex(buffer); // 0x45E7B0
	if (index != -1) {
		return BuildingTypeClass::Array.Items[index]; // 0xA83C6C
	}
	return nullptr;
}

// gamemd 0x477440 INIClass::Read3Integers(const char*, const char*, int*, int*, int*) (?)
void INIClass::Read3Integers(char const * section, char const * key, int * first, int * second, int * third)
{
	char buffer[0x200] = {};
	if (ReadString(section, key, EmptyDefault, buffer, sizeof(buffer)) == 0) { // 0x528A10
		return;
	}
	char * piece = std::strtok(buffer, Separator); // 0x7C9CC2
	if (piece != nullptr) {
		*first = std::atoi(piece); // 0x7C9BFD
	}
	piece = std::strtok(nullptr, Separator);
	if (piece != nullptr) {
		*second = std::atoi(piece);
	}
	piece = std::strtok(nullptr, Separator);
	if (piece != nullptr) {
		*third = std::atoi(piece);
	}
}

// gamemd 0x477510 INIClass::Write3Integers(const char*, const char*, int, int, int) (?)
void INIClass::Write3Integers(char const * section, char const * key, int first, int second, int third)
{
	char buffer[0x200] = {};
	std::sprintf(buffer, "%d,%d,%d", first, second, third); // 0x7C8EF4; 0x8189B0
	WriteString(section, key, buffer); // 0x528660
}

// gamemd 0x679F40 INIClass::Exists(const char*, const char*)
bool INIClass::Exists(char const * section, char const * key)
{
	if (key == nullptr) {
		return GetSection(section) != nullptr; // 0x526810
	}
	return GetEntry(section, key) != nullptr; // 0x526B10
}

// gamemd 0x475030 INIClass::WriteRTTIName(const char*, const char*, AbstractType) (?)
void INIClass::WriteRTTIName(char const * section, char const * key, AbstractType type)
{
	WriteString(section, key, AbstractClass::GetRTTIName(type)); // 0x40DCB0; 0x528660
}

// gamemd 0x475460 INIClass::WriteSound(const char*, const char*, int) (?)
void INIClass::WriteSound(char const * section, char const * key, int index)
{
	// Only the low byte is compared with -1 (cmp cl, 0xFF); the whole
	// word goes to GetName.
	if (static_cast<unsigned char>(index) == 0xFF) {
		WriteString(section, key, NoneText); // 0x528660
		return;
	}
	WriteString(section, key, VocClass::GetName(index)); // 0x751590
}

// gamemd 0x476F70 INIClass::WriteTechnoType(const char*, const char*, TargetClass const &) (?)
void INIClass::WriteTechnoType(char const * section, char const * key, TargetClass const & target)
{
	TechnoTypeClass const * const type = target.As_TechnoType(); // 0x6E7330
	if (type != nullptr) {
		WriteString(section, key, type->ID); // +0x24
		return;
	}
	WriteString(section, key, NoneText); // 0x528660
}

// gamemd 0x476420 INIClass::ReadCoordinates(CoordStruct*, const char*, const char*, CoordStruct const*) (?)
CoordStruct * INIClass::ReadCoordinates(CoordStruct * result, char const * section, char const * key, CoordStruct const * defaultValue)
{
	char buffer[0x200];
	if (ReadString(section, key, EmptyDefault, buffer, sizeof(buffer)) != 0) { // 0x528A10
		// The three pieces are all read before any is stored. A missing
		// piece is atoi(null).
		auto const read = [](char const * piece) {
			if constexpr (Fixes::Enabled) {
				// FIX ReadCoordinatesMissingPiece: the executable's atoi
				// reads through the null of a missing piece and faults;
				// this reads 0.
				if (piece == nullptr) {
					return 0;
				}
			}
			return std::atoi(piece); // 0x7C9BFD
		};
		char * piece = std::strtok(buffer, Separator); // 0x7C9CC2
		int const x = read(piece);
		piece = std::strtok(nullptr, Separator);
		int const y = read(piece);
		piece = std::strtok(nullptr, Separator);
		int const z = read(piece);
		result->X = x;
		result->Y = y;
		result->Z = z;
		return result;
	}
	*result = *defaultValue;
	return result;
}

#include "ground/groundtype.h"
#include "rules/nametables.h"
#include "super/superweapontypeclass.h"
#include "types/technotypeclass.h"

// gamemd 0x4749E0 INIClass::ReadCategory(const char*, const char*, int)
int INIClass::ReadCategory(char const * section, char const * key, int defaultValue)
{
	char buffer[0x20];
	ReadString(section, key, NameTables::CategoryName(defaultValue), buffer, sizeof(buffer)); // 0x473960; 0x528A10
	return NameTables::CategoryFromName(buffer); // 0x473980
}

// gamemd 0x474A20 INIClass::WriteCategory(const char*, const char*, int) (?)
bool INIClass::WriteCategory(char const * section, char const * key, int value)
{
	// Quirk kept: category 0 is never written.
	if (value == 0) {
		return false;
	}
	return WriteString(section, key, NameTables::CategoryName(value)); // 0x473960; 0x528660
}

// gamemd 0x474F50 INIClass::ReadSWType(const char*, const char*, int)
int INIClass::ReadSWType(char const * section, char const * key, int defaultValue)
{
	// -1 gives an empty default text; any other index is read from the
	// array unchecked in the executable.
	char const * defaultName = EmptyDefault;
	if (defaultValue != -1) {
		bool read = true;
		if constexpr (Fixes::Enabled) {
			// FIX IniReadSWTypeBound: the executable reads the ID of a
			// default outside the super weapon types unchecked (past the
			// list's block); this gives the empty default text then.
			read = defaultValue >= 0 && defaultValue < SuperWeaponTypeClass::ArrayCount;
		}
		if (read) {
			defaultName = SuperWeaponTypeClass::ArrayItems[defaultValue]->ID; // 0xA8E334; +0x24
		}
	}
	char buffer[0x20];
	ReadString(section, key, defaultName, buffer, sizeof(buffer)); // 0x528A10
	return SuperWeaponTypeClass::FindIndex(buffer); // 0x6CEE60
}

// gamemd 0x475060 INIClass::ReadBuildCat(const char*, const char*, int)
int INIClass::ReadBuildCat(char const * section, char const * key, int defaultValue)
{
	char buffer[0x20];
	ReadString(section, key, NameTables::BuildCatName(defaultValue), buffer, sizeof(buffer)); // 0x45DD20; 0x528A10
	return NameTables::BuildCatFromName(buffer); // 0x45DD50
}

// gamemd 0x4750A0 INIClass::WriteBuildCat(const char*, const char*, int) (?)
void INIClass::WriteBuildCat(char const * section, char const * key, int value)
{
	WriteString(section, key, NameTables::BuildCatName(value)); // 0x45DD20; 0x528660
}

// gamemd 0x4750D0 INIClass::ReadHouseTypesList(const char*, const char*, int)
unsigned INIClass::ReadHouseTypesList(char const * section, char const * key, unsigned defaultValue)
{
	// LIBRARY Gamma1 list lengths (0.1): up to 2,047 characters.
	char buffer[Library::Points ? 0x800 : 0x80];
	int size = 0x80;
	if constexpr (Library::Points) {
		size = Library::Gamma1::List_Size(size);
	}
	if (ReadString(section, key, EmptyDefault, buffer, size) == 0) { // 0x528A10
		return defaultValue;
	}
	unsigned houses = 0;
	for (char * piece = std::strtok(buffer, Separator); piece != nullptr; piece = std::strtok(nullptr, Separator)) { // 0x7C9CC2
		houses |= NameTables::HouseTypeBit(piece); // 0x48DEB0
	}
	return houses;
}

// gamemd 0x4754B0 INIClass::ReadLandType(const char*, const char*, int)
int INIClass::ReadLandType(char const * section, char const * key, int defaultValue)
{
	char buffer[0x80];
	if (ReadString(section, key, NameTables::LandTypeName(defaultValue), buffer, sizeof(buffer)) != 0) { // 0x48DFD0; 0x528A10
		return static_cast<int>(GroundType::GetLandTypeFromName(buffer)); // 0x48DF80
	}
	return defaultValue;
}

// gamemd 0x475510 INIClass::WriteLandType(const char*, const char*, int) (?)
void INIClass::WriteLandType(char const * section, char const * key, int value)
{
	WriteString(section, key, NameTables::LandTypeName(value)); // 0x48DFD0; 0x528660
}

// gamemd 0x475980 INIClass::ReadEdge(const char*, const char*, int)
int INIClass::ReadEdge(char const * section, char const * key, int defaultValue)
{
	char buffer[0x80];
	if (ReadString(section, key, EmptyDefault, buffer, sizeof(buffer)) != 0) { // 0x528A10
		return NameTables::EdgeFromName(buffer); // 0x48DB80
	}
	return defaultValue;
}

// gamemd 0x476FC0 INIClass::ReadSpeedType(const char*, const char*, int)
int INIClass::ReadSpeedType(char const * section, char const * key, int defaultValue)
{
	char buffer[0x80];
	if (ReadString(section, key, NameTables::SpeedTypeName(defaultValue), buffer, sizeof(buffer)) != 0) { // 0x48E030
		return NameTables::SpeedTypeFromName(buffer); // 0x48DFF0
	}
	return defaultValue;
}

// gamemd 0x477020 INIClass::WriteSpeedType(const char*, const char*, int) (?)
void INIClass::WriteSpeedType(char const * section, char const * key, int value)
{
	WriteString(section, key, NameTables::SpeedTypeName(value)); // 0x48E030; 0x528660
}

// gamemd 0x477050 INIClass::ReadLayer(const char*, const char*, int)
int INIClass::ReadLayer(char const * section, char const * key, int defaultValue)
{
	char buffer[0x80];
	if (ReadString(section, key, NameTables::LayerName(defaultValue), buffer, sizeof(buffer)) != 0) { // 0x48E090
		return NameTables::LayerFromName(buffer); // 0x48E050
	}
	return defaultValue;
}

// gamemd 0x4770B0 INIClass::WriteLayer(const char*, const char*, int) (?)
void INIClass::WriteLayer(char const * section, char const * key, int value)
{
	WriteString(section, key, NameTables::LayerName(value)); // 0x48E090; 0x528660
}

// gamemd 0x477640 INIClass::ReadAbilities(byte*, const char*, const char*, byte*)
AbilitiesStruct * INIClass::ReadAbilities(AbilitiesStruct * result, char const * section, char const * key, AbilitiesStruct const * defaults)
{
	char buffer[0x80];
	if (ReadString(section, key, EmptyDefault, buffer, sizeof(buffer)) == 0) { // 0x528A10
		*result = *defaults;
		return result;
	}
	AbilitiesStruct abilities{};
	for (char * piece = std::strtok(buffer, Separator); piece != nullptr && *piece != '\0'; piece = std::strtok(nullptr, Separator)) {
		int const index = NameTables::AbilityFromName(piece); // 0x74FEF0
		if (index != -1) {
			abilities.Flags[index] = true;
		}
	}
	*result = abilities;
	return result;
}
