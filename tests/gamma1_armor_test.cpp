// Library Gamma 1 (Ares 0.1), part i1: [ArmorTypes] name=base or
// name=percentage, Versus.<armor>=, Versus.<armor>.ForceFire=/Retaliate=/
// PassiveAcquire=, the special values compared as doubles, and Verses=
// with fewer than eleven pieces.

#include "w10a_world.h"

#include "ini/cciniclass.h"
#include "library/alpha8.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;

WarheadTypeClass & Warhead(char const * id)
{
	WarheadTypeClass & warhead = *new WarheadTypeClass; // kept, as the other tests' types
	std::strcpy(warhead.ID, id);
	return warhead;
}

void TestArmors()
{
	CCINIClass ini;
	ini.WriteString("ArmorTypes", "paper", "steel");
	ini.WriteString("ArmorTypes", "Magic", "11%");
	ini.WriteString("ArmorTypes", "cloth", "PAPER");
	ini.WriteString("ArmorTypes", "odd", "nosuch");
	ini.WriteString("ArmorTypes", "none", "50%"); // one of the eleven: not again
	ini.WriteString("ArmorTypes", "plain", "0.5");

	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	Library::Read_General(&ini);
	Check("alpha8: its own form (the values are the names)", ArmorType_FindIndex("odd") == 0
		&& ArmorType_FindIndex("nosuch") == 14);
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_General(&ini);
	Check("declared in order, 11 and on", ArmorType_FindIndex("PAPER") == 11 && ArmorType_FindIndex("magic") == 12
		&& ArmorType_FindIndex("cloth") == 13 && ArmorType_FindIndex("odd") == 14
		&& ArmorType_FindIndex("plain") == 15 && Library::Alpha8::Armor_Count() == 16);
	Check("the eleven first, not declared again", ArmorType_FindIndex("none") == 0
		&& ArmorType_FindIndex("special_2") == 10);
	Check("names as given; none for the eleven", Library::Alpha8::Armor_Name(12) != nullptr
		&& std::strcmp(Library::Alpha8::Armor_Name(12), "Magic") == 0 && Library::Alpha8::Armor_Name(7) == nullptr
		&& Library::Alpha8::Armor_Name(16) == nullptr);
	CCINIClass types;
	types.WriteString("G1TANK", "Armor", "Cloth");
	Check("ReadArmorType: a declared armor", types.ReadArmorType("G1TANK", "Armor", 3) == 13);

	WarheadTypeClass & keyed = Warhead("G1KEYED");
	WarheadTypeClass & plainHead = Warhead("G1PLAINHEAD");
	keyed.Verses[7] = 0.25; // steel
	plainHead.Verses[7] = 0.75;
	CCINIClass heads;
	heads.WriteString("G1KEYED", "Versus.magic", "150%");
	heads.WriteString("G1KEYED", "Versus.steel", "10%"); // the eleven: Verses= gives those
	heads.WriteString("G1KEYED", "Versus.cloth.Retaliate", "no");
	heads.WriteString("G1KEYED", "Versus.Steel.PassiveAcquire", "no");
	heads.WriteString("G1KEYED", "Versus.flak.ForceFire", "no");
	heads.WriteString("G1KEYED", "Versus.light.Retaliate", "yes");
	Library::Read_Warhead_Type(&keyed, &heads);
	Library::Read_Warhead_Type(&plainHead, &heads);
	Check("versus: the eleven from Verses", Library::Alpha8::Verse(&keyed, 7) == 0.25);
	Check("versus: name=base takes the base's", Library::Alpha8::Verse(&keyed, 11) == 0.25
		&& Library::Alpha8::Verse(&plainHead, 11) == 0.75);
	Check("versus: the warhead's own key", Library::Alpha8::Verse(&keyed, 12) == WarheadTypeClass::ReadVerse("150%")
		&& Library::Alpha8::Verse(&plainHead, 12) == WarheadTypeClass::ReadVerse("11%"));
	Check("versus: a base declared before", Library::Alpha8::Verse(&keyed, 13) == 0.25);
	Check("versus: a base that is no armor, 100%; a number", Library::Alpha8::Verse(&keyed, 14) == 1.0
		&& Library::Alpha8::Verse(&keyed, 15) == 0.5);
	Check("versus: past the armors, 100%", Library::Alpha8::Verse(&keyed, 40) == 1.0);
	int const cap = worldPointer->Rules.MaxDamage;
	worldPointer->Rules.MaxDamage = 10000;
	keyed.CellSpread = 0.0f;
	keyed.PercentAtMax = 1.0f;
	Check("damage: the declared armor's verse", MapClass::GetTotalDamage(100, &keyed, 12, 0) == 150
		&& MapClass::GetTotalDamage(100, &keyed, 13, 0) == 25);
	worldPointer->Rules.MaxDamage = cap;
	keyed.Verses[7] = 0.5;
	CCINIClass again;
	again.WriteString("G1KEYED", "Name", "again");
	Library::Read_Warhead_Type(&keyed, &again);
	Check("a read again: the base's new verse, the keys kept", Library::Alpha8::Verse(&keyed, 11) == 0.5
		&& Library::Alpha8::Verse(&keyed, 12) == WarheadTypeClass::ReadVerse("150%"));
	CCINIClass map;
	map.WriteString("ArmorTypes", "magic", "steel");
	map.WriteString("ArmorTypes", "mapped", "3%");
	Library::Read_General(&map);
	Check("a map: a declared name's new base, a new armor after", ArmorType_FindIndex("mapped") == 16
		&& Library::Alpha8::Verse(&plainHead, 12) == 0.75 && Library::Alpha8::Verse(&keyed, 12) == WarheadTypeClass::ReadVerse("150%")
		&& Library::Alpha8::Verse(&plainHead, 16) == WarheadTypeClass::ReadVerse("3%"));

	// The behaviours.
	keyed.Verses[1] = 1.0;  // flak
	keyed.Verses[3] = 0.5;  // light
	Check("force fire: the key over the verse", !Library::Gamma1::Force_Fire(&keyed, 1)
		&& Library::Gamma1::Force_Fire(&keyed, 7));
	Check("retaliate: the key for a declared armor", !Library::Gamma1::Retaliates(&keyed, 13)
		&& Library::Gamma1::Retaliates(&keyed, 11));
	Check("passive acquire: the key for one of the eleven", !Library::Gamma1::Acquires(&keyed, 7)
		&& Library::Gamma1::Acquires(&plainHead, 7));
	WarheadTypeClass & special = Warhead("G1SPECIAL");
	special.Verses[2] = 0.0;
	special.Verses[3] = WarheadTypeClass::ReadVerse("1%");
	special.Verses[4] = WarheadTypeClass::ReadVerse("2%");
	special.Verses[5] = WarheadTypeClass::ReadVerse("3%");
	Check("0%: no force fire", !Library::Gamma1::Force_Fire(&special, 2) && Library::Gamma1::Force_Fire(&special, 3));
	Check("1%: no retaliation (as a double)", !Library::Gamma1::Retaliates(&special, 3)
		&& Library::Gamma1::Retaliates(&special, 4));
	Check("2%: no passive acquisition", !Library::Gamma1::Acquires(&special, 4)
		&& Library::Gamma1::Acquires(&special, 5));
	CCINIClass turned;
	turned.WriteString("G1SPECIAL", "Versus.plate.ForceFire", "yes");
	turned.WriteString("G1SPECIAL", "Versus.light.Retaliate", "yes");
	Library::Read_Warhead_Type(&special, &turned);
	Check("keys over the special values", Library::Gamma1::Force_Fire(&special, 2)
		&& Library::Gamma1::Retaliates(&special, 3));

	// Out of the series: gamemd's.
	Library::Clear();
	Check("not chosen: no declared armors", ArmorType_FindIndex("paper") == 0
		&& Library::Alpha8::Armor_Count() == 11 && Library::Alpha8::Verse(&keyed, 7) == 0.5);
	Library::Select(Library::Id::Gamma1);
	Check("cleared: none kept", ArmorType_FindIndex("paper") == 0 && Library::Alpha8::Armor_Count() == 11);
	Library::Clear();
}

void TestShortVerses()
{
	WarheadTypeClass & warhead = Warhead("G1SHORT");
	CCINIClass ini;
	ini.WriteString("G1SHORT", "Verses", "50%,25%");
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	for (double & verse : warhead.Verses) {
		verse = 0.75;
	}
	warhead.LoadFromINI(&ini);
	Check("fewer than eleven: those read, the rest kept", warhead.Verses[0] == 0.5 && warhead.Verses[1] == 0.25
		&& warhead.Verses[2] == 0.75 && warhead.Verses[10] == 0.75);
	if (warhead.Verses[2] != 0.75) {
		std::printf("verses %g %g %g %g\n", warhead.Verses[0], warhead.Verses[1], warhead.Verses[2], warhead.Verses[10]);
	}
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	worldPointer = &world;
	TestArmors();
	TestShortVerses();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
