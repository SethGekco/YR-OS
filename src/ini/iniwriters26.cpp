// INIClass: writers and readers no caller in the executable reaches
// (wave 26, batch w26a03, 0x474660-0x476A20).

#include "ini/iniclass.h"

#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "platform/stricmp.h"
#include "rules/powerups.h"
#include "runtime/fixes.h"
#include "runtime/vectorclass.h"
#include "side/sideclass.h"
#include "target/targetclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

// The empty default string the readers pass (the zero byte at 0x889F64).
char const EmptyDefault[] = "";

// The list separator (0x817F70).
char const Separator[] = ",";

// The list writers' join, strcat in line twice: the separator when the
// text so far is not empty, then the piece, into a stack buffer of `size`
// bytes the executable does not bound. The text is kept whole here.
void Join(std::string & text, char const * piece, std::size_t size)
{
	if constexpr (Fixes::Enabled) {
		// FIX ini-list-join-bound: the executable's strcat runs past its
		// stack buffer (128 or 512 bytes) for a longer list, over its other
		// locals and its return address; this leaves out a piece that would
		// not fit.
		std::size_t const grown = text.size() + (text.empty() ? 0 : 1) + std::strlen(piece);
		if (grown >= size) {
			return;
		}
	}
	if (!text.empty()) {
		text += Separator;
	}
	text += piece;
}

// x86 arithmetic: a product that wraps instead of overflowing.
int Wrapping_Multiply(int a, int b)
{
	return static_cast<int>(static_cast<unsigned>(a) * static_cast<unsigned>(b));
}

} // namespace

// gamemd 0x474660 INIClass::WriteLeptons(char const *, char const *, int) (?)
bool INIClass::WriteLeptons(char const * section, char const * key, int value)
{
	return WriteDouble(section, key, static_cast<double>(value) * 0.00390625); // fild; fmul 0x7E1740; 0x5285B0
}

// gamemd 0x474690 INIClass::WriteFacingDegrees(char const *, char const *, int) (?)
bool INIClass::WriteFacingDegrees(char const * section, char const * key, int value)
{
	char text[32];
	std::sprintf(text, "%d", Wrapping_Multiply(value, 360) / 256); // 0x7C8EF4; 0x817F6C
	return WriteString(section, key, text); // 0x528660
}

// gamemd 0x4746E0 INIClass::ReadFacingDegrees(char const *, char const *, int) (?)
int INIClass::ReadFacingDegrees(char const * section, char const * key, int defaultValue)
{
	char text[32];
	if (ReadString(section, key, EmptyDefault, text, sizeof(text)) != 0) { // 0x528A10
		return Wrapping_Multiply(std::atoi(text), 256) / 360; // 0x7C9BFD
	}
	return defaultValue;
}

// gamemd 0x474740 INIClass::ReadCell(CellStruct *, char const *, char const *, CellStruct const *) (?)
CellStruct * INIClass::ReadCell(CellStruct * result, char const * section, char const * key,
	CellStruct const * defaultValue)
{
	char text[64];
	if (ReadString(section, key, EmptyDefault, text, sizeof(text)) != 0) { // 0x528A10
		// Quirk kept: sscanf writes into the argument slots of `key` (x)
		// and `section` (y); a number the text does not give leaves that
		// slot's word, the pointer, whose low half is taken.
		int x = static_cast<int>(reinterpret_cast<std::intptr_t>(key));
		int y = static_cast<int>(reinterpret_cast<std::intptr_t>(section));
		std::sscanf(text, "%d,%d", &x, &y); // 0x7CA530; 0x81C000
		result->X = static_cast<short>(x);
		result->Y = static_cast<short>(y);
		return result;
	}
	*result = *defaultValue;
	return result;
}

// gamemd 0x4747C0 INIClass::WriteCell(char const *, char const *, CellStruct const *) (?)
bool INIClass::WriteCell(char const * section, char const * key, CellStruct const * value)
{
	char text[64];
	std::sprintf(text, "%d,%d", static_cast<int>(value->X), static_cast<int>(value->Y)); // 0x7C8EF4; 0x81C000
	return WriteString(section, key, text); // 0x528660
}

// gamemd 0x474870 INIClass::WritePercent256(char const *, char const *, int) (?)
bool INIClass::WritePercent256(char const * section, char const * key, int value)
{
	return WriteInteger(section, key, Wrapping_Multiply(value, 100) / 256, 0); // 0x5275C0
}

// gamemd 0x474A50 INIClass::ReadHexInto(int *, char const *, char const *, int) (?)
int * INIClass::ReadHexInto(int * result, char const * section, char const * key, int defaultValue)
{
	*result = ReadHex(section, key, defaultValue); // 0x528220
	return result;
}

// gamemd 0x474A70 INIClass::WriteHexValue(char const *, char const *, int) (?)
bool INIClass::WriteHexValue(char const * section, char const * key, int value)
{
	return WriteHex(section, key, value); // 0x528170
}

// gamemd 0x475150 INIClass::WriteHouseTypesList(char const *, char const *, unsigned) (?)
bool INIClass::WriteHouseTypesList(char const * section, char const * key, unsigned countries)
{
	std::string text; // 128 bytes on the stack in the executable
	if (countries != 0) {
		int const count = HouseTypeClass::ArrayCount;               // 0xA83CA8, read once
		HouseTypeClass * const * const items = HouseTypeClass::ArrayItems; // 0xA83C9C, read once
		for (int i = 0; i < count; ++i) {
			HouseTypeClass const * const country = items[i];
			if ((countries & (1u << (country->ArrayIndex & 0x1F))) != 0) { // +0xB8
				Join(text, country->ID, 0x80); // +0x24
			}
		}
		if (!text.empty()) {
			return WriteString(section, key, text.c_str()); // 0x528660
		}
	}
	return true;
}

// gamemd 0x4757A0 INIClass::WriteSide(char const *, char const *, int) (?)
bool INIClass::WriteSide(char const * section, char const * key, int value)
{
	char const * name = "<none>"; // 0x817474
	if (value != -1) {
		if constexpr (Fixes::Enabled) {
			// FIX ini-side-write-bound: the executable reads the side
			// array at `value` unchecked (garbage or a fault past it); this
			// writes "<none>" for an index the array does not hold.
			if (value < 0 || value >= SideClass::Array.Count) {
				return WriteString(section, key, name);
			}
		}
		name = SideClass::Array.Items[value]->ID; // 0x8B4124; +0x24
	}
	return WriteString(section, key, name); // 0x528660
}

// gamemd 0x475A40 INIClass::WritePowerup(char const *, char const *, int) (?)
bool INIClass::WritePowerup(char const * section, char const * key, int value)
{
	if constexpr (Fixes::Enabled) {
		// FIX ini-powerup-write-bound: the executable reads the name table
		// (0x7E523C, 19 names) at `value` unchecked; this writes nothing
		// (false) for a value outside it.
		if (value < 0 || value >= Powerups::Count) {
			return false;
		}
	}
	return WriteString(section, key, Powerups::Effects[value]); // 0x528660
}

// gamemd 0x475A60 INIClass::ReadBuildingsList(char const *, char const *, unsigned) (?)
unsigned INIClass::ReadBuildingsList(char const * section, char const * key, unsigned defaultValue)
{
	char buffer[0x80];
	if (ReadString(section, key, EmptyDefault, buffer, sizeof(buffer)) == 0) { // 0x528A10
		return defaultValue;
	}
	unsigned buildings = 0;
	for (char * piece = std::strtok(buffer, Separator); piece != nullptr && *piece != '\0';
		piece = std::strtok(nullptr, Separator)) { // 0x7C9CC2
		if (Platform_Stricmp(piece, "POWER") == 0) { // 0x7C8D20; 0x81C030
			buildings |= 0x80000000u;
		}
		if (Platform_Stricmp(piece, "FACTORY") == 0) { // 0x81C028
			buildings |= 0x40000000u;
		}
		if (Platform_Stricmp(piece, "BARRACKS") == 0) { // 0x81C01C
			buildings |= 0x20000000u;
		}
		if (Platform_Stricmp(piece, "RADAR") == 0) { // 0x81C014
			buildings |= 0x10000000u;
		}
		int const index = BuildingTypeClass::FindIndex(piece); // 0x45E7B0
		if (index != -1) {
			buildings |= 1u << (index & 0x1F); // shl by cl: the count masked to five bits
		}
	}
	return buildings;
}

// gamemd 0x475B70 INIClass::WriteBuildingsList(char const *, char const *, unsigned) (?)
bool INIClass::WriteBuildingsList(char const * section, char const * key, unsigned buildings)
{
	std::string text; // 128 bytes on the stack in the executable
	int count = BuildingTypeClass::ArrayCount; // 0xA83C78, read once
	if (count > 32) {
		count = 32;
	}
	BuildingTypeClass * const * const items = BuildingTypeClass::ArrayItems; // 0xA83C6C, read once
	for (int i = 0; i < count; ++i) {
		if ((buildings & (1u << i)) != 0) {
			Join(text, items[i]->ID, 0x80); // +0x24
		}
	}
	return WriteString(section, key, text.c_str()); // 0x528660
}

// gamemd 0x475C70 INIClass::WriteSoundList(char const *, char const *, TypeList<int>) (?)
bool INIClass::WriteSoundList(char const * section, char const * key, DynamicVectorClass<int> const & list)
{
	std::string text; // 128 bytes on the stack in the executable
	int const count = list.Count; // the by-value copy's
	for (int i = 0; i < count; ++i) {
		Join(text, VocClass::GetName(list.Items[i]), 0x80); // 0x751590
	}
	return WriteString(section, key, text.c_str()); // 0x528660
	// The executable then frees the by-value list's Items (0x7C8B3D) when
	// it owns them.
}

// gamemd 0x476020 INIClass::ReadTargetList(TypeList<int> *, char const *, char const *, TypeList<int>) (?)
DynamicVectorClass<int> * INIClass::ReadTargetList(DynamicVectorClass<int> * result, char const * section,
	char const * key, DynamicVectorClass<int> const & defaults)
{
	char buffer[0x200];
	if (ReadString(section, key, EmptyDefault, buffer, sizeof(buffer)) == 0) { // 0x528A10
		// An empty vector given a copy of the defaults (0x478720) and their
		// Count and CapacityIncrement.
		*result = defaults;
		return result;
	}
	// A local list (0x477BE0 with 0 and null, growth 10), filled with
	// AddItem in line.
	DynamicVectorClass<int> list(0, nullptr);
	list.CapacityIncrement = 10;
	for (char * piece = std::strtok(buffer, Separator); piece != nullptr && *piece != '\0';
		piece = std::strtok(nullptr, Separator)) { // 0x7C9CC2
		AbstractClass * type = nullptr;
		int index = InfantryTypeClass::FindIndex(piece); // 0x523C90
		if (index != -1) {
			type = InfantryTypeClass::Array.Items[index]; // 0xA8E34C
		} else {
			index = UnitTypeClass::FindIndex(piece); // 0x747370
			if (index == -1) {
				continue;
			}
			type = UnitTypeClass::Array.Items[index]; // 0xA83CE4
		}
		TargetClass const target(type); // 0x6E6AB0
		if (target.m_RTTI != 0) {
			unsigned const packed = (static_cast<unsigned>(target.m_RTTI) << 24)
				| (static_cast<unsigned>(target.m_ID) & 0xFFFFFFu);
			list.AddItem(static_cast<int>(packed));
		}
	}
	// The answer is a copy of the list (0x477B60 and the two counts); the
	// list is freed.
	*result = list;
	return result;
}

// gamemd 0x476240 INIClass::WriteTargetList(char const *, char const *, TypeList<int> const &) (?)
bool INIClass::WriteTargetList(char const * section, char const * key, DynamicVectorClass<int> const & list)
{
	std::string text; // 512 bytes on the stack in the executable
	for (int i = 0; i < list.Count; ++i) { // +0x10, read again on every pass
		int const packed = list.Items[i]; // +0x04, read again on every pass
		TargetClass target(static_cast<AbstractClass *>(nullptr));
		target.m_ID = packed & 0xFFFFFF;
		target.m_RTTI = static_cast<unsigned char>(packed >> 24); // sar 24, its low byte
		TechnoTypeClass const * const type = target.As_TechnoType(); // 0x6E7330
		if constexpr (Fixes::Enabled) {
			// FIX ini-target-list-null: the executable reads the ID of a
			// target that names no techno type through null (a fault);
			// this passes it over.
			if (type == nullptr) {
				continue;
			}
		}
		Join(text, type->ID, 0x200); // +0x24
	}
	return WriteString(section, key, text.c_str()); // 0x528660
}

// gamemd 0x476A20 INIClass::WriteHouseTypeList(char const *, char const *, TypeList<int>) (?)
bool INIClass::WriteHouseTypeList(char const * section, char const * key, DynamicVectorClass<int> const & list)
{
	std::string text; // 128 bytes on the stack in the executable
	int const count = list.Count; // the by-value copy's
	for (int i = 0; i < count; ++i) {
		int const index = list.Items[i];
		if constexpr (Fixes::Enabled) {
			// FIX ini-housetype-list-bound: the executable reads the
			// country array (0xA83C9C) at each index unchecked (garbage or
			// a fault past it); this passes such an index over.
			if (index < 0 || index >= HouseTypeClass::ArrayCount) {
				continue;
			}
		}
		Join(text, HouseTypeClass::ArrayItems[index]->ID, 0x80); // +0x24
	}
	return WriteString(section, key, text.c_str()); // 0x528660
	// The executable then frees the by-value list's Items (0x7C8B3D) when
	// it owns them.
}
