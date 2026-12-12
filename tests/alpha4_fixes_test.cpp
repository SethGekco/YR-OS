// Library Alpha 4's fixes and random map changes (RockPatch 1.07,
// feat.htm, rmgimprovements.htm), as src/library/alpha4fixes.cpp models
// them: clones' SuperAnims by index, Owner= with room for about 50 names,
// the Archipelago offered, urban maps withdrawn, PlaceUrbanAreas read.
#include "w10a_world.h"

#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha4.h"
#include "library/library.h"
#include "runtime/gamenew.h"
#include "super/superweapontypeclass.h"

#include <cstring>
#include <string>

using namespace W10a;

namespace {

void TestSuperAnims()
{
	SuperWeaponTypeClass * const money = new SuperWeaponTypeClass("A4FIXMONEY"); // never deleted
	SuperWeaponTypeClass * const plain = new SuperWeaponTypeClass("A4FIXPLAIN");
	CCINIClass ini;
	ini.WriteString("A4FIXMONEY", "Type", "Money");
	int const index = money->ArrayIndex;
	Check("the types are listed", index >= 0 && plain->ArrayIndex >= 0);

	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	Library::Read_Super_Weapon_Type(money, &ini);
	Check("alpha3: no match by index", !Library::Alpha4::Super_Anim_Match(money, index));

	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_Super_Weapon_Type(money, &ini);
	Library::Read_Super_Weapon_Type(plain, &ini);
	Check("alpha4: a clone by its index", Library::Alpha4::Super_Anim_Match(money, index));
	Check("alpha4: not another index", !Library::Alpha4::Super_Anim_Match(money, index + 1)
		&& !Library::Alpha4::Super_Anim_Match(money, -1));
	Check("alpha4: gamemd's kinds keep gamemd's match", !Library::Alpha4::Super_Anim_Match(plain, plain->ArrayIndex));
	Library::Clear();
}

void TestOwners()
{
	HouseTypeClass * const first = GameNew<HouseTypeClass>("A4OWNFIRST");
	HouseTypeClass * const last = GameNew<HouseTypeClass>("A4OWNLAST");
	int const a = HouseTypeClass::Array.FindItemIndex(first);
	int const z = HouseTypeClass::Array.FindItemIndex(last);
	unsigned const both = (1u << (a & 31)) | (1u << (z & 31));
	// 44 names, 439 characters: gamemd's 0x80 bytes end long before the
	// last.
	std::string owners = "A4OWNFIRST";
	for (int i = 0; i < 42; ++i) {
		owners += ",NOSUCHLAND";
	}
	owners += ",A4OWNLAST";
	CCINIClass ini;
	ini.WriteString("A4TANK", "Owner", owners.c_str());
	Check("gamemd's reader: the last owner cut off",
		ini.ReadHouseTypesList("A4TANK", "Owner", 0) == (1u << (a & 31)));

	unsigned flags = 0x55;
	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	Check("alpha3: gamemd's reader", !Library::Alpha4::Read_Owners(&ini, "A4TANK", &flags) && flags == 0x55);
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Check("alpha4: every owner", Library::Alpha4::Read_Owners(&ini, "A4TANK", &flags) && flags == both);
	flags = 0x55;
	Check("alpha4: no key keeps the value", Library::Alpha4::Read_Owners(&ini, "A4NONE", &flags) && flags == 0x55);
	Library::Clear();
}

void TestRandomMaps()
{
	CCINIClass rmg;
	rmg.WriteString("General", "PlaceUrbanAreas", "yes");
	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	Library::Alpha4::Read_Generator_Rules(&rmg);
	Check("alpha3: from the continent, urban offered, no towns", !Library::Alpha4::Archipelago_Offered()
		&& !Library::Alpha4::Urban_Withdrawn() && !Library::Alpha4::Place_Urban_Areas(3));
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Check("alpha4: the archipelago, urban withdrawn", Library::Alpha4::Archipelago_Offered()
		&& Library::Alpha4::Urban_Withdrawn());
	Library::Alpha4::Read_Generator_Rules(&rmg);
	Check("alpha4: towns on inland maps only", Library::Alpha4::Place_Urban_Areas(3)
		&& !Library::Alpha4::Place_Urban_Areas(1) && !Library::Alpha4::Place_Urban_Areas(4));
	CCINIClass off;
	Library::Alpha4::Read_Generator_Rules(&off);
	Check("alpha4: off without the key", !Library::Alpha4::Place_Urban_Areas(3));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestSuperAnims();
	TestOwners();
	TestRandomMaps();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
