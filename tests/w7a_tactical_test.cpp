// VERIFIES 0x4A8D50 (DisplayClass::SetActiveFoundationCopy)
// VERIFIES 0x4A9650 (DisplayClass::MarkFoundationCopy)
// VERIFIES 0x4AEB10 (DisplayClass::GetObjectToFollow)
// VERIFIES 0x4AEB30 (DisplayClass::SetObjectToFollow)
// VERIFIES 0x6D2360 (TacticalClass::PixelToCoords)
// VERIFIES 0x6D2790 (TacticalClass::RegisterDirtyArea)
// VERIFIES 0x6DA560 (TacticalClass::PointerExpired)
// VERIFIES 0x6DBCE0 (TacticalClass::GetClassID)
// VERIFIES 0x6DC450 (TacticalClass::WhatAmI)
// VERIFIES 0x6DC460 (TacticalClass::Size)
// VERIFIES 0x4852D0 (CellClass::MarkDiamondDirty)
// VERIFIES 0x483C80 (CellClass::RecalcPassability)
// Expected values by hand, from the pseudocode. The dirty rectangles are
// worked out with Drawing::Intersect and Drawing::Union as converted (the
// union is one pixel too large where its second rectangle reaches further
// right or down); each case says its arithmetic. The view's matrix holds
// powers of two so every float result is exact. The usable area for a map
// 100 wide with the visible rectangle (2, 3, 40, 50) is 106 + level <
// x + y <= 208 + level, x - y < -16, y - x < 96.
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "w12a_typerules.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <memory>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

CellStruct const End{0x7FFF, 0x7FFF};

// The TechnoClass constructor appends to TechnoClass::Array and nothing
// takes a techno out again: each test drops its own.
struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

// A 0x40000-entry map with cells only where the test puts them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(8)
	{
		OldItems = MapClass::Instance.Cells.Items;
		OldCapacity = MapClass::Instance.Cells.Capacity;
		OldMapRect = MapClass::Instance.MapRect;
		OldVisibleRect = MapClass::Instance.VisibleRect;
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = OldItems;
		MapClass::Instance.Cells.Capacity = OldCapacity;
		MapClass::Instance.MapRect = OldMapRect;
		MapClass::Instance.VisibleRect = OldVisibleRect;
	}
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[Used++]; // never more than the eight made
		cell.MapCoords = CellStruct{x, y};
		Cells[y * 0x200 + x] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
	CellClass ** OldItems;
	int OldCapacity;
	RectangleStruct OldMapRect;
	RectangleStruct OldVisibleRect;
};

ObjectClass * Thing(std::uintptr_t which)
{
	// Never read: only compared.
	return reinterpret_cast<ObjectClass *>(which * 0x1000);
}

void TestFollow()
{
	DisplayClass display;
	Check("follow: nothing at first", display.GetObjectToFollow() == nullptr);
	display.SetObjectToFollow(Thing(1));
	Check("follow: set", display.ObjectToFollow == Thing(1) && display.FollowObject);
	Check("follow: asked", display.GetObjectToFollow() == Thing(1));
	display.FollowObject = false;
	Check("follow: switched off, the object is not answered", display.GetObjectToFollow() == nullptr
		&& display.ObjectToFollow == Thing(1));
	display.FollowObject = true;
	display.ObjectToFollow = nullptr;
	Check("follow: switched on without an object", display.GetObjectToFollow() == nullptr);
	display.SetObjectToFollow(Thing(2));
	Check("follow: another", display.GetObjectToFollow() == Thing(2));
	display.SetObjectToFollow(nullptr);
	Check("follow: none switches it off", display.ObjectToFollow == nullptr && !display.FollowObject
		&& display.GetObjectToFollow() == nullptr);
}

void TestFoundationCopy()
{
	Board board;
	MapClass::Instance.MapRect = RectangleStruct{0, 0, 10, 10};
	CellClass & a = board.Put(8, 8);
	CellClass & b = board.Put(9, 8);
	CellClass & c = board.Put(8, 9);
	CellClass & off = board.Put(2, 2); // 2 + 2 is not beyond the width: off the diamond
	unsigned const flag = static_cast<unsigned>(AltCellFlag::Unknown_4);

	// MarkFoundationCopy.
	{
		DisplayClass display;
		CellStruct offsets[] = {{0, 0}, {1, 0}, {0, 1}, {-6, -6}, End};
		display.CurrentFoundationCopy_Data = offsets;
		CellStruct const center{8, 8};
		a.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
		display.MarkFoundationCopy(&center, true);
		Check("mark: the three legal cells", (a.AltFlags & flag) != 0 && b.AltFlags == flag && c.AltFlags == flag);
		Check("mark: other flags stay", a.AltFlags == (flag | static_cast<unsigned>(AltCellFlag::Mapped)));
		Check("mark: (2, 2) is off the diamond and skipped", off.AltFlags == 0);
		off.AltFlags = flag;
		display.MarkFoundationCopy(&center, false);
		Check("mark: unmarked", a.AltFlags == static_cast<unsigned>(AltCellFlag::Mapped) && b.AltFlags == 0
			&& c.AltFlags == 0 && off.AltFlags == flag);
		a.AltFlags = flag;
		CellStruct const none{0, 0};
		display.MarkFoundationCopy(&none, false);
		Check("mark: the zero cell marks nothing", a.AltFlags == flag);
		// The regular foundation's flag is another one.
		Check("mark: not the building flag", flag != static_cast<unsigned>(AltCellFlag::ContainsBuilding));
		a.AltFlags = 0;
		off.AltFlags = 0;
	}

	// SetActiveFoundationCopy: a 4 x 2 footprint placed at (9, 8) starts
	// at (8, 8): -(4 - 1) / 2 = -1 toward zero, -(2 - 1) / 2 = 0.
	{
		DisplayClass placing;
		placing.CurrentFoundationCopy_CenterCell = CellStruct{9, 8};
		CellStruct const wide[50] = {{0, 0}, {1, 0}, {0, 1}, {3, 0}, End}; // the 50 cells the copy reads
		placing.SetActiveFoundationCopy(wide);
		Check("copy: the list is copied", placing.CurrentFoundationCopy_Data == DisplayClass::FoundationCopyBuffer
			&& DisplayClass::FoundationCopyBuffer[0] == CellStruct{0, 0}
			&& DisplayClass::FoundationCopyBuffer[1] == CellStruct{1, 0}
			&& DisplayClass::FoundationCopyBuffer[3] == CellStruct{3, 0} && DisplayClass::FoundationCopyBuffer[4] == End);
		Check("copy: 4 x 2, the offset is (-1, 0)", placing.CurrentFoundationCopy_TopLeftOffset == CellStruct{-1, 0});
		Check("copy: marked from the top left", a.AltFlags == flag && b.AltFlags == flag && c.AltFlags == flag
			&& off.AltFlags == 0);
		Check("copy: the centre stays", placing.CurrentFoundationCopy_CenterCell == CellStruct{9, 8});

		// A 1 x 1 footprint next: the old cells are unmarked, the new one
		// marked at the centre itself.
		CellStruct const one[50] = {{0, 0}, End};
		placing.SetActiveFoundationCopy(one);
		Check("copy: 1 x 1, no offset", placing.CurrentFoundationCopy_TopLeftOffset == CellStruct{0, 0});
		Check("copy: the old footprint unmarked, the new one marked", a.AltFlags == 0 && b.AltFlags == flag
			&& c.AltFlags == 0);
		Check("copy: the buffer holds the new list", DisplayClass::FoundationCopyBuffer[1] == End);

		// 3 x 3 around (9, 9): the offset (-1, -1), marked from (8, 8).
		placing.CurrentFoundationCopy_CenterCell = CellStruct{9, 9};
		b.AltFlags = 0;
		CellStruct const big[50] = {{0, 0}, {2, 2}, {0, 1}, End};
		placing.CurrentFoundationCopy_Data = nullptr; // nothing to unmark
		placing.SetActiveFoundationCopy(big);
		Check("copy: 3 x 3, the offset is (-1, -1)", placing.CurrentFoundationCopy_TopLeftOffset == CellStruct{-1, -1});
		Check("copy: marked from (8, 8)", a.AltFlags == flag && c.AltFlags == flag && b.AltFlags == 0);

		placing.SetActiveFoundationCopy(nullptr);
		Check("copy: none, unmarked and forgotten", placing.CurrentFoundationCopy_Data == nullptr
			&& placing.CurrentFoundationCopy_TopLeftOffset == CellStruct{0, 0} && a.AltFlags == 0 && c.AltFlags == 0);
		placing.SetActiveFoundationCopy(nullptr);
		Check("copy: none twice is harmless", placing.CurrentFoundationCopy_Data == nullptr);

		if constexpr (Fixes::Enabled) {
			// FIX ActiveFoundationCopyMarker: a list without an end marker
			// in its first 49 cells gets one in the last slot (the
			// executable leaves it unmarked and its readers run off).
			CellStruct endless[60];
			for (CellStruct & cell : endless) {
				cell = CellStruct{0, 0};
			}
			endless[48] = CellStruct{1, 1};
			DisplayClass::FoundationCopyBuffer[49] = CellStruct{5, 5};
			placing.CurrentFoundationCopy_CenterCell = CellStruct{0, 0}; // marks nothing
			placing.SetActiveFoundationCopy(endless);
			Check("copy: 49 cells and a marker", DisplayClass::FoundationCopyBuffer[48] == CellStruct{1, 1}
				&& DisplayClass::FoundationCopyBuffer[49] == End);
			// 2 x 2: -(2 - 1) / 2 = 0 both ways.
			Check("copy: 2 x 2, no offset", placing.CurrentFoundationCopy_TopLeftOffset == CellStruct{0, 0});
			placing.SetActiveFoundationCopy(nullptr);
		}
	}
	MapClass::InvalidCell.AltFlags = 0;
}

void TestPixelToCoords(TacticalClass & tactical)
{
	TacticalClass::view_bound = RectangleStruct{0, 0, 800, 600};
	TacticalClass::OffViewCoords = CoordStruct{-1, -2, -3};
	tactical.TacticalPos = Point2D{10, 5}; // not added
	// A scale of 2 on X and 0.5 on Y plus a translation of (5, 7).
	Matrix3D & m = tactical.IsoTransformMatrix;
	std::memset(&m, 0, sizeof(m));
	m.row[0][0] = 2.0f;
	m.row[0][3] = 5.0f;
	m.row[1][1] = 0.5f;
	m.row[1][3] = 7.0f;
	m.row[2][2] = 1.0f;

	CoordStruct coords{9, 9, 9};
	Check("pixel: answers its argument", tactical.PixelToCoords(&coords, Point2D{100, 50}) == &coords);
	// 100 * 2 + 5, 50 * 0.5 + 7, Z 0: the camera position is not added.
	Check("pixel: through the matrix", coords.X == 205 && coords.Y == 32 && coords.Z == 0);
	tactical.PixelToCoords(&coords, Point2D{3, 5});
	Check("pixel: truncated", coords.X == 11 && coords.Y == 9 && coords.Z == 0); // 9.5
	tactical.PixelToCoords(&coords, Point2D{799, 599});
	Check("pixel: the last pixel", coords.X == 1603 && coords.Y == 306 && coords.Z == 0); // 306.5
	tactical.PixelToCoords(&coords, Point2D{800, 50});
	Check("pixel: right of the view", coords.X == -1 && coords.Y == -2 && coords.Z == -3);
	tactical.PixelToCoords(&coords, Point2D{100, 600});
	Check("pixel: below the view", coords.X == -1 && coords.Y == -2 && coords.Z == -3);
	tactical.PixelToCoords(&coords, Point2D{-50, -50});
	Check("pixel: left and above are not checked", coords.X == -95 && coords.Y == -18 && coords.Z == 0);
	// Where the view lies on the screen does not count (ClientToCoords
	// adds its Y to the bottom test; this one does not).
	TacticalClass::view_bound = RectangleStruct{40, 100, 800, 600};
	tactical.PixelToCoords(&coords, Point2D{799, 599});
	Check("pixel: the view's origin is not added", coords.X == 1603 && coords.Y == 306 && coords.Z == 0);
	tactical.PixelToCoords(&coords, Point2D{799, 600});
	Check("pixel: nor to the bottom test", coords.X == -1 && coords.Z == -3);
	TacticalClass::view_bound = RectangleStruct{0, 0, 800, 600};
}

void Preset(std::initializer_list<DirtyAreaStruct> areas)
{
	Drawing::DirtyAreas.Count = 0;
	for (DirtyAreaStruct const & area : areas) {
		Drawing::DirtyAreas.AddItem(area);
	}
}

bool Listed(int index, RectangleStruct const & rect, bool alpha)
{
	return index < Drawing::DirtyAreas.Count && Drawing::DirtyAreas.Items[index] == DirtyAreaStruct{rect, alpha};
}

void TestRegisterDirtyArea(TacticalClass & tactical)
{
	DynamicVectorClass<DirtyAreaStruct> & areas = Drawing::DirtyAreas;

	// An empty list takes the rectangle; one that touches nothing listed
	// is added.
	Preset({});
	tactical.RegisterDirtyArea(RectangleStruct{10, 10, 20, 20}, false);
	Check("dirty: the first area", areas.Count == 1 && Listed(0, RectangleStruct{10, 10, 20, 20}, false));
	tactical.RegisterDirtyArea(RectangleStruct{100, 100, 10, 10}, true);
	Check("dirty: a second apart from it", areas.Count == 2 && Listed(1, RectangleStruct{100, 100, 10, 10}, true));
	// Touching edges do not overlap.
	tactical.RegisterDirtyArea(RectangleStruct{30, 10, 5, 20}, false);
	Check("dirty: side by side is apart", areas.Count == 3 && Listed(2, RectangleStruct{30, 10, 5, 20}, false));

	// Within a listed area: nothing to do.
	Preset({{RectangleStruct{10, 10, 20, 20}, false}, {RectangleStruct{100, 100, 10, 10}, true}});
	tactical.RegisterDirtyArea(RectangleStruct{12, 12, 5, 5}, false);
	Check("dirty: within an area", areas.Count == 2);
	tactical.RegisterDirtyArea(RectangleStruct{10, 10, 20, 20}, false);
	Check("dirty: the same area again", areas.Count == 2);
	// With alpha, within an area that has none: listed on its own.
	tactical.RegisterDirtyArea(RectangleStruct{12, 12, 5, 5}, true);
	Check("dirty: alpha within a plain area", areas.Count == 3 && Listed(0, RectangleStruct{10, 10, 20, 20}, false)
		&& Listed(2, RectangleStruct{12, 12, 5, 5}, true));
	// With alpha, within an area that has it: nothing.
	tactical.RegisterDirtyArea(RectangleStruct{101, 101, 2, 2}, true);
	Check("dirty: alpha within an alpha area", areas.Count == 3);
	// Without alpha within an alpha area: nothing either.
	tactical.RegisterDirtyArea(RectangleStruct{101, 101, 2, 2}, false);
	Check("dirty: plain within an alpha area", areas.Count == 3);

	// A listed area within the new one leaves the list.
	Preset({{RectangleStruct{10, 10, 20, 20}, false}});
	tactical.RegisterDirtyArea(RectangleStruct{0, 0, 100, 100}, false);
	Check("dirty: swallows a plain area", areas.Count == 1 && Listed(0, RectangleStruct{0, 0, 100, 100}, false));
	// Unless it has alpha and the new one has not.
	Preset({{RectangleStruct{10, 10, 20, 20}, true}});
	tactical.RegisterDirtyArea(RectangleStruct{0, 0, 100, 100}, false);
	Check("dirty: an alpha area within a plain one stays", areas.Count == 2
		&& Listed(0, RectangleStruct{10, 10, 20, 20}, true) && Listed(1, RectangleStruct{0, 0, 100, 100}, false));
	Preset({{RectangleStruct{10, 10, 20, 20}, true}});
	tactical.RegisterDirtyArea(RectangleStruct{0, 0, 100, 100}, true);
	Check("dirty: an alpha area within an alpha one goes", areas.Count == 1
		&& Listed(0, RectangleStruct{0, 0, 100, 100}, true));

	// A partial overlap merges when the enclosing rectangle is smaller
	// than both together. (0, 0, 10, 10) and (5, 0, 10, 10): measured with
	// the listed area first, the union is 5 - 0 + 1 + 10 = 16 wide, 160 <
	// 200; stored with the new one first it is 10 + 5 = 15 wide.
	Preset({{RectangleStruct{0, 0, 10, 10}, false}});
	tactical.RegisterDirtyArea(RectangleStruct{5, 0, 10, 10}, false);
	Check("dirty: merged to the right", areas.Count == 1 && Listed(0, RectangleStruct{0, 0, 15, 10}, false));
	// The new one reaching left: measured 14 wide (140 < 200), stored
	// 0 - -4 + 1 + 10 = 15 wide, a pixel more than the two cover. The
	// alpha of either stays.
	Preset({{RectangleStruct{0, 0, 10, 10}, true}});
	tactical.RegisterDirtyArea(RectangleStruct{-4, 0, 10, 10}, false);
	Check("dirty: merged to the left, a pixel wider", areas.Count == 1
		&& Listed(0, RectangleStruct{-4, 0, 15, 10}, true));
	// Corner to corner: (5, 5, 10, 10) and (0, 0, 10, 10) enclose 15 x 15
	// = 225, not less than 200: both are listed.
	Preset({{RectangleStruct{5, 5, 10, 10}, true}});
	tactical.RegisterDirtyArea(RectangleStruct{0, 0, 10, 10}, false);
	Check("dirty: too little shared to merge", areas.Count == 2 && Listed(0, RectangleStruct{5, 5, 10, 10}, true)
		&& Listed(1, RectangleStruct{0, 0, 10, 10}, false));

	// Two candidates: the smaller union wins. (8, 0, 24, 10) against
	// (0, 0, 10, 10): 8 + 1 + 24 = 33 wide, 330 < 340; against
	// (30, 0, 10, 10): 10 + 22 = 32 wide, 320. Merged with the second:
	// 30 - 8 + 1 + 10 = 33 wide.
	Preset({{RectangleStruct{0, 0, 10, 10}, false}, {RectangleStruct{30, 0, 10, 10}, false}});
	tactical.RegisterDirtyArea(RectangleStruct{8, 0, 24, 10}, false);
	Check("dirty: the smaller union", areas.Count == 2 && Listed(0, RectangleStruct{0, 0, 10, 10}, false)
		&& Listed(1, RectangleStruct{8, 0, 33, 10}, false));
	// Two equal ones: the first wins. (5, 0, 10, 10) against (0, 0, 10,
	// 10) is 16 x 10 = 160; against (5, -5, 10, 10) it is 10 wide and
	// 10 - -5 + 1 = 16 high, 160 too.
	Preset({{RectangleStruct{0, 0, 10, 10}, false}, {RectangleStruct{5, -5, 10, 10}, false}});
	tactical.RegisterDirtyArea(RectangleStruct{5, 0, 10, 10}, true);
	Check("dirty: the first of two equal unions", areas.Count == 2 && Listed(0, RectangleStruct{0, 0, 15, 10}, true)
		&& Listed(1, RectangleStruct{5, -5, 10, 10}, false));
	Preset({{RectangleStruct{5, -5, 10, 10}, false}, {RectangleStruct{0, 0, 10, 10}, false}});
	tactical.RegisterDirtyArea(RectangleStruct{5, 0, 10, 10}, true);
	// Stored: the new one grown upward by 5.
	Check("dirty: the first of two equal unions, the other way round", areas.Count == 2
		&& Listed(0, RectangleStruct{5, -5, 10, 15}, true) && Listed(1, RectangleStruct{0, 0, 10, 10}, false));

	// A swallowed area leaves, the walk goes on with the one that took its
	// place, and an alpha area inside the new plain one stays.
	Preset({{RectangleStruct{6, 1, 2, 2}, false}, {RectangleStruct{0, 0, 10, 10}, false},
		{RectangleStruct{7, 2, 1, 1}, true}});
	tactical.RegisterDirtyArea(RectangleStruct{5, 0, 10, 10}, false);
	Check("dirty: swallow, merge and keep in one walk", areas.Count == 2
		&& Listed(0, RectangleStruct{0, 0, 15, 10}, false) && Listed(1, RectangleStruct{7, 2, 1, 1}, true));

	// An empty rectangle overlaps nothing and is listed as it is.
	Preset({{RectangleStruct{0, 0, 10, 10}, false}});
	tactical.RegisterDirtyArea(RectangleStruct{2, 2, 0, 5}, false);
	Check("dirty: an empty rectangle", areas.Count == 2 && Listed(1, RectangleStruct{2, 2, 0, 5}, false));

	areas.Count = 0;
}

void TestMarkDiamondDirty(TacticalClass & tactical)
{
	TacticalClass * const oldInstance = TacticalClass::Instance;
	RectangleStruct const oldBounds = DSurface::ViewBounds;
	TacticalClass::Instance = &tactical;
	TacticalClass::HeightToPixelFactor = 0.0;
	TacticalClass::view_bound = RectangleStruct{0, 0, 800, 600};
	tactical.TacticalPos = Point2D{10, 5};
	DSurface::ViewBounds.Y = 7;
	DynamicVectorClass<DirtyAreaStruct> & areas = Drawing::DirtyAreas;
	areas.Count = 0;

	// Cell (4, 2) at level 1: the corner (1024, 512) is at (512 * 30 / 256,
	// 1536 * 15 / 256) = (60, 90) on the screen, (50, 85) in the view; 30
	// to the left, and 7 - 15 - 15 = -23 down.
	CellClass cell;
	cell.MapCoords = CellStruct{4, 2};
	cell.Level = 1;
	cell.MarkDiamondDirty();
	Check("diamond: a cell at level 1", areas.Count == 1 && Listed(0, RectangleStruct{20, 62, 60, 30}, false));

	// Cell (0, 0) on the ground: (-10, -5) in the view, then (-40, -13).
	CellClass origin;
	origin.MarkDiamondDirty();
	Check("diamond: the origin", areas.Count == 2 && Listed(1, RectangleStruct{-40, -13, 60, 30}, false));

	// The same cell again lies within its own area.
	cell.MarkDiamondDirty();
	Check("diamond: a second time adds nothing", areas.Count == 2);

	// Its neighbour (5, 2): (768 * 30 / 256, 1792 * 15 / 256) = (90, 105),
	// (80, 100) in the view, the rectangle (50, 77, 60, 30). With the
	// first it would enclose 91 x 46 = 4186, not less than 3600: listed
	// apart.
	CellClass neighbour;
	neighbour.MapCoords = CellStruct{5, 2};
	neighbour.Level = 1;
	neighbour.MarkDiamondDirty();
	Check("diamond: a neighbour is listed apart", areas.Count == 3 && Listed(2, RectangleStruct{50, 77, 60, 30}, false));

	// A cell below the ground: level -2 moves it 30 down instead.
	areas.Count = 0;
	cell.Level = -2;
	cell.MarkDiamondDirty();
	Check("diamond: a negative level", areas.Count == 1 && Listed(0, RectangleStruct{20, 107, 60, 30}, false));

	areas.Count = 0;
	DSurface::ViewBounds = oldBounds;
	TacticalClass::Instance = oldInstance;
}

void TestPointerExpired(TacticalClass & tactical)
{
	Board board;
	MapClass::Instance.MapRect = RectangleStruct{0, 0, 10, 10};
	CellClass & placed = board.Put(8, 8);
	unsigned const flag = static_cast<unsigned>(AltCellFlag::Unknown_4);
	DisplayClass & display = DisplayClass::Instance;
	ObjectTypeClass * const someType = reinterpret_cast<ObjectTypeClass *>(static_cast<std::uintptr_t>(0x7000));
	FakeObject first;
	FakeObject second;

	TacticalSelectableStruct * const list = TacticalClass::TacticalSelectables;
	list[0] = TacticalSelectableStruct{&first, 11, 12};
	list[1] = TacticalSelectableStruct{&second, 21, 22};
	list[499] = TacticalSelectableStruct{&first, 31, 32};

	// The building copy is another object: left alone.
	CellStruct offsets[] = {{0, 0}, End};
	display.CurrentFoundationCopy_Data = offsets;
	display.CurrentFoundationCopy_CenterCell = CellStruct{8, 8};
	display.CurrentFoundationCopy_TopLeftOffset = CellStruct{0, 0};
	display.CurrentBuildingCopy = &second;
	display.CurrentBuildingTypeCopy = someType;
	display.CurrentBuildingOwnerArrayIndexCopy = 3;
	placed.AltFlags = flag;

	AbstractClass & slot = tactical;
	slot.PointerExpired(&first, false);
	Check("expired: every entry of the object is cleared", list[0].Object == nullptr && list[499].Object == nullptr);
	Check("expired: where it was drawn stays", list[0].X == 11 && list[0].Y == 12 && list[499].X == 31
		&& list[499].Y == 32);
	Check("expired: other entries stay", list[1].Object == &second && list[1].X == 21);
	Check("expired: another object's building copy stays", display.CurrentBuildingCopy == &second
		&& display.CurrentBuildingTypeCopy == someType && display.CurrentBuildingOwnerArrayIndexCopy == 3
		&& display.CurrentFoundationCopy_Data == offsets && placed.AltFlags == flag);

	// The building copy itself: its footprint is unmarked and forgotten.
	slot.PointerExpired(&second, true);
	Check("expired: the other entry", list[1].Object == nullptr);
	Check("expired: the building copy is dropped", display.CurrentBuildingCopy == nullptr
		&& display.CurrentBuildingTypeCopy == nullptr && display.CurrentBuildingOwnerArrayIndexCopy == -1);
	Check("expired: and its footprint", display.CurrentFoundationCopy_Data == nullptr && placed.AltFlags == 0);

	// Quirk: a null pointer matches an empty copy and resets it again.
	display.CurrentBuildingTypeCopy = someType;
	display.CurrentBuildingOwnerArrayIndexCopy = 5;
	slot.PointerExpired(nullptr, false);
	Check("expired: null matches the empty copy", display.CurrentBuildingTypeCopy == nullptr
		&& display.CurrentBuildingOwnerArrayIndexCopy == -1);

	display.CurrentBuildingOwnerArrayIndexCopy = 0;
	display.CurrentFoundationCopy_CenterCell = CellStruct{0, 0};
}

void TestIdentity(TacticalClass & tactical)
{
	AbstractClass & slot = tactical;
	ClassID id{};
	Check("identity: S_OK", static_cast<int>(slot.GetClassID(&id)) == 0);
	unsigned char const expected[16] = {
		0x8A, 0xB3, 0x56, 0xCF, 0x0D, 0x24, 0xD2, 0x11, 0x81, 0x7C, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5,
	};
	Check("identity: the class id", std::memcmp(&id, expected, sizeof(expected)) == 0);
	// E_POINTER, negative as an HRESULT.
	int const error = static_cast<int>(slot.GetClassID(nullptr));
	Check("identity: no room for the id", error == static_cast<int>(0x80004003u) && error < 0);
	Check("identity: the kind", slot.WhatAmI() == AbstractType::TacticalMap && static_cast<int>(slot.WhatAmI()) == 56);
	Check("identity: the size", slot.Size() == 0xE18);
}

void TestRecalcPassability()
{
	TechnoArrayGuard guard;
	Board board;
	MapClass::Instance.MapRect = RectangleStruct{0, 0, 100, 100};
	MapClass::Instance.VisibleRect = RectangleStruct{2, 3, 40, 50};
	static ScenarioClass scenario;
	ScenarioClass * const oldScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	GroundType::Data oldGround[12];
	for (int i = 0; i < 12; ++i) {
		oldGround[i] = GroundType::Array[i];
		GroundType::Array[i] = GroundType::Data{};
	}
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[2] = 1.0f;
	GroundType::Array[static_cast<int>(LandType::Road)].Cost[2] = 0.011f;
	GroundType::Array[static_cast<int>(LandType::Rough)].Cost[2] = 0.01f; // 0.0099999998 as a float
	GroundType::Array[static_cast<int>(LandType::Ice)].Cost[2] = std::numeric_limits<float>::quiet_NaN();
	GroundType::Array[static_cast<int>(LandType::Water)].Cost[2] = 1.0f;
	GroundType::Array[static_cast<int>(LandType::Beach)].Cost[2] = 1.0f;
	// Only the third speed type's multiplier counts.
	GroundType::Array[static_cast<int>(LandType::Rock)].Cost[0] = 1.0f;
	GroundType::Array[static_cast<int>(LandType::Rock)].Cost[1] = 1.0f;
	GroundType::Array[static_cast<int>(LandType::Rock)].Cost[3] = 1.0f;

	// Outside the usable area: 7, whatever lies there.
	{
		CellClass & outside = board.Put(10, 10);
		outside.Passability = 0;
		outside.Land = LandType::Water;
		outside.RecalcPassability();
		Check("passability: outside the usable area", outside.Passability == 7);
	}

	CellClass & cell = board.Put(40, 70); // 110: just inside
	auto reset = [&cell]() {
		cell.Passability = 99;
		cell.OverlayTypeIndex = -1;
		cell.Land = LandType::Clear;
		cell.FirstObject = nullptr;
		cell.Level = 0;
		cell.SlopeIndex = 0;
	};

	reset();
	cell.RecalcPassability();
	Check("passability: clear ground", cell.Passability == 0);

	// The level moves the edge: 106 + 3 < 110, 106 + 4 is not; a slope
	// near the edge counts as one level more.
	reset();
	cell.Level = 3;
	cell.RecalcPassability();
	Check("passability: level 3 is still inside", cell.Passability == 0);
	cell.Level = 4;
	cell.RecalcPassability();
	Check("passability: level 4 is outside", cell.Passability == 7);
	cell.Level = 3;
	cell.SlopeIndex = 1;
	cell.RecalcPassability();
	Check("passability: a slope at level 3 is outside", cell.Passability == 7);

	// The ground.
	reset();
	cell.Land = LandType::Water;
	cell.RecalcPassability();
	Check("passability: water", cell.Passability == 4);
	reset();
	cell.Land = LandType::Beach;
	cell.RecalcPassability();
	Check("passability: beach", cell.Passability == 3);
	reset();
	cell.Land = LandType::Rock;
	cell.RecalcPassability();
	Check("passability: ground nothing of speed type 2 moves on", cell.Passability == 6);
	reset();
	cell.Land = LandType::Road;
	cell.RecalcPassability();
	Check("passability: just above a hundredth", cell.Passability == 0);
	reset();
	cell.Land = LandType::Rough;
	cell.RecalcPassability();
	Check("passability: the float 0.01 is below the double", cell.Passability == 6);
	reset();
	cell.Land = LandType::Ice;
	cell.RecalcPassability();
	Check("passability: not a number", cell.Passability == 6);

	// Overlays.
	OverlayTypeClass crate;
	crate.Land = LandType::Clear;
	crate.Crushable = true;
	OverlayTypeClass wall;
	wall.Land = LandType::Clear;
	wall.Wall = true;
	OverlayTypeClass crushableWall;
	crushableWall.Land = LandType::Rock;
	crushableWall.Crushable = true;
	crushableWall.Wall = true;
	OverlayTypeClass boulder;
	boulder.Land = LandType::Rock; // cost 0
	OverlayTypeClass rock;
	rock.Land = LandType::Clear;
	rock.IsARock = true;
	OverlayTypeClass rubble;
	rubble.Land = LandType::Clear;
	rubble.IsRubble = true;
	OverlayTypeClass plain;
	plain.Land = LandType::Clear;
	OverlayTypeClass wallOnRock;
	wallOnRock.Land = LandType::Rock;
	wallOnRock.Wall = true;
	OverlayTypeClass nanOverlay;
	nanOverlay.Land = LandType::Ice; // not a number: counts as zero
	int const oldOverlayCount = OverlayTypeClass::Array.Count;
	OverlayTypeClass * const overlays[] = {&crate, &wall, &crushableWall, &boulder, &rock, &rubble, &plain,
		&wallOnRock, &nanOverlay};
	for (OverlayTypeClass * overlay : overlays) {
		OverlayTypeClass::Array.AddItem(overlay);
	}
	auto withOverlay = [&](int index, LandType land) {
		reset();
		cell.OverlayTypeIndex = oldOverlayCount + index;
		cell.Land = land;
		cell.RecalcPassability();
		return cell.Passability;
	};
	Check("passability: a crushable overlay", withOverlay(0, LandType::Water) == 1);
	Check("passability: a wall", withOverlay(1, LandType::Water) == 2);
	Check("passability: crushable comes before wall", withOverlay(2, LandType::Clear) == 1);
	Check("passability: a wall before its ground", withOverlay(7, LandType::Clear) == 2);
	Check("passability: an overlay on impassable ground of its own", withOverlay(3, LandType::Clear) == 6);
	Check("passability: an overlay whose ground cost is not a number", withOverlay(8, LandType::Clear) == 6);
	Check("passability: a rock", withOverlay(4, LandType::Clear) == 6);
	Check("passability: rubble hides the ground", withOverlay(5, LandType::Water) == 0);
	Check("passability: rubble hides impassable ground too", withOverlay(5, LandType::Rock) == 0);
	Check("passability: a plain overlay leaves it to the ground", withOverlay(6, LandType::Water) == 4);
	Check("passability: a plain overlay on clear ground", withOverlay(6, LandType::Clear) == 0);

	// Occupants.
	auto house = std::make_unique<HouseClass>();
	BuildingTypeClass firestormType;
	firestormType.FirestormWall = true;
	firestormType.LaserFence = true; // not looked at for a firestorm wall
	BuildingTypeClass fenceType;
	fenceType.LaserFence = true;
	BuildingTypeClass plainType;
	TerrainTypeClass treeType;
	treeType.TemperateOccupationBits = 7;
	treeType.SnowOccupationBits = 1;
	{
		FakeBuilding firestorm;
		firestorm.Type = &firestormType;
		firestorm.Owner = house.get();
		FakeBuilding fence;
		fence.Type = &fenceType;
		fence.Owner = house.get();
		FakeBuilding hut;
		hut.Type = &plainType;
		hut.Owner = house.get();
		FakeTerrain tree;
		tree.Type = &treeType;
		FakeObject unit(AbstractType::Unit);

		reset();
		cell.FirstObject = &unit;
		cell.RecalcPassability();
		Check("passability: a unit does not count", cell.Passability == 0);

		reset();
		cell.FirstObject = &hut;
		cell.RecalcPassability();
		Check("passability: a plain building does not count here", cell.Passability == 0);

		reset();
		cell.FirstObject = &firestorm;
		house->FirestormActive = false;
		cell.RecalcPassability();
		Check("passability: a firestorm wall switched off", cell.Passability == 0);
		house->FirestormActive = true;
		cell.Passability = 99;
		cell.RecalcPassability();
		Check("passability: a firestorm wall switched on", cell.Passability == 6);

		// Quirk: a laser fence post writes 6 and the search goes on, so
		// alone it leaves the cell passable whatever its frame.
		reset();
		cell.FirstObject = &fence;
		fence.LaserFenceFrame = 0;
		cell.RecalcPassability();
		Check("passability: a laser fence post alone (quirk)", cell.Passability == 0);
		fence.LaserFenceFrame = 12;
		cell.RecalcPassability();
		Check("passability: frame 12", cell.Passability == 0);
		fence.LaserFenceFrame = 8;
		cell.RecalcPassability();
		Check("passability: frame 8", cell.Passability == 0);

		// Terrain: 2 for an object that takes all three bits, 5 otherwise;
		// the bits of the theater.
		reset();
		cell.FirstObject = &tree;
		scenario.Theater = 0;
		cell.RecalcPassability();
		Check("passability: terrain taking the whole cell", cell.Passability == 2);
		scenario.Theater = 1;
		cell.RecalcPassability();
		Check("passability: the snow bits in snow", cell.Passability == 5);
		scenario.Theater = 3;
		cell.RecalcPassability();
		Check("passability: the temperate bits elsewhere", cell.Passability == 2);
		treeType.TemperateOccupationBits = 3;
		cell.RecalcPassability();
		Check("passability: terrain taking part of the cell", cell.Passability == 5);
		treeType.TemperateOccupationBits = 7;

		// The first occupant that decides ends the search.
		reset();
		cell.FirstObject = &unit;
		unit.NextObject = &fence;
		fence.NextObject = &tree;
		tree.NextObject = &firestorm;
		scenario.Theater = 0;
		fence.LaserFenceFrame = 0;
		cell.RecalcPassability();
		Check("passability: terrain before a firestorm wall", cell.Passability == 2);
		reset();
		cell.FirstObject = &firestorm;
		firestorm.NextObject = &tree;
		tree.NextObject = nullptr;
		cell.RecalcPassability();
		Check("passability: a firestorm wall before terrain", cell.Passability == 6);
		house->FirestormActive = false;
		cell.RecalcPassability();
		Check("passability: a firestorm wall switched off lets the terrain decide", cell.Passability == 2);

		// The ground comes before the occupants.
		cell.Land = LandType::Water;
		cell.RecalcPassability();
		Check("passability: water before the occupants", cell.Passability == 4);

		unit.NextObject = nullptr;
		fence.NextObject = nullptr;
		tree.NextObject = nullptr;
		firestorm.NextObject = nullptr;
		cell.FirstObject = nullptr;
	}

	while (OverlayTypeClass::Array.Count > oldOverlayCount) {
		OverlayTypeClass::Array.RemoveItem(OverlayTypeClass::Array.Count - 1);
	}
	for (int i = 0; i < 12; ++i) {
		GroundType::Array[i] = oldGround[i];
	}
	ScenarioClass::Instance = oldScenario;
	MapClass::InvalidCell.AltFlags = 0;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the overlay types' destructors tell the rules (w12a_typerules.h)
	// A static: zeroed before its constructor runs.
	static TacticalClass tactical;

	TestFollow();
	TestFoundationCopy();
	TestPixelToCoords(tactical);
	TestRegisterDirtyArea(tactical);
	TestMarkDiamondDirty(tactical);
	TestPointerExpired(tactical);
	TestIdentity(tactical);
	TestRecalcPassability();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
