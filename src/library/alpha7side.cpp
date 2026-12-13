#include "library/alpha7.h"

#include "buildingtype/buildingtypeclass.h"
#include "ini/iniclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/beta3.h"
#include "library/library.h"
#include "runtime/vectorclass.h"

#include <cstdlib>
#include <cstring>

// Not game functions: library Alpha 7's fourth-side and Soviet AI keys
// (RockPatch_Docs_Misc.htm, RockPatch_Docs_Adding_a_new_Side.htm;
// alpha7.h).

namespace Library {
namespace Alpha7 {

namespace {

// A name of up to 0x1F characters, kept in a vector.
struct Name
{
	char Text[0x20];

	bool operator==(Name const & other) const
	{
		return std::strcmp(Text, other.Text) == 0;
	}
	bool operator!=(Name const & other) const
	{
		return !(*this == other);
	}
};

// [General] SovietAdvancedPower=, FourthDisguise= (names, empty when not
// given) and FthParaDropInf=, FthParaDropNum= (FthKeys when given).
char AdvancedPower[0x20] = "";
char FourthDisguise[0x20] = "";
DynamicVectorClass<Name> DropInf;
DynamicVectorClass<int> DropNum;
bool DropKeys = false;

// An EVA line's Fourth= (evamd.ini), by the line's name.
struct EvaKeys
{
	char Line[0x28];
	char Fourth[9];

	bool operator==(EvaKeys const & other) const
	{
		return std::strcmp(Line, other.Line) == 0;
	}
	bool operator!=(EvaKeys const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<EvaKeys> Evas;

char const NoVoice[1] = "";

void Read_Name(INIClass * ini, char const * key, char * name)
{
	char value[0x20];
	if (ini->ReadString("General", key, "", value, sizeof(value)) != 0) {
		std::memcpy(name, value, sizeof(value));
	}
}

} // namespace

void Read_Side_Keys(INIClass * ini)
{
	// A later read without a key keeps it (as Alpha 2's FourthPowerPlant).
	Read_Name(ini, "SovietAdvancedPower", AdvancedPower);
	Read_Name(ini, "FourthDisguise", FourthDisguise);
	char value[0x200];
	if (ini->ReadString("General", "FthParaDropInf", "", value, sizeof(value)) != 0) {
		DropInf.Clear();
		DropKeys = true;
		for (char * token = std::strtok(value, ","); token != nullptr; token = std::strtok(nullptr, ",")) {
			while (*token == ' ' || *token == '\t') {
				++token;
			}
			Name name;
			std::memset(&name, 0, sizeof(name));
			std::strncpy(name.Text, token, sizeof(name.Text) - 1);
			for (int end = static_cast<int>(std::strlen(name.Text)) - 1;
					end >= 0 && (name.Text[end] == ' ' || name.Text[end] == '\t'); --end) {
				name.Text[end] = '\0';
			}
			DropInf.AddItem(name);
		}
	}
	if (ini->ReadString("General", "FthParaDropNum", "", value, sizeof(value)) != 0) {
		DropNum.Clear();
		DropKeys = true;
		for (char * token = std::strtok(value, ","); token != nullptr; token = std::strtok(nullptr, ",")) {
			DropNum.AddItem(std::atoi(token));
		}
	}
}

BuildingTypeClass * Advanced_Power(BuildingTypeClass * plant)
{
	// Series 7 only: 1.10 dropped it ("no longer supported").
	if (Alpha_Series() != 7 || AdvancedPower[0] == '\0') {
		return plant;
	}
	int const index = BuildingTypeClass::FindIndex(AdvancedPower);
	return index != -1 ? BuildingTypeClass::Array.Items[index] : plant;
}

InfantryTypeClass * Fourth_Disguise(int side)
{
	// Beta 3 (NPatch AE): no longer supported (Beta3::Disguise).
	if (!Renamed() || Beta3::In_Series() || side != 3 || FourthDisguise[0] == '\0') {
		return nullptr;
	}
	int const index = InfantryTypeClass::FindIndex(FourthDisguise);
	return index != -1 ? InfantryTypeClass::Array.Items[index] : nullptr;
}

bool Fourth_Para_Drop(int side, DynamicVectorClass<InfantryTypeClass *> & kinds, DynamicVectorClass<int> & numbers)
{
	// Beta 3 (NPatch AE): no longer supported (Beta3::Para_Drop).
	if (!Renamed() || Beta3::In_Series() || side != 3 || !DropKeys) {
		return false;
	}
	// As the Allies' and Yuri's lists: nothing when their lengths differ.
	if (DropInf.Count != DropNum.Count) {
		return true;
	}
	for (int index = 0; index < DropInf.Count; ++index) {
		int const kind = InfantryTypeClass::FindIndex(DropInf.Items[index].Text);
		if (kind != -1) {
			kinds.AddItem(InfantryTypeClass::Array.Items[kind]);
			numbers.AddItem(DropNum.Items[index]);
		}
	}
	return true;
}

void Read_Eva(char const * line, INIClass * ini)
{
	Beta3::Read_Eva(line, ini);
	char value[0x20];
	if (line == nullptr || ini->ReadString(line, "Fourth", "", value, sizeof(value)) == 0) {
		return;
	}
	EvaKeys keys;
	std::memset(&keys, 0, sizeof(keys));
	std::strncpy(keys.Line, line, sizeof(keys.Line) - 1);
	// Eight characters, as the line's other names.
	std::strncpy(keys.Fourth, value, sizeof(keys.Fourth) - 1);
	int const index = Evas.FindItemIndex(keys);
	if (index != -1) {
		Evas.Items[index] = keys;
	} else {
		Evas.AddItem(keys);
	}
}

char const * Fourth_Eva(char const * line, int side)
{
	if (Beta3::In_Series()) {
		return Beta3::Side_Eva(line, side);
	}
	if (!Renamed() || line == nullptr || side != 3) {
		return nullptr;
	}
	for (int index = 0; index < Evas.Count; ++index) {
		if (std::strcmp(Evas.Items[index].Line, line) == 0) {
			return Evas.Items[index].Fourth;
		}
	}
	// "If you didn't add EVA for 4th side, you will not been listen any
	// EVA voices in game at all."
	return NoVoice;
}

void Reset_Side()
{
	AdvancedPower[0] = '\0';
	FourthDisguise[0] = '\0';
	DropInf.Clear();
	DropNum.Clear();
	DropKeys = false;
	Evas.Clear();
}

} // namespace Alpha7
} // namespace Library
