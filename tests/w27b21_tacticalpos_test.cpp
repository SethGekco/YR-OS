// Wave 27, batch 21: the tactical view's position (SetTacticalPosition,
// ClampTacticalPos, UpdateViewOrigin), the bridge owner search and the
// object extras' draw, on the wave 10a world. Expected values by hand from
// the disassembly:
//  - SetTacticalPosition (0x6D6070): the pixel (X*60/2 + Y*-60/2) / 256 and
//    (X*30/2 + Y*30/2) / 256 less AdjustForZ(Z) (0x6D20E0, verified on its
//    own), each division toward zero (cdq / sub / sar, cdq / and 0xFF /
//    add / sar); ClampTacticalPos on a copy, taken when it answers true and
//    Armageddon mode (0xA8ED6B) is off; the point into +0xD64 and +0xD74,
//    UpdateViewOrigin, Redrawing (+0xD7D) set;
//  - ClampTacticalPos (0x6D8640): the box of the w15g scan test (MapRect 10
//    wide, VisibleRect {1, 1, 8, 8}, a 100 x 50 view): X from -190 to 190,
//    Y from 130 to 455 (Y first, then X, which answers true at once);
//  - UpdateViewOrigin (0x6D8B30): TacticalPos = TacticalCoord1 less half
//    view_bound (toward zero); the corner (TacticalPos.X - 60,
//    TacticalPos.Y - 30, 0) through IsoTransformMatrix, each coordinate
//    _ftol'd and / 256 toward zero; the size Width / 60 + 2 and
//    Height / 15 + 4 (toward zero). The test's matrix has small whole
//    entries, so every product is exact in floats;
//  - FindBridgeOwner (0x6D6BB0): five cells down from (X+2, Y), then from
//    (X+1, Y), wanting flags 0x80 and 0x800 and an OverlayTypeIndex (+0x44)
//    other than 0; then five cells east from (X, Y+2), then (X, Y+1),
//    wanting 0x80, the index and no 0x800; the cell, else null;
//  - DrawObjectExtras (0x6D8C60): slot 18's coordinates projected as
//    SetTacticalPosition does, less TacticalClass::Instance->TacticalPos;
//    when X is within -360 .. view_bound.Width + 360 and Y within
//    -180 .. view_bound.Height + 180 (edges inclusive), slot 67 then slot
//    68 with the point and the clip (EDX).
// VERIFIES 0x6D6070
// VERIFIES 0x6D8640
// VERIFIES 0x6D8B30
// VERIFIES 0x6D6BB0
// VERIFIES 0x6D8C60
#include "w10a_world.h"

#include "graphics/matrix3d.h"

#include <string>
#include <vector>

using namespace W10a;

namespace {

void Expect(std::string const & what, bool ok)
{
	Check(what.c_str(), ok);
}

bool Same(Point2D const & a, int x, int y)
{
	return a.X == x && a.Y == y;
}

// The map, view and matrix of these tests, the old ones put back after.
struct ViewSetup
{
	ViewSetup()
		: SavedMap(MapClass::Instance.MapRect), SavedVisible(MapClass::Instance.VisibleRect),
		  SavedView(DSurface::ViewBounds), SavedBound(TacticalClass::view_bound)
	{
		MapClass::Instance.MapRect = RectangleStruct{0, 0, 10, 10};
		MapClass::Instance.VisibleRect = RectangleStruct{1, 1, 8, 8};
		DSurface::ViewBounds = RectangleStruct{0, 0, 100, 50};
		TacticalClass::view_bound = RectangleStruct{0, 0, 200, 100};
		Unsorted::ArmageddonMode = false;
	}
	~ViewSetup()
	{
		MapClass::Instance.MapRect = SavedMap;
		MapClass::Instance.VisibleRect = SavedVisible;
		DSurface::ViewBounds = SavedView;
		TacticalClass::view_bound = SavedBound;
		Unsorted::ArmageddonMode = false;
	}
	RectangleStruct SavedMap;
	RectangleStruct SavedVisible;
	RectangleStruct SavedView;
	RectangleStruct SavedBound;
};

// Rows {20, 10, 0, 7} and {-10, 30, 0, -5}: whole numbers, exact.
void SetMatrix(TacticalClass & tactical)
{
	Matrix3D matrix{};
	matrix.row[0][0] = 20.0f;
	matrix.row[0][1] = 10.0f;
	matrix.row[0][3] = 7.0f;
	matrix.row[1][0] = -10.0f;
	matrix.row[1][1] = 30.0f;
	matrix.row[1][3] = -5.0f;
	matrix.row[2][2] = 1.0f;
	tactical.IsoTransformMatrix = matrix;
}

void TestClamp(TacticalClass & tactical)
{
	ViewSetup setup;
	struct Row
	{
		int X, Y;      // in
		int OutX, OutY;
		bool Answer;
	};
	Row const rows[] = {
		{0, 200, 0, 200, false},       // inside
		{-190, 130, -190, 130, false}, // the corners themselves
		{190, 455, 190, 455, false},
		{0, 129, 0, 130, true},        // above
		{0, 456, 0, 455, true},        // below
		{-191, 200, -190, 200, true},  // left
		{191, 200, 190, 200, true},    // right
		{-300, 100, -190, 130, true},  // both
		{300, 600, 190, 455, true},
	};
	for (Row const & row : rows) {
		Point2D point{row.X, row.Y};
		bool const answer = tactical.ClampTacticalPos(&point);
		Expect("clamp " + std::to_string(row.X) + "," + std::to_string(row.Y),
			answer == row.Answer && Same(point, row.OutX, row.OutY));
	}
	// An odd view: half of 101 is 50, half of 51 is 25 (as 100 and 50).
	DSurface::ViewBounds = RectangleStruct{0, 0, 101, 51};
	// left 50 + (2 - 10) * 30 = -190, right 480 - 101 - 190 = 189; top
	// 105 + 25 = 130, bottom 375 - 51 + 130 = 454.
	Point2D point{1000, 1000};
	Expect("clamp odd view", tactical.ClampTacticalPos(&point) && Same(point, 189, 454));
	point = Point2D{-1000, -1000};
	Expect("clamp odd view, low", tactical.ClampTacticalPos(&point) && Same(point, -190, 130));
}

void TestUpdateViewOrigin(TacticalClass & tactical)
{
	ViewSetup setup;
	SetMatrix(tactical);
	tactical.TacticalCoord1 = Point2D{60, 130};
	tactical.UpdateViewOrigin();
	// TacticalPos (60 - 100, 130 - 50) = (-40, 80); corner (-100, 50, 0):
	// X 20 * -100 + 10 * 50 + 7 = -1493 -> -5 (toward zero), Y -10 * -100 +
	// 30 * 50 - 5 = 2495 -> 9; size 200 / 60 + 2 = 5, 100 / 15 + 4 = 10.
	Expect("origin: TacticalPos", Same(tactical.TacticalPos, -40, 80));
	Expect("origin: the corner cell", tactical.ContainingMapCoords.X == -5 && tactical.ContainingMapCoords.Y == 9);
	Expect("origin: the size", tactical.ContainingMapCoords.Width == 5 && tactical.ContainingMapCoords.Height == 10);
	// An odd, smaller view: half of 119 is 59, of 29 is 14; size 119 / 60
	// + 2 = 3, 29 / 15 + 4 = 5. TacticalPos (1, 136); corner (-59, 106):
	// X -1180 + 1060 + 7 = -113 -> 0; Y 590 + 3180 - 5 = 3765 -> 14.
	TacticalClass::view_bound = RectangleStruct{0, 0, 119, 29};
	tactical.TacticalCoord1 = Point2D{60, 150};
	tactical.UpdateViewOrigin();
	Expect("origin odd: TacticalPos", Same(tactical.TacticalPos, 1, 136));
	Expect("origin odd: the corner cell", tactical.ContainingMapCoords.X == 0 && tactical.ContainingMapCoords.Y == 14);
	Expect("origin odd: the size", tactical.ContainingMapCoords.Width == 3 && tactical.ContainingMapCoords.Height == 5);
}

void TestSetTacticalPosition(TacticalClass & tactical)
{
	ViewSetup setup;
	SetMatrix(tactical);
	// (768, 256, 0): X (23040 - 7680) / 256 = 60, Y (11520 + 3840) / 256 =
	// 60; clamped down to Y 130.
	CoordStruct coords{768, 256, 0};
	tactical.Redrawing = false;
	tactical.SetTacticalPosition(&coords);
	Expect("position: clamped", Same(tactical.TacticalCoord1, 60, 130) && Same(tactical.TacticalCoord2, 60, 130));
	Expect("position: the origin and a redraw", Same(tactical.TacticalPos, -40, 80) && tactical.Redrawing
		&& tactical.ContainingMapCoords.X == -5 && tactical.ContainingMapCoords.Y == 9);

	// Armageddon: unclamped.
	Unsorted::ArmageddonMode = true;
	tactical.SetTacticalPosition(&coords);
	Expect("position: Armageddon, unclamped", Same(tactical.TacticalCoord1, 60, 60) && Same(tactical.TacticalCoord2, 60, 60)
		&& Same(tactical.TacticalPos, -40, 10));
	// Negative: X (-1001 * 60 / 2 + 3 * -60 / 2) = -30120 -> -117 (toward
	// zero, not -118); Y (-15015 + 45) = -14970 -> -58 (not -59).
	CoordStruct negative{-1001, 3, 0};
	tactical.SetTacticalPosition(&negative);
	Expect("position: toward zero", Same(tactical.TacticalCoord1, -117, -58));
	Unsorted::ArmageddonMode = false;

	// Inside the box: (1280, 1280, 0) is (0, 150); a height lifts it by
	// AdjustForZ (verified on its own).
	CoordStruct inside{1280, 1280, 0};
	tactical.SetTacticalPosition(&inside);
	Expect("position: inside", Same(tactical.TacticalCoord1, 0, 150) && Same(tactical.TacticalCoord2, 0, 150));
	CoordStruct high{1280, 1280, 104};
	int const rise = TacticalClass::AdjustForZ(104);
	tactical.SetTacticalPosition(&high);
	Expect("position: raised", rise > 0 && Same(tactical.TacticalCoord1, 0, 150 - rise));
	// A clamp that moves X only, with Y left as it was.
	CoordStruct east{4096, 0, 0}; // X 122880 / 256 = 480, Y 61440 / 256 = 240
	tactical.SetTacticalPosition(&east);
	Expect("position: east clamped", Same(tactical.TacticalCoord1, 190, 240));
}

void TestFindBridgeOwner(World & world)
{
	world.Reset();
	CellStruct const origin{5, 5};
	unsigned const owner = static_cast<unsigned>(CellFlag::BridgeOwner);
	unsigned const across = static_cast<unsigned>(CellFlag::BridgeDir);
	auto Mark = [&world](int x, int y, unsigned flags, int overlay) {
		world.At(x, y).Flags = flags;
		world.At(x, y).OverlayTypeIndex = overlay;
	};
	Expect("bridge: none", TacticalClass::FindBridgeOwner(&origin) == nullptr);

	// (X+1, Y+3) with BridgeDir: the second column.
	Mark(6, 8, owner | across, 3);
	Expect("bridge: second column", TacticalClass::FindBridgeOwner(&origin) == &world.At(6, 8));
	// (X+2, Y+4): the first column wins.
	Mark(7, 9, owner | across, 3);
	Expect("bridge: first column first", TacticalClass::FindBridgeOwner(&origin) == &world.At(7, 9));
	// Six cells down is past the column.
	world.Reset();
	Mark(7, 10, owner | across, 3);
	Expect("bridge: the sixth cell is not looked at", TacticalClass::FindBridgeOwner(&origin) == nullptr);
	// Overlay 0 fails; no overlay (-1) passes; no BridgeOwner fails.
	world.Reset();
	Mark(7, 6, owner | across, 0);
	Expect("bridge: overlay 0", TacticalClass::FindBridgeOwner(&origin) == nullptr);
	Mark(7, 6, owner | across, -1);
	Expect("bridge: no overlay passes", TacticalClass::FindBridgeOwner(&origin) == &world.At(7, 6));
	Mark(7, 6, across, 3);
	Expect("bridge: without BridgeOwner", TacticalClass::FindBridgeOwner(&origin) == nullptr);

	// The rows want no BridgeDir. (7, 7) is in the first column and in
	// the first row: with BridgeDir the column finds it, without it the
	// row.
	world.Reset();
	Mark(7, 7, owner, 2);
	Expect("bridge: first row", TacticalClass::FindBridgeOwner(&origin) == &world.At(7, 7));
	Mark(7, 7, owner | across, 2);
	Expect("bridge: the same cell by the column", TacticalClass::FindBridgeOwner(&origin) == &world.At(7, 7));
	world.Reset();
	// (X+4, Y+1): the second row; (X+1, Y+2) on the first row wins.
	Mark(9, 6, owner, 1);
	Expect("bridge: second row", TacticalClass::FindBridgeOwner(&origin) == &world.At(9, 6));
	Mark(6, 7, owner, 1);
	Expect("bridge: first row first", TacticalClass::FindBridgeOwner(&origin) == &world.At(6, 7));
	// A column cell beats both rows.
	Mark(6, 5, owner | across, 1);
	Expect("bridge: columns before rows", TacticalClass::FindBridgeOwner(&origin) == &world.At(6, 5));
	// A row cell with BridgeDir and a column cell without: none.
	world.Reset();
	Mark(9, 7, owner | across, 1);
	Mark(6, 9, owner, 1);
	Expect("bridge: each side wants its own direction", TacticalClass::FindBridgeOwner(&origin) == nullptr);
	// (X+5, Y+2) is past the row.
	world.Reset();
	Mark(10, 7, owner, 1);
	Expect("bridge: the sixth cell of a row", TacticalClass::FindBridgeOwner(&origin) == nullptr);
	world.Reset();
}

// An object whose coordinates the test sets and whose draws are recorded.
struct Extras : FakeObject
{
	CoordStruct * GetCoords(CoordStruct * coords) const override
	{
		*coords = At;
		return coords;
	}
	void DrawBehind(Point2D const * location, RectangleStruct const * bounds) const override
	{
		Calls.push_back(Call{67, *location, bounds});
	}
	void DrawExtras(Point2D const * location, RectangleStruct const * bounds) const override
	{
		Calls.push_back(Call{68, *location, bounds});
	}
	struct Call
	{
		int Slot;
		Point2D Where;
		RectangleStruct const * Clip;
	};
	CoordStruct At{};
	mutable std::vector<Call> Calls;
};

void TestDrawObjectExtras(World & world)
{
	TacticalClass & tactical = world.Tactical;
	RectangleStruct const savedBound = TacticalClass::view_bound;
	Point2D const savedPos = tactical.TacticalPos;
	TacticalClass::view_bound = RectangleStruct{0, 0, 640, 400};
	Extras object;
	object.At = CoordStruct{768, 256, 0}; // the pixel (60, 60)
	RectangleStruct const clip{1, 2, 3, 4};

	auto Drawn = [&](int x, int y) {
		bool const ok = object.Calls.size() == 2 && object.Calls[0].Slot == 67 && object.Calls[1].Slot == 68
			&& Same(object.Calls[0].Where, x, y) && Same(object.Calls[1].Where, x, y) && object.Calls[0].Clip == &clip
			&& object.Calls[1].Clip == &clip;
		object.Calls.clear();
		return ok;
	};
	auto None = [&]() {
		bool const ok = object.Calls.empty();
		object.Calls.clear();
		return ok;
	};

	tactical.TacticalPos = Point2D{10, -20};
	TacticalClass::DrawObjectExtras(&object, &clip);
	Expect("extras: drawn behind then on top", Drawn(50, 80));
	// The edges: X -360 and 1000, Y -180 and 580 draw; one further does not.
	struct Edge
	{
		int PosX, PosY;
		bool Draws;
	};
	Edge const edges[] = {{420, 0, true}, {421, 0, false}, {-940, 0, true}, {-941, 0, false},
		{0, 240, true}, {0, 241, false}, {0, -520, true}, {0, -521, false}};
	for (Edge const & edge : edges) {
		tactical.TacticalPos = Point2D{edge.PosX, edge.PosY};
		TacticalClass::DrawObjectExtras(&object, &clip);
		std::string const name = "extras: edge " + std::to_string(edge.PosX) + "," + std::to_string(edge.PosY);
		Expect(name, edge.Draws ? Drawn(60 - edge.PosX, 60 - edge.PosY) : None());
	}
	// The view's size moves the far edges: a 100 x 50 view ends at 460 and
	// 230.
	TacticalClass::view_bound = RectangleStruct{0, 0, 100, 50};
	tactical.TacticalPos = Point2D{-400, 0}; // X 460
	TacticalClass::DrawObjectExtras(&object, &clip);
	Expect("extras: the view's right edge", Drawn(460, 60));
	tactical.TacticalPos = Point2D{-401, 0};
	TacticalClass::DrawObjectExtras(&object, &clip);
	Expect("extras: past it", None());
	tactical.TacticalPos = Point2D{0, -171}; // Y 231
	TacticalClass::DrawObjectExtras(&object, &clip);
	Expect("extras: past the bottom", None());
	TacticalClass::view_bound = RectangleStruct{0, 0, 640, 400};
	// Rounding toward zero and the height.
	object.At = CoordStruct{-1001, 3, 0};
	tactical.TacticalPos = Point2D{0, 0};
	TacticalClass::DrawObjectExtras(&object, &clip);
	Expect("extras: toward zero", Drawn(-117, -58));
	for (int height : {104, 728, 1000}) {
		object.At = CoordStruct{768, 256, height};
		int const rise = TacticalClass::AdjustForZ(height);
		TacticalClass::DrawObjectExtras(&object, &clip);
		Expect("extras: height " + std::to_string(height), rise > 0 && Drawn(60, 60 - rise));
	}
	TacticalClass::view_bound = savedBound;
	tactical.TacticalPos = savedPos;
}

} // namespace

int main()
{
	World world;
	TacticalClass & tactical = world.Tactical;
	TestClamp(tactical);
	TestUpdateViewOrigin(tactical);
	TestSetTacticalPosition(tactical);
	TestFindBridgeOwner(world);
	TestDrawObjectExtras(world);
	if (failures == 0) {
		std::printf("w27b21 tactical position: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
