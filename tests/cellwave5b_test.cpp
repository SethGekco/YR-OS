// VERIFIES 0x47E8A0 (CellClass::AddContent), VERIFIES 0x480A30 (GetCellCoords),
// VERIFIES 0x486840 (GetCoords), VERIFIES 0x487950 (IsShrouded), VERIFIES 0x4879B0 (IsFogged),
// VERIFIES 0x485010 (GetContainedTiberiumIndex), VERIFIES 0x484FF0 (GetUIName), VERIFIES 0x485020
// (GetContainedTiberiumValue), VERIFIES 0x481870 (UpdateThreat), VERIFIES 0x4838E0
// (CanTiberiumGerminate). Expected values worked out by hand: the threat
// index of the cell (8, 12) is 8/4 + 131 + (12/4) * 130 = 523, which is
// row 4, column 3 of a house's 130-wide table; the usable area of the
// test map (width 50, visible rectangle 2, 3, 40, 60) is 56 < x + y <=
// 178, x - y < 34, y - x < 46.
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "session/sessionclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/tiberiumclass.h"
#include "w12a_typerules.h"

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

// An object that records what a cell tells it on arrival.
class Watched : public FakeObject
{
public:
	explicit Watched(AbstractType kind) : FakeObject(kind) {}
	bool DiscoveredBy(HouseClass * house) override
	{
		++Discoveries;
		LastDiscoverer = house;
		return true;
	}
	bool IsStandingStill() const override { return Still; }
	void MarkAllOccupationBits(CoordStruct const & coords) override
	{
		++Occupations;
		LastOccupied = coords;
	}
	bool Still = true;
	int Discoveries = 0;
	HouseClass * LastDiscoverer = nullptr;
	int Occupations = 0;
	CoordStruct LastOccupied{};
};

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the overlay types' destructors tell the rules (w12a_typerules.h)
	int const savedLevelHeight = Unsorted::LevelHeight;
	Unsorted::LevelHeight = 104;

	std::vector<CellClass *> cells(0x40000, nullptr);
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());

	static HouseClass player;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	int const savedMode = SessionClass::Instance.GameMode;

	// AddContent
	{
		static CellClass cell;
		cell.MapCoords = CellStruct{3, 7};
		cells[7 * 0x200 + 3] = &cell;
		CoordStruct const centre{3 * 256 + 128, 7 * 256 + 128, 0};

		Watched a(AbstractType::Unit);
		Watched b(AbstractType::Unit);
		Watched house(AbstractType::Building);
		Watched soldier(AbstractType::Infantry);
		a.Location = CoordStruct{900, 1900, 5};

		// A shrouded cell in a campaign: nobody is told.
		SessionClass::Instance.GameMode = 0;
		cell.AddContent(nullptr, false);
		Check("null adds nothing", cell.FirstObject == nullptr && cell.AltObject == nullptr);
		cell.AddContent(&a, false);
		Check("the first object is the head", cell.FirstObject == &a && a.NextObject == nullptr);
		Check("hidden cell in a campaign: not discovered", a.Discoveries == 0);
		Check("a standing vehicle marks where it is", a.Occupations == 1 && Same(a.LastOccupied, a.Location));

		// Outside a campaign the object is told even on a hidden cell.
		SessionClass::Instance.GameMode = 3;
		cell.AddContent(&b, false);
		Check("the next object goes to the front", cell.FirstObject == &b && b.NextObject == &a && a.NextObject == nullptr);
		Check("hidden cell outside a campaign: discovered by the player", b.Discoveries == 1 && b.LastDiscoverer == &player);

		// The second link is left where it is (but told and marked again).
		cell.AddContent(&a, false);
		Check("the second link is not moved", cell.FirstObject == &b && b.NextObject == &a && a.NextObject == nullptr);
		Check("it is still told", a.Discoveries == 1 && a.Occupations == 2);

		// A building goes behind everything and marks the cell's centre
		// at height 0, not its own position.
		house.Location = CoordStruct{1, 2, 3};
		cell.AddContent(&house, false);
		Check("a building goes to the end", cell.FirstObject == &b && a.NextObject == &house && house.NextObject == nullptr);
		Check("a building marks the cell's centre", house.Occupations == 1 && Same(house.LastOccupied, centre));

		// Infantry and anything moving mark nothing.
		cell.AddContent(&soldier, false);
		Check("infantry goes to the front", cell.FirstObject == &soldier && soldier.NextObject == &b);
		Check("infantry marks nothing", soldier.Occupations == 0);

		// The bridge list is separate.
		Watched upper(AbstractType::Unit);
		upper.Still = false;
		cell.AddContent(&upper, true);
		Check("the bridge list takes it", cell.AltObject == &upper && upper.NextObject == nullptr && cell.FirstObject == &soldier);
		Check("a moving object marks nothing", upper.Occupations == 0);

		// A building into an empty list is its head.
		cell.FirstObject = nullptr;
		house.NextObject = nullptr;
		house.Occupations = 0;
		cell.AddContent(&house, false);
		Check("a building alone is the head", cell.FirstObject == &house && house.NextObject == nullptr && house.Occupations == 1);

		// A revealed cell in a campaign: discovered.
		SessionClass::Instance.GameMode = 0;
		cell.FirstObject = nullptr;
		cell.AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
		Watched c(AbstractType::Unit);
		cell.AddContent(&c, false);
		Check("revealed cell in a campaign: discovered", c.Discoveries == 1 && c.LastDiscoverer == &player);

		// Quirk kept: the head added again follows itself.
		cell.AddContent(&c, false);
		Check("quirk: the head added again follows itself", cell.FirstObject == &c && c.NextObject == &c);
		c.NextObject = nullptr;

		// IsShrouded / IsFogged ask the map about the cell's centre.
		Check("a revealed cell is not shrouded", !cell.IsShrouded());
		cell.AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
		Check("an unrevealed cell is shrouded", cell.IsShrouded());
		Check("no cell is fogged", !cell.IsFogged());

		cell.FirstObject = nullptr;
		cell.AltObject = nullptr;
		cells[7 * 0x200 + 3] = nullptr;
	}

	// GetCellCoords and GetCoords: the centre, at the floor's height there.
	{
		CellClass cell;
		cell.MapCoords = CellStruct{3, 7};
		CoordStruct coords{-1, -1, -1};
		Check("GetCellCoords answers its buffer", cell.GetCellCoords(&coords) == &coords);
		Check("GetCellCoords: the centre", Same(coords, CoordStruct{896, 1920, 0}));
		coords = CoordStruct{-1, -1, -1};
		Check("GetCoords answers its buffer", cell.GetCoords(&coords) == &coords);
		Check("GetCoords: the centre", Same(coords, CoordStruct{896, 1920, 0}));
		cell.Level = 3;
		cell.GetCellCoords(&coords);
		Check("GetCellCoords: three levels up", Same(coords, CoordStruct{896, 1920, 312}));
		cell.GetCoords(&coords);
		Check("GetCoords: three levels up", Same(coords, CoordStruct{896, 1920, 312}));
		cell.MapCoords = CellStruct{-2, 0};
		cell.GetCoords(&coords);
		Check("GetCoords: a negative column", coords.X == -384 && coords.Y == 128);
	}

	// The ore on a cell.
	{
		OverlayTypeClass types[4];
		for (int i = 0; i < 4; ++i) {
			types[i].ArrayIndex = i;
			OverlayTypeClass::Array.AddItem(&types[i]);
		}
		types[1].Tiberium = true;
		types[2].Tiberium = true;
		types[3].Tiberium = true;
		static WideChar const Name[] = u"Gems";
		TiberiumClass ore;
		ore.ArrayIndex = 0;
		ore.Image = &types[1];
		ore.NumImages = 1;
		ore.Value = 7;
		TiberiumClass gems;
		gems.ArrayIndex = 1;
		gems.Image = &types[2];
		gems.NumImages = 2;
		gems.Value = 25;
		gems.UIName = Name;
		TiberiumClass * ores[2] = {&ore, &gems};
		TiberiumClass::Array.Items = ores;
		TiberiumClass::Array.Count = 2;

		CellClass cell;
		Check("no overlay: no ore", cell.GetContainedTiberiumIndex() == -1 && cell.GetUIName() == nullptr && cell.GetContainedTiberiumValue() == 0);
		cell.OverlayTypeIndex = 0;
		cell.OverlayData = 9;
		Check("an overlay that is not ore", cell.GetContainedTiberiumIndex() == -1 && cell.GetUIName() == nullptr && cell.GetContainedTiberiumValue() == 0);
		cell.OverlayTypeIndex = 3;
		cell.OverlayData = 4;
		Check("the second ore's index", cell.GetContainedTiberiumIndex() == 1);
		Check("the ore's name", cell.GetUIName() == Name);
		Check("value: 25 a unit, frame 4 is five units", cell.GetContainedTiberiumValue() == 125);
		cell.OverlayTypeIndex = 1;
		cell.OverlayData = 0;
		Check("the first ore, first frame", cell.GetContainedTiberiumIndex() == 0 && cell.GetContainedTiberiumValue() == 7);
		cell.OverlayData = 11;
		Check("the first ore, last frame", cell.GetContainedTiberiumValue() == 84);

		TiberiumClass::Array.Items = nullptr;
		TiberiumClass::Array.Count = 0;
		OverlayTypeClass::Array.Clear();
	}

	// UpdateThreat
	{
		static HouseClass own;
		static HouseClass ally;
		static HouseClass enemy;
		own.ArrayIndex = 0;
		ally.ArrayIndex = 1;
		ally.Allies = 1u << 0;
		enemy.ArrayIndex = 2;
		HouseClass * houses[4] = {&own, nullptr, &ally, &enemy};
		HouseClass::ArrayItems = houses;
		HouseClass::ArrayCount = 4;

		CellClass cell;
		cell.MapCoords = CellStruct{8, 12};
		cell.UpdateThreat(0, 100);
		auto const total = [](HouseClass const & house) {
			unsigned sum = 0;
			for (auto const & row : house.ThreatPosedEstimates) {
				for (unsigned value : row) {
					sum += value;
				}
			}
			return sum;
		};
		Check("the house itself is not told", total(own) == 0);
		Check("an ally is not told", total(ally) == 0);
		Check("the enemy: the full amount at the cell's block", enemy.ThreatPosedEstimates[4][3] == 100);
		Check("half along the sides", enemy.ThreatPosedEstimates[4][2] == 50 && enemy.ThreatPosedEstimates[4][4] == 50
			&& enemy.ThreatPosedEstimates[3][3] == 50 && enemy.ThreatPosedEstimates[5][3] == 50);
		Check("a quarter at the corners", enemy.ThreatPosedEstimates[3][2] == 25 && enemy.ThreatPosedEstimates[3][4] == 25
			&& enemy.ThreatPosedEstimates[5][2] == 25 && enemy.ThreatPosedEstimates[5][4] == 25);
		Check("nothing else", total(enemy) == 400);
		cell.UpdateThreat(0, -60);
		Check("taken away again", enemy.ThreatPosedEstimates[4][3] == 40 && enemy.ThreatPosedEstimates[4][2] == 20 && enemy.ThreatPosedEstimates[3][2] == 10);
		// Told about house 2's units, house 0 and its ally both listen.
		cell.UpdateThreat(2, 8);
		Check("the other side hears of the enemy", own.ThreatPosedEstimates[4][3] == 8 && ally.ThreatPosedEstimates[4][3] == 8 && enemy.ThreatPosedEstimates[4][3] == 40);
		cell.UpdateThreat(0, -1000);
		Check("never below nothing", total(enemy) == 0);

		HouseClass::ArrayItems = nullptr;
		HouseClass::ArrayCount = 0;
	}

	// CanTiberiumGerminate
	{
		RectangleStruct const savedMapRect = MapClass::Instance.MapRect;
		RectangleStruct const savedVisible = MapClass::Instance.VisibleRect;
		bool const savedActive = Game::IsActive;
		GroundType::Data const savedClear = GroundType::Array[static_cast<int>(LandType::Clear)];
		GroundType::Data const savedWater = GroundType::Array[static_cast<int>(LandType::Water)];
		MapClass::Instance.MapRect.Width = 50;
		MapClass::Instance.VisibleRect = RectangleStruct{2, 3, 40, 60};
		GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = true;
		GroundType::Array[static_cast<int>(LandType::Water)].Buildable = false;
		Game::IsActive = false;

		IsometricTileTypeClass tile;
		tile.AllowTiberium = true;
		IsometricTileTypeClass::Array.AddItem(&tile);

		static CellClass cell;
		cell.MapCoords = CellStruct{40, 30};
		cells[30 * 0x200 + 40] = &cell;
		cell.IsoTileTypeIndex = 0;
		cell.OverlayTypeIndex = -1;
		cell.Land = LandType::Clear;

		Check("clear buildable ground takes ore", cell.CanTiberiumGerminate(nullptr));
		tile.AllowTiberium = false;
		Check("not on a tile that forbids it", !cell.CanTiberiumGerminate(nullptr));
		cell.IsoTileTypeIndex = 5;
		Check("a tile index past the theater's tiles passes", cell.CanTiberiumGerminate(nullptr));
		cell.IsoTileTypeIndex = -1;
		Check("a negative tile index passes", cell.CanTiberiumGerminate(nullptr));
		tile.AllowTiberium = true;
		cell.IsoTileTypeIndex = 0;

		cell.SlopeIndex = 1;
		Check("not on a ramp", !cell.CanTiberiumGerminate(nullptr));
		cell.SlopeIndex = 0;
		cell.OverlayTypeIndex = 2;
		Check("not under an overlay", !cell.CanTiberiumGerminate(nullptr));
		cell.OverlayTypeIndex = -1;
		cell.Land = LandType::Water;
		Check("not on ground nothing is built on", !cell.CanTiberiumGerminate(nullptr));
		cell.Land = LandType::Clear;
		cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
		Check("not on a bridge head", !cell.CanTiberiumGerminate(nullptr));
		cell.Flags = 0x400;
		Check("not under a bridge body", !cell.CanTiberiumGerminate(nullptr));
		cell.Flags = 0x200;
		Check("another flag does not matter", cell.CanTiberiumGerminate(nullptr));
		cell.Flags = 0;

		// Outside the playable area: x + y = 20 is not above 56.
		static CellClass outside;
		outside.MapCoords = CellStruct{10, 10};
		cells[10 * 0x200 + 10] = &outside;
		outside.IsoTileTypeIndex = 0;
		Check("not outside the playable area", !outside.CanTiberiumGerminate(nullptr));
		// The lowest diagonal inside is x + y = 57.
		outside.MapCoords = CellStruct{28, 28};
		cells[28 * 0x200 + 28] = &outside;
		Check("the diagonal x + y = 56 is outside", !outside.CanTiberiumGerminate(nullptr));
		outside.MapCoords = CellStruct{29, 28};
		cells[28 * 0x200 + 29] = &outside;
		Check("the diagonal x + y = 57 is inside", outside.CanTiberiumGerminate(nullptr));
		// One level up the edge moves one diagonal further.
		outside.Level = 1;
		Check("a raised cell on x + y = 57 is outside", !outside.CanTiberiumGerminate(nullptr));
		outside.Level = 0;

		// What stands on the cell counts only while a game runs.
		BuildingTypeClass visible;
		BuildingTypeClass unseen;
		unseen.Invisible = true;
		BuildingTypeClass hidden;
		hidden.InvisibleInGame = true;
		static FakeBuilding building;
		static FakeBuilding second;
		building.Type = &visible;
		building.Health = 100;
		second.Type = &visible;
		second.Health = 100;
		cell.FirstObject = &building;
		Check("no game running: a building does not matter", cell.CanTiberiumGerminate(nullptr));
		Game::IsActive = true;
		Check("a standing building keeps ore off", !cell.CanTiberiumGerminate(nullptr));
		building.Type = &unseen;
		Check("an invisible building does not", cell.CanTiberiumGerminate(nullptr));
		building.Type = &hidden;
		Check("nor one invisible in game", cell.CanTiberiumGerminate(nullptr));
		building.Type = &visible;
		building.Health = 0;
		Check("nor a dead one", cell.CanTiberiumGerminate(nullptr));
		building.NextObject = &second;
		Check("quirk: only the first building is looked at", cell.CanTiberiumGerminate(nullptr));
		building.NextObject = nullptr;

		TerrainTypeClass plain;
		TerrainTypeClass spawner;
		spawner.SpawnsTiberium = true;
		static FakeTerrain tree;
		static FakeTerrain oreTree;
		tree.Type = &plain;
		oreTree.Type = &spawner;
		cell.FirstObject = &oreTree;
		Check("an ore tree keeps ore off its own cell", !cell.CanTiberiumGerminate(nullptr));
		cell.FirstObject = &tree;
		Check("another tree does not", cell.CanTiberiumGerminate(nullptr));
		tree.NextObject = &oreTree;
		Check("quirk: only the first terrain object is looked at", cell.CanTiberiumGerminate(nullptr));
		tree.NextObject = nullptr;
		// A unit before the ore tree is passed over.
		static FakeUnit unit;
		cell.FirstObject = &unit;
		unit.NextObject = &oreTree;
		Check("other objects are passed over", !cell.CanTiberiumGerminate(nullptr));
		unit.NextObject = nullptr;
		Game::IsActive = false;
		cell.FirstObject = &oreTree;
		Check("no game running: an ore tree does not matter", cell.CanTiberiumGerminate(nullptr));
		cell.FirstObject = nullptr;

		IsometricTileTypeClass::Array.Clear();
		cells[30 * 0x200 + 40] = nullptr;
		cells[10 * 0x200 + 10] = nullptr;
		cells[28 * 0x200 + 28] = nullptr;
		cells[28 * 0x200 + 29] = nullptr;
		MapClass::Instance.MapRect = savedMapRect;
		MapClass::Instance.VisibleRect = savedVisible;
		Game::IsActive = savedActive;
		GroundType::Array[static_cast<int>(LandType::Clear)] = savedClear;
		GroundType::Array[static_cast<int>(LandType::Water)] = savedWater;
	}

	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = savedPlayer;
	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;
	Unsorted::LevelHeight = savedLevelHeight;

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
