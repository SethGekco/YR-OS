// VERIFIES 0x42E6D0
// VERIFIES 0x42E820
// VERIFIES 0x42E780
// VERIFIES 0x42EB50
// VERIFIES 0x42EB20
// VERIFIES 0x42ED60
// The AI base plan's node helpers (wave 17b, lower range): which nodes
// stand, the next one to build and the plan written to an INI, on the wave
// 10a ground in a game (buildings are found in their cells). Expected values
// by hand from the disassembly.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "base/baseclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

CellClass & CellAt(int x, int y)
{
	return *MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

BaseNodeClass Node(int type, int x, int y, bool placed = false)
{
	BaseNodeClass node;
	node.BuildingTypeIndex = type;
	node.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
	node.Placed = placed;
	return node;
}

void Run(World & world)
{
	static BuildingTypeClass plant;   // index 0
	static BuildingTypeClass upgrade; // index 1
	static BuildingTypeClass wall;    // index 2
	static BuildingTypeClass other;   // index 3
	std::strcpy(plant.ID, "W17LPLNT");
	std::strcpy(upgrade.ID, "W17LUPGR");
	std::strcpy(wall.ID, "W17LWALL");
	std::strcpy(other.ID, "W17LOTHR");
	plant.Power = 10;
	std::strcpy(upgrade.PowersUpBuilding, "W17LPLNT");
	static OverlayTypeClass wallOverlay("W17LWOVL");
	static OverlayTypeClass rubble("W17LRUBL");
	wall.Wall = true;
	wall.ToOverlay = &wallOverlay;
	BuildingTypeClass * items[4] = {&plant, &upgrade, &wall, &other};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, items, 4);

	static HouseTypeClass country;
	static HouseClass house;
	static HouseClass enemy;
	house.Type = &country;
	enemy.Type = &country;
	static FakeBuilding standing;
	standing.Type = &plant;
	standing.Owner = &house;
	standing.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
	bool const savedActive = Game::IsActive;
	Game::IsActive = true;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;

	BaseClass base;
	base.Owner = &house;
	auto plan = [&](std::initializer_list<BaseNodeClass> nodes) {
		base.BaseNodes.Clear();
		for (BaseNodeClass const & node : nodes) {
			base.BaseNodes.AddItem(node);
		}
	};
	auto ready = [&]() {
		world.Reset();
		standing.Type = &plant;
		standing.Owner = &house;
		standing.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
		standing.NextObject = nullptr;
		for (BuildingTypeClass *& slot : standing.Upgrades) {
			slot = nullptr;
		}
		CellAt(6, 6).FirstObject = &standing;
	};

	// ShiftBy: word by word.
	BaseNodeClass moved = Node(0, 6, 6);
	moved.ShiftBy(CellStruct{-2, 3});
	Check("shift: moved", moved.MapCoords.X == 4 && moved.MapCoords.Y == 9);
	moved.MapCoords = CellStruct{0x7FFF, 0};
	moved.ShiftBy(CellStruct{1, 0});
	Check("shift: 16-bit wrap", moved.MapCoords.X == -32768);

	// GetBuilding.
	ready();
	plan({Node(0, 6, 6), Node(0, 7, 7), Node(0, 0, 0), Node(-1, 6, 6), Node(3, 6, 6)});
	Check("its building", base.GetBuilding(0) == &standing);
	Check("an empty cell: none", base.GetBuilding(1) == nullptr);
	CellAt(0, 0).FirstObject = &standing;
	Check("the zero cell: none", base.GetBuilding(2) == nullptr);
	CellAt(0, 0).FirstObject = nullptr;
	Check("no type: none", base.GetBuilding(3) == nullptr);
	Check("another type, not an upgrade: none", base.GetBuilding(4) == nullptr);
	standing.Owner = &enemy;
	Check("another house's: none", base.GetBuilding(0) == nullptr);
	standing.Owner = &house;
	standing.Location = CoordStruct{7 * 256 + 128, 6 * 256 + 128, 0};
	Check("listed in the cell, standing elsewhere: none", base.GetBuilding(0) == nullptr);
	standing.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};

	// Upgrades: as many carried as nodes up to this one plan at its cell.
	plan({Node(1, 6, 6), Node(1, 6, 6), Node(1, 5, 5)});
	Check("an upgrade not carried: none", base.GetBuilding(0) == nullptr);
	standing.Upgrades[0] = &upgrade;
	Check("one carried, the first node", base.GetBuilding(0) == &standing);
	Check("one carried, the second node: the first takes it", base.GetBuilding(1) == nullptr);
	standing.Upgrades[2] = &upgrade;
	Check("two carried, the second node", base.GetBuilding(1) == &standing);
	plan({Node(1, 5, 5), Node(1, 6, 6)});
	standing.Upgrades[2] = nullptr;
	Check("a node elsewhere before it does not count", base.GetBuilding(1) == &standing);

	// IsBuilt.
	ready();
	plan({Node(0, 6, 6), Node(0, 9, 9), Node(-1, 9, 9), Node(2, 8, 8)});
	Check("built: its building", base.IsBuilt(0));
	Check("not built", !base.IsBuilt(1));
	Check("no type: not built", !base.IsBuilt(2));
	Check("a wall: not built", !base.IsBuilt(3));
	CellAt(8, 8).OverlayTypeIndex = wallOverlay.ArrayIndex;
	Check("a wall: its overlay there", base.IsBuilt(3));
	CellAt(8, 8).OverlayTypeIndex = rubble.ArrayIndex;
	Check("a wall: another overlay", !base.IsBuilt(3));
	CellAt(8, 8).OverlayTypeIndex = -1;
	standing.Owner = &enemy;
	CellAt(8, 8).FirstObject = &standing;
	Check("a wall: any building there", base.IsBuilt(3));
	CellAt(8, 8).FirstObject = nullptr;
	standing.Owner = &house;

	// NextBuildableIndex and NextBuildable, in the campaign.
	ready();
	plan({Node(0, 6, 6), Node(2, 8, 8, true), Node(0, 9, 9, true)});
	CheckIs("next of any type", base.NextBuildableIndex(-1), 1);
	CheckIs("next plant", base.NextBuildableIndex(0), 2);
	CheckIs("next wall", base.NextBuildableIndex(2), 1);
	CheckIs("no upgrade planned", base.NextBuildableIndex(1), -1);
	Check("next: the node", base.NextBuildable(-1) == &base.BaseNodes.Items[1]);
	Check("none: null", base.NextBuildable(1) == nullptr);

	// LIBRARY Delta6 AI.BasePlan.Rebuild=no (Phobos 0.6): a node placed
	// before is passed over, for any type and by type ([AI]'s for every
	// type, or a type's own); a node never placed is built as before.
	{
		CCINIClass rules;
		rules.WriteString("AI", "AI.BasePlan.Rebuild", "no");
		CCINIClass own;
		own.WriteString("W17LPLNT", "AI.BasePlan.Rebuild", "yes");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&rules);
		CheckIs("delta6 AI.BasePlan.Rebuild=no: placed nodes passed over", base.NextBuildableIndex(-1), -1);
		CheckIs("delta6 AI.BasePlan.Rebuild=no, by type: the placed plant passed over", base.NextBuildableIndex(0), -1);
		CheckIs("delta6 AI.BasePlan.Rebuild=no, the lost-yard look: gamemd's node", Library::Delta6::Plain_Next_Buildable_Index(base), 1);
		CheckIs("delta6 AI.BasePlan.Rebuild=no: passed over again after that look", base.NextBuildableIndex(-1), -1);
		base.BaseNodes.AddItem(Node(0, 10, 10));
		CheckIs("delta6 AI.BasePlan.Rebuild=no: a node never placed", base.NextBuildableIndex(-1), 3);
		CheckIs("delta6 AI.BasePlan.Rebuild=no, by type: the node never placed", base.NextBuildableIndex(0), 3);
		Library::Read_Techno_Type(&plant, &own);
		CheckIs("delta6, the plant's own AI.BasePlan.Rebuild=yes: the placed plant again", base.NextBuildableIndex(-1), 2);
		Library::Clear();
		Library::Select(Library::Id::Delta5);
		Library::Read_General(&rules);
		CheckIs("delta5 AI.BasePlan.Rebuild=no: not read", base.NextBuildableIndex(-1), 1);
		Library::Clear();
		base.BaseNodes.Count = 3;
	}

	// Outside the campaign a node placed before must be ready again: the
	// wall has no building of the house beside it (no), the plant makes
	// power (yes, and its cell is forgotten).
	SessionClass::Instance.GameMode = 3;
	CheckIs("skirmish: the wall not ready, the plant", base.NextBuildableIndex(-1), 2);
	Check("skirmish: the plant's cell forgotten", base.BaseNodes.Items[2].MapCoords.X == 0
		&& base.BaseNodes.Items[2].MapCoords.Y == 0 && base.BaseNodes.Items[1].MapCoords.X == 8);
	base.BaseNodes.Items[2].MapCoords = CellStruct{9, 9};
	base.BaseNodes.Items[1].Placed = false;
	CheckIs("skirmish: a node never placed counts", base.NextBuildableIndex(-1), 1);
	base.BaseNodes.Items[1].Placed = true;
	static FakeBuilding neighbour;
	neighbour.Type = &other;
	neighbour.Owner = &house;
	neighbour.Location = CoordStruct{8 * 256 + 128, 7 * 256 + 128, 0};
	CellAt(8, 7).FirstObject = &neighbour;
	CheckIs("skirmish: the wall beside a building of the house", base.NextBuildableIndex(-1), 1);
	Check("skirmish: the wall's cell forgotten", base.BaseNodes.Items[1].MapCoords.X == 0);
	CheckIs("by type: no readiness asked", base.NextBuildableIndex(0), 2);
	CellAt(8, 7).FirstObject = nullptr;
	SessionClass::Instance.GameMode = 0;
	ready();
	plan({Node(0, 6, 6)});
	CheckIs("all built", base.NextBuildableIndex(-1), -1);

	// Write_INI.
	plan({Node(0, 6, 6), Node(-1, 3, 4)});
	base.PercentBuilt = 40;
	CCINIClass ini;
	base.Write_INI(ini, "W17LBase");
	char text[64];
	CheckIs("ini: PercentBuilt", ini.ReadInteger("W17LBase", "PercentBuilt", -1), 40);
	CheckIs("ini: NodeCount", ini.ReadInteger("W17LBase", "NodeCount", -1), 2);
	ini.ReadString("W17LBase", "000", "", text, sizeof text);
	Check("ini: a node by its type's ID", std::strcmp(text, "W17LPLNT,6,6") == 0);
	ini.ReadString("W17LBase", "001", "", text, sizeof text);
	Check("ini: a node without a type by its index", std::strcmp(text, "-1,3,4") == 0);

	base.BaseNodes.Clear();
	CellAt(6, 6).FirstObject = nullptr;
	Game::IsActive = savedActive;
	SessionClass::Instance.GameMode = savedMode;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	static World w;
	Run(w);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
