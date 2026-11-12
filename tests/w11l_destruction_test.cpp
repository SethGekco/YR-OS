// BuildingClass: what a destroyed building leaves on the map (wave 11b,
// lower range).
// VERIFIES 0x441F60 (BuildingClass::AfterDestruction (?))
//
// Expected values by hand from the disassembly, except the redrawn
// rectangle: its model is the converted CellClass::ShapeRect and
// GetContainingRect joined by Drawing::Union (the executable inlines the
// union), and the test asks only that a dirty area covers it.
#include "w10a_world.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "w12a_typerules.h"

using namespace W10a;

namespace {

CellStruct Footprint[5] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0x7FFF, 0x7FFF}};

// RecalcAttributes reads the overlay type of overlay 239: 240 types. Made
// on first use: a static made while main runs goes before the
// announcement lists its destructor (0x5FEF30) tells, which a
// namespace-scope array would outlive.
OverlayTypeClass * OverlayTypes()
{
	static OverlayTypeClass types[240];
	return types;
}
OverlayTypeClass * overlayItems[240];

struct Site
{
	explicit Site(World & world) : World_(world)
	{
		world.Reset();
		Type.Strength = 100;
		Type.FoundationData = Footprint;
		Building.Type = &Type;
		Building.Owner = &House;
		Building.Health = 0;
		// The render coordinates (Location less 128 on X and Y) lie in the
		// cell (6, 6).
		Building.Location = CoordStruct{6 * 256 + 138, 6 * 256 + 148, 0};
		for (int i = 0; i < 240; ++i) {
			overlayItems[i] = &OverlayTypes()[i];
			OverlayTypes()[i].ArrayIndex = i;
		}
	}
	~Site()
	{
		// World::Reset leaves Rubble alone.
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				World_.At(x, y).Rubble = nullptr;
			}
		}
		World_.Reset();
	}
	World & World_;
	HouseClass House;
	BuildingTypeClass Type;
	FakeBuilding Building;
};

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

void Test_Rubble(World & world)
{
	Site site(world);
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlayItems, 240);
	static SHPStruct rubbleShape{};
	site.Type.LeaveRubble = true;
	site.Type.Rubble = &rubbleShape;
	static BuildingTypeClass other;
	CellClass & east = world.At(7, 6);
	east.Rubble = &other;
	east.OverlayTypeIndex = 5;
	CellClass & away = world.At(9, 9);
	away.Rubble = &other;
	away.OverlayTypeIndex = 5;
	CellClass & origin = world.At(6, 6);
	origin.AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
	origin.VisibleFrame = Unsorted::CurrentFrame - 1;
	// RegisterCellAsVisible looks at nothing while the map waits for a
	// full redraw.
	int const savedRedraw = MapClass::Instance.RedrawBitfield;
	MapClass::Instance.RedrawBitfield = 0;
	Drawing::DirtyAreas.Count = 0;

	site.Building.BuildingClass::AfterDestruction();

	bool overlays = true;
	for (CellStruct const * at = Footprint; at->X != 0x7FFF; ++at) {
		overlays = overlays && world.At(6 + at->X, 6 + at->Y).OverlayTypeIndex == 0xEF;
	}
	Check("rubble: every footprint cell gets overlay 239", overlays);
	Check("rubble: the other footprint cells lose their rubble", east.Rubble == nullptr
		&& world.At(6, 7).Rubble == nullptr && world.At(7, 7).Rubble == nullptr);
	Check("rubble: the origin cell keeps the building's type", origin.Rubble == &site.Type);
	Check("rubble: a cell off the footprint is left", away.Rubble == &other && away.OverlayTypeIndex == 5);
	Check("rubble: the origin cell is noted visible", origin.VisibleFrame == Unsorted::CurrentFrame);
	RectangleStruct shape;
	RectangleStruct containing;
	RectangleStruct both;
	Drawing::Union(&both, *origin.GetContainingRect(&containing), *origin.ShapeRect(&shape));
	both.X -= DSurface::ViewBounds.X;
	both.Y -= DSurface::ViewBounds.Y;
	Check("rubble: the origin cell's area is redrawn", Drawing::DirtyAreas.Count > 0 && Covered(both));
	Check("rubble: no crate without CrateBeneath", MapClass::Instance.Crates[0].Location.X == 0
		&& MapClass::Instance.Crates[0].Location.Y == 0);
	Drawing::DirtyAreas.Count = 0;
	MapClass::Instance.RedrawBitfield = savedRedraw;
	origin.AltFlags = 0;
}

void Test_NoRubble(World & world)
{
	// Without LeaveRubble GetRubbleImage answers false: nothing changes.
	Site site(world);
	static SHPStruct rubbleShape{};
	site.Type.LeaveRubble = false;
	site.Type.Rubble = &rubbleShape;
	static BuildingTypeClass other;
	CellClass & east = world.At(7, 6);
	east.Rubble = &other;
	east.OverlayTypeIndex = 5;
	site.Building.BuildingClass::AfterDestruction();
	Check("no rubble: the cells are left", east.Rubble == &other && east.OverlayTypeIndex == 5
		&& world.At(6, 6).OverlayTypeIndex == -1 && world.At(6, 6).Rubble == nullptr);
}

// CrateBeneath: a crate placed on the origin cell, money (powerup 0) or
// powerup 0x14 (which leaves the cell's OverlayData as it was).
void Test_Crate(World & world, bool money)
{
	Site site(world);
	static OverlayTypeClass crateType;
	static OverlayTypeClass * crateItems[1] = {&crateType};
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, crateItems, 1);
	crateType.ArrayIndex = 0;
	world.Rules.WoodCrateImg = &crateType;
	world.Rules.WaterCrateImg = &crateType;
	world.Rules.CrateRegen = 1.0;
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	MapClass & map = MapClass::Instance;
	for (Crate & crate : map.Crates) {
		crate.Location = CellStruct{0, 0};
	}
	site.Type.LeaveRubble = false;
	site.Type.CrateBeneath = true;
	site.Type.CrateBeneathIsMoney = money;
	world.At(6, 6).OverlayData = 9;

	site.Building.BuildingClass::AfterDestruction();

	char const * const name = money ? "crate, money: placed on the origin cell" : "crate, powerup 0x14: placed on the origin cell";
	Check(name, map.Crates[0].Location.X == 6 && map.Crates[0].Location.Y == 6);
	if (money) {
		Check("crate, money: the cell's data is 0", world.At(6, 6).OverlayData == 0);
	} else {
		Check("crate, powerup 0x14: the cell's data is left", world.At(6, 6).OverlayData == 9);
	}
	for (Crate & crate : map.Crates) {
		crate.Location = CellStruct{0, 0};
	}
	world.At(6, 6).OverlayData = 0;
	world.At(6, 6).OverlayTypeIndex = -1;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedCost;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the overlay types' destructors tell the rules (w12a_typerules.h)
	static World world;
	Test_Rubble(world);
	Test_NoRubble(world);
	Test_Crate(world, true);
	Test_Crate(world, false);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
