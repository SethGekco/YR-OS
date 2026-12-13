#include "library/alpha8.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "runtime/vectorclass.h"
#include "types/warheadtypeclass.h"

#include <cstring>

// Not game functions: library Alpha 8's armor types
// (RockPatch_Docs_Add_new_armor_type.htm; alpha8.h).

namespace Library {
namespace Alpha8 {

namespace {

// [ArmorTypes]: armor 11 is the first, and on.
struct ArmorName
{
	char Name[Armor_Name_Length + 1];

	bool operator==(ArmorName const & other) const
	{
		return std::strcmp(Name, other.Name) == 0;
	}
	bool operator!=(ArmorName const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<ArmorName> Armors;

// A warhead's EVerses=, by the warhead's ID: armor 11's first.
struct WarheadVerses
{
	char ID[0x18 + 1];
	double Verses[Max_Armors - 11];
};
DynamicVectorClass<WarheadVerses *> Warheads;

WarheadVerses * Verses_Of(char const * id)
{
	for (int index = 0; index < Warheads.Count; ++index) {
		if (std::strcmp(Warheads.Items[index]->ID, id) == 0) {
			return Warheads.Items[index];
		}
	}
	return nullptr;
}

char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	int end = static_cast<int>(std::strlen(text)) - 1;
	while (end >= 0 && (text[end] == ' ' || text[end] == '\t')) {
		text[end--] = '\0';
	}
	return text;
}

} // namespace

void Read_Armor_Types(CCINIClass * ini)
{
	static char const Section[] = "ArmorTypes";
	if (ini->GetSection(Section) == nullptr) {
		return;
	}
	Armors.Clear();
	int const count = ini->GetKeyCount(Section);
	char value[0x80];
	for (int index = 0; index < count && Armors.Count < Max_Armors - 11; ++index) {
		char const * const key = ini->GetKeyName(Section, index);
		if (key == nullptr || ini->ReadString(Section, key, "", value, sizeof(value)) == 0) {
			continue;
		}
		char * const name = Trim(value);
		if (name[0] == '\0') {
			continue;
		}
		ArmorName armor;
		std::memset(&armor, 0, sizeof(armor));
		std::strncpy(armor.Name, name, Armor_Name_Length);
		Armors.AddItem(armor);
	}
}

int Armor_Index(char const * name)
{
	if (Gamma1::In_Series()) {
		return Gamma1::Armor_Index(name);
	}
	if (!In_Series() || name == nullptr) {
		return -1;
	}
	for (int index = 0; index < Armors.Count; ++index) {
		if (Platform_Stricmp(Armors.Items[index].Name, name) == 0) {
			return 11 + index;
		}
	}
	return -1;
}

char const * Armor_Name(int armor)
{
	if (Gamma1::In_Series()) {
		return Gamma1::Armor_Name(armor);
	}
	if (!In_Series() || armor < 11 || armor >= 11 + Armors.Count) {
		return nullptr;
	}
	return Armors.Items[armor - 11].Name;
}

int Armor_Count()
{
	if (Gamma1::In_Series()) {
		return Gamma1::Armor_Count();
	}
	return In_Series() ? 11 + Armors.Count : 11;
}

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	Read_Warhead_Iron_Curtain(warhead, ini);
	char value[0x400];
	if (ini->ReadString(warhead->ID, "EVerses", "", value, sizeof(value)) == 0) {
		return;
	}
	WarheadVerses * verses = Verses_Of(warhead->ID);
	if (verses == nullptr) {
		verses = new WarheadVerses;
		std::memset(verses->ID, 0, sizeof(verses->ID));
		std::strncpy(verses->ID, warhead->ID, sizeof(verses->ID) - 1);
		for (int index = 0; index < Max_Armors - 11; ++index) {
			verses->Verses[index] = 1.0;
		}
		Warheads.AddItem(verses);
	}
	char * piece = std::strtok(value, ",");
	for (int index = 0; index < Max_Armors - 11 && piece != nullptr; ++index) {
		verses->Verses[index] = WarheadTypeClass::ReadVerse(piece);
		piece = std::strtok(nullptr, ",");
	}
}

double Verse(WarheadTypeClass const * warhead, int armor)
{
	if (armor >= 11 && Gamma1::In_Series()) {
		return Gamma1::Verse(warhead, armor);
	}
	if (armor < 11 || !In_Series()) {
		return warhead->Verses[armor];
	}
	if (armor >= Max_Armors) {
		return 1.0;
	}
	WarheadVerses const * const verses = Verses_Of(warhead->ID);
	return verses != nullptr ? verses->Verses[armor - 11] : 1.0;
}

void Reset_Armors()
{
	Armors.Clear();
	for (int index = 0; index < Warheads.Count; ++index) {
		delete Warheads.Items[index];
	}
	Warheads.Clear();
}

} // namespace Alpha8
} // namespace Library
