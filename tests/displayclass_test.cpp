// VERIFIES 0x4A94F0 (DisplayClass::FoundationBoundsSize), VERIFIES 0x4A95A0
// (MarkFoundation), VERIFIES 0x4A8EB0 (PassesProximityCheck) and
// VERIFIES 0x4A8BF0 (SetActiveFoundation: the top-left offset is minus
// (size - 1) halved toward zero, so (-1, 0) for a 4 x 2 footprint). Expected
// values worked out by hand: the extent of the listed offsets plus one in
// each direction, at least 1 x 1 for an empty list, 0 x 0 for none; the
// marked cells; the proximity rule's reach of Adjacent + 1 around the
// footprint. Library Delta 6's Adjacent.Disallowed.Prohibit= and
// .ProhibitDistance= in the same world.
#include "display/displayclass.h"
#include "w12a_typerules.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "object/objectclass.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

CellStruct const End{0x7FFF, 0x7FFF};

// A building with an owner and a type.
class Building : public FakeObject
{
public:
	Building(HouseClass * owner, BuildingTypeClass * type) : Owner(owner), Type(type) {}
	AbstractType WhatAmI() const override { return AbstractType::Building; }
	HouseClass * GetOwningHouse() const override { return Owner; }
	ObjectTypeClass * GetType() const override { return Type; }
	HouseClass * Owner;
	BuildingTypeClass * Type;
};

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	CellStruct size{99, 99};

	CellStruct const square[] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}, End};
	DisplayClass::FoundationBoundsSize(&size, square);
	Check("2 x 2", size == CellStruct{2, 2});

	CellStruct const row[] = {{0, 0}, {2, 0}, End};
	DisplayClass::FoundationBoundsSize(&size, row);
	Check("gaps count: 3 x 1", size == CellStruct{3, 1});

	CellStruct const around[] = {{-1, -1}, {1, 1}, End};
	DisplayClass::FoundationBoundsSize(&size, around);
	Check("negative offsets: 3 x 3", size == CellStruct{3, 3});

	CellStruct const single[] = {{5, -3}, End};
	DisplayClass::FoundationBoundsSize(&size, single);
	Check("one cell anywhere: 1 x 1", size == CellStruct{1, 1});

	CellStruct const empty[] = {End};
	DisplayClass::FoundationBoundsSize(&size, empty);
	Check("empty list: 1 x 1", size == CellStruct{1, 1});

	DisplayClass::FoundationBoundsSize(&size, nullptr);
	Check("no list: 0 x 0", size == CellStruct{0, 0});

	// MarkFoundation: a 10-wide map, the foundation of the building being
	// placed centred on (8, 8).
	{
		std::vector<CellClass *> cells(0x40000, nullptr);
		std::vector<CellClass> storage(4);
		MapClass::Instance.Cells.Items = cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
		MapClass::Instance.MapRect = RectangleStruct{0, 0, 10, 10};
		CellStruct const places[] = {{8, 8}, {9, 8}, {8, 9}, {2, 2}};
		for (int i = 0; i < 4; ++i) {
			storage[i].MapCoords = places[i];
			cells[places[i].Y * 0x200 + places[i].X] = &storage[i];
		}
		DisplayClass display;
		CellStruct offsets[] = {{0, 0}, {1, 0}, {0, 1}, {-6, -6}, End};
		display.CurrentFoundation_Data = offsets;
		CellStruct const center{8, 8};
		unsigned const flag = static_cast<unsigned>(AltCellFlag::ContainsBuilding);
		display.MarkFoundation(&center, true);
		Check("marked the three legal cells", (storage[0].AltFlags & flag) != 0 && (storage[1].AltFlags & flag) != 0
			&& (storage[2].AltFlags & flag) != 0);
		Check("(2, 2) is off the diamond and skipped", storage[3].AltFlags == 0);
		storage[3].AltFlags = flag;
		display.MarkFoundation(&center, false);
		Check("unmarked the three", storage[0].AltFlags == 0 && storage[1].AltFlags == 0 && storage[2].AltFlags == 0
			&& storage[3].AltFlags == flag);
		storage[0].AltFlags = flag;
		CellStruct const none{0, 0};
		display.MarkFoundation(&none, false);
		Check("the zero cell marks nothing", storage[0].AltFlags == flag);

		// SetActiveFoundation: a 4 x 2 footprint placed at (9, 8) starts at
		// (8, 8) and covers the three cells (8, 8), (9, 8), (8, 9) of its
		// list; (11, 8) has no cell.
		{
			for (CellClass & cell : storage) {
				cell.AltFlags = 0;
			}
			DisplayClass placing;
			placing.CurrentFoundation_CenterCell = CellStruct{9, 8};
			CellStruct const wide[120] = {{0, 0}, {1, 0}, {0, 1}, {3, 0}, End}; // the 120 cells the copy reads
			placing.SetActiveFoundation(wide);
			Check("the list is copied", placing.CurrentFoundation_Data == DisplayClass::FoundationBuffer
				&& DisplayClass::FoundationBuffer[0] == CellStruct{0, 0} && DisplayClass::FoundationBuffer[3] == CellStruct{3, 0}
				&& DisplayClass::FoundationBuffer[4] == End);
			Check("4 x 2: the offset is (-1, 0)", placing.CurrentFoundation_TopLeftOffset == CellStruct{-1, 0});
			Check("the footprint is marked from the top left", (storage[0].AltFlags & flag) != 0 && (storage[1].AltFlags & flag) != 0
				&& (storage[2].AltFlags & flag) != 0 && storage[3].AltFlags == 0);

			// A 1 x 1 footprint next: the old cells are unmarked, the new
			// one marked at the centre itself.
			CellStruct const one[120] = {{0, 0}, End};
			placing.SetActiveFoundation(one);
			Check("1 x 1: no offset", placing.CurrentFoundation_TopLeftOffset == CellStruct{0, 0});
			Check("the old footprint is unmarked, the new one marked", storage[0].AltFlags == 0 && (storage[1].AltFlags & flag) != 0
				&& storage[2].AltFlags == 0);

			// 3 x 3 around the centre: the offset (-1, -1).
			placing.CurrentFoundation_CenterCell = CellStruct{9, 9};
			storage[1].AltFlags = 0;
			CellStruct const big[120] = {{0, 0}, {2, 2}, {0, 1}, End};
			placing.CurrentFoundation_Data = nullptr; // nothing to unmark
			placing.SetActiveFoundation(big);
			Check("3 x 3: the offset is (-1, -1)", placing.CurrentFoundation_TopLeftOffset == CellStruct{-1, -1});
			Check("marked from (8, 8)", (storage[0].AltFlags & flag) != 0 && (storage[2].AltFlags & flag) != 0 && storage[1].AltFlags == 0);

			placing.SetActiveFoundation(nullptr);
			Check("none: unmarked and forgotten", placing.CurrentFoundation_Data == nullptr
				&& placing.CurrentFoundation_TopLeftOffset == CellStruct{0, 0} && storage[0].AltFlags == 0 && storage[2].AltFlags == 0);
			placing.SetActiveFoundation(nullptr);
			Check("none twice is harmless", placing.CurrentFoundation_Data == nullptr);
			storage[0].AltFlags = flag;
			storage[3].AltFlags = flag;
		}

		// PassesProximityCheck (GetBuilding finds nothing outside a game)
		Game::IsActive = true;
		HouseClass player;
		player.ArrayIndex = 0;
		HouseClass enemy;
		enemy.ArrayIndex = 1;
		HouseClass ally;
		ally.ArrayIndex = 2;
		ally.Allies = 1u << 0;
		HouseClass * houses[3] = {&player, &enemy, &ally};
		HouseClass::ArrayItems = houses;
		HouseClass::ArrayCount = 3;
		HouseClass::CurrentPlayer = &player;
		Unsorted::ArmageddonMode = false;
		Unsorted::BuildOffAlly = false;
		BuildingTypeClass placing;
		placing.Shape = Foundation::_1x1;
		placing.Adjacent = 1;
		BuildingTypeClass normal;
		normal.BaseNormal = true;
		BuildingTypeClass allyNormal;
		allyNormal.EligibileForAllyBuilding = true;
		CellStruct foundation[] = {{0, 0}, End};
		Building neighbour(&player, &normal);
		CellClass far;
		far.MapCoords = CellStruct{11, 8};
		cells[8 * 0x200 + 11] = &far;
		CellClass near;
		near.MapCoords = CellStruct{10, 8};
		cells[8 * 0x200 + 10] = &near;

		Check("nothing near: fails", !display.PassesProximityCheck(&placing, 0, foundation, &center));
		near.FirstObject = &neighbour;
		Check("own BaseNormal building within reach: passes", display.PassesProximityCheck(&placing, 0, foundation, &center));
		near.FirstObject = nullptr;
		far.FirstObject = &neighbour;
		Check("three cells away is out of reach", !display.PassesProximityCheck(&placing, 0, foundation, &center));
		placing.Adjacent = 2;
		Check("Adjacent 2 reaches three cells", display.PassesProximityCheck(&placing, 0, foundation, &center));
		placing.Adjacent = 1;
		far.FirstObject = nullptr;
		storage[0].FirstObject = &neighbour;
		Check("a building under the footprint does not count", !display.PassesProximityCheck(&placing, 0, foundation, &center));
		storage[0].FirstObject = nullptr;
		Building enemyBuilding(&enemy, &normal);
		near.FirstObject = &enemyBuilding;
		Check("another house's building does not count", !display.PassesProximityCheck(&placing, 0, foundation, &center));
		Building allyBuilding(&ally, &allyNormal);
		near.FirstObject = &allyBuilding;
		Check("an ally's without the option: fails", !display.PassesProximityCheck(&placing, 0, foundation, &center));
		Unsorted::BuildOffAlly = true;
		Check("an ally's EligibileForAllyBuilding with the option: passes", display.PassesProximityCheck(&placing, 0, foundation, &center));
		allyBuilding.Type = &normal;
		Check("an ally's BaseNormal only: fails", !display.PassesProximityCheck(&placing, 0, foundation, &center));
		Building enemyAlly(&enemy, &allyNormal);
		near.FirstObject = &enemyAlly;
		Check("a non-ally's EligibileForAllyBuilding: fails", !display.PassesProximityCheck(&placing, 0, foundation, &center));
		Unsorted::BuildOffAlly = false;
		Check("another house than the player's always passes", display.PassesProximityCheck(&placing, 1, foundation, &center));
		Unsorted::ArmageddonMode = true;
		Check("armageddon passes", display.PassesProximityCheck(&placing, 0, foundation, &center));
		Unsorted::ArmageddonMode = false;
		Check("no foundation passes", display.PassesProximityCheck(&placing, 0, nullptr, &center));
		Check("the zero cell passes", display.PassesProximityCheck(&placing, 0, foundation, &none));
		Check("no type passes", display.PassesProximityCheck(nullptr, 0, foundation, &center));
		AnimTypeClass anim;
		Check("a type that is not a building type passes", display.PassesProximityCheck(&anim, 0, foundation, &center));

		// LIBRARY Delta6 Adjacent.Disallowed.Prohibit= and ProhibitDistance=
		// (Phobos 0.5): a disallowed type within reach forbids the place
		// even beside a building that gives the area.
		{
			BuildingTypeClass & strict = *new BuildingTypeClass("D6STRICT"); // kept
			strict.Shape = Foundation::_1x1;
			strict.Adjacent = 1;
			BuildingTypeClass & wide = *new BuildingTypeClass("D6WIDE"); // kept
			wide.Shape = Foundation::_1x1;
			wide.Adjacent = 1;
			BuildingTypeClass & gap = *new BuildingTypeClass("D6GAP"); // kept
			gap.BaseNormal = true;
			CCINIClass ini;
			ini.WriteString("D6STRICT", "Adjacent.Disallowed", "D6GAP");
			ini.WriteString("D6STRICT", "Adjacent.Disallowed.Prohibit", "yes");
			ini.WriteString("D6WIDE", "Adjacent.Disallowed", "d6gap");
			ini.WriteString("D6WIDE", "Adjacent.Disallowed.Prohibit", "yes");
			ini.WriteString("D6WIDE", "Adjacent.Disallowed.ProhibitDistance", "2");
			auto series = [&](Library::Id id) {
				Library::Clear();
				Library::Select(id);
				Library::Read_Techno_Type(&strict, &ini);
				Library::Read_Techno_Type(&wide, &ini);
			};
			CellClass west;
			west.MapCoords = CellStruct{7, 8};
			cells[8 * 0x200 + 7] = &west;
			CellClass farWest;
			farWest.MapCoords = CellStruct{5, 8};
			cells[8 * 0x200 + 5] = &farWest;
			// Real buildings: Delta 4's rule reads BuildingClass::Type.
			auto building = [](FakeBuilding & made, HouseClass * owner, BuildingTypeClass * type) {
				made.Owner = owner;
				made.Type = type;
			};
			FakeBuilding anchor;
			building(anchor, &player, &normal);
			FakeBuilding gapOwn;
			building(gapOwn, &player, &gap);
			near.FirstObject = &anchor;
			west.FirstObject = &gapOwn;
			Unsorted::BuildOffAlly = false;

			series(Library::Id::Delta5);
			Check("delta5: a disallowed type beside: the other building still gives the area",
				display.PassesProximityCheck(&strict, 0, foundation, &center));
			series(Library::Id::Delta6);
			Check("delta6: Prohibit: a disallowed type within reach forbids it",
				!display.PassesProximityCheck(&strict, 0, foundation, &center));
			west.FirstObject = nullptr;
			Check("delta6: ... none: passes", display.PassesProximityCheck(&strict, 0, foundation, &center));
			farWest.FirstObject = &gapOwn;
			Check("delta6: three cells off: out of Adjacent's reach",
				display.PassesProximityCheck(&strict, 0, foundation, &center));
			Check("delta6: ProhibitDistance=2 reaches it", !display.PassesProximityCheck(&wide, 0, foundation, &center));
			farWest.FirstObject = nullptr;
			FakeBuilding gapEnemy;
			building(gapEnemy, &enemy, &gap);
			west.FirstObject = &gapEnemy;
			Check("delta6: another house's: not asked (modelled)", display.PassesProximityCheck(&strict, 0, foundation, &center));
			FakeBuilding gapAlly;
			building(gapAlly, &ally, &gap);
			west.FirstObject = &gapAlly;
			Check("delta6: an ally's without BuildOffAlly: not asked", display.PassesProximityCheck(&strict, 0, foundation, &center));
			Unsorted::BuildOffAlly = true;
			Check("delta6: an ally's with BuildOffAlly: forbids", !display.PassesProximityCheck(&strict, 0, foundation, &center));
			Unsorted::BuildOffAlly = false;
			near.FirstObject = nullptr;
			west.FirstObject = &gapOwn;
			Check("delta6: no building giving the area: fails as before",
				!display.PassesProximityCheck(&strict, 0, foundation, &center));
			west.FirstObject = nullptr;
			for (FakeBuilding * made : {&anchor, &gapOwn, &gapEnemy, &gapAlly}) {
				made->Type = nullptr;
			}
			cells[8 * 0x200 + 7] = nullptr;
			cells[8 * 0x200 + 5] = nullptr;
			Library::Clear();
		}

		near.FirstObject = nullptr;
		Game::IsActive = false;
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = nullptr;
		HouseClass::ArrayCount = 0;
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
