// Library Alpha 8's armor types (RockPatch 1.10,
// RockPatch_Docs_Add_new_armor_type.htm): [ArmorTypes] names after the
// eleven (case-insensitive, 32 characters, up to 96 in all), the
// executable's armor readers and writer taking them, and the warheads'
// EVerses= in the damage formula and the targeting checks.

#include "w10a_world.h"

#include "ini/cciniclass.h"
#include "library/alpha8.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W10a;

namespace {

// Made in main: the game's statics first.
World * worldPointer = nullptr;

void Choose(Library::Id id, CCINIClass & ini)
{
	Library::Clear();
	Library::Select(id);
	Library::Read_General(&ini);
}

void TestNames()
{
	CCINIClass ini;
	ini.WriteString("ArmorTypes", "1", "test_armor");
	ini.WriteString("ArmorTypes", "2", " Second ");
	ini.WriteString("ArmorTypes", "3", "abcdefghijklmnopqrstuvwxyz0123456789");

	Choose(Library::Id::Alpha7, ini);
	Check("alpha7: not read, unknown is none", ArmorType_FindIndex("test_armor") == 0
		&& Library::Alpha8::Armor_Count() == 11);

	Choose(Library::Id::Alpha8, ini);
	Check("alpha8: 11 and on, any letter case", ArmorType_FindIndex("TEST_ARMOR") == 11
		&& ArmorType_FindIndex("second") == 12 && Library::Alpha8::Armor_Count() == 14);
	Check("the eleven first", ArmorType_FindIndex("Heavy") == 5 && ArmorType_FindIndex("none") == 0);
	Check("unknown: none", ArmorType_FindIndex("nothing") == 0 && ArmorType_FindIndex(nullptr) == 0);
	Check("32 characters kept", ArmorType_FindIndex("abcdefghijklmnopqrstuvwxyz012345") == 13
		&& ArmorType_FindIndex("abcdefghijklmnopqrstuvwxyz0123456789") == 0
		&& std::strlen(Library::Alpha8::Armor_Name(13)) == 32);
	Check("names by index", std::strcmp(Library::Alpha8::Armor_Name(12), "Second") == 0
		&& Library::Alpha8::Armor_Name(10) == nullptr && Library::Alpha8::Armor_Name(14) == nullptr);

	// The executable's readers: a type's Armor= and its default kept.
	CCINIClass types;
	types.WriteString("A8TANK", "Armor", "Test_Armor");
	Check("ReadArmorType: a custom armor", types.ReadArmorType("A8TANK", "Armor", 3) == 11);
	Check("ReadArmorType: a custom default kept", types.ReadArmorType("A8OTHER", "Armor", 12) == 12);
	Check("ReadArmorType: an original default", types.ReadArmorType("A8OTHER", "Armor", 4) == 4);
	CCINIClass written;
	Check("WriteArmorType: a custom armor's name", written.WriteArmorType("A8TANK", "Armor", 12));
	char value[0x40];
	written.ReadString("A8TANK", "Armor", "", value, sizeof(value));
	Check("written as its name", std::strcmp(value, "Second") == 0);

	// A later read without the section keeps the list; one with it
	// replaces it.
	CCINIClass none;
	Library::Read_General(&none);
	Check("kept without the section", ArmorType_FindIndex("second") == 12);
	CCINIClass other;
	other.WriteString("ArmorTypes", "1", "Second");
	Library::Read_General(&other);
	Check("replaced by a new section", ArmorType_FindIndex("second") == 11 && ArmorType_FindIndex("test_armor") == 0);

	// At most 96 armors, the eleven included.
	CCINIClass many;
	for (int index = 1; index <= 90; ++index) {
		char key[8];
		char name[16];
		std::snprintf(key, sizeof(key), "%d", index);
		std::snprintf(name, sizeof(name), "armor%d", index);
		many.WriteString("ArmorTypes", key, name);
	}
	Library::Read_General(&many);
	Check("96 at most", Library::Alpha8::Armor_Count() == 96 && ArmorType_FindIndex("armor85") == 95
		&& ArmorType_FindIndex("armor86") == 0);
	Library::Clear();
	Check("cleared", Library::Alpha8::Armor_Count() == 11);
}

void TestVerses()
{
	CCINIClass ini;
	ini.WriteString("ArmorTypes", "1", "test_armor");
	ini.WriteString("ArmorTypes", "2", "second");
	ini.WriteString("ArmorTypes", "3", "third");
	WarheadTypeClass warhead;
	std::strcpy(warhead.ID, "A8WH");
	for (int index = 0; index < 11; ++index) {
		warhead.Verses[index] = 1.0;
	}
	warhead.Verses[5] = 0.25;
	CCINIClass rules;
	rules.WriteString("A8WH", "EVerses", "0%, 50%,1.5");

	Choose(Library::Id::Alpha8, ini);
	Library::Read_Warhead_Type(&warhead, &rules);
	Check("EVerses: in order, % or a number", Library::Alpha8::Verse(&warhead, 11) == 0.0
		&& Library::Alpha8::Verse(&warhead, 12) == 0.5 && Library::Alpha8::Verse(&warhead, 13) == 1.5);
	Check("past the list: 100%", Library::Alpha8::Verse(&warhead, 14) == 1.0 && Library::Alpha8::Verse(&warhead, 95) == 1.0);
	Check("the eleven: Verses", Library::Alpha8::Verse(&warhead, 5) == 0.25 && Library::Alpha8::Verse(&warhead, 0) == 1.0);
	WarheadTypeClass plain;
	std::strcpy(plain.ID, "A8PLAIN");
	Check("no EVerses: 100%", Library::Alpha8::Verse(&plain, 11) == 1.0);

	// The damage formula.
	int const cap = worldPointer->Rules.MaxDamage;
	worldPointer->Rules.MaxDamage = 10000;
	warhead.CellSpread = 0.0f;
	warhead.PercentAtMax = 1.0f;
	Check("damage: EVerses 50%", MapClass::GetTotalDamage(100, &warhead, 12, 0) == 50);
	Check("damage: EVerses 0%", MapClass::GetTotalDamage(100, &warhead, 11, 0) == 0);
	Check("damage: an original armor", MapClass::GetTotalDamage(100, &warhead, 5, 0) == 25);
	worldPointer->Rules.MaxDamage = cap;

	// A later read without the key keeps the values.
	CCINIClass none;
	Library::Read_Warhead_Type(&warhead, &none);
	Check("kept without the key", Library::Alpha8::Verse(&warhead, 12) == 0.5);
	CCINIClass part;
	part.WriteString("A8WH", "EVerses", "20%");
	Library::Read_Warhead_Type(&warhead, &part);
	// (As Verses' pieces read: 20 times 0.01 chopped.)
	Check("a shorter list: the rest kept", Library::Alpha8::Verse(&warhead, 11) == WarheadTypeClass::ReadVerse("20%")
		&& Library::Alpha8::Verse(&warhead, 12) == 0.5);
	Library::Clear();
	Check("cleared", Library::Alpha8::Verse(&warhead, 5) == 0.25);
}

} // namespace

int main()
{
	static World world;
	worldPointer = &world;
	TestNames();
	TestVerses();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
