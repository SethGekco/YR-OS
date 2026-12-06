#include "mapseed/rmgcells.h"

#include "astar/astarclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/mapseedrandom.h"
#include "object/objectclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"

#include <cstdlib>
#include <new>

// The random-map generator's connections between regions (wave 20a): the
// regions' neighbour lists, the tests of a rectangle of cells, and the
// mask of where a region lies around a cell. Ghidra FUN_ functions of the
// generator's code, named by behavior.

namespace {

int RecordIndex(CellStruct const & cell)
{
	return cell.Y * AStarClass::MapCellDimension + cell.X; // 0x89C2DC
}

CellStruct At(int x, int y)
{
	return CellStruct{static_cast<short>(x), static_cast<short>(y)};
}

// The four corners of `rect` (X and Y taken as shorts) inside the
// generator's map: top left, top right, bottom left, bottom right.
bool CornersInside(RectangleStruct const * rect)
{
	short const left = static_cast<short>(rect->X);
	short const top = static_cast<short>(rect->Y);
	short const right = static_cast<short>(rect->X - 1 + rect->Width);
	short const bottom = static_cast<short>(rect->Height - 1 + rect->Y);
	return RMG::IsInsideMap(At(left, top)) && RMG::IsInsideMap(At(right, top)) && RMG::IsInsideMap(At(left, bottom))
		&& RMG::IsInsideMap(At(right, bottom));
}

} // namespace

// gamemd 0x58F0C0 MapRegionClass::FindNeighbours() (?)
void MapRegionClass::FindNeighbours()
{
	// operator new (0x18): VectorClass(0, null) with DynamicVectorClass's
	// table, growth 10.
	Neighbours = new DynamicVectorClass<int>(); // +0x04
	int const numbers = NextIndex; // 0xABED14
	bool * const beside = new bool[static_cast<std::size_t>(numbers > 0 ? numbers : 0)]();
	DynamicVectorClass<CellStruct> * const border = BorderCells(); // 0x58D410
	for (int i = 0; i < border->Count; ++i) {
		for (int facing = 0; facing < 8; ++facing) {
			CellStruct const near = border->Items[i] + Unsorted::AdjacentCell[facing & 7]; // 0x89F688
			if (!RMG::IsInsideMap(near) || RMG::Cells == nullptr) { // in line
				continue;
			}
			int const owner = RMG::Cells[RecordIndex(near)].MapRegionIndex; // 0xABED10; +0x38
			if (owner >= 0) {
				beside[owner] = true;
			}
		}
	}
	for (int number = 0; number < NextIndex; ++number) {
		if (beside[number] && number != ArrayIndex) { // +0x08
			Neighbours->AddItem(number); // in line
		}
	}
	NumValidCells = 0; // +0x0C
	int const records = AStarClass::MapCellDimension * AStarClass::MapCellDimension;
	for (int i = 0; i < records; ++i) {
		RMGCellDataStruct const & record = RMG::Cells[i];
		if (record.MapRegionIndex == ArrayIndex && (record.Coords.X != 0 || record.Coords.Y != 0)) {
			++NumValidCells;
		}
	}
	delete border; // slot 0, flag 1
	delete[] beside; // 0x7C8B3D
}

// gamemd 0x5A1E50 RMG::RectHasRegionCells(RectangleStruct const *, int, int, int) (?)
bool RMG::RectHasRegionCells(RectangleStruct const * rect, int region, int unused, int count)
{
	(void)unused; // a stack argument the function does not read
	int found = 0;
	for (int dy = 0; dy < rect->Height; ++dy) { // +0x0C
		short const y = static_cast<short>(rect->Y + dy); // +0x04 as a short
		for (int dx = 0; dx < rect->Width; ++dx) { // +0x08
			short const x = static_cast<short>(dx + rect->X);
			CellStruct const cell = At(x, y);
			if (!IsInsideMap(cell)) { // in line
				continue;
			}
			int const owner = Cells == nullptr ? -1 : Cells[RecordIndex(cell)].MapRegionIndex; // in line
			if (owner == region) {
				++found;
				if (count <= found) {
					return true;
				}
			}
		}
	}
	return false;
}

// gamemd 0x5A7440 RMG::IsFlatRect(RectangleStruct const *, bool) (?)
bool RMG::IsFlatRect(RectangleStruct const * rect, bool paved)
{
	if (!CornersInside(rect)) { // in line
		return false;
	}
	MapClass & map = MapClass::Instance; // 0x87F7E8
	int const level = map.GetCellAt(At(rect->X, rect->Y))->Level; // 0x5657A0; +0x11B
	for (int y = rect->Y; y < rect->Y + rect->Height; ++y) {
		for (int x = rect->X; x < rect->Width + rect->X; ++x) {
			CellClass const * const cell = map.GetCellAt(At(x, y));
			if (cell->Level != level) {
				return false;
			}
			if (cell->Tile_Is_PavedRoad() || cell->Tile_Is_PavedRoadEnd()) { // 0x4866D0, 0x4866F0
				if (!paved) {
					return false;
				}
			} else if (!cell->Tile_Is_Blank() && !cell->Tile_Is_MiscPave() && !cell->Tile_Is_Pave()) { // 0x486380, 0x486650, 0x486670
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x5902C0 RMG::CanBuildOn(RectangleStruct const *) (?)
bool RMG::CanBuildOn(RectangleStruct const * rect)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	int const level = map.GetCellAt(At(rect->X, rect->Y))->Level; // read before the tests
	if (!CornersInside(rect)) { // in line
		return false;
	}
	// One row and one column more than the rectangle (y up to Y + Height,
	// x up to X + Width, both included), as in the original.
	for (int y = rect->Y; y < rect->Y + 1 + rect->Height; ++y) {
		for (int x = rect->X; x < rect->Width + 1 + rect->X; ++x) {
			CellClass const * const cell = map.GetCellAt(At(x, y));
			if (cell->OverlayTypeIndex != -1 || cell->Level != level) { // +0x44, +0x11B
				return false;
			}
			if (!cell->Tile_Is_Blank() && !cell->Tile_Is_Wet()) { // 0x486380, 0x4865D0
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x5904B0 RMG::PlaceRepairHut(RectangleStruct const *) (?)
bool RMG::PlaceRepairHut(RectangleStruct const * rect)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	for (int y = rect->Y; y < rect->Height + 1 + rect->Y; ++y) {
		for (int x = rect->X; x < rect->Width + 1 + rect->X; ++x) {
			CellClass * const cell = map.GetCellAt(At(x, y));
			if (cell->OverlayTypeIndex != -1 || !cell->Tile_Is_Blank() || cell->FirstObject != nullptr) { // +0x44; +0xE4
				continue;
			}
			// The first free blank cell takes a "CABHUT" of "Neutral".
			HouseClass * const house = HouseClass::FindByCountryIndex(HouseTypeClass::FindIndexOfName("Neutral")); // 0x5117D0, 0x502D30
			int const type = BuildingTypeClass::FindIndex("CABHUT"); // 0x45E7B0
			BuildingClass * const hut = new BuildingClass(BuildingTypeClass::ArrayItems[type], house); // 0x720; 0x43B740
			CoordStruct const coords{cell->MapCoords.X * 256 + 128, cell->MapCoords.Y * 256 + 128, 0}; // +0x24, +0x26
			hut->Unlimbo(coords, static_cast<DirType>(0)); // slot 0xD8
			return true;
		}
	}
	return false;
}

// gamemd 0x590FD0 MapRegionClass::RampMask(CellStruct const *, bool *, int, float) const (?)
unsigned MapRegionClass::RampMask(CellStruct const * cell, bool * ok, int unused, float fraction) const
{
	// The cells of this region a 5 x 5 square needs: 5 + 10 * (1 - fraction).
	int const count = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Subtract(15.0, 5.0),
		FPU::Chop_Subtract(1.0, static_cast<double>(fraction))), 5.0)); // 0x7ED6E0, 0x7ED6D8, 0x7E2AC8
	int const left = static_cast<short>(cell->X - 2);
	int const top = static_cast<short>(cell->Y - 2);
	RectangleStruct square{left, top, 5, 5};
	if (!RMG::RectHasRegionCells(&square, ArrayIndex, unused, count)) { // 0x5A1E50
		*ok = false;
		return 0;
	}
	// The eight squares around it, each a neighbour's bit (0x82AF18).
	static unsigned const Bits[9] = {0x40, 0x80, 0x01, 0x20, 0x00, 0x02, 0x10, 0x08, 0x04};
	unsigned mask = 0;
	for (int row = 0; row < 3; ++row) {
		for (int column = 0; column < 3; ++column) {
			if (row == 1 && column == 1) {
				continue;
			}
			RectangleStruct around{left - 5 + column * 5, top + row * 5 - 5, 5, 5};
			if (RMG::RectHasRegionCells(&around, ArrayIndex, unused, count)) {
				mask |= Bits[row * 3 + column];
			}
		}
	}
	return mask;
}

namespace {

// Walks `strip` (three cells across) a step at a time by (dx, dy) until
// it can be paved (RMG::CanPaveRect, no roads); false as soon as one of
// its two outer cells (the strip's first cell and the one two along it)
// leaves the usable area or is a cliff.
bool WalkStrip(RectangleStruct & strip, int dx, int dy)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	while (!RMG::CanPaveRect(&strip, false, false)) { // 0x5A7250
		strip.X += dx;
		strip.Y += dy;
		CellStruct const one = At(strip.X, strip.Y);
		CellStruct const two = dy != 0 ? At(strip.X + 2, strip.Y) : At(strip.X, strip.Y + 2);
		CellClass const * const first = map.GetCellAt(one); // 0x5657A0
		CellClass const * const second = map.GetCellAt(two);
		if (!map.IsWithinUsableArea(one, true) || !map.IsWithinUsableArea(two, true) // 0x578460
			|| first->Tile_Is_Cliff() || second->Tile_Is_Cliff()) { // 0x4863D0
			return false;
		}
	}
	return true;
}

bool CanPave(int x, int y, int width, int height)
{
	RectangleStruct const rect{x, y, width, height};
	return RMG::CanPaveRect(&rect, false, false); // 0x5A7250
}

int RecordRegion(RectangleStruct const & strip)
{
	return RMG::Cells[static_cast<short>(strip.Y) * AStarClass::MapCellDimension + static_cast<short>(strip.X)].MapRegionIndex; // +0x38
}

bool Joins(int one, int two, int first, int second)
{
	return (one == first && two == second) || (one == second && two == first);
}

// The tile laid at a bridge's end: the long road piece `roadPiece` of
// IsometricTileTypeClass::PavedRoads at `road` when the 6 x 6 (or 7 x 6)
// square `flat` is flat and a draw of 0 .. 1 gives 1; else the road end
// `endPiece` of PavedRoadEnds at `end`.
void BridgeEnd(RectangleStruct const & flat, int roadPiece, CellStruct const & road, int endPiece, CellStruct const & end)
{
	if (RMG::IsFlatRect(&flat, false) && MapSeed_RandomRanged(0, 1) != 0) { // 0x5A7440; in line
		RMG::PlaceTile(IsometricTileTypeClass::PavedRoads + roadPiece, road, -1, -1); // 0xABBEC8; 0x5A6C10
	} else {
		RMG::PlaceTile(IsometricTileTypeClass::PavedRoadEnds + endPiece, end, -1, -1); // 0xABBEC4
	}
}

// A repair hut in `first` or, failing that, in `second`.
void BridgeHut(RectangleStruct const & first, RectangleStruct const & second)
{
	if (!RMG::PlaceRepairHut(&first)) { // 0x5904B0
		RMG::PlaceRepairHut(&second);
	}
}

} // namespace

// gamemd 0x58F2C0 MapRegionClass::Bridge(MapRegionClass *, MapRegionClass *) (?)
bool MapRegionClass::Bridge(MapRegionClass * first, MapRegionClass * second)
{
	int const one = first->ArrayIndex; // +0x08
	int const two = second->ArrayIndex;
	MapClass & map = MapClass::Instance; // 0x87F7E8
	bool built = false;
	int attempts = 0;
	for (;;) {
		if (built) {
			return built;
		}
		// A random cell of this region (a record other than (0, 0)).
		int const records = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
		int index;
		do {
			index = MapSeed_RandomRanged(0, records - 1); // in line, the same draw
		} while (RMG::Cells[index].MapRegionIndex != ArrayIndex || RMG::Cells[index].Coords == CellStruct{0, 0}); // 0x50E470
		CellStruct const start = RMG::Cells[index].Coords;
		// North and south: rows three cells wide walked out of the water,
		// then a 3 x 3 square beyond each end that can be paved.
		RectangleStruct north{start.X - 1, start.Y, 3, 1};
		RectangleStruct south{start.X - 1, start.Y, 3, 1};
		RectangleStruct west{start.X, start.Y - 1, 1, 3};
		RectangleStruct east{start.X, start.Y - 1, 1, 3};
		bool across = WalkStrip(north, 0, -1) && CanPave(north.X, north.Y - 3, 3, 3) && WalkStrip(south, 0, 1)
			&& CanPave(south.X, south.Y + 1, 3, 3);
		bool along = WalkStrip(west, -1, 0) && CanPave(west.X - 3, west.Y, 3, 3) && WalkStrip(east, 1, 0)
			&& CanPave(east.X + 1, east.Y, 3, 3);
		int acrossLength = 999;
		int alongLength = 999;
		int northRegion = -1;
		int southRegion = -1;
		int eastRegion = -1;
		int westRegion = -1;
		if (across) {
			acrossLength = std::abs(south.Y - north.Y);
			if (RMG::Cells != nullptr) { // 0xABED10
				northRegion = RecordRegion(north);
				southRegion = RecordRegion(south);
			}
		}
		if (along) {
			alongLength = std::abs(east.X - west.X);
			if (RMG::Cells != nullptr) {
				eastRegion = RecordRegion(east);
				westRegion = RecordRegion(west);
			}
		}
		// The ends must reach the two regions; with both ways open, the
		// shorter (across on a tie) is kept.
		if (across && !Joins(northRegion, southRegion, one, two)) {
			across = false;
		}
		if (along) {
			if (!Joins(eastRegion, westRegion, one, two)) {
				along = false;
			} else if (across) {
				if (acrossLength < alongLength) {
					along = false;
				} else {
					across = false;
				}
			}
		}
		RectangleStruct rect{0, 0, 0, 0};
		int const limit = attempts / 25 + 8;
		bool chosen = false;
		if (along && alongLength < limit) {
			rect = RectangleStruct{west.X, west.Y, (east.X - west.X) + 1, 3};
			chosen = true;
		} else if (across && acrossLength < limit) {
			rect = RectangleStruct{north.X, north.Y, 3, (south.Y - north.Y) + 1};
			chosen = true;
		}
		if (chosen && rect.Width > 0 && rect.Height > 0) {
			if (along) {
				if (RMG::CanBuildOn(&rect)) { // 0x5902C0
					// The bridge overlays east-west: 0x5E at the west end,
					// 0x5C at the east end, 0x4A + column % 4 between; the
					// overlay data is the row.
					for (int y = rect.Y; y < rect.Y + rect.Height; ++y) {
						for (int x = rect.X; x < rect.Width + rect.X; ++x) {
							CellClass * const cell = map.GetCellAt(At(x, y));
							if (x == rect.X) {
								cell->OverlayTypeIndex = 0x5E; // +0x44
							} else if (x == rect.Width + rect.X - 1) {
								cell->OverlayTypeIndex = 0x5C;
							} else {
								cell->OverlayTypeIndex = x % 4 + 0x4A; // a signed remainder
							}
							map.GetCellAt(At(x, y))->OverlayData = static_cast<unsigned char>(y - rect.Y); // +0x11E
						}
					}
					BridgeEnd(RectangleStruct{rect.Width + rect.X, rect.Y - 2, 6, 6}, 10, At(rect.Width + rect.X, rect.Y), 0,
						At(rect.Width + rect.X, rect.Y));
					BridgeEnd(RectangleStruct{rect.X - 6, rect.Y - 2, 6, 6}, 9, At(rect.X - 4, rect.Y), 2, At(rect.X - 1, rect.Y));
					BridgeHut(RectangleStruct{rect.X, rect.Y - 1, 2, 5}, RectangleStruct{rect.X - 1, rect.Y - 2, 3, 7});
					BridgeHut(RectangleStruct{rect.Width + rect.X - 2, rect.Y - 1, 2, 5},
						RectangleStruct{rect.Width + rect.X - 2, rect.Y - 2, 3, 7});
					built = true;
				}
			} else if (across && RMG::CanBuildOn(&rect)) {
				// North-south: 0x60 at the north end, 0x62 at the south end,
				// 0x53 + row % 4 between; the overlay data is the column.
				for (int y = rect.Y; y < rect.Height + rect.Y; ++y) {
					for (int x = rect.X; x < rect.Width + rect.X; ++x) {
						CellClass * const cell = map.GetCellAt(At(x, y));
						if (y == rect.Y) {
							cell->OverlayTypeIndex = 0x60;
						} else if (y == rect.Height - 1 + rect.Y) {
							cell->OverlayTypeIndex = 0x62;
						} else {
							cell->OverlayTypeIndex = y % 4 + 0x53;
						}
						map.GetCellAt(At(x, y))->OverlayData = static_cast<unsigned char>(x - rect.X);
					}
				}
				BridgeEnd(RectangleStruct{rect.X - 2, rect.Y - 6, 7, 6}, 13, At(rect.X, rect.Y - 4), 1, At(rect.X, rect.Y - 1));
				BridgeEnd(RectangleStruct{rect.X - 2, rect.Height + rect.Y, 7, 6}, 12, At(rect.X, rect.Height + rect.Y), 3,
					At(rect.X, rect.Height + rect.Y));
				BridgeHut(RectangleStruct{rect.X - 1, rect.Y, 5, 2}, RectangleStruct{rect.X - 2, rect.Y - 1, 7, 3});
				BridgeHut(RectangleStruct{rect.X - 1, rect.Height + rect.Y - 2, 5, 2},
					RectangleStruct{rect.X - 2, rect.Height + rect.Y - 2, 7, 3});
				built = true;
			}
		}
		if (++attempts >= 200) {
			return built;
		}
	}
}

// gamemd 0x5905D0 MapRegionClass::Connect() (?)
void MapRegionClass::Connect()
{
	if (Wet) { // +0x14
		// Water: a bridge between each pair of its neighbours (each with
		// more than one neighbour or more than 50 cells), both dry and at
		// this region's level. A number with no region is a null read in
		// the original (FIX RMGConnectNoRegion skips it).
		for (int i = 0; i < Neighbours->Count - 1; ++i) { // +0x04
			MapRegionClass * const near = RMG::FindRegion(Neighbours->Items[i]); // in line, as 0x5943E0
			if constexpr (Fixes::Enabled) {
				// FIX RMGConnectNoRegion: a neighbour number no region has is
				// passed over (the executable reads its fields through null).
				if (near == nullptr) {
					continue;
				}
			}
			if (near->Neighbours->Count <= 1 && near->NumValidCells <= 50) {
				continue;
			}
			for (int j = i + 1; j < Neighbours->Count; ++j) {
				MapRegionClass * const far = RMG::FindRegion(Neighbours->Items[j]);
				if constexpr (Fixes::Enabled) {
					// FIX RMGConnectNoRegion
					if (far == nullptr) {
						continue;
					}
				}
				if ((far->Neighbours->Count > 1 || far->NumValidCells > 50) && !far->Wet && far->Level == near->Level
					&& near->Level == Level) {
					Bridge(near, far); // 0x58F2C0
				}
			}
		}
		return;
	}
	// Land: ramps to each neighbour of a higher number and another level,
	// 1 of them, or 2 .. 3 when a draw of 0 .. 100 falls below the seed's
	// Accessibility; at most 100 tries from the higher region's border.
	for (int k = 0; k < Neighbours->Count; ++k) {
		MapRegionClass * const near = RMG::FindRegion(Neighbours->Items[k]); // in line
		if constexpr (Fixes::Enabled) {
			// FIX RMGConnectNoRegion
			if (near == nullptr) {
				continue;
			}
		}
		if (near->ArrayIndex <= ArrayIndex || near->Level == Level) {
			continue;
		}
		int placed = 0;
		int const chance = MapSeed_DrawScaled(2.3515895014516053e-08, 0.0, 100); // 101 / (2^32 - 1), 0x7ED8B8
		int extra = 0;
		if (chance < MapSeedClass::Instance.Accessibility) { // 0xABE044
			extra = MapSeed_DrawScaled(4.656612874161595e-10, 1.0, 2); // 0x7ED8B0, 0x7E1718
		}
		int const wanted = extra + 1;
		int const high = near->Level > Level ? near->ArrayIndex : ArrayIndex;
		int const low = near->Level > Level ? ArrayIndex : near->ArrayIndex;
		MapRegionClass * const upper = RMG::FindRegion(high); // in line
		DynamicVectorClass<CellStruct> * const border = upper->BorderCells(); // 0x58D410
		int tries = 0;
		do {
			if (tries >= 100) {
				break;
			}
			int const pick = MapSeed_RandomRanged(0, border->Count - 1); // in line, the same draw
			CellStruct const cell = border->Items[pick];
			if (MapClass::Instance.IsWithinUsableArea(cell, true)) { // 0x578460
				float const fraction = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(tries), static_cast<double>(0.01f))); // 0x7EAAE0
				if (upper->PlaceRamp(&cell, low, fraction)) { // 0x590970
					++placed;
				}
			}
			++tries;
		} while (placed < wanted);
		if (placed == 0) {
			unknown_bool_1B = false; // +0x1B
		}
		delete border; // slot 0, flag 1
	}
}

// gamemd 0x58EF10 RMG::ConnectRegions() (?)
bool RMG::ConnectRegions()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	bool ok = true;
	DisplayClass::Instance.SetActiveFoundation(nullptr); // 0x4A8BF0 (this 0x87F7E8)
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr && ok; cell = map.CellIteratorNext()) { // 0x578290
		ok = RaiseCliffGap(cell, -1); // 0x579010
	}
	MapRegionClass::DeleteAll(); // in line, as 0x58CE90
	// The regions again: one grown from each cell left without a region
	// (a record other than (0, 0)), none of them marked done.
	int const records = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	for (int i = 0; i < records; ++i) {
		if (Cells[i].MapRegionIndex != -1 || Cells[i].Coords == CellStruct{0, 0}) { // 0x5AC370
			continue;
		}
		MapRegionClass * const region = GrowRegion(map.GetCellAt(Cells[i].Coords)); // 0x5657A0, 0x58C800
		if (region != nullptr) {
			region->unknown_bool_1A = false; // +0x1A
		}
	}
	if (ok) {
		for (int i = 0; i < MapRegionClass::Array.Count; ++i) { // 0xABDFA0
			MapRegionClass::Array.Items[i]->FindNeighbours(); // 0x58F0C0
		}
		for (int i = 0; i < MapRegionClass::Array.Count; ++i) {
			MapRegionClass::Array.Items[i]->Connect(); // 0x5905D0
		}
		for (int i = 0; i < MapRegionClass::Array.Count; ++i) {
			delete MapRegionClass::Array.Items[i]->Neighbours; // slot 0, flag 1
			MapRegionClass::Array.Items[i]->Neighbours = nullptr;
		}
	}
	return true;
}
