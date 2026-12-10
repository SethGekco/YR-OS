// The tactical view's scans of the ground layer and the building list,
// its selection band, its scroll steps, its view moves, its save and its
// line drawer (wave 15g). Expected values by hand from the disassembly.
// The clamp box of ClampTacticalPos (0x6D8640) for the map set up here
// (MapRect 10 wide, VisibleRect {1, 1, 8, 8}, a 100 x 50 view): X from
// 50 + (2 - 10) * 30 = -190 to 8 * 60 - 100 - 190 = 190, Y from (10 - 5 + 2)
// * 15 + 25 = 130 to (480 + 270) / 2 - 50 + 130 = 455.
// VERIFIES 0x6D9F80
// VERIFIES 0x6DA080
// VERIFIES 0x6DA180
// VERIFIES 0x6DA230
// VERIFIES 0x6DA770
// VERIFIES 0x6D97D0
// VERIFIES 0x6D9920
// VERIFIES 0x6D9A50
// VERIFIES 0x6D9B50
// VERIFIES 0x6D9CE0
// VERIFIES 0x6D5F60
// VERIFIES 0x6D6000
// VERIFIES 0x6D8530
// VERIFIES 0x6DBE00
// VERIFIES 0x6DBB60
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "convert/convertclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "layer/layerclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "terraintype/terraintypeclass.h"
#include "ui/shapebuttonclass.h"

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

int drawOrder = 0;

// An object whose redraw rectangle the test sets and whose draws are
// recorded (slots 65 and 75), and whose render point (slot 43) and
// deselection (slot 84) are the test's.
template<class Base>
struct Shown : Base
{
	using Base::Base;
	RectangleStruct * GetRenderDimensions(RectangleStruct * result) override
	{
		*result = Dims;
		return result;
	}
	bool DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown) override
	{
		DrawnAt = ++drawOrder;
		DrawnBounds = *bounds;
		DrawnForce = force;
		DrawnUnknown = unknown;
		return true;
	}
	CoordStruct * GetRenderCoords(CoordStruct * result) const override
	{
		*result = RenderAt;
		return result;
	}
	void Deselect() override { ++Deselects; }
	RectangleStruct Dims{};
	CoordStruct RenderAt{};
	int DrawnAt = 0;
	RectangleStruct DrawnBounds{};
	bool DrawnForce = false;
	unsigned DrawnUnknown = 99;
	int Deselects = 0;
};

using Tree = Shown<FakeTerrain>;
using Building = Shown<FakeBuilding>;
using Thing = Shown<FakeObject>;

// A surface that records the rectangle and line it is asked to draw.
struct Recorder : BSurface
{
	Recorder() : BSurface(8, 8) {}
	bool DrawRectEx(RectangleStruct const * clip, RectangleStruct const * rect, unsigned color) override
	{
		++Rects;
		RectClip = clip;
		Rect = *rect;
		RectColor = color;
		return true;
	}
	bool DrawLineColor_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color,
		unsigned startDepth, unsigned endDepth, bool writeDepth) override
	{
		++Lines;
		LineClip = clip;
		Start = *start;
		End = *end;
		LineColor = color;
		StartDepth = startDepth;
		EndDepth = endDepth;
		WriteDepth = writeDepth;
		return true;
	}
	int Rects = 0;
	RectangleStruct const * RectClip = nullptr;
	RectangleStruct Rect{};
	unsigned RectColor = 0;
	int Lines = 0;
	RectangleStruct const * LineClip = nullptr;
	Point2D Start{};
	Point2D End{};
	unsigned LineColor = 0;
	unsigned StartDepth = 0;
	unsigned EndDepth = 0;
	bool WriteDepth = false;
};

// A stream that keeps the byte count and answers `Answer` for each write.
struct CountingStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return 0; }
	long OPENYR_SYSTEM_CALL Write(void const *, unsigned long count, unsigned long *) override
	{
		Bytes += count;
		++Writes;
		return Answer;
	}
	unsigned long Bytes = 0;
	int Writes = 0;
	long Answer = 0;
};

template<class T>
struct Lent
{
	Lent(DynamicVectorClass<T> & vector, std::vector<T> & items)
		: Vector(vector), Items(vector.Items), Count(vector.Count), Capacity(vector.Capacity), Allocated(vector.IsAllocated)
	{
		vector.Items = items.data();
		vector.Count = static_cast<int>(items.size());
		vector.Capacity = static_cast<int>(items.size());
		vector.IsAllocated = false;
	}
	~Lent()
	{
		Vector.Items = Items;
		Vector.Count = Count;
		Vector.Capacity = Capacity;
		Vector.IsAllocated = Allocated;
	}
	DynamicVectorClass<T> & Vector;
	T * Items;
	int Count;
	int Capacity;
	bool Allocated;
};

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

void TestBand(TacticalClass & tactical)
{
	tactical.Band = LTRBStruct{0, 0, 0, 0};
	Point2D const first{30, 40};
	tactical.SetBandStart(&first);
	Check("band start: all four corners", tactical.Band.Left == 30 && tactical.Band.Top == 40
		&& tactical.Band.Right == 30 && tactical.Band.Bottom == 40);
	tactical.Band.Right = 50;
	Point2D const second{1, 1};
	tactical.SetBandStart(&second);
	Check("band start: a band already started is kept", tactical.Band.Left == 30 && tactical.Band.Right == 50);

	// Selectables: entries in map pixels, the band in view pixels.
	tactical.TacticalPos = Point2D{100, 50};
	FakeObject alive(AbstractType::Unit);
	alive.IsAlive = true;
	FakeObject dead(AbstractType::Unit);
	dead.IsAlive = false;
	TacticalClass::TacticalSelectables[0] = TacticalSelectableStruct{&dead, 140, 95};
	TacticalClass::TacticalSelectables[1] = TacticalSelectableStruct{nullptr, 140, 95};
	TacticalClass::TacticalSelectables[2] = TacticalSelectableStruct{&alive, 151, 95};
	tactical.SelectableCount = 3;
	// The band drawn backwards: {50, 50} to {30, 40}: X 30 .. 50, Y 40 .. 50
	// (21 x 11 pixels, the far edges inside).
	tactical.Band = LTRBStruct{50, 50, 30, 40};
	Check("band: the dead and the empty entries ignored, X 51 outside", !tactical.IsAnySelectableInBand());
	TacticalClass::TacticalSelectables[2].X = 150;
	Check("band: X 50 inside", tactical.IsAnySelectableInBand());
	TacticalClass::TacticalSelectables[2].Y = 101;
	Check("band: Y 51 outside", !tactical.IsAnySelectableInBand());
	TacticalClass::TacticalSelectables[2].Y = 90;
	tactical.SelectableCount = 2;
	Check("band: only the entries in use", !tactical.IsAnySelectableInBand());
	tactical.SelectableCount = 0;

	// Drawn: palette entry 15 of the button palette, through the view's
	// rectangle onto the temporary surface.
	BytePalette const colours{};
	BSurface pixels16(1, 1);
	ConvertClass convert(colours, colours, &pixels16, 1, true);
	static_cast<unsigned short *>(convert.PaletteData)[15] = 0x1234;
	ConvertClass * const savedPal = ShapeButtonClass::PalettePal;
	ShapeButtonClass::PalettePal = &convert;
	Recorder screen;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &screen;
	tactical.DrawBand();
	Check("draw band: the normalized rectangle", screen.Rects == 1 && Same(screen.Rect, RectangleStruct{30, 40, 21, 11})
		&& screen.RectClip == &DSurface::ViewBounds && screen.RectColor == 0x1234);
	tactical.Band = LTRBStruct{0, 0, 9, 9};
	tactical.DrawBand();
	Check("draw band: none started, nothing", screen.Rects == 1);
	DSurface::Temp = savedTemp;
	ShapeButtonClass::PalettePal = savedPal;
}

void TestDeselect(TacticalClass & tactical)
{
	static HouseClass own;
	static HouseClass other;
	own.IsInPlayerControl = true;
	other.IsInPlayerControl = false;
	Thing mine(AbstractType::Unit, &own);
	Thing theirs(AbstractType::Unit, &other);
	Thing nobodys(AbstractType::Unit, nullptr);
	SessionClass::Instance.GameMode = 0;
	{
		std::vector<ObjectClass *> two{&theirs, &mine};
		Lent<ObjectClass *> lent(ObjectClass::CurrentObjects, two);
		Check("deselect: two selected, nothing", !tactical.DeselectForeignSingle() && theirs.Deselects == 0);
	}
	{
		std::vector<ObjectClass *> one{&nobodys};
		Lent<ObjectClass *> lent(ObjectClass::CurrentObjects, one);
		Check("deselect: no owner, nothing", !tactical.DeselectForeignSingle() && nobodys.Deselects == 0);
	}
	{
		std::vector<ObjectClass *> one{&mine};
		Lent<ObjectClass *> lent(ObjectClass::CurrentObjects, one);
		Check("deselect: the player's own, kept", !tactical.DeselectForeignSingle() && mine.Deselects == 0);
	}
	{
		std::vector<ObjectClass *> one{&theirs};
		Lent<ObjectClass *> lent(ObjectClass::CurrentObjects, one);
		Check("deselect: another's, deselected", tactical.DeselectForeignSingle() && theirs.Deselects == 1);
		// In a multiplayer game the current player's house is the own one.
		SessionClass::Instance.GameMode = 1;
		HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
		HouseClass::CurrentPlayer = &other;
		Check("deselect: multiplayer, the current player's", !tactical.DeselectForeignSingle() && theirs.Deselects == 1);
		HouseClass::CurrentPlayer = savedPlayer;
		SessionClass::Instance.GameMode = 0;
	}
}

void TestLayer(TacticalClass & tactical)
{
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{10, 20, 100, 50};
	LayerClass & ground = LayerArray[static_cast<int>(Layer::Ground)];

	TerrainTypeClass still;
	TerrainTypeClass animated;
	animated.IsAnimated = true;
	auto tree = [&](RectangleStruct dims) {
		auto * made = new Tree;
		made->Type = &still;
		made->IsAlive = true;
		made->NeedsRedraw = true;
		made->Dims = dims;
		return made;
	};
	// The area {0, 0, 50, 40} cut by the bounds {5, 5, 100, 100}: X 5 .. 50,
	// Y 5 .. 40; a rectangle is moved by the view's corner (10, 20) first.
	Tree * a = tree(RectangleStruct{0, 0, 10, 10});   // at (10, 20): drawn
	Tree * deadTree = tree(RectangleStruct{0, 0, 10, 10});
	deadTree->IsAlive = false;
	Tree * moving = tree(RectangleStruct{0, 0, 10, 10});
	moving->Type = &animated;
	Tree * falling = tree(RectangleStruct{0, 0, 10, 10});
	falling->IsCrumbling = true;
	Tree * edge = tree(RectangleStruct{40, 0, 5, 5});  // at (50, 20): the right edge, outside
	Tree * g = tree(RectangleStruct{36, 0, 5, 5});     // at (46, 20): drawn
	Thing unit(AbstractType::Unit);
	unit.IsAlive = true;
	unit.NeedsRedraw = true;
	unit.Dims = RectangleStruct{0, 0, 10, 10};
	std::vector<ObjectClass *> items{a, deadTree, moving, falling, &unit, edge, g};
	Lent<ObjectClass *> lent(ground, items);

	RectangleStruct const area{0, 0, 50, 40};
	RectangleStruct const bounds{5, 5, 100, 100};
	drawOrder = 0;
	tactical.DrawTerrainIn(true, &area, &bounds);
	Check("terrain: back to front", g->DrawnAt == 1 && a->DrawnAt == 2);
	Check("terrain: drawn within the bounds, forced, flags 0", Same(a->DrawnBounds, bounds) && a->DrawnForce
		&& a->DrawnUnknown == 0 && !a->NeedsRedraw && !g->NeedsRedraw);
	Check("terrain: dead, animated, crumbling, other kinds and outside not drawn", deadTree->DrawnAt == 0
		&& moving->DrawnAt == 0 && falling->DrawnAt == 0 && unit.DrawnAt == 0 && edge->DrawnAt == 0
		&& edge->NeedsRedraw && moving->NeedsRedraw);

	// Buildings, front to back; fogged ones only in Armageddon mode.
	BuildingTypeClass type;
	auto building = [&](RectangleStruct dims) {
		auto * made = new Building;
		made->Type = &type;
		made->IsAlive = true;
		made->NeedsRedraw = true;
		made->Dims = dims;
		return made;
	};
	Building * first = building(RectangleStruct{0, 0, 10, 10});
	Building * fogged = building(RectangleStruct{0, 0, 10, 10});
	fogged->IsFogged = true;
	Building * second = building(RectangleStruct{30, 10, 10, 10});
	Building * away = building(RectangleStruct{0, 20, 10, 10}); // at (10, 40): the bottom edge
	std::vector<ObjectClass *> built{first, a, fogged, second, away};
	{
		Lent<ObjectClass *> lentBuilt(ground, built);
		drawOrder = 0;
		tactical.DrawBuildingsIn(false, &area, &bounds);
		Check("buildings: front to back", first->DrawnAt == 1 && second->DrawnAt == 2 && !first->DrawnForce
			&& Same(second->DrawnBounds, bounds) && !first->NeedsRedraw);
		Check("buildings: fogged and outside not drawn", fogged->DrawnAt == 0 && away->DrawnAt == 0 && away->NeedsRedraw);
		Unsorted::ArmageddonMode = true;
		tactical.DrawBuildingsIn(false, &area, &bounds);
		Unsorted::ArmageddonMode = false;
		Check("buildings: fogged drawn in Armageddon mode", fogged->DrawnAt == 4);

		// Registered: a building flagged for redraw whose rectangle meets
		// (5, 5, 45, 35) goes to the dirty areas as it is, unflagged.
		Drawing::DirtyAreas.Clear();
		first->NeedsRedraw = true;
		second->NeedsRedraw = false;
		away->NeedsRedraw = true;
		a->NeedsRedraw = true;
		tactical.RegisterBuildingsIn(5, 5, 45, 35);
		Check("register: the flagged building inside", Drawing::DirtyAreas.Count == 1
			&& Same(Drawing::DirtyAreas.Items[0].Rect, RectangleStruct{0, 0, 10, 10}) && !first->NeedsRedraw);
		Check("register: outside, unflagged and other kinds left", away->NeedsRedraw && a->NeedsRedraw);
		Drawing::DirtyAreas.Clear();
	}

	// The building list, by screen point: (1024, 0, 0) is (120, 60) on the
	// map, (20, 10) in the view at (100, 50); the region's edges inside.
	tactical.TacticalPos = Point2D{100, 50};
	first->RenderAt = CoordStruct{1024, 0, 0};
	first->Location = CoordStruct{1024, 0, 0};
	first->IsOnMap = true;
	first->NeedsRedraw = true;
	std::vector<BuildingClass *> list{first};
	{
		Lent<BuildingClass *> lentList(BuildingClass::Array, list);
		Check("redraw: the point on the region's corner", tactical.IsBuildingToRedrawIn(20, 10, 0, 0));
		Check("redraw: past the left edge", !tactical.IsBuildingToRedrawIn(21, 10, 5, 5));
		Check("redraw: within", tactical.IsBuildingToRedrawIn(15, 5, 5, 5));
		first->NeedsRedraw = false;
		Check("redraw: not flagged", !tactical.IsBuildingToRedrawIn(15, 5, 5, 5));
		first->NeedsRedraw = true;
		first->IsOnMap = false;
		Check("redraw: not on the map", !tactical.IsBuildingToRedrawIn(15, 5, 5, 5));
		first->IsOnMap = true;
		first->IsAlive = false;
		Check("redraw: dead", !tactical.IsBuildingToRedrawIn(15, 5, 5, 5));
		first->IsAlive = true;

		// Selectable: by its location; entered at its map point.
		tactical.SelectableCount = 0;
		tactical.AddSelectableBuildingsIn(15, 5, 5, 5);
		Check("selectable: entered", tactical.SelectableCount == 1 && TacticalClass::TacticalSelectables[0].Object == first
			&& TacticalClass::TacticalSelectables[0].X == 120 && TacticalClass::TacticalSelectables[0].Y == 60);
		tactical.SelectableCount = 0;
		tactical.AddSelectableBuildingsIn(0, 0, 19, 9);
		Check("selectable: outside", tactical.SelectableCount == 0);
		type.InvisibleInGame = true;
		tactical.AddSelectableBuildingsIn(15, 5, 5, 5);
		Check("selectable: an invisible type", tactical.SelectableCount == 0);
		type.InvisibleInGame = false;
		first->IsOnMap = false;
		tactical.AddSelectableBuildingsIn(15, 5, 5, 5);
		Check("selectable: not on the map", tactical.SelectableCount == 0);
	}

	for (Building * made : {first, fogged, second, away}) {
		Retire(*made);
		delete made;
	}
	for (Tree * made : {a, deadTree, moving, falling, edge, g}) {
		delete made;
	}
	DSurface::ViewBounds = savedView;
}

void TestScroll(TacticalClass & tactical)
{
	MapClass & map = MapClass::Instance;
	RectangleStruct const savedView = DSurface::ViewBounds;
	RectangleStruct const savedBound = TacticalClass::view_bound;
	map.MapRect = RectangleStruct{0, 0, 10, 10};
	map.VisibleRect = RectangleStruct{1, 1, 8, 8};
	DSurface::ViewBounds = RectangleStruct{0, 0, 100, 50};

	// The step table backwards: north answers 4, east 6, south-west 1.
	tactical.TacticalCoord1 = Point2D{0, 200};
	Check("scroll direction: north", tactical.ScrollDirection(0) == 4);
	Check("scroll direction: east", tactical.ScrollDirection(2) == 6);
	Check("scroll direction: south-west", tactical.ScrollDirection(5) == 1);
	// At the left edge a step west is clamped away: no direction.
	tactical.TacticalCoord1 = Point2D{-190, 200};
	Check("scroll direction: west at the edge", tactical.ScrollDirection(6) == -1);
	Check("scroll direction: north-west at the edge, north only", tactical.ScrollDirection(7) == 4);
	Unsorted::ArmageddonMode = true;
	Check("scroll direction: Armageddon, unclamped", tactical.ScrollDirection(6) == 2);
	Unsorted::ArmageddonMode = false;
	// A view far outside the box: the clamp is more than a step, answered
	// as no direction (the original reads beside its table).
	tactical.TacticalCoord1 = Point2D{-300, 200};
	Check("scroll direction: outside the box", tactical.ScrollDirection(2) == -1);

	// The view's rectangle, then the target clamped and taken.
	tactical.Redrawing = false;
	tactical.TacticalCoord2 = Point2D{500, 0};
	RectangleStruct const bound{0, 0, 200, 100};
	tactical.SetViewBound(&bound);
	Check("view bound: taken", Same(TacticalClass::view_bound, bound));
	Check("view bound: the target clamped", tactical.TacticalCoord1.X == 190 && tactical.TacticalCoord1.Y == 130
		&& tactical.TacticalCoord2.X == 190 && tactical.TacticalCoord2.Y == 130);
	Check("view bound: the origin and a redraw", tactical.TacticalPos.X == 90 && tactical.TacticalPos.Y == 80
		&& tactical.Redrawing);
	Unsorted::ArmageddonMode = true;
	tactical.TacticalCoord2 = Point2D{500, 0};
	tactical.SetViewBound(&bound);
	Unsorted::ArmageddonMode = false;
	Check("view bound: Armageddon, unclamped", tactical.TacticalCoord1.X == 500 && tactical.TacticalCoord1.Y == 0);

	tactical.Redrawing = false;
	Point2D const inside{0, 200};
	tactical.SetTacticalCoord(&inside);
	Check("coord: inside, taken", tactical.TacticalCoord1.X == 0 && tactical.TacticalCoord1.Y == 200
		&& tactical.TacticalCoord2.Y == 200 && tactical.TacticalPos.X == -100 && tactical.TacticalPos.Y == 150
		&& tactical.Redrawing);
	Point2D const outside{-300, 600};
	tactical.SetTacticalCoord(&outside);
	Check("coord: clamped", tactical.TacticalCoord1.X == -190 && tactical.TacticalCoord1.Y == 455
		&& tactical.TacticalCoord2.X == -190);

	// Scrolled: the target moves by the step times the distance.
	tactical.TacticalCoord1 = Point2D{0, 200};
	tactical.TacticalCoord2 = Point2D{7, 9};
	tactical.ScrollBy(3, 5);
	Check("scroll: south-east by 5", tactical.TacticalCoord2.X == 12 && tactical.TacticalCoord2.Y == 14
		&& tactical.TacticalCoord1.X == 0 && tactical.TacticalCoord1.Y == 200);
	tactical.ScrollBy(7, 2);
	Check("scroll: north-west by 2", tactical.TacticalCoord2.X == 10 && tactical.TacticalCoord2.Y == 12);
	tactical.ScrollBy(2, 0);
	Check("scroll: no distance, nothing", tactical.TacticalCoord2.X == 10 && tactical.TacticalCoord2.Y == 12);

	TacticalClass::view_bound = savedBound;
	DSurface::ViewBounds = savedView;
}

void TestSaveAndLine(TacticalClass & tactical)
{
	CountingStream stream;
	tactical.Dirty = true;
	Check("save: S_OK", tactical.Save(&stream, 1) == 0);
	Check("save: the id and the object", stream.Bytes == 4 + 0xE18 && stream.Writes == 2 && !tactical.Dirty);
	stream.Answer = 1; // S_FALSE
	tactical.Dirty = true;
	Check("save: a success code answered as 0", tactical.Save(&stream, 0) == 0 && tactical.Dirty);
	stream.Answer = static_cast<long>(static_cast<int>(0x80004005u));
	Check("save: a failure answered", tactical.Save(&stream, 1) == static_cast<long>(static_cast<int>(0x80004005u))
		&& stream.Writes == 5);

	// The line: (256, 0, 100) is (30, 15) less a rise of 100 * 0.5 + 0.5
	// -> 50; (0, 300, 728) is (-9000 / 256 -> -35, 4500 / 256 -> 17) less
	// 728 * 0.5 + 1 + 0.5 -> 365; both less the view's (10, 5). Depths 14
	// less the rises.
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.5;
	tactical.TacticalPos = Point2D{10, 5};
	Recorder screen;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &screen;
	CoordStruct const from{256, 0, 100};
	CoordStruct const to{0, 300, 728};
	TacticalClass & asBase = tactical;
	Check("line: true", asBase.DrawLineAZ(&from, &to, 0xABCD, true));
	Check("line: the points", screen.Lines == 1 && screen.Start.X == 20 && screen.Start.Y == -40
		&& screen.End.X == -45 && screen.End.Y == -353);
	Check("line: the depths, colour, clip and depth writing", screen.StartDepth == static_cast<unsigned>(14 - 50)
		&& screen.EndDepth == static_cast<unsigned>(14 - 365) && screen.LineColor == 0xABCD
		&& screen.LineClip == &DSurface::ViewBounds && screen.WriteDepth);
	DSurface::Temp = savedTemp;
	TacticalClass::HeightToPixelFactor = savedFactor;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static TacticalClass tactical{};
	TestBand(tactical);
	TestDeselect(tactical);
	TestLayer(tactical);
	TestScroll(tactical);
	TestSaveAndLine(tactical);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
