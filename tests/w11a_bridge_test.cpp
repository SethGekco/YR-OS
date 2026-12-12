// The high bridges (map/maphighbridges.cpp) and the zone connections they
// take apart (map/mapzones.cpp).
// VERIFIES 0x56ED40 (MapClass::WeakenWoodBridgeBottomRight)
// VERIFIES 0x56EE40 (MapClass::WeakenWoodBridgeTopLeft)
// VERIFIES 0x56F690 (MapClass::WeakenWoodBridgeBottomLeft)
// VERIFIES 0x56F7A0 (MapClass::WeakenWoodBridgeTopRight)
// VERIFIES 0x572230 (MapClass::WeakenBridgeBottomRight)
// VERIFIES 0x572330 (MapClass::WeakenBridgeTopLeft)
// VERIFIES 0x572B80 (MapClass::WeakenBridgeBottomLeft)
// VERIFIES 0x572C90 (MapClass::WeakenBridgeTopRight)
// VERIFIES 0x56EF50 (MapClass::BreakWoodBridgeBottomRight)
// VERIFIES 0x56F2F0 (MapClass::BreakWoodBridgeTopLeft)
// VERIFIES 0x56F8B0 (MapClass::BreakWoodBridgeBottomLeft)
// VERIFIES 0x56FC80 (MapClass::BreakWoodBridgeTopRight)
// VERIFIES 0x572440 (MapClass::BreakBridgeBottomRight)
// VERIFIES 0x5727E0 (MapClass::BreakBridgeTopLeft)
// VERIFIES 0x572DA0 (MapClass::BreakBridgeBottomLeft)
// VERIFIES 0x573170 (MapClass::BreakBridgeTopRight)
// VERIFIES 0x570AE0 (MapClass::CollapseWoodBridgeSpan)
// VERIFIES 0x576200 (MapClass::CollapseBridgeSpan)
// VERIFIES 0x571050 (MapClass::CollapseWoodBridgeNear)
// VERIFIES 0x576770 (MapClass::CollapseBridgeNear)
// VERIFIES 0x571490 (MapClass::DamageHighWoodBridge)
// VERIFIES 0x576BA0 (MapClass::DamageHighBridge)
// VERIFIES 0x587180 (MapClass::DamageBridgeAt)
// VERIFIES 0x56D6E0 (MapClass::RebuildZoneConnections)
// VERIFIES 0x584E50 (MapClass::UnlinkSubzonesAcross)
// VERIFIES 0x56DAE0 (MapClass::DisconnectBridgeAt)
// VERIFIES 0x589290 (DynamicVectorClass<SubzoneConnectionStruct>::RemoveItem)
// Expected values by hand from the pseudocode and the disassembly: the
// frame and tile steps of each of the eight ways are written out in tables
// here, not computed.
//
// The test theater: wood set 20, concrete set 40; BridgeMiddle1 3 (so the
// wood middle piece along X is tile 22, damaged near 23, far 24, both 25,
// the gap 26), BridgeMiddle2 8 (27 .. 31); the heads 13 .. 20.
//
// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): a third set, the rail
// set at 60 (tiles 60 .. 75), and the rail overlays 0x3B and 0x3C. The
// high bridge functions are run for it as the hut and DamageBridgeAt run
// them: the concrete ones with a rail bridge in hand.
//
// Not pinned: the redraw rectangle Collapse...Span joins (only that it
// grows), the bridge events it raises (no tags here), the unreachable
// second branches of the destroyed middle piece, and DamageBridgeAt's low
// bridges beyond the dispatch (the low-bridge functions have their own
// test, w10m_bridge_test).
#include "runtime/fixes.h"
#include "alpha2_rail.h"
#include "w10a_world.h"

#include "types/warheadtypeclass.h"

#include <cstdint>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

constexpr int OverlayCount = 0xF0;
constexpr int TileCount = 80;
constexpr int WoodSet = 20;
constexpr int ConcreteSet = 40;
constexpr int RailSet = 60;
constexpr int M1 = 3;
constexpr int M2 = 8;

// A tile file of sixteen cells in a row (the world's TileFile holds four):
// the bridge code tells the cells of a piece apart by their number.
struct WideTile
{
	IsoTileFile Header;
	IsoTileCellImage * Cells[16];
	IsoTileCellImage Images[16];

	WideTile()
	{
		Header.CellsAcross = 16;
		Header.CellsDown = 1;
		Header.CellWidth = 60;
		Header.CellHeight = 30;
		for (int i = 0; i < 16; ++i) {
			Images[i] = IsoTileCellImage{};
			Images[i].Flags = 4; // so that SetTileFlag2000 takes the cell
			Cells[i] = &Images[i];
		}
	}
	SHPStruct * AsImage() { return reinterpret_cast<SHPStruct *>(&Header); }
};

struct Things
{
	OverlayTypeClass Overlays[OverlayCount];
	OverlayTypeClass * OverlayItems[OverlayCount];
	IsometricTileTypeClass Tiles[TileCount];
	IsometricTileTypeClass * TileItems[TileCount];
	WideTile Wide;
	WarheadTypeClass C4;
};
Things * thingsPointer = nullptr;
#define things (*thingsPointer)

using EndFunction = void (MapClass::*)(CellStruct const *, int);

CellStruct Next(CellStruct at, int facing)
{
	CellStruct const & step = Unsorted::AdjacentCell[facing & 7];
	return CellStruct{static_cast<short>(at.X + step.X), static_cast<short>(at.Y + step.Y)};
}

CellClass & At(CellStruct at)
{
	return world.At(at.X, at.Y);
}

void Clear()
{
	// The connections go first: Reset numbers the subzones afresh and
	// links them across every connection, whose bridge cells it has made
	// bare (the executable reads a tunnel's exit through a null tube there).
	MapClass::Instance.ZoneConnections.Clear();
	world.Reset();
	World::Forget();
	MapClass::Instance.CellStructs1.Clear();
}

// The cells back to bare ground without numbering the zones afresh (which
// Clear does, and which takes long): enough between cases that only touch
// the cells' own fields.
void Light()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass & cell = world.At(x, y);
			cell.IsoTileTypeIndex = 0xFFFF;
			cell.OverlayTypeIndex = -1;
			cell.OverlayData = 0;
			cell.Land = LandType::Clear;
			cell.SlopeIndex = 0;
			cell.Level = 0;
			cell.SubTileIndex = 0;
			cell.Flags = 0;
			cell.BridgeOwnerCell = nullptr;
			cell.FirstObject = nullptr;
			cell.AltObject = nullptr;
		}
	}
	World::Forget();
	MapClass::Instance.CellStructs1.Clear();
}

bool Blown(CellStruct at)
{
	DynamicVectorClass<CellStruct> const & list = MapClass::Instance.CellStructs1;
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i].X == at.X && list.Items[i].Y == at.Y) {
			return true;
		}
	}
	return false;
}

// One of the eight ways.
struct Way
{
	char const * Name;
	EndFunction Weaken;
	EndFunction Break;
	int Set;
	bool AlongY;
	bool Far;
	int Head1; // the head's offsets (two variants)
	int Head2;
	int OtherHead;
};

// The overlay frame an owner cell has after Weaken, by the frame before
// (-1: unchanged). X near, X far, Y near, Y far; frames 0 .. 17.
int const WeakFrames[4][18] = {
	{4, 4, 4, 4, -1, 6, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
	{5, 5, 5, 5, 6, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
	{-1, -1, -1, -1, -1, -1, -1, -1, -1, 0xE, 0xE, 0xE, 0xE, 0xF, -1, -1, -1, -1},
	{-1, -1, -1, -1, -1, -1, -1, -1, -1, 0xD, 0xD, 0xD, 0xD, -1, 0xF, -1, -1, -1},
};
// The same for Break; -2: the span comes down.
int const BreakFrames[4][18] = {
	{7, 7, 7, 7, 7, 7, 7, -1, -2, -1, -1, -1, -1, -1, -1, -1, -1, -1},
	{8, 8, 8, 8, 8, 8, 8, -2, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
	{-1, -1, -1, -1, -1, -1, -1, -1, -1, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, -2, -1},
	{-1, -1, -1, -1, -1, -1, -1, -1, -1, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, -1, -2},
};
// The damage state (0 whole, 1 near, 2 far, 3 both, 4 the gap) a middle
// piece has after Weaken / Break, by the state before; near, far.
int const WeakStates[2][5] = {{1, 1, 3, 3, 4}, {2, 3, 2, 3, 4}};
int const BreakStates[2][5] = {{3, 1, 3, 4, 4}, {3, 3, 2, 4, 4}};

void TestEnds()
{
	MapClass & map = MapClass::Instance;
	Way const ways[8] = {
		{"wood bottom right", &MapClass::WeakenWoodBridgeBottomRight, &MapClass::BreakWoodBridgeBottomRight, WoodSet, false, false, 13, 14, 15},
		{"wood top left", &MapClass::WeakenWoodBridgeTopLeft, &MapClass::BreakWoodBridgeTopLeft, WoodSet, false, true, 15, 16, 13},
		{"wood bottom left", &MapClass::WeakenWoodBridgeBottomLeft, &MapClass::BreakWoodBridgeBottomLeft, WoodSet, true, false, 17, 18, 19},
		{"wood top right", &MapClass::WeakenWoodBridgeTopRight, &MapClass::BreakWoodBridgeTopRight, WoodSet, true, true, 19, 20, 17},
		{"bottom right", &MapClass::WeakenBridgeBottomRight, &MapClass::BreakBridgeBottomRight, ConcreteSet, false, false, 13, 14, 15},
		{"top left", &MapClass::WeakenBridgeTopLeft, &MapClass::BreakBridgeTopLeft, ConcreteSet, false, true, 15, 16, 13},
		{"bottom left", &MapClass::WeakenBridgeBottomLeft, &MapClass::BreakBridgeBottomLeft, ConcreteSet, true, false, 17, 18, 19},
		{"top right", &MapClass::WeakenBridgeTopRight, &MapClass::BreakBridgeTopRight, ConcreteSet, true, true, 19, 20, 17},
	};
	CellStruct const from{5, 5};
	for (Way const & way : ways) {
		Clear();
		int const row = (way.AlongY ? 2 : 0) + (way.Far ? 1 : 0);
		int const middle = way.AlongY ? M2 : M1;
		int const otherSet = way.Set == WoodSet ? ConcreteSet : WoodSet;
		for (int direction : {2, 5}) {
			CellStruct const where = Next(from, direction);
			CellClass & cell = At(where);

			// The owner cell's frame.
			for (int frame = 0; frame < 18; ++frame) {
				Light();
				cell.Flags = static_cast<unsigned>(CellFlag::BridgeOwner);
				cell.OverlayData = static_cast<unsigned char>(frame);
				(map.*way.Weaken)(&from, direction);
				int const expected = WeakFrames[row][frame] == -1 ? frame : WeakFrames[row][frame];
				if (cell.OverlayData != expected) {
					std::printf("FAIL weaken %s: frame %d gives %d, expected %d\n", way.Name, frame, cell.OverlayData, expected);
					++failures;
				}
				// Without the owner flag the frame is left alone.
				cell.Flags = 0;
				cell.OverlayData = static_cast<unsigned char>(frame);
				(map.*way.Weaken)(&from, direction);
				Check("weaken: a cell that is no owner keeps its frame", cell.OverlayData == frame);

				// Break: the same, but a frame broken on the other side
				// brings the span down.
				Light();
				cell.Flags = static_cast<unsigned>(CellFlag::BridgeOwner);
				cell.OverlayData = static_cast<unsigned char>(frame);
				cell.OverlayTypeIndex = 0x18;
				(map.*way.Break)(&from, direction);
				if (BreakFrames[row][frame] == -2) {
					bool const down = cell.OverlayData == 0 && cell.OverlayTypeIndex == -1
						&& (cell.Flags & static_cast<unsigned>(CellFlag::BridgeBody)) != 0
						&& (cell.Flags & static_cast<unsigned>(CellFlag::BridgeOwner)) == 0 && World::RadarHas(where.X, where.Y);
					if (!down) {
						std::printf("FAIL break %s: frame %d should bring the span down\n", way.Name, frame);
						++failures;
					}
				} else {
					int const after = BreakFrames[row][frame] == -1 ? frame : BreakFrames[row][frame];
					if (cell.OverlayData != after || cell.OverlayTypeIndex != 0x18) {
						std::printf("FAIL break %s: frame %d gives %d, expected %d\n", way.Name, frame, cell.OverlayData, after);
						++failures;
					}
				}
			}

			// The middle piece's tile.
			for (int state = 0; state < 5; ++state) {
				Light();
				cell.IsoTileTypeIndex = way.Set + middle - 1 + state;
				(map.*way.Weaken)(&from, direction);
				int const weak = way.Set + middle - 1 + WeakStates[way.Far ? 1 : 0][state];
				if (cell.IsoTileTypeIndex != weak) {
					std::printf("FAIL weaken %s: state %d gives tile %d, expected %d\n", way.Name, state, cell.IsoTileTypeIndex, weak);
					++failures;
				}
				// The same tile number of the other set is not a piece of
				// this bridge.
				Light();
				cell.IsoTileTypeIndex = otherSet + middle - 1 + state;
				(map.*way.Weaken)(&from, direction);
				(map.*way.Break)(&from, direction);
				Check("the other set's tiles are left alone", cell.IsoTileTypeIndex == otherSet + middle - 1 + state
					&& map.CellStructs1.Count == 0);

				Light();
				cell.IsoTileTypeIndex = way.Set + middle - 1 + state;
				cell.Level = 6;
				cell.SubTileIndex = way.AlongY ? 2 : 4; // the centre cell: the first branch
				(map.*way.Break)(&from, direction);
				int const broken = way.Set + middle - 1 + BreakStates[way.Far ? 1 : 0][state];
				if (cell.IsoTileTypeIndex != broken) {
					std::printf("FAIL break %s: state %d gives tile %d, expected %d\n", way.Name, state, cell.IsoTileTypeIndex, broken);
					++failures;
				}
				if (state == 3) {
					// Destroyed: the three cells across blow up and the
					// gap lies four levels lower.
					CellStruct const a = way.AlongY ? CellStruct{static_cast<short>(where.X - 1), where.Y}
						: CellStruct{where.X, static_cast<short>(where.Y - 1)};
					CellStruct const b = way.AlongY ? CellStruct{static_cast<short>(where.X + 1), where.Y}
						: CellStruct{where.X, static_cast<short>(where.Y + 1)};
					if (!(map.CellStructs1.Count == 3 && Blown(where) && Blown(a) && Blown(b) && cell.Level == 2)) {
						std::printf("FAIL break %s: a piece damaged on both sides: %d blown, level %d\n", way.Name,
							map.CellStructs1.Count, cell.Level);
						++failures;
					}
				} else {
					Check("break: nothing blows up otherwise", map.CellStructs1.Count == 0);
				}
			}

			// The other row of the piece: one cell toward lower X (along
			// X, an odd tile cell) or lower Y (along Y, tile cell 5 or
			// more) is the middle of the three.
			Light();
			cell.IsoTileTypeIndex = way.Set + middle - 1 + 3;
			cell.SubTileIndex = way.AlongY ? 5 : 1;
			CellStruct const centre = way.AlongY ? CellStruct{where.X, static_cast<short>(where.Y - 1)}
				: CellStruct{static_cast<short>(where.X - 1), where.Y};
			At(centre).Level = 9;
			(map.*way.Break)(&from, direction);
			CellStruct const a = way.AlongY ? CellStruct{static_cast<short>(centre.X - 1), centre.Y}
				: CellStruct{centre.X, static_cast<short>(centre.Y - 1)};
			CellStruct const b = way.AlongY ? CellStruct{static_cast<short>(centre.X + 1), centre.Y}
				: CellStruct{centre.X, static_cast<short>(centre.Y + 1)};
			if (!(map.CellStructs1.Count == 3 && Blown(centre) && Blown(a) && Blown(b) && cell.Level == 5
				&& cell.IsoTileTypeIndex == way.Set + middle + 3)) {
				std::printf("FAIL break %s: the other row: %d blown, level %d, tile %d\n", way.Name, map.CellStructs1.Count,
					cell.Level, cell.IsoTileTypeIndex);
				++failures;
			}

			// The break runs on: a second piece damaged on both sides,
			// one further in the same direction, goes too. (The first
			// piece's tile spreads over what touches it, so the second is
			// kept apart by its own number: the other variant's.)
			Light();
			CellStruct const further = Next(Next(where, direction), direction);
			cell.IsoTileTypeIndex = way.Set + middle - 1 + 3;
			cell.SubTileIndex = way.AlongY ? 2 : 4;
			(map.*way.Break)(&from, direction);
			Check("break: the cell one further is asked as well (nothing there)", At(further).IsoTileTypeIndex == 0xFFFF);

			// A head tile: flag 0x2000 (through SetTileFlag2000, which
			// wants the tile's cell flag 4); the other side's head is not
			// this function's.
			for (int head : {way.Head1, way.Head2}) {
				Light();
				cell.IsoTileTypeIndex = way.Set + head - 1;
				(map.*way.Weaken)(&from, direction);
				Check("weaken: a head of this side gets flag 0x2000", (cell.Flags & 0x2000u) != 0);
				cell.Flags = 0;
				(map.*way.Break)(&from, direction);
				Check("break: a head of this side gets flag 0x2000", (cell.Flags & 0x2000u) != 0);
			}
			Light();
			cell.IsoTileTypeIndex = way.Set + way.OtherHead - 1;
			(map.*way.Weaken)(&from, direction);
			(map.*way.Break)(&from, direction);
			Check("a head of the other side is left alone", (cell.Flags & 0x2000u) == 0);
		}
	}
	Clear();
}

void TestSpan()
{
	MapClass & map = MapClass::Instance;
	struct Kind
	{
		bool (MapClass::*Span)(CellStruct const *, int, RectangleStruct *);
		int Set;
	};
	Kind const kinds[2] = {{&MapClass::CollapseWoodBridgeSpan, WoodSet}, {&MapClass::CollapseBridgeSpan, ConcreteSet}};
	for (Kind const & kind : kinds) {
		for (int direction : {2, 4}) {
			bool const alongY = direction == 4;
			CellStruct const start{5, 5};
			CellStruct const c1 = Next(start, direction);
			CellStruct const c2 = Next(c1, direction);
			CellStruct const c3 = Next(c2, direction);
			int const middle = alongY ? M2 : M1;
			int const tileCell = alongY ? 2 : 4;
			int const head = alongY ? 17 : 13; // BottomLeft1 / BottomRight1

			// No piece within 29 cells: false.
			Clear();
			RectangleStruct rect{0, 0, 0, 0};
			Check("span: no piece ahead", !(map.*kind.Span)(&start, direction, &rect) && rect.Width == 0);

			// The centre cell of a head three cells on, nothing hanging:
			// false; the stretch's place joins the rectangle.
			Clear();
			At(c3).IsoTileTypeIndex = kind.Set + head - 1;
			At(c3).SubTileIndex = static_cast<char>(tileCell);
			Check("span: a head ahead, nothing hangs", !(map.*kind.Span)(&start, direction, &rect));
			Check("span: the stretch joins the rectangle", rect.Width >= 0x80 && rect.Height >= 0x80);
			Check("span: without a rectangle too", !(map.*kind.Span)(&start, direction, nullptr));
			// The wrong tile cell is no centre; nor is the other
			// direction's head.
			At(c3).SubTileIndex = static_cast<char>(tileCell + 1);
			rect = RectangleStruct{0, 0, 0, 0};
			Check("span: another tile cell of the head is no centre", !(map.*kind.Span)(&start, direction, &rect) && rect.Width == 0);
			At(c3).SubTileIndex = static_cast<char>(tileCell);
			At(c3).IsoTileTypeIndex = kind.Set + (alongY ? 13 : 17) - 1;
			Check("span: the other way's head is not looked for", !(map.*kind.Span)(&start, direction, &rect) && rect.Width == 0);
			// A middle piece in any state of damage ends the stretch
			// as well; the gap does not.
			for (int state = 0; state < 5; ++state) {
				At(c3).IsoTileTypeIndex = kind.Set + middle - 1 + state;
				rect = RectangleStruct{0, 0, 0, 0};
				(map.*kind.Span)(&start, direction, &rect);
				Check("span: a middle piece ends the stretch unless it is the gap", (rect.Width != 0) == (state < 4));
			}

			// A span of overlay hanging free (a free cell, an owner cell,
			// a free cell): it comes down, and the answer is true.
			Clear();
			At(c3).IsoTileTypeIndex = kind.Set + head - 1;
			At(c3).SubTileIndex = static_cast<char>(tileCell);
			At(c1).Flags = static_cast<unsigned>(CellFlag::BridgeOwner) | static_cast<unsigned>(CellFlag::BridgeHead);
			At(c1).OverlayTypeIndex = 0x18;
			At(c1).OverlayData = 5;
			Check("span: a hanging span comes down", (map.*kind.Span)(&start, direction, nullptr));
			Check("span: laid down, its overlay gone, the radar told", At(c1).OverlayTypeIndex == -1 && At(c1).OverlayData == 0
				&& (At(c1).Flags & static_cast<unsigned>(CellFlag::BridgeOwner)) == 0
				&& (At(c1).Flags & static_cast<unsigned>(CellFlag::BridgeBody)) != 0 && World::RadarHas(c1.X, c1.Y));

			// An owner cell at the very start does not hang (nothing free
			// before it).
			Clear();
			At(c3).IsoTileTypeIndex = kind.Set + head - 1;
			At(c3).SubTileIndex = static_cast<char>(tileCell);
			At(start).Flags = static_cast<unsigned>(CellFlag::BridgeOwner);
			At(start).OverlayTypeIndex = 0x18;
			Check("span: an owner cell at the start stays", !(map.*kind.Span)(&start, direction, nullptr)
				&& At(start).OverlayTypeIndex == 0x18);
		}
	}
	Clear();
}

void TestNear()
{
	MapClass & map = MapClass::Instance;
	struct Kind
	{
		void (MapClass::*Near)(CellStruct const *);
		int Set;
		bool Concrete;
	};
	Kind const kinds[2] = {{&MapClass::CollapseWoodBridgeNear, WoodSet, false}, {&MapClass::CollapseBridgeNear, ConcreteSet, true}};
	LTRBStruct const savedBounds = map.MapCoordBounds;
	for (Kind const & kind : kinds) {
		// The scene: beside the cell hit, to the north, a bridge overlay's
		// owner cell (6, 6); walking north from it, at (6, 5), a middle
		// piece along X by the cell before its centre (tile cell 5); the
		// stretch east of that has a free cell, an owner cell and a free
		// cell before the next head's centre.
		auto const scene = [&]() {
			Clear();
			map.MapCoordBounds = LTRBStruct{0, 0, 15, 15};
			CellClass & owner = world.At(6, 6);
			owner.Flags = static_cast<unsigned>(CellFlag::BridgeOwner) | static_cast<unsigned>(CellFlag::BridgeHead);
			world.At(6, 5).IsoTileTypeIndex = kind.Set + M1 - 1;
			world.At(6, 5).SubTileIndex = 5;
			world.At(7, 5).Flags = static_cast<unsigned>(CellFlag::BridgeOwner) | static_cast<unsigned>(CellFlag::BridgeHead);
			world.At(7, 5).OverlayTypeIndex = 0x18;
			world.At(9, 5).IsoTileTypeIndex = kind.Set + 13 - 1; // BottomRight1
			world.At(9, 5).SubTileIndex = 4;
		};
		CellStruct const hit{6, 7};

		scene();
		int const dirtyBefore = World::DirtyCount();
		(map.*kind.Near)(&hit);
		Check("near: the hanging span beside comes down", world.At(7, 5).OverlayTypeIndex == -1
			&& (world.At(7, 5).Flags & static_cast<unsigned>(CellFlag::BridgeBody)) != 0);
		Check("near: its place is registered for a redraw", World::DirtyCount() > dirtyBefore);

		// No bridge overlay or laid-down bridge beside the cell: nothing.
		scene();
		world.At(6, 6).Flags = 0;
		(map.*kind.Near)(&hit);
		Check("near: no bridge beside", world.At(7, 5).OverlayTypeIndex == 0x18);

		// A cell under the overlay that is not the owner starts from its
		// owner cell.
		scene();
		world.At(6, 6).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
		world.At(6, 6).BridgeOwnerCell = &world.At(6, 5);
		(map.*kind.Near)(&hit);
		Check("near: from the owner cell of the overlay", world.At(7, 5).OverlayTypeIndex == -1);
		world.At(6, 6).BridgeOwnerCell = nullptr;

		// The other set's piece is not this bridge's.
		scene();
		world.At(6, 5).IsoTileTypeIndex = (kind.Concrete ? WoodSet : ConcreteSet) + M1 - 1;
		(map.*kind.Near)(&hit);
		Check("near: the other set's tiles are passed over", world.At(7, 5).OverlayTypeIndex == 0x18);

		// Where the walk ends: the wood function at the map's coordinate
		// bounds (this map's), the concrete one at the playable diamond.
		scene();
		map.MapCoordBounds = LTRBStruct{0, 0, 15, 5}; // row 6 is outside
		(map.*kind.Near)(&hit);
		Check("near: the wood walk stops at MapCoordBounds, the concrete one does not read them",
			(world.At(7, 5).OverlayTypeIndex == -1) == kind.Concrete);
	}
	map.MapCoordBounds = savedBounds;
	Clear();
}

void TestDamageHigh()
{
	MapClass & map = MapClass::Instance;
	struct Kind
	{
		bool (MapClass::*Damage)(CellStruct const *);
		int Set;
		bool Concrete;
		bool Rail; // library Alpha 2: the concrete function with a rail bridge in hand
	};
	Kind const kinds[3] = {{&MapClass::DamageHighWoodBridge, WoodSet, false, false},
		{&MapClass::DamageHighBridge, ConcreteSet, true, false}, {&MapClass::DamageHighBridge, RailSet, true, true}};
	CellStruct const hit{6, 6};
	for (Kind const & kind : kinds) {
		if (kind.Rail) {
			Alpha2Rail::Choose(RailSet);
		}
		Alpha2Rail::InHand const hand(kind.Rail);
		// Not a bridge at all.
		Clear();
		Check("high: no bridge", !(map.*kind.Damage)(&hit));

		// A bare middle piece along X, hit at its centre cell: damaged on
		// both sides at once; the neighbours east (2) and west (6) show
		// it (owner cells here: frame 0 becomes 4 on the near side, 5 on
		// the far side).
		Clear();
		CellClass & piece = At(hit);
		piece.IsoTileTypeIndex = kind.Set + M1 - 1;
		piece.SubTileIndex = 4;
		At(Next(hit, 2)).Flags = static_cast<unsigned>(CellFlag::BridgeOwner);
		At(Next(hit, 6)).Flags = static_cast<unsigned>(CellFlag::BridgeOwner);
		Check("high X: the first hit answers false", !(map.*kind.Damage)(&hit));
		Check("high X: damaged on both sides", piece.IsoTileTypeIndex == kind.Set + M1 + 2);
		Check("high X: the neighbours are weakened", At(Next(hit, 2)).OverlayData == 4 && At(Next(hit, 6)).OverlayData == 5);

		// The second hit destroys it: the three cells across blow up,
		// the tile is the gap, the neighbours break (frame 4 becomes 7,
		// 5 becomes 8).
		map.CellStructs1.Clear();
		Check("high X: the second hit answers false too", !(map.*kind.Damage)(&hit));
		Check("high X: the gap", piece.IsoTileTypeIndex == kind.Set + M1 + 3);
		Check("high X: its three cells blew up", Blown(hit) && Blown(CellStruct{6, 5}) && Blown(CellStruct{6, 7}));
		Check("high X: the neighbours break", At(Next(hit, 2)).OverlayData == 7 && At(Next(hit, 6)).OverlayData == 8);
		Check("high X: the gap is no bridge any more", !(map.*kind.Damage)(&hit) && piece.IsoTileTypeIndex == kind.Set + M1 + 3);

		// An odd tile cell along X is not a place to hit.
		Clear();
		piece.IsoTileTypeIndex = kind.Set + M1 - 1;
		piece.SubTileIndex = 3;
		Check("high X: an odd tile cell", !(map.*kind.Damage)(&hit) && piece.IsoTileTypeIndex == kind.Set + M1 - 1);
		// From another cell of the piece the centre is walked to: below 4
		// toward the south (4), from 4 up toward the north (0).
		Clear();
		piece.IsoTileTypeIndex = kind.Set + M1 - 1;
		piece.SubTileIndex = 0;
		CellClass & south = At(Next(hit, 4));
		south.IsoTileTypeIndex = kind.Set + M1 - 1;
		south.SubTileIndex = 4;
		At(Next(Next(hit, 4), 2)).Flags = static_cast<unsigned>(CellFlag::BridgeOwner);
		(map.*kind.Damage)(&hit);
		Check("high X: the centre cell is found to the south", At(Next(Next(hit, 4), 2)).OverlayData == 4);
		Clear();
		piece.IsoTileTypeIndex = kind.Set + M1 - 1;
		piece.SubTileIndex = 6;
		CellClass & north = At(Next(hit, 0));
		north.IsoTileTypeIndex = kind.Set + M1 - 1;
		north.SubTileIndex = 4;
		At(Next(Next(hit, 0), 2)).Flags = static_cast<unsigned>(CellFlag::BridgeOwner);
		(map.*kind.Damage)(&hit);
		Check("high X: or to the north", At(Next(Next(hit, 0), 2)).OverlayData == 4);
		// A piece without a centre cell: the executable walks on for ever
		// (a hang); FIX HighBridgeWalkBound gives up on it.
		if constexpr (Fixes::Enabled) {
			Clear();
			piece.IsoTileTypeIndex = kind.Set + M1 - 1;
			piece.SubTileIndex = 0;
			Check("high X: no centre cell anywhere (fix)", !(map.*kind.Damage)(&hit));
		}

		// Along Y: the centre is tile cell 2; a tile cell above 4 is not
		// a place to hit. The neighbours south (4) and north (0) are
		// weakened - by the concrete bridge's functions in both kinds
		// (quirk), so a middle piece of the concrete set next door shows
		// the damage and one of the wood set does not. (With a rail
		// bridge in hand those functions compare with the rail set.)
		Clear();
		piece.IsoTileTypeIndex = kind.Set + M2 - 1;
		piece.SubTileIndex = 5;
		Check("high Y: a tile cell above 4", !(map.*kind.Damage)(&hit) && piece.IsoTileTypeIndex == kind.Set + M2 - 1);
		piece.SubTileIndex = 2;
		int const sideSet = kind.Rail ? RailSet : ConcreteSet;
		At(Next(hit, 4)).IsoTileTypeIndex = sideSet + M2 - 1 + 2; // damaged far: the near side's damage makes it both
		At(Next(hit, 0)).IsoTileTypeIndex = WoodSet + M2 - 1 + 1; // damaged near: the far side's would make it both
		Check("high Y: the first hit", !(map.*kind.Damage)(&hit) && piece.IsoTileTypeIndex == kind.Set + M2 + 2);
		Check("high Y: the concrete neighbour is weakened, the wooden one is not (quirk for wood)",
			At(Next(hit, 4)).IsoTileTypeIndex == sideSet + M2 + 2 && At(Next(hit, 0)).IsoTileTypeIndex == WoodSet + M2);
		At(Next(hit, 4)).IsoTileTypeIndex = 0xFFFF;
		At(Next(hit, 0)).IsoTileTypeIndex = 0xFFFF;
		map.CellStructs1.Clear();
		(map.*kind.Damage)(&hit);
		Check("high Y: the second hit: the gap, three cells across blown", piece.IsoTileTypeIndex == kind.Set + M2 + 3
			&& Blown(hit) && Blown(CellStruct{5, 6}) && Blown(CellStruct{7, 6}));

		// Under a bridge overlay the owner cell takes the hit by its
		// frame. Whole or damaged: both sides damaged, false.
		for (int frame : {0, 5, 9, 14}) {
			Clear();
			CellClass & owner = At(hit);
			owner.Flags = static_cast<unsigned>(CellFlag::BridgeOwner) | static_cast<unsigned>(CellFlag::BridgeHead);
			owner.OverlayTypeIndex = 0x18;
			owner.OverlayData = static_cast<unsigned char>(frame);
			bool const y = frame >= 9;
			CellClass & nearCell = At(Next(hit, y ? 4 : 2));
			CellClass & farCell = At(Next(hit, y ? 0 : 6));
			nearCell.Flags = static_cast<unsigned>(CellFlag::BridgeOwner);
			farCell.Flags = static_cast<unsigned>(CellFlag::BridgeOwner);
			nearCell.OverlayData = static_cast<unsigned char>(y ? 9 : 0);
			farCell.OverlayData = static_cast<unsigned char>(y ? 9 : 0);
			Check("overlay: whole or damaged answers false", !(map.*kind.Damage)(&hit));
			Check("overlay: damaged on both sides, the overlay stays", owner.OverlayData == (y ? 0xF : 6)
				&& owner.OverlayTypeIndex == 0x18);
			Check("overlay: the neighbours are weakened", nearCell.OverlayData == (y ? 0xE : 4)
				&& farCell.OverlayData == (y ? 0xD : 5));
		}
		// Damaged on both sides, or broken on one: the sides still
		// standing break their neighbours and the span comes down: true.
		struct Case
		{
			int Frame;
			bool BreaksNear;
			bool BreaksFar;
		};
		for (Case const & each : {Case{6, true, true}, Case{7, true, false}, Case{8, false, true}, Case{0xF, true, true},
				Case{0x10, false, true}, Case{0x11, true, false}}) {
			Clear();
			CellClass & owner = At(hit);
			owner.Flags = static_cast<unsigned>(CellFlag::BridgeOwner) | static_cast<unsigned>(CellFlag::BridgeHead);
			owner.OverlayTypeIndex = 0x18;
			owner.OverlayData = static_cast<unsigned char>(each.Frame);
			bool const answer = (map.*kind.Damage)(&hit);
			Check("overlay: the span comes down: true", answer && owner.OverlayData == 0 && owner.OverlayTypeIndex == -1
				&& (owner.Flags & static_cast<unsigned>(CellFlag::BridgeBody)) != 0);
		}
		// Which neighbours break is seen by their tiles: a whole middle
		// piece of this set becomes damaged on both sides when broken.
		for (Case const & each : {Case{6, true, true}, Case{7, true, false}, Case{8, false, true}, Case{0xF, true, true},
				Case{0x10, false, true}, Case{0x11, true, false}}) {
			Clear();
			CellClass & owner = At(hit);
			owner.Flags = static_cast<unsigned>(CellFlag::BridgeOwner) | static_cast<unsigned>(CellFlag::BridgeHead);
			owner.OverlayTypeIndex = 0x18;
			owner.OverlayData = static_cast<unsigned char>(each.Frame);
			bool const y = each.Frame >= 9;
			int const middle = y ? M2 : M1;
			CellClass & nearCell = At(Next(hit, y ? 4 : 2));
			CellClass & farCell = At(Next(hit, y ? 0 : 6));
			nearCell.IsoTileTypeIndex = kind.Set + middle - 1;
			farCell.IsoTileTypeIndex = kind.Set + middle - 1;
			// The two neighbours hold the same tile but do not touch
			// (the owner cell lies between), so each changes alone.
			(map.*kind.Damage)(&hit);
			Check("overlay: the near neighbour breaks only for a side still standing",
				(nearCell.IsoTileTypeIndex == kind.Set + middle + 2) == each.BreaksNear);
			Check("overlay: the far neighbour likewise", (farCell.IsoTileTypeIndex == kind.Set + middle + 2) == each.BreaksFar);
		}
		// A frame above 17 is none of the bridge's.
		Clear();
		At(hit).Flags = static_cast<unsigned>(CellFlag::BridgeOwner) | static_cast<unsigned>(CellFlag::BridgeHead);
		At(hit).OverlayData = 18;
		Check("overlay: a frame above 17", !(map.*kind.Damage)(&hit) && At(hit).OverlayData == 18);
		// A cell under the overlay that is not the owner: the owner cell
		// takes the hit.
		Clear();
		At(hit).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
		At(hit).BridgeOwnerCell = &world.At(8, 8);
		world.At(8, 8).OverlayData = 2;
		Check("overlay: the owner cell takes the hit", !(map.*kind.Damage)(&hit) && world.At(8, 8).OverlayData == 6);
		At(hit).BridgeOwnerCell = nullptr;
	}
	Clear();
	Library::Clear();
}

void TestDamageBridgeAt()
{
	MapClass & map = MapClass::Instance;
	CellStruct const hit{6, 6};
	CellClass & cell = At(hit);

	// No bridge: false; the blown-up list is emptied on the way in.
	Clear();
	map.CellStructs1.AddItem(CellStruct{1, 1});
	Check("at: no bridge", !map.DamageBridgeAt(&hit) && map.CellStructs1.Count == 0);

	// A middle piece of the concrete set goes to the concrete function, of
	// the wood set to the wood one (each leaves the other's tiles alone).
	Clear();
	cell.IsoTileTypeIndex = ConcreteSet + M1 - 1;
	cell.SubTileIndex = 4;
	map.DamageBridgeAt(&hit);
	Check("at: a concrete middle piece", cell.IsoTileTypeIndex == ConcreteSet + M1 + 2);
	Clear();
	cell.IsoTileTypeIndex = WoodSet + M1 - 1;
	cell.SubTileIndex = 4;
	map.DamageBridgeAt(&hit);
	Check("at: a wooden middle piece", cell.IsoTileTypeIndex == WoodSet + M1 + 2);

	// Under a bridge overlay the owner cell's overlay decides: 0x18 and
	// 0x19 are concrete, 0xED and 0xEE wood; any other overlay, with no
	// middle piece under it, is none.
	for (int overlay : {0x18, 0x19, 0xED, 0xEE, 0x30}) {
		Clear();
		cell.Flags = static_cast<unsigned>(CellFlag::BridgeOwner) | static_cast<unsigned>(CellFlag::BridgeHead);
		cell.OverlayTypeIndex = overlay;
		cell.OverlayData = 0;
		Check("at: the first hit on an overlay bridge answers false", !map.DamageBridgeAt(&hit));
		Check("at: the overlay's kind decides", (cell.OverlayData == 6) == (overlay != 0x30));
	}
	// A cell under the overlay asks its owner cell.
	Clear();
	cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	cell.BridgeOwnerCell = &world.At(8, 8);
	world.At(8, 8).OverlayTypeIndex = 0xED;
	world.At(8, 8).OverlayData = 9;
	map.DamageBridgeAt(&hit);
	Check("at: through the owner cell", world.At(8, 8).OverlayData == 0xF);
	cell.BridgeOwnerCell = nullptr;

	// A span that comes down answers true, and the list of blown-up cells
	// is empty again afterwards.
	Clear();
	cell.Flags = static_cast<unsigned>(CellFlag::BridgeOwner) | static_cast<unsigned>(CellFlag::BridgeHead);
	cell.OverlayTypeIndex = 0x18;
	cell.OverlayData = 6;
	Check("at: a span that comes down", map.DamageBridgeAt(&hit) && cell.OverlayTypeIndex == -1 && map.CellStructs1.Count == 0);

	// The low bridges go to their own functions: the same answer and the
	// same cell afterwards as calling them directly.
	for (int overlay : {0x4A, 0x63, 0xCD, 0xE6, 0x64, 0xE7}) {
		Clear();
		cell.OverlayTypeIndex = overlay;
		cell.OverlayData = 0;
		bool const answer = map.DamageBridgeAt(&hit);
		int const overlayAfter = cell.OverlayTypeIndex;
		int const frameAfter = cell.OverlayData;
		Clear();
		cell.OverlayTypeIndex = overlay;
		cell.OverlayData = 0;
		bool direct = false;
		if (overlay >= 0x4A && overlay <= 0x63) {
			direct = map.DamageWoodBridge(&hit);
		} else if (overlay >= 0xCD && overlay <= 0xE6) {
			direct = map.DamageConcreteBridge(&hit);
		}
		Check("at: a low bridge overlay goes to its own function", answer == direct && overlayAfter == cell.OverlayTypeIndex
			&& frameAfter == cell.OverlayData);
	}

	// Library Alpha 2 (TrainBridgeSet): a middle piece of the rail set,
	// and the rail overlays 0x3B and 0x3C, go to the concrete function
	// with a rail bridge in hand; none is in hand afterwards.
	Alpha2Rail::Choose(RailSet);
	Clear();
	cell.IsoTileTypeIndex = RailSet + M1 - 1;
	cell.SubTileIndex = 4;
	map.DamageBridgeAt(&hit);
	Check("at alpha2: a rail middle piece", cell.IsoTileTypeIndex == RailSet + M1 + 2);
	Check("at alpha2: no rail bridge in hand afterwards", Library::Alpha2::Work_Set(true, ConcreteSet) == ConcreteSet);
	for (int overlay : {0x3B, 0x3C}) {
		Clear();
		cell.Flags = static_cast<unsigned>(CellFlag::BridgeOwner) | static_cast<unsigned>(CellFlag::BridgeHead);
		cell.OverlayTypeIndex = overlay;
		cell.OverlayData = 0;
		Check("at alpha2: a rail overlay, the first hit", !map.DamageBridgeAt(&hit) && cell.OverlayData == 6);
		Check("at alpha2: the second brings the span down", map.DamageBridgeAt(&hit) && cell.OverlayTypeIndex == -1);
	}
	// gamemd's tests come first: a concrete or wood overlay over a rail
	// middle piece is that kind's (the rail tile is left alone).
	for (int overlay : {0x18, 0xED}) {
		Clear();
		cell.Flags = static_cast<unsigned>(CellFlag::BridgeOwner) | static_cast<unsigned>(CellFlag::BridgeHead);
		cell.OverlayTypeIndex = overlay;
		cell.OverlayData = 0;
		cell.IsoTileTypeIndex = RailSet + M1 - 1;
		cell.SubTileIndex = 4;
		map.DamageBridgeAt(&hit);
		Check("at alpha2: gamemd's kinds first", cell.OverlayData == 6 && cell.IsoTileTypeIndex == RailSet + M1 - 1);
	}
	// A rail bridge in hand outside (a hut's) is not one for gamemd's
	// kinds: a concrete middle piece takes the concrete set's damage.
	Clear();
	cell.IsoTileTypeIndex = ConcreteSet + M1 - 1;
	cell.SubTileIndex = 4;
	{
		Alpha2Rail::InHand const hand;
		map.DamageBridgeAt(&hit);
	}
	Check("at alpha2: gamemd's kinds without the rail bridge in hand", cell.IsoTileTypeIndex == ConcreteSet + M1 + 2);
	// Without the library the rail set and overlays are no bridge.
	Library::Clear();
	Clear();
	cell.IsoTileTypeIndex = RailSet + M1 - 1;
	cell.SubTileIndex = 4;
	Check("at: a rail middle piece without the library", !map.DamageBridgeAt(&hit) && cell.IsoTileTypeIndex == RailSet + M1 - 1);
	Clear();
	cell.Flags = static_cast<unsigned>(CellFlag::BridgeOwner) | static_cast<unsigned>(CellFlag::BridgeHead);
	cell.OverlayTypeIndex = 0x3B;
	cell.OverlayData = 0;
	Check("at: a rail overlay without the library", !map.DamageBridgeAt(&hit) && cell.OverlayData == 0);
	Clear();
}

void TestZones()
{
	MapClass & map = MapClass::Instance;

	// DynamicVectorClass<SubzoneConnectionStruct>::RemoveItem.
	{
		DynamicVectorClass<SubzoneConnectionStruct> list;
		for (unsigned number : {11u, 12u, 13u}) {
			SubzoneConnectionStruct item;
			item.unknown_dword_0 = number;
			item.unknown_byte_4 = static_cast<unsigned char>(number);
			list.AddItem(item);
		}
		Check("remove: the middle one", list.RemoveItem(1) && list.Count == 2 && list.Items[0].unknown_dword_0 == 11
			&& list.Items[1].unknown_dword_0 == 13 && list.Items[1].unknown_byte_4 == 13);
		Check("remove: outside the count", !list.RemoveItem(2) && list.Count == 2);
		Check("remove: the last", list.RemoveItem(1) && list.Count == 1);
	}

	// RebuildZoneConnections: a bridge along X from (5, 6). Tile 6 of the
	// set starts one at tile cell 4 and runs east (face 2); tile 7 ends
	// one at tile cell 4.
	Clear();
	world.At(5, 6).IsoTileTypeIndex = ConcreteSet + 6;
	world.At(5, 6).SubTileIndex = 4;
	world.At(6, 6).IsoTileTypeIndex = ConcreteSet + 8; // a bridge tile that ends nothing (tile cell 0)
	world.At(7, 6).IsoTileTypeIndex = ConcreteSet + 7;
	world.At(7, 6).SubTileIndex = 4;
	map.RebuildZoneConnections();
	Check("rebuild: one connection for the bridge", map.ZoneConnections.Count == 1);
	if (map.ZoneConnections.Count == 1) {
		ZoneConnectionClass const & c = map.ZoneConnections.Items[0];
		Check("rebuild: from the start cell to the end cell, in use, 0 in the last word", c.FromMapCoords.X == 5
			&& c.FromMapCoords.Y == 6 && c.ToMapCoords.X == 7 && c.ToMapCoords.Y == 6 && c.unknown_bool_08 && c.Cell == nullptr);
	}
	// A cell on the way that is neither a bridge tile nor under a bridge
	// overlay: the connection is out of use; under an overlay it stays in
	// use.
	world.At(6, 6).IsoTileTypeIndex = 0xFFFF;
	map.RebuildZoneConnections();
	Check("rebuild: a gap on the way: not in use", map.ZoneConnections.Count == 1 && !map.ZoneConnections.Items[0].unknown_bool_08);
	world.At(6, 6).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	map.RebuildZoneConnections();
	Check("rebuild: an overlay on the way: in use", map.ZoneConnections.Count == 1 && map.ZoneConnections.Items[0].unknown_bool_08);
	// Another tile cell of the start tile starts nothing; a bridge with
	// no end before the edge of the map gives none.
	world.At(5, 6).SubTileIndex = 3;
	map.RebuildZoneConnections();
	Check("rebuild: only the start tile's own cell starts a bridge", map.ZoneConnections.Count == 0);
	world.At(5, 6).SubTileIndex = 4;
	world.At(7, 6).SubTileIndex = 0;
	map.RebuildZoneConnections();
	Check("rebuild: no end before the edge", map.ZoneConnections.Count == 0);
	// The wood set the same; along Y: tile 11 starts at tile cell 2 and
	// runs south (face 4), tile 12 ends at tile cell 2.
	Clear();
	world.At(6, 5).IsoTileTypeIndex = WoodSet + 11;
	world.At(6, 5).SubTileIndex = 2;
	world.At(6, 6).IsoTileTypeIndex = WoodSet + 12;
	world.At(6, 6).SubTileIndex = 2;
	map.RebuildZoneConnections();
	Check("rebuild: a wooden bridge along Y", map.ZoneConnections.Count == 1 && map.ZoneConnections.Items[0].FromMapCoords.X == 6
		&& map.ZoneConnections.Items[0].FromMapCoords.Y == 5 && map.ZoneConnections.Items[0].ToMapCoords.X == 6
		&& map.ZoneConnections.Items[0].ToMapCoords.Y == 6);
	// Library Alpha 2: the rail set the same; without the library its
	// tiles are none (no tunnel either).
	Clear();
	world.At(5, 6).IsoTileTypeIndex = RailSet + 6;
	world.At(5, 6).SubTileIndex = 4;
	world.At(6, 6).IsoTileTypeIndex = RailSet + 8;
	world.At(7, 6).IsoTileTypeIndex = RailSet + 7;
	world.At(7, 6).SubTileIndex = 4;
	map.RebuildZoneConnections();
	Check("rebuild: rail tiles without the library", map.ZoneConnections.Count == 0);
	Alpha2Rail::Choose(RailSet);
	map.RebuildZoneConnections();
	Check("rebuild alpha2: a rail bridge", map.ZoneConnections.Count == 1 && map.ZoneConnections.Items[0].FromMapCoords.X == 5
		&& map.ZoneConnections.Items[0].ToMapCoords.X == 7 && map.ZoneConnections.Items[0].unknown_bool_08);
	// A rail tile on the way of a concrete bridge is a bridge tile too.
	world.At(5, 6).IsoTileTypeIndex = ConcreteSet + 6;
	map.RebuildZoneConnections();
	Check("rebuild alpha2: a rail tile ends a concrete bridge's walk", map.ZoneConnections.Count == 1
		&& map.ZoneConnections.Items[0].ToMapCoords.X == 7);
	Library::Clear();

	// UnlinkSubzonesAcross: tile 6's side cells are north (face 0) and
	// south (face 4) of each end. The subzone numbers are written by hand
	// here: the ends 10 and 11, the north sides 12 and 13, the south
	// sides 14 and 15, at levels 0 and 2 (level 1 keeps the world's).
	Clear();
	world.At(5, 6).IsoTileTypeIndex = ConcreteSet + 6;
	world.At(5, 6).SubTileIndex = 4;
	ZoneConnectionClass const link(CellStruct{5, 6}, CellStruct{7, 6}, true, nullptr);
	struct Number
	{
		int X;
		int Y;
		short Subzone;
	};
	Number const numbers[6] = {{5, 6, 10}, {7, 6, 11}, {5, 5, 12}, {7, 5, 13}, {5, 7, 14}, {7, 7, 15}};
	auto const setUp = [&] {
		for (int level : {0, 2}) {
			DynamicVectorClass<SubzoneTrackingStruct> & tracking = map.SubzoneTracking[level];
			tracking.SetCapacity(16, nullptr);
			tracking.Count = 16;
			for (Number const & n : numbers) {
				world.SubEntry(n.X, n.Y).word_0[level] = n.Subzone;
			}
			auto const neighbours = [&tracking](int subzone, std::initializer_list<unsigned> list) {
				tracking.Items[subzone].SubzoneConnections.Clear();
				for (unsigned other : list) {
					SubzoneConnectionStruct item;
					item.unknown_dword_0 = other;
					item.unknown_byte_4 = 1; // the flag is not compared
					tracking.Items[subzone].SubzoneConnections.AddItem(item);
				}
			};
			neighbours(10, {9, 11, 8});
			neighbours(11, {10});
			neighbours(12, {13, 10});
			neighbours(13, {12});
			neighbours(14, {15});
			neighbours(15, {7, 14});
		}
	};
	// Library Alpha 2: the same from a tile of the rail set; without the
	// library such a first cell is no bridge tile (only the ends part).
	auto const sidesParted = [&] {
		bool parted = true;
		for (int level : {0, 2}) {
			DynamicVectorClass<SubzoneConnectionStruct> const & north = map.SubzoneTracking[level].Items[12].SubzoneConnections;
			for (int i = 0; i < north.Count; ++i) {
				parted = parted && north.Items[i].unknown_dword_0 != 13;
			}
		}
		return parted;
	};
	setUp();
	world.At(5, 6).IsoTileTypeIndex = RailSet + 6;
	map.UnlinkSubzonesAcross(&link);
	Check("unlink: a rail tile without the library: the sides stay", !sidesParted());
	setUp();
	Alpha2Rail::Choose(RailSet);
	map.UnlinkSubzonesAcross(&link);
	Library::Clear();
	Check("unlink alpha2: a rail tile: the sides part", sidesParted());
	world.At(5, 6).IsoTileTypeIndex = ConcreteSet + 6;
	setUp();
	map.UnlinkSubzonesAcross(&link);
	for (int level : {0, 2}) {
		DynamicVectorClass<SubzoneTrackingStruct> const & tracking = map.SubzoneTracking[level];
		auto const has = [&tracking](int subzone, unsigned other) {
			DynamicVectorClass<SubzoneConnectionStruct> const & list = tracking.Items[subzone].SubzoneConnections;
			for (int i = 0; i < list.Count; ++i) {
				if (list.Items[i].unknown_dword_0 == other) {
					return true;
				}
			}
			return false;
		};
		auto const count = [&tracking](int subzone) { return tracking.Items[subzone].SubzoneConnections.Count; };
		Check("unlink: the two ends forget each other, and only each other", !has(10, 11) && !has(11, 10) && has(10, 9)
			&& has(10, 8) && count(10) == 2 && count(11) == 0);
		Check("unlink: the north sides too", !has(12, 13) && !has(13, 12) && has(12, 10) && count(12) == 1);
		Check("unlink: and the south sides", !has(14, 15) && !has(15, 14) && has(15, 7) && count(15) == 1);
	}
	// A connection whose first cell is no bridge tile parts the ends
	// (and the zero cell's subzone from itself).
	world.At(5, 6).IsoTileTypeIndex = 0xFFFF;
	{
		DynamicVectorClass<SubzoneTrackingStruct> & tracking = map.SubzoneTracking[0];
		SubzoneConnectionStruct item;
		item.unknown_dword_0 = 11;
		tracking.Items[10].SubzoneConnections.AddItem(item);
		item.unknown_dword_0 = 13;
		tracking.Items[12].SubzoneConnections.AddItem(item);
		int const before12 = tracking.Items[12].SubzoneConnections.Count;
		map.UnlinkSubzonesAcross(&link);
		bool has11 = false;
		for (int i = 0; i < tracking.Items[10].SubzoneConnections.Count; ++i) {
			has11 = has11 || tracking.Items[10].SubzoneConnections.Items[i].unknown_dword_0 == 11;
		}
		Check("unlink: no bridge tile: only the ends part", !has11 && tracking.Items[12].SubzoneConnections.Count == before12);
	}

	// DisconnectBridgeAt: a connection in use through the cell is taken
	// apart and flagged out of use.
	Clear();
	world.At(5, 6).IsoTileTypeIndex = ConcreteSet + 6;
	world.At(5, 6).SubTileIndex = 4;
	world.At(7, 6).IsoTileTypeIndex = ConcreteSet + 7;
	world.At(7, 6).SubTileIndex = 4;
	world.At(6, 6).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	CellStruct const on{6, 6};
	// None listed: the connections are rebuilt first.
	Check("disconnect: the connections are rebuilt when none is found", map.DisconnectBridgeAt(&on)
		&& map.ZoneConnections.Count == 1 && !map.ZoneConnections.Items[0].unknown_bool_08);
	Check("disconnect: one that is out of use already", !map.DisconnectBridgeAt(&on));
	CellStruct const away{12, 12};
	Check("disconnect: no bridge through the cell", !map.DisconnectBridgeAt(&away));
	Clear();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	static Things theThings;
	thingsPointer = &theThings;
	for (int i = 0; i < OverlayCount; ++i) {
		things.Overlays[i].ArrayIndex = i;
		things.Overlays[i].Land = LandType::Clear;
		things.OverlayItems[i] = &things.Overlays[i];
	}
	for (int i = 0; i < TileCount; ++i) {
		things.Tiles[i].ArrayIndex = i;
		things.TileItems[i] = &things.Tiles[i];
		things.Tiles[i].Image = things.Wide.AsImage();
	}
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, things.OverlayItems, OverlayCount);
	LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, things.TileItems, TileCount);
	world.Rules.C4Warhead = &things.C4;
	IsometricTileTypeClass::WoodBridgeSet = WoodSet;
	IsometricTileTypeClass::BridgeSet = ConcreteSet;
	IsometricTileTypeClass::BridgeMiddle1 = M1;
	IsometricTileTypeClass::BridgeMiddle2 = M2;
	IsometricTileTypeClass::BridgeBottomRight1 = 13;
	IsometricTileTypeClass::BridgeBottomRight2 = 14;
	IsometricTileTypeClass::BridgeTopLeft1 = 15;
	IsometricTileTypeClass::BridgeTopLeft2 = 16;
	IsometricTileTypeClass::BridgeBottomLeft1 = 17;
	IsometricTileTypeClass::BridgeBottomLeft2 = 18;
	IsometricTileTypeClass::BridgeTopRight1 = 19;
	IsometricTileTypeClass::BridgeTopRight2 = 20;

	TestEnds();
	TestSpan();
	TestNear();
	TestDamageHigh();
	TestDamageBridgeAt();
	TestZones();

	IsometricTileTypeClass::WoodBridgeSet = -1;
	IsometricTileTypeClass::BridgeSet = -1;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
