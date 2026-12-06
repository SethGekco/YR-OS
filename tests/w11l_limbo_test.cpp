// BuildingClass: a building taken off the map (wave 11b, lower range).
// VERIFIES 0x445880 (BuildingClass::Limbo, slot 53)
//
// Expected values by hand from the disassembly. TechnoClass's body
// (0x6F6AC0) is converted and verified in tests/w12a_limbo_test.cpp; here
// its start shows through slot 291 (vt_entry_48C, the first thing it
// calls), which the test's building overrides to record the state it
// found; its end through the building in limbo and the answer. The base
// plan's update (HouseClass::ForgetBaseNode 0x50A490, converted and
// separately verified) shows in the owner's plan: a second node at the
// building's cell moves to the zero cell; the wall damage is that of the
// converted CellClass::DamageWall (0x480CB0, separately verified): a hit of
// 200 on a wall of Strength 100 always takes one stage.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "drawing/drawing.h"
#include "overlaytype/overlaytypeclass.h"
#include "power/powerclass.h"
#include "rules/rulesclass.h"

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// A fire on the building: counts its UnInit (FakeAnim's recorder).
class Fire : public FakeAnim
{
public:
	HouseClass * GetOwningHouse() const override { return nullptr; }
	ObjectTypeClass * GetType() const override { return nullptr; }
};

// The spotlight: counts its UnInit and does nothing else.
class Light : public FakeBuildingLight
{
public:
	void UnInit() override { ++Count; }
	int Count = 0;
};

// What TechnoClass's body showed when it began.
int technoLimbos = 0;
TechnoClass * technoLimboSelf = nullptr;
// The state the techno's part found: whether the base plan was told, the
// owner's tech tree flag and its threat-node flag.
bool forgottenBefore = false;
bool techTreeBefore = false;
bool threatNodeBefore = true;

// The owner's base plan: the building's own node (type 7 at 6,6) and a
// second node at the same cell (type 8).
void PlanNodes(HouseClass & house)
{
	house.Base.BaseNodes.Clear();
	house.Base.BaseNodes.AddItem(BaseNodeClass{7, CellStruct{6, 6}, false, 0});
	house.Base.BaseNodes.AddItem(BaseNodeClass{8, CellStruct{6, 6}, false, 0});
}

// Whether ForgetBaseNode has run: the second node is at the zero cell.
bool Forgotten(HouseClass const & house)
{
	return house.Base.BaseNodes.Count == 2 && house.Base.BaseNodes.Items[1].MapCoords.X == 0
		&& house.Base.BaseNodes.Items[1].MapCoords.Y == 0;
}

// A building whose slot 291 (TechnoClass's sight taken back, the first
// call of TechnoClass::Limbo) records what TechnoClass's body found.
class Watched : public FakeBuilding
{
public:
	void vt_entry_48C(bool, bool, bool, HouseClass *) override
	{
		++technoLimbos;
		technoLimboSelf = this;
		forgottenBefore = Forgotten(*Owner);
		techTreeBefore = Owner->RecheckTechTree;
		threatNodeBefore = Owner->HasThreatNode;
	}
};

void ResetSeams()
{
	technoLimbos = 0;
	technoLimboSelf = nullptr;
	forgottenBefore = false;
	techTreeBefore = false;
	threatNodeBefore = true;
}

// Whether one dirty area holds all of `rect`.
bool Covered(RectangleStruct const & rect)
{
	for (int i = 0; i < Drawing::DirtyAreas.Count; ++i) {
		RectangleStruct const & area = Drawing::DirtyAreas.Items[i].Rect;
		if (area.X <= rect.X && area.Y <= rect.Y && area.X + area.Width >= rect.X + rect.Width
			&& area.Y + area.Height >= rect.Y + rect.Height) {
			return true;
		}
	}
	return false;
}

// Overlay type 5 is a wall of four stages and Strength 100 (the vanishing
// rules of UpdateWallConnections for types 0 to 3 do not reach it).
OverlayTypeClass * * WallTypes()
{
	static OverlayTypeClass overlays[6];
	static OverlayTypeClass * items[6];
	for (int i = 0; i < 6; ++i) {
		items[i] = &overlays[i];
		overlays[i].ArrayIndex = i;
	}
	overlays[5].Wall = true;
	overlays[5].Strength = 100;
	overlays[5].DamageLevels = 4;
	return items;
}

struct Site
{
	Site()
	{
		world.Reset();
		ResetSeams();
		Type.Shape = Foundation::_1x1;
		Building.Type = &Type;
		Building.Owner = &House;
		Building.InLimbo = false;
		Building.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
		House.ArrayIndex = 3;
		Type.ArrayIndex = 7;
		PlanNodes(House);
	}
	~Site()
	{
		for (AnimClass *& fire : Building.DamageFireAnims) {
			fire = nullptr;
		}
		Building.Spotlight = nullptr;
		Game::IsActive = false;
		Unsorted::ScenarioInit = 0;
		HouseClass::CurrentPlayer = nullptr;
		world.Reset();
	}
	HouseClass House;
	BuildingTypeClass Type;
	Watched Building;
};

// Outside an active game: the counts, the fires and (outside scenario
// set-up) the base spacing; true without TechnoClass's body.
void Test_Inactive()
{
	Site site;
	Unsorted::ScenarioInit = 1;
	BuildingTypeClass & type = site.Type;
	type.OrePurifier = true;
	type.Helipad = true;
	type.NumberOfDocks = 2;
	type.InfantryGainSelfHeal = 1;
	type.UnitsGainSelfHeal = 2;
	type.LaserFencePost = true;
	BuildingTypeClass threat;
	threat.IsThreatRatingNode = true;
	Watched & building = site.Building;
	building.ActuallyPlacedOnMap = true;
	building.Upgrades[0] = &threat;
	building.LaserFenceFrame = 5;
	Fire first;
	Fire second;
	building.DamageFireAnims[1] = &first;
	building.DamageFireAnims[5] = &second;
	HouseClass & house = site.House;
	house.NumOrePurifiers = 0;
	house.AirportDocks = 5;
	house.InfantrySelfHeal = 1;
	house.UnitsSelfHeal = 1;

	bool const result = building.BuildingClass::Limbo();

	Check("inactive: true", result);
	Check("inactive: the fires go", first.UnInits == 1 && second.UnInits == 1
		&& building.DamageFireAnims[1] == nullptr && building.DamageFireAnims[5] == nullptr);
	Check("inactive: no ore purifier count below zero", house.NumOrePurifiers == 0);
	Check("inactive: the docks less NumberOfDocks", house.AirportDocks == 3);
	Check("inactive: the infantry heal step goes", house.InfantrySelfHeal == 0);
	Check("inactive: the units heal step, not below zero", house.UnitsSelfHeal == 0);
	Check("inactive: no TechnoClass body, no base plan", technoLimbos == 0 && !Forgotten(site.House));
	Check("inactive: no threat node, no tech tree", !house.HasThreatNode && !house.RecheckTechTree);
	Check("inactive: a post's frame is left during scenario set-up", building.LaserFenceFrame == 5);
}

// A building never placed takes nothing off the counts; outside scenario
// set-up the base spacing is unmarked and a post ends dark.
void Test_InactiveNotPlaced()
{
	Site site;
	int const spacing = world.Rules.AIBaseSpacing;
	world.Rules.AIBaseSpacing = 1;
	site.Type.OrePurifier = true;
	site.Type.Helipad = true;
	site.Type.NumberOfDocks = 2;
	site.Type.LaserFencePost = true;
	site.Building.ActuallyPlacedOnMap = false;
	site.Building.LaserFenceFrame = 5;
	site.House.NumOrePurifiers = 2;
	site.House.AirportDocks = 5;
	unsigned const bit = 1u << 3;
	world.At(6, 6).BaseSpacerOfHouses = bit;
	world.At(12, 12).BaseSpacerOfHouses = bit;

	bool const result = site.Building.BuildingClass::Limbo();

	Check("not placed: true", result);
	Check("not placed: the counts are left", site.House.NumOrePurifiers == 2 && site.House.AirportDocks == 5);
	Check("not placed: the base spacing is unmarked", world.At(6, 6).BaseSpacerOfHouses == 0);
	Check("not placed: a cell out of reach keeps its mark", world.At(12, 12).BaseSpacerOfHouses == bit);
	Check("not placed: a post ends dark", site.Building.LaserFenceFrame == 0);
	Check("not placed: no TechnoClass body", technoLimbos == 0);
	world.At(6, 6).BaseSpacerOfHouses = 0;
	world.At(12, 12).BaseSpacerOfHouses = 0;
	site.House.Base.Cells_24.Clear();
	world.Rules.AIBaseSpacing = spacing;
}

// In an active game: a wall tower's walls, the blocking counts, the
// redraw, the spotlight, the owner's flags and the player's sidebar, the
// base plan, then TechnoClass's body; a threat node acquired again.
void Test_ActiveWallTower()
{
	Site site;
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	world.Rules.WallTower = &site.Type;
	HouseClass::CurrentPlayer = &site.House;
	PowerClass::Instance.PowerNeedRedraw = false;
	world.Tactical.Redrawing = false;

	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, WallTypes(), 6);
	CellClass & east = world.At(7, 6);   // undamaged: one stage more
	east.OverlayTypeIndex = 5;
	east.OverlayData = 0x03;
	CellClass & south = world.At(6, 7);  // damaged already: left at its stage
	south.OverlayTypeIndex = 5;
	south.OverlayData = 0x21;
	CellClass & corner = world.At(7, 7); // diagonal: not hit
	corner.OverlayTypeIndex = 5;
	corner.OverlayData = 0x00;

	for (int y = 4; y <= 8; ++y) {
		for (int x = 4; x <= 8; ++x) {
			world.At(x, y).BlockedNeighbours = 2;
		}
	}
	site.Building.RenderDimensions = RectangleStruct{100, 80, 30, 20};
	Drawing::DirtyAreas.Count = 0;
	Light light;
	site.Building.Spotlight = &light;
	BuildingTypeClass threat;
	threat.IsThreatRatingNode = true;
	site.Building.Upgrades[2] = &threat;

	bool const result = site.Building.BuildingClass::Limbo();

	Check("tower: TechnoClass's body runs and answers: in limbo", result && technoLimbos == 1
		&& technoLimboSelf == &site.Building && site.Building.InLimbo);
	Check("tower: the base plan is told, before", Forgotten(site.House) && forgottenBefore);
	Check("tower: its own node kept (not a multiplayer game)", site.House.Base.BaseNodes.Items[0].BuildingTypeIndex == 7
		&& site.House.Base.BaseNodes.Items[0].MapCoords.X == 6 && site.House.Base.BaseNodes.Items[0].MapCoords.Y == 6);
	Check("tower: the tech tree flag, before", techTreeBefore && site.House.RecheckTechTree);
	Check("tower: the threat node, after", !threatNodeBefore && site.House.HasThreatNode);
	Check("tower: the undamaged wall takes a stage", (east.OverlayData >> 4) == 1 && east.OverlayTypeIndex == 5);
	Check("tower: the damaged wall keeps its stage", (south.OverlayData >> 4) == 2 && south.OverlayTypeIndex == 5);
	Check("tower: the diagonal wall is not hit", (corner.OverlayData >> 4) == 0);
	bool blocked = true;
	for (int y = 4; y <= 8; ++y) {
		for (int x = 4; x <= 8; ++x) {
			bool const ring = x >= 5 && x <= 7 && y >= 5 && y <= 7;
			blocked = blocked && world.At(x, y).BlockedNeighbours == (ring ? 1 : 2);
		}
	}
	Check("tower: the footprint and its ring block one less", blocked);
	Check("tower: the building's rectangle is redrawn", Covered(RectangleStruct{100, 80, 30, 20}));
	Check("tower: the spotlight goes", light.Count == 1);
	Check("tower: the player's sidebar", PowerClass::Instance.PowerNeedRedraw && world.Tactical.Redrawing);

	for (int y = 4; y <= 8; ++y) {
		for (int x = 4; x <= 8; ++x) {
			world.At(x, y).BlockedNeighbours = 0;
			world.At(x, y).OverlayTypeIndex = -1;
			world.At(x, y).OverlayData = 0;
		}
	}
	Drawing::DirtyAreas.Count = 0;
	PowerClass::Instance.PowerNeedRedraw = false;
	world.Rules.WallTower = nullptr;
}

// A gate's wall ends join up again; a type that becomes a tile keeps the
// blocking counts; a building in limbo already goes straight to
// TechnoClass's body (which leaves it be).
void Test_ActiveGate()
{
	Site site;
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	world.Rules.GDIGateOne = &site.Type;
	static IsometricTileTypeClass tile;
	site.Type.ToTile = &tile;
	world.At(6, 6).BlockedNeighbours = 2;
	world.At(5, 5).BlockedNeighbours = 2;
	// The walls at the gate's ends, (5, 6) and (9, 6), have joins that
	// no neighbour backs: they lose them (the stage stays). A wall above
	// the gate is left (only the second kind of gate looks there).
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, WallTypes(), 6);
	CellClass & west = world.At(5, 6);
	west.OverlayTypeIndex = 5;
	west.OverlayData = 0x0F;
	CellClass & east = world.At(9, 6);
	east.OverlayTypeIndex = 5;
	east.OverlayData = 0x2F;
	CellClass & north = world.At(6, 4);
	north.OverlayTypeIndex = 5;
	north.OverlayData = 0x0F;

	bool const result = site.Building.BuildingClass::Limbo();

	Check("gate: TechnoClass's body answers", result && technoLimbos == 1 && site.Building.InLimbo
		&& Forgotten(site.House));
	Check("gate: a type that becomes a tile keeps the blocking counts",
		world.At(6, 6).BlockedNeighbours == 2 && world.At(5, 5).BlockedNeighbours == 2);
	Check("gate: no threat node", !site.House.HasThreatNode);
	Check("gate: the west end's joins are worked out again", west.OverlayData == 0x00);
	Check("gate: the east end's joins, its stage kept", east.OverlayData == 0x20);
	Check("gate: a wall off the ends is left", north.OverlayData == 0x0F);
	for (CellClass * cell : {&west, &east, &north}) {
		cell->OverlayTypeIndex = -1;
		cell->OverlayData = 0;
	}
	world.Rules.GDIGateOne = nullptr;
	world.At(6, 6).BlockedNeighbours = 0;
	world.At(5, 5).BlockedNeighbours = 0;

	// In limbo already: nothing but TechnoClass's body, which does nothing
	// either and answers false (ObjectClass's).
	ResetSeams();
	PlanNodes(site.House);
	site.Building.InLimbo = true;
	site.House.RecheckTechTree = false;
	bool const again = site.Building.BuildingClass::Limbo();
	Check("in limbo: TechnoClass's body alone, false", !again && technoLimbos == 0 && !Forgotten(site.House)
		&& !site.House.RecheckTechTree);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	Test_Inactive();
	Test_InactiveNotPlaced();
	Test_ActiveWallTower();
	Test_ActiveGate();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
