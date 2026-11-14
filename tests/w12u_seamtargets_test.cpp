// Functions other ranges reach through forwarding seams (wave 12b, upper
// range): the placement cell, the cell under a pixel, the quaternion
// helpers, the cliff matrices, whether a type may be placed, and the clip
// and locks of a blit.
// VERIFIES 0x6DA360
// VERIFIES 0x653760
// VERIFIES 0x645D00
// VERIFIES 0x645ED0
// VERIFIES 0x755C60
// VERIFIES 0x716150
// VERIFIES 0x7BC040
//
// Expected values by hand from the disassembly, except the quaternion
// products, whose float bits come from a small Python model of the x87
// steps under the game's chop rounding (/tmp/w12u_quat.py: exact
// fractions, each step cut to 53 bits, each store to 24).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "graphics/cliplock.h"
#include "graphics/matrix3d.h"
#include "graphics/quaternion.h"
#include "unittype/unittypeclass.h"

#include <cstring>

using namespace W10a;

namespace {

World * theWorld = nullptr;

unsigned Bits(float value)
{
	unsigned bits;
	std::memcpy(&bits, &value, 4);
	return bits;
}

void TestPlacementCell()
{
	CellStruct const cell{12, -3};
	CellStruct const foundation{2, 2};
	CellStruct result{0, 0};
	Check("placement cell: the cell, the result answered",
		TacticalClass::Instance->GetPlacementCell(&result, &cell, &foundation) == &result && result.X == 12
			&& result.Y == -3);
}

void TestCellAtPixel()
{
	theWorld->Reset();
	TacticalClass & view = *TacticalClass::Instance;
	// Ten leptons a pixel, no turn.
	Matrix3D const saved = view.IsoTransformMatrix;
	view.IsoTransformMatrix = Matrix3D{};
	view.IsoTransformMatrix.row[0][0] = 10.0f;
	view.IsoTransformMatrix.row[1][1] = 10.0f;
	view.IsoTransformMatrix.row[2][2] = 1.0f;
	CellStruct result{9, 9};
	CellStruct direct{0, 0};
	// Off the view (the right edge): ClientToCoords answers (0, 0, 0).
	Point2D const off{700, 10};
	view.CoordsToCell(&direct, &off);
	Check("pixel: off the view, the zero cell (CoordsToCell would differ)",
		RadarClass::Instance.CellAtPixel(&result, &off) == &result && result.X == 0 && result.Y == 0
			&& !(direct.X == 0 && direct.Y == 0));
	// In the view: CoordsToCell of the pixel.
	Point2D const in{100, 200};
	view.CoordsToCell(&direct, &in);
	result = CellStruct{-1, -1};
	RadarClass::Instance.CellAtPixel(&result, &in);
	Check("pixel: in the view, CoordsToCell's cell", result.X == direct.X && result.Y == direct.Y
		&& !(direct.X == 0 && direct.Y == 0));
	Unsorted::ArmageddonMode = true;
	result = CellStruct{-1, -1};
	RadarClass::Instance.CellAtPixel(&result, &in);
	Check("pixel: armageddon, the same", result.X == direct.X && result.Y == direct.Y);
	Unsorted::ArmageddonMode = false;
	// The origin of the view is the "nowhere" position too.
	Point2D const corner{0, 0};
	RadarClass::Instance.CellAtPixel(&result, &corner);
	Check("pixel: the view's corner, the zero cell", result.X == 0 && result.Y == 0);
	view.IsoTransformMatrix = saved;
}

void TestQuaternions()
{
	Quaternion q{1.0f, 2.0f, 3.0f, 4.0f};
	Check("component: each part's address", q.Component(0) == &q.X && q.Component(1) == &q.Y && q.Component(2) == &q.Z
		&& q.Component(3) == &q.W && *q.Component(3) == 4.0f);

	Quaternion result;
	Quaternion const i{1.0f, 0.0f, 0.0f, 0.0f};
	Quaternion const j{0.0f, 1.0f, 0.0f, 0.0f};
	Check("product: i j = k, the result answered", Quaternion::Multiply(&result, &i, &j) == &result
		&& result.X == 0.0f && result.Y == 0.0f && result.Z == 1.0f && result.W == 0.0f);
	Quaternion::Multiply(&result, &j, &i);
	Check("product: j i = -k", result.X == 0.0f && result.Y == 0.0f && result.Z == -1.0f && result.W == 0.0f);
	// Divided by the squared length 30 (not the length), chopped.
	Quaternion const one{0.0f, 0.0f, 0.0f, 1.0f};
	Quaternion::Multiply(&result, &one, &q);
	Check("product: 1 q = q / 30, chopped", Bits(result.X) == 0x3D088888 && Bits(result.Y) == 0x3D888888
		&& Bits(result.Z) == 0x3DCCCCCC && Bits(result.W) == 0x3E088888);
	Quaternion const a{0.5f, -1.25f, 2.0f, 0.75f};
	Quaternion const b{1.5f, 0.25f, -0.5f, 2.0f};
	Quaternion::Multiply(&result, &a, &b);
	Check("product: a general one (model)", Bits(result.X) == 0x3D5C4A00 && Bits(result.Y) == 0x3CB79300
		&& Bits(result.Z) == 0x3E09AE40 && Bits(result.W) == 0x3D49EE80);
	// A zero product is left as it is.
	Quaternion const zero{0.0f, 0.0f, 0.0f, 0.0f};
	Quaternion::Multiply(&result, &zero, &q);
	Check("product: zero, not divided", result.X == 0.0f && result.Y == 0.0f && result.Z == 0.0f && result.W == 0.0f);
	// The result may be an operand: everything is read first.
	Quaternion same = i;
	Quaternion::Multiply(&same, &same, &j);
	Check("product: into an operand", same.Z == 1.0f && same.X == 0.0f);
}

void TestCliffMatrices()
{
	for (int m = 0; m < 4; ++m) {
		for (int r = 0; r < 3; ++r) {
			for (int c = 0; c < 4; ++c) {
				VoxelCliffMatrix[m].row[r][c] = static_cast<float>(m * 100 + r * 10 + c);
			}
		}
	}
	Matrix3D out{};
	Check("cliff: entry 2, the output answered", GetCliffMatrix(&out, 2) == &out && out.row[0][0] == 200.0f
		&& out.row[2][3] == 223.0f);
	GetCliffMatrix(&out, 0);
	Check("cliff: entry 0", out.row[1][2] == 12.0f);
	GetCliffMatrix(&out, 7);
	Check("cliff: 7 takes entry 3", out.row[0][0] == 300.0f && out.row[2][1] == 321.0f);
	GetCliffMatrix(&out, 4);
	Check("cliff: 4 takes entry 0", out.row[0][1] == 1.0f);
	for (Matrix3D & matrix : VoxelCliffMatrix) {
		matrix = Matrix3D{};
	}
}

// A foundation of two cells: here and one to the right.
CellStruct twoCells[3] = {{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}};

class TwoCellUnitType : public UnitTypeClass
{
public:
	using UnitTypeClass::UnitTypeClass;
	CellStruct * GetFoundationData(bool) const override { return twoCells; }
};

class TwoCellBuildingType : public BuildingTypeClass
{
public:
	using BuildingTypeClass::BuildingTypeClass;
	CellStruct * GetFoundationData(bool) const override
	{
		++Asked;
		return twoCells;
	}
	mutable int Asked = 0;
};

void TestCanPlaceHere()
{
	theWorld->Reset();
	CellStruct zero{0, 0};
	CellStruct here{6, 7};

	// A vehicle type: IsClearToMove for each cell.
	TwoCellUnitType unit;
	unit.SpeedType = 2; // clear ground costs 1 (the world)
	Check("unit: the zero cell, no", !unit.TechnoTypeClass::CanPlaceHere(&zero, nullptr));
	Check("unit: two clear cells (precondition)", theWorld->At(6, 7).IsClearToMove(2, false, false, -1,
		static_cast<MovementZone>(0), -1, true) && theWorld->At(7, 7).IsClearToMove(2, false, false, -1,
		static_cast<MovementZone>(0), -1, true));
	Check("unit: two clear cells, yes", unit.TechnoTypeClass::CanPlaceHere(&here, nullptr));
	theWorld->At(7, 7).OccupationFlags = 0x20; // a vehicle there
	Check("unit: the second cell taken, no", !unit.TechnoTypeClass::CanPlaceHere(&here, nullptr));
	theWorld->At(7, 7).OccupationFlags = 0;
	theWorld->At(6, 7).OccupationFlags = 0x01;
	Check("unit: the first cell taken, no", !unit.TechnoTypeClass::CanPlaceHere(&here, nullptr));
	theWorld->At(6, 7).OccupationFlags = 0;
	// Winged: IsClearToMove says yes whatever stands there.
	unit.SpeedType = 4;
	theWorld->At(6, 7).OccupationFlags = 0x01;
	Check("unit: winged, yes", unit.TechnoTypeClass::CanPlaceHere(&here, nullptr));
	theWorld->At(6, 7).OccupationFlags = 0;

	// A building type: CanThisExistHere for each cell.
	TwoCellBuildingType building;
	building.SpeedType = 2;
	Unsorted::ScenarioInit = 1; // CanThisExistHere's yes at once
	theWorld->At(7, 7).OccupationFlags = 0x01;
	Check("building: while the scenario loads, yes; the foundation with the bib",
		building.TechnoTypeClass::CanPlaceHere(&here, nullptr) && building.Asked == 1);
	Unsorted::ScenarioInit = 0;
	theWorld->At(7, 7).OccupationFlags = 0;
	CellClass & first = theWorld->At(6, 7);
	CellClass & second = theWorld->At(7, 7);
	second.OverlayTypeIndex = 5; // an overlay in the way of either kind
	Check("building: the first cell agrees, the second not (precondition)",
		first.CanThisExistHere(2, &building, nullptr) && !second.CanThisExistHere(2, &building, nullptr));
	Check("building: one cell refused, no", !building.TechnoTypeClass::CanPlaceHere(&here, nullptr));
	// Turning into a tile: one cell that agrees is enough.
	building.ToTile = reinterpret_cast<IsometricTileTypeClass *>(&twoCells); // only compared with null
	Check("tile: the same answers (precondition)",
		first.CanThisExistHere(2, &building, nullptr) && !second.CanThisExistHere(2, &building, nullptr));
	Check("tile: one cell agreed, yes", building.TechnoTypeClass::CanPlaceHere(&here, nullptr));
	first.OverlayTypeIndex = 5;
	Check("tile: none agreed, no", !building.TechnoTypeClass::CanPlaceHere(&here, nullptr));
	building.ToTile = nullptr;
	first.OverlayTypeIndex = -1;
	second.OverlayTypeIndex = -1;
	// Occupation bits refuse a plain building's cell.
	second.OccupationFlags = 0x01;
	Check("building: an object's bit on a cell, no", !building.TechnoTypeClass::CanPlaceHere(&here, nullptr));
	second.OccupationFlags = 0;
	Check("building: both clear, yes", building.TechnoTypeClass::CanPlaceHere(&here, nullptr));
	theWorld->At(7, 7).OccupationFlags = 0;
}

// A surface whose locks are recorded.
class LockSurface : public Surface
{
public:
	LockSurface() : Surface(64, 64) {}
	void * Lock(int x, int y) override
	{
		++Locks;
		LockX = x;
		LockY = y;
		return Refuse ? nullptr : static_cast<void *>(Pixels + y * 64 + x);
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	unsigned short Pixels[64 * 64];
	bool Refuse = false;
	int Locks = 0;
	int Unlocks = 0;
	int LockX = -1;
	int LockY = -1;
};

void TestClipAndLock()
{
	LockSurface dest;
	LockSurface source;
	RectangleStruct const destClip{4, 6, 40, 30};
	RectangleStruct const sourceBounds{1, 2, 50, 50};
	RectangleStruct destRect{3, 5, 10, 8};
	RectangleStruct sourceRect{7, 9, 10, 8};
	bool overlap = true;
	void * destPixels = &dest;
	void * sourcePixels = &dest;
	Check("clip: both locked", Drawing::ClipAndLock(&dest, &destClip, &destRect, &source, &sourceBounds, &sourceRect,
		&overlap, &destPixels, &sourcePixels));
	Check("clip: the destination at its clip's corner plus the rectangle's", dest.Locks == 1 && dest.LockX == 7
		&& dest.LockY == 11 && destPixels == dest.Pixels + 11 * 64 + 7);
	Check("clip: the source at its bounds' corner plus the rectangle's", source.Locks == 1 && source.LockX == 8
		&& source.LockY == 11 && sourcePixels == source.Pixels + 11 * 64 + 8);
	Check("clip: two surfaces, no overlap", !overlap && dest.Unlocks == 0);

	// Clipped first: a destination hanging off its clip's right edge is cut
	// and the source cut alike.
	destRect = RectangleStruct{35, 0, 10, 4};
	sourceRect = RectangleStruct{0, 0, 10, 4};
	Drawing::ClipAndLock(&dest, &destClip, &destRect, &source, &sourceBounds, &sourceRect, &overlap, &destPixels,
		&sourcePixels);
	Check("clip: cut to the clip, both", destRect.Width == 5 && sourceRect.Width == 5 && dest.LockX == 39);

	// An empty rectangle: nothing, the outputs cleared.
	destRect = RectangleStruct{3, 5, 0, 8};
	sourceRect = RectangleStruct{7, 9, 10, 8};
	overlap = true;
	destPixels = &dest;
	sourcePixels = &dest;
	Check("clip: an empty rectangle, false, cleared", !Drawing::ClipAndLock(&dest, &destClip, &destRect, &source,
		&sourceBounds, &sourceRect, &overlap, &destPixels, &sourcePixels) && !overlap && destPixels == nullptr
		&& sourcePixels == nullptr && dest.Locks == 2);
	RectangleStruct const emptyClip{0, 0, 10, 0};
	destRect = RectangleStruct{3, 5, 10, 8};
	Check("clip: an empty clip, false", !Drawing::ClipAndLock(&dest, &emptyClip, &destRect, &source, &sourceBounds,
		&sourceRect, &overlap, &destPixels, &sourcePixels) && dest.Locks == 2);
	// Nothing left after the clip.
	destRect = RectangleStruct{50, 5, 10, 8};
	Check("clip: outside the clip, false", !Drawing::ClipAndLock(&dest, &destClip, &destRect, &source, &sourceBounds,
		&sourceRect, &overlap, &destPixels, &sourcePixels) && dest.Locks == 2);

	// One surface: the overlap flag.
	auto const same = [&](RectangleStruct to, RectangleStruct from) {
		RectangleStruct const whole{0, 0, 64, 64};
		Drawing::ClipAndLock(&dest, &whole, &to, &dest, &whole, &from, &overlap, &destPixels, &sourcePixels);
		return overlap;
	};
	Check("overlap: the source above", same(RectangleStruct{10, 10, 8, 8}, RectangleStruct{12, 5, 8, 8}));
	Check("overlap: the source below, no", !same(RectangleStruct{10, 10, 8, 8}, RectangleStruct{12, 15, 8, 8}));
	Check("overlap: same row, to the left", same(RectangleStruct{10, 10, 8, 8}, RectangleStruct{5, 10, 8, 8}));
	Check("overlap: same row, to the right, no", !same(RectangleStruct{10, 10, 8, 8}, RectangleStruct{12, 10, 8, 8}));
	Check("overlap: apart, no", !same(RectangleStruct{10, 10, 8, 8}, RectangleStruct{30, 1, 8, 8}));
	Check("overlap: touching edges, no", !same(RectangleStruct{10, 10, 8, 8}, RectangleStruct{2, 2, 8, 8}));

	// The source's lock fails: the destination is unlocked again.
	source.Refuse = true;
	int const unlocks = dest.Unlocks;
	destRect = RectangleStruct{3, 5, 10, 8};
	sourceRect = RectangleStruct{7, 9, 10, 8};
	Check("lock: the source refuses, false, the destination unlocked", !Drawing::ClipAndLock(&dest, &destClip,
		&destRect, &source, &sourceBounds, &sourceRect, &overlap, &destPixels, &sourcePixels)
		&& dest.Unlocks == unlocks + 1 && destPixels != nullptr && sourcePixels == nullptr);
	source.Refuse = false;
	dest.Refuse = true;
	int const sourceLocks = source.Locks;
	Check("lock: the destination refuses, false, the source not asked", !Drawing::ClipAndLock(&dest, &destClip,
		&destRect, &source, &sourceBounds, &sourceRect, &overlap, &destPixels, &sourcePixels)
		&& source.Locks == sourceLocks && dest.Unlocks == unlocks + 1);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	theWorld = &world;
	TestPlacementCell();
	TestCellAtPixel();
	TestQuaternions();
	TestCliffMatrices();
	TestCanPlaceHere();
	TestClipAndLock();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
