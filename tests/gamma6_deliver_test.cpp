// Library Gamma 6 (Ares 0.8): Type=UnitDelivery's Deliver.Owner= (invoker,
// neutral: the Neutral country, special: the Special country, civilian:
// the first house of the Civilian side; the invoker when the house is not
// in the game) and its placing "more random" (each ring of the spread
// table's cells in a drawn order). The placing itself and the delivered
// units' hunt or guard missions (Super_Types_Update) are checked by the
// code review.

#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "runtime/randomizer.h"
#include "side/sideclass.h"
#include "super/superweapontypeclass.h"

#include <algorithm>
#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	SideClass & civilianSide = *new SideClass("Civilian"); // kept
	HouseTypeClass & civilians = *new HouseTypeClass("G6DLCIVIL"); // kept
	HouseTypeClass & neutralCountry = *new HouseTypeClass("Neutral"); // kept
	HouseTypeClass & special = *new HouseTypeClass("Special"); // kept
	HouseTypeClass & player = *new HouseTypeClass("G6DLPLAYER"); // kept
	civilians.SideIndex = SideClass::Array.FindItemIndex(&civilianSide);
	neutralCountry.SideIndex = civilians.SideIndex;
	player.SideIndex = -1;
	special.SideIndex = -1;
	HouseClass & mine = *new HouseClass; // kept
	HouseClass & town = *new HouseClass; // kept
	HouseClass & neutral = *new HouseClass; // kept
	HouseClass & specialHouse = *new HouseClass; // kept
	mine.Type = &player;
	town.Type = &civilians;
	neutral.Type = &neutralCountry;
	specialHouse.Type = &special;

	SuperWeaponTypeClass & drop = *new SuperWeaponTypeClass("G6DLSW"); // kept
	SuperWeaponTypeClass & gift = *new SuperWeaponTypeClass("G6DLGIFT"); // kept
	CCINIClass rules;
	rules.WriteString("G6DLSW", "Type", "UnitDelivery");
	rules.WriteString("G6DLGIFT", "Type", "UnitDelivery");
	rules.WriteString("G6DLGIFT", "Deliver.Owner", "Special");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&drop, &gift}) {
			type->Type = 5;
			Library::Read_Super_Weapon_Type(type, &rules);
		}
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	read();
	Check("gamma5: no Deliver.Owner=", Library::Gamma1::Deliver_Owner_Kind(&gift) == 0);

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: invoker by default", Library::Gamma1::Deliver_Owner_Kind(&drop) == 0);
	Check("gamma6: Deliver.Owner=special", Library::Gamma1::Deliver_Owner_Kind(&gift) == 2);
	{
		HouseClass * houses[4] = {&mine, &town, &neutral, &specialHouse};
		LentArray<HouseClass *> lent(HouseClass::Array, houses, 4);
		Check("gamma6: invoker", Library::Gamma1::Delivery_Owner(0, &mine) == &mine);
		Check("gamma6: neutral, the Neutral country", Library::Gamma1::Delivery_Owner(1, &mine) == &neutral);
		Check("gamma6: special", Library::Gamma1::Delivery_Owner(2, &mine) == &specialHouse);
		Check("gamma6: civilian, the first Civilian house", Library::Gamma1::Delivery_Owner(3, &mine) == &town);
	}
	{
		HouseClass * houses[2] = {&mine, &town};
		LentArray<HouseClass *> lent(HouseClass::Array, houses, 2);
		Check("gamma6: no Neutral country, the first Civilian house", Library::Gamma1::Delivery_Owner(1, &mine) == &town);
		Check("gamma6: no Special country, the invoker", Library::Gamma1::Delivery_Owner(2, &mine) == &mine);
	}

	Randomizer random(5u);
	int order[100];
	Library::Gamma1::Delivery_Order(order, 100, random);
	bool rings = true;
	bool moved = false;
	int start = 0;
	for (int ring = 1; ring < 12 && start < 100; ++ring) {
		int const end = std::min(CellSpread::NumCells[ring], 100);
		std::sort(order + start, order + end);
		for (int i = start; i < end; ++i) {
			rings = rings && order[i] == i;
		}
		start = end;
	}
	Randomizer again(5u);
	int second[100];
	Library::Gamma1::Delivery_Order(second, 100, again);
	for (int i = 0; i < 100; ++i) {
		moved = moved || second[i] != i;
	}
	Check("gamma6: each ring's cells, nearest ring first", rings && second[0] == 0);
	Check("gamma6: drawn, not in table order", moved);

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
