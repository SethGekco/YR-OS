// MapClass: looking for a free place near a position.

#include "map/mapclass.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "cell/cellclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"

namespace {

// The zero cell at 0xABD480 (static initializer 0x5618B0): "no place" as a
// result and "no preference" as the cell to stay close to.
const CellStruct NoCell{InitialValues::g_abd480, InitialValues::g_abd482};

} // namespace

// gamemd 0x586E50 MapClass::ClampToUsableArea(CellStruct *, CellStruct const *) const (?)
CellStruct * MapClass::ClampToUsableArea(CellStruct * result, CellStruct const * cell) const
{
	int x = cell->X;
	int y = cell->Y;
	int const width = MapRect.Width;   // +0xF4
	int const left = VisibleRect.X;    // +0xFC

	// Past the right edge, or past the left one: slide along the row of
	// the screen (X and Y in opposite directions) by half the overshoot,
	// rounded toward zero.
	if (x - y >= (VisibleRect.Width + left) * 2 - width) { // +0x104
		int const half = ((1 - left - VisibleRect.Width) * 2 - y + width + x) / 2;
		x -= half;
		y += half;
	} else if (y - x >= width - left * 2) {
		int const half = (left * 2 + 2 - width - x + y) / 2;
		y -= half;
		x += half;
	}

	// The cell there, on the global map (GetCellAt in line; the two
	// coordinates are cut to 16 bits).
	CellStruct at{static_cast<short>(x), static_cast<short>(y)};
	CellClass const * const found = Instance.GetCellAt(at);
	int level = found->Level; // +0x11B
	if (found->SlopeIndex != 0 && y + x < width + 4 + VisibleRect.Y * 2 + level) { // +0x11C; +0x100
		++level;
	}

	// Above the top edge: down the screen (X and Y both up) until the
	// usable area is reached; below the bottom edge: up the screen. A
	// position between the two is answered as it is. Neither walk has an
	// end other than IsWithinUsableArea (with the level check).
	if (width + VisibleRect.Y * 2 + level >= y + x) {
		do {
			++x;
			++y;
			at = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		} while (!IsWithinUsableArea(at, true));
	} else if (width + 2 + (VisibleRect.Height + VisibleRect.Y) * 2 + level < y + x) { // +0x108
		do {
			--x;
			--y;
			at = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		} while (!IsWithinUsableArea(at, true));
	}
	*result = CellStruct{static_cast<short>(x), static_cast<short>(y)};
	return result;
}

// gamemd 0x56DC20 MapClass::NearByLocation(CellStruct&, const CellStruct&, SpeedType, int, MovementZone, bool, int, int, bool, bool, bool, bool, const CellStruct&, bool, bool)
CellStruct * MapClass::NearByLocation(CellStruct & result, CellStruct const & position, int speedType, int zone,
	MovementZone movementZone, bool alt, int spaceSizeX, int spaceSizeY, bool disallowOverlay, bool sameLevel,
	bool requireBurrowable, bool allowBridge, CellStruct const & closeTo, bool southEastOnly, bool buildable) const
{
	int const centerX = position.X;
	int const centerY = position.Y;
	CellStruct found[24]; // at most 24 candidates are collected
	int count = 0;
	bool settled = false;

	if (zone == 0xFFFF) {
		zone = -1;
	}

	// The level candidates are compared with: the start cell's, four more
	// when it is asked for on a bridge (`alt`) and has the bridge-head
	// flag 0x100. (The cells are the global map's throughout.)
	int baseLevel = Instance.GetCellAt(position)->Level; // +0x11B
	if (alt && (Instance.GetCellAt(position)->Flags & 0x100) != 0) { // +0x140
		baseLevel += 4;
	}

	// One candidate: usable map, room for the block, and the options.
	// Every hit is listed; a hit ends the search after its ring when it is
	// asked for on a bridge or is not hidden behind higher ground (the
	// cell drawn over it is itself).
	auto const consider = [&](int x, int y) {
		CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
		CellClass * const cell = Instance.GetCellAt(at);
		RectangleStruct const block{at.X, at.Y, spaceSizeX, spaceSizeY};
		if (!IsWithinUsableArea(cell, true)) {
			return;
		}
		if (!IsBlockClearToMove(&at, spaceSizeX, spaceSizeY, speedType, zone, movementZone, -1, alt, disallowOverlay)) {
			return;
		}
		if (sameLevel) {
			int difference = baseLevel - static_cast<int>(cell->Flags >> 8 & 1) * 4 - cell->Level;
			if (difference < 0) {
				difference = -difference;
			}
			if (difference >= 2) {
				return;
			}
		}
		if (requireBurrowable && !cell->CanBurrowHere()) {
			return;
		}
		if (!allowBridge && (cell->Flags & 0x100) != 0) {
			return;
		}
		if (buildable && !IsAreaFree(&block, -1)) {
			return;
		}
		found[count++] = at;
		if (!alt) {
			// The view is only the object of a function that reads nothing
			// of it (ECX = [0x887324]): the executable hands it on
			// unchecked, so without a view the candidate is tested all the
			// same (the call through the null view reads no member here
			// either).
			CoordStruct const centre{at.X * 0x100 + 0x80, at.Y * 0x100 + 0x80, 0};
			CellStruct covering;
			TacticalClass::Instance->GetCoveringCell(&covering, &centre); // 0x6D6410
			if (at.X != covering.X || at.Y != covering.Y) {
				return;
			}
		}
		settled = true;
	};

	// Rings of growing radius around the start, up to the map's width
	// plus height and at most 32: the top and bottom rows from west to
	// east, a cell of the top row before the one below it; then the west
	// and east columns between them. With `southEastOnly` (?) the top row
	// and the west column are left out, and so is the bottom row's first
	// cell.
	int rings = MapRect.Width + MapRect.Height; // +0xF4, +0xF8
	if (rings > 0x20) {
		rings = 0x20;
	}
	for (int radius = 0; radius < rings; ++radius) {
		bool full = false;
		for (int i = -radius; i <= radius && !full; ++i) {
			if (!southEastOnly) {
				consider(centerX + i, centerY - radius);
			}
			if (count == 24) {
				full = true;
				break;
			}
			if (!southEastOnly || i > -radius) {
				consider(centerX + i, centerY + radius);
			}
			if (count == 24) {
				full = true;
			}
		}
		if (full || count == 24) {
			break;
		}
		for (int j = 1 - radius; j <= radius - 1 && !full; ++j) {
			if (!southEastOnly) {
				consider(centerX - radius, centerY + j);
			}
			if (count == 24) {
				full = true;
				break;
			}
			consider(centerX + radius, centerY + j);
			if (count == 24) {
				full = true;
			}
		}
		if (full || count == 24 || settled) {
			break;
		}
	}

	if (count <= 0) {
		result = NoCell;
		return &result;
	}

	// The candidates in sight (not hidden behind higher ground) are
	// preferred over the hidden ones.
	CellStruct inSight[24];
	CellStruct hidden[24];
	int inSightCount = 0;
	int hiddenCount = 0;
	for (int i = 0; i < count; ++i) {
		// The view handed on unchecked, as above.
		CellStruct covering;
		CoordStruct const centre{found[i].X * 0x100 + 0x80, found[i].Y * 0x100 + 0x80, 0};
		TacticalClass::Instance->GetCoveringCell(&covering, &centre); // 0x6D6410
		if (covering.X == found[i].X && covering.Y == found[i].Y) {
			inSight[inSightCount++] = found[i];
		} else {
			hidden[hiddenCount++] = found[i];
		}
	}

	if (closeTo.X == NoCell.X && closeTo.Y == NoCell.Y) {
		// No preference: one by the frame number (a signed remainder).
		if (inSightCount != 0) {
			result = inSight[Unsorted::CurrentFrame % inSightCount]; // 0xA8ED84
		} else {
			result = hidden[Unsorted::CurrentFrame % hiddenCount];
		}
		return &result;
	}

	// The one nearest `closeTo` (the game's square root of the squared
	// cell distance; the first of equals), which must be nearer than
	// 100,000 cells.
	CellStruct const * const list = inSightCount != 0 ? inSight : hidden;
	int const listCount = inSightCount != 0 ? inSightCount : hiddenCount;
	double best = 100000.0;
	CellStruct nearest = NoCell;
	for (int i = 0; i < listCount; ++i) {
		int const dx = list[i].X - closeTo.X;
		int const dy = list[i].Y - closeTo.Y;
		double const distance = Math::sqrt(static_cast<double>(dy * dy + dx * dx));
		if (distance < best) {
			best = distance;
			nearest = list[i];
		}
	}
	result = nearest;
	return &result;
}

// gamemd 0x56BEC0 MapClass::PlacePowerupCrate(CellStruct, Powerup)
bool MapClass::PlacePowerupCrate(CellStruct cell, int powerup)
{
	// A free place near the cell: afloat (speed type 5) when the cell is
	// water, on foot (1) otherwise. (The cells and the search are the
	// global map's.)
	int const speedType = Instance.GetCellAt(cell)->Land == LandType::Water ? 5 : 1; // +0xEC
	CellStruct const noPreference{0, 0};
	CellStruct place;
	cell = *Instance.NearByLocation(place, cell, speedType, -1, MovementZone::Normal, false, 1, 1, false, false, false,
		true, noPreference, false, false);

	// The first crate that lies nowhere (its cell the zero cell at
	// 0xABD480).
	int index = 0;
	while (index < 0x100 && !(Crates[index].Location.X == NoCell.X && Crates[index].Location.Y == NoCell.Y)) { // +0x164
		++index;
	}
	if (index == 0x100) {
		return false;
	}
	if (!Crates[index].Place(cell)) { // 0x4A17C0
		return false;
	}
	// Powerup 0x14 leaves the overlay's frame as Place set it.
	if (powerup != 0x14) {
		Instance.GetCellAt(cell)->OverlayData = static_cast<unsigned char>(powerup); // +0x11E
	}
	return true;
}

// gamemd 0x56BD40 MapClass::PlaceRandomCrate() (?)
bool MapClass::PlaceRandomCrate()
{
	// The first crate that lies nowhere (the zero cell at 0xABD480).
	int index = 0;
	while (index < 0x100 && !(Crates[index].Location.X == NoCell.X && Crates[index].Location.Y == NoCell.Y)) { // +0x164
		++index;
	}
	if (index == 0x100) {
		return false;
	}
	// The bounds, cells and search are the global map's (0x87F90C on).
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230, +0x218
	LTRBStruct const & bounds = Instance.MapCoordBounds; // +0x124
	for (int tries = 0; tries < 1000; ++tries) {
		CellStruct cell;
		cell.X = static_cast<short>(bounds.Left + random.RandomRanged(0, bounds.Right - 1)); // 0x65C7E0
		cell.Y = static_cast<short>(bounds.Top + random.RandomRanged(0, bounds.Bottom - 1));
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): evenly over the playable area,
			// with CrateOnlyOnLand= only on land.
			if (!Library::Delta4::Crate_Cell_Allowed(cell)) {
				continue;
			}
		}
		// As PlacePowerupCrate: afloat (speed type 5) on water, on foot
		// (1) otherwise.
		int const speedType = Instance.GetCellAt(cell)->Land == LandType::Water ? 5 : 1; // +0xEC
		CellStruct const noPreference{0, 0};
		CellStruct place;
		cell = *Instance.NearByLocation(place, cell, speedType, -1, MovementZone::Normal, false, 1, 1, false, false,
			false, true, noPreference, false, false); // 0x56DC20
		if (Crates[index].Place(cell)) { // 0x4A17C0
			return true;
		}
	}
	return false;
}

namespace {

// The zero cell at 0x8A03F8 (storage nothing initializes): "none" for
// PickCellOnEdge's start cells and its answer when the south edge has no
// place.
bool IsZeroCell(CellStruct const & cell)
{
	return cell.X == InitialValues::g_8a03f8 && cell.Y == InitialValues::g_8a03fa;
}

// GetCellFromVisibleCoords for (column, row), cut to a cell.
CellStruct EdgeCell(MapClass const & map, int column, int row)
{
	Point2D const visible{column, row};
	Point2D cell;
	map.GetCellFromVisibleCoords(&cell, &visible); // 0x5654A0
	return CellStruct{static_cast<short>(cell.X), static_cast<short>(cell.Y)};
}

} // namespace

// gamemd 0x4AAB30 MapClass::IsEdgeCellClear(CellStruct const &, CellStruct const &, SpeedType, int, MovementZone) const (?)
bool MapClass::IsEdgeCellClear(CellStruct const & edge, CellStruct const & inner, int speedType, int zone,
	MovementZone movementZone) const
{
	if (speedType == 4) { // Winged
		return true;
	}
	if (!GetCellAt(edge)->IsClearToMove(speedType, true, true, -1, static_cast<MovementZone>(0), -1, true)) { // 0x5657A0; 0x4834A0
		return false;
	}
	if (!GetCellAt(inner)->IsClearToMove(speedType, true, true, zone, movementZone, -1, true)) {
		return false;
	}
	Point2D const corner{0, 0};
	if (GetCellAt(edge)->FindTechnoNearestTo(corner, false, nullptr) != nullptr) { // 0x47C3D0
		return false;
	}
	return GetCellAt(inner)->FindTechnoNearestTo(corner, false, nullptr) == nullptr;
}

// gamemd 0x4AA440 MapClass::PickCellOnEdge(CellStruct &, Edge, CellStruct const &, CellStruct const &, SpeedType, bool, MovementZone) const
// (The edge choices and the random ranges are from the disassembly.)
CellStruct * MapClass::PickCellOnEdge(CellStruct * result, int edge, CellStruct const & current, CellStruct const & fallback,
	int speedType, bool validate, MovementZone movementZone) const
{
	CellStruct start{0, 0};
	if (!IsZeroCell(current)) {
		start = current;
	}
	if (IsZeroCell(start)) {
		start = fallback;
	}
	if (edge == -1) {
		edge = 0;
	}
	int zone = -1;
	if (validate && !IsZeroCell(start)) {
		// Asked of the global map (0x87F7E8), not `this`.
		zone = Instance.GetMovementZoneType(start, movementZone, true); // 0x56D230
	}
	Point2D const startCell{start.X, start.Y};
	Point2D visible;
	GetVisibleCoordsFromCell(&visible, &startCell); // 0x565520

	bool alongSide = false;   // a west or east edge: the column is fixed
	bool alongTop = false;    // a north or south edge: the row is fixed
	int column = 0;           // the fixed column of a side
	int row = 0;              // the fixed row of the north or south edge
	int first = 0;            // where the walk along the edge starts
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
	if (IsZeroCell(start)) {
		// No start: the edge asked for, from a random place along it.
		int drawn;
		if (edge == 1) {
			alongSide = true;
			column = VisibleRect.Width; // +0x104
			drawn = random.RandomRanged(1, VisibleRect.Height * 2); // +0x108; 0x65C7E0
		} else if (edge == 2) {
			alongTop = true;
			row = VisibleRect.Height * 2 + 2;
			drawn = random.RandomRanged(1, VisibleRect.Width);
		} else if (edge == 3) {
			alongSide = true;
			// The west edge alone draws from 0 (quirk kept): the walk may
			// start at row -1.
			drawn = random.RandomRanged(0, VisibleRect.Height * 2);
		} else {
			alongTop = true;
			drawn = random.RandomRanged(1, VisibleRect.Width);
		}
		first = drawn - 1;
	} else {
		// A start: the nearer of the sides or of the top and bottom. The
		// visible coordinates are already relative to VisibleRect, and
		// VisibleRect is taken off once more here (quirk kept).
		int const fromLeft = visible.X - VisibleRect.X; // +0xFC
		int const fromRight = VisibleRect.X + (VisibleRect.Width - visible.X);
		int const across = fromRight <= fromLeft ? fromRight : fromLeft;
		int const fromTop = visible.Y - VisibleRect.Y * 2; // +0x100
		int const fromBottom = (VisibleRect.Height + VisibleRect.Y) * 2 - visible.Y;
		int const down = fromBottom <= fromTop ? fromBottom : fromTop;
		if (across * 2 < down) {
			alongSide = true;
			first = visible.Y - VisibleRect.Y;
			if (fromLeft < VisibleRect.Width / 2) {
				column = -1;
				edge = 3;
			} else {
				column = VisibleRect.Width;
				edge = 1;
			}
		} else {
			alongTop = true;
			first = fromLeft;
			if (fromTop < VisibleRect.Height * 2 / 2) {
				edge = 0;
				row = -1;
			} else {
				edge = 2;
				row = VisibleRect.Height * 2;
			}
		}
	}

	// Nothing found: the cell at visible (1, Width / 2).
	CellStruct const none = EdgeCell(*this, 1, VisibleRect.Width / 2);

	if (alongSide) {
		// One step inward: column + 1 on the west edge, - 1 on the east
		// one (any edge other than 1 counts as west).
		int const inward = column + (edge != 1 ? 1 : -1);
		for (int step = 0; step < VisibleRect.Height * 2; ++step) {
			int const at = (step + first) % (VisibleRect.Height * 2);
			CellStruct const cell = EdgeCell(*this, column, at);
			CellStruct const inner = EdgeCell(*this, inward, at);
			if (!IsWithinUsableArea(cell, true) && IsEdgeCellClear(cell, inner, speedType, zone, movementZone)) { // 0x578460
				*result = cell;
				return result;
			}
		}
		*result = none;
		return result;
	}
	if (!alongTop) {
		*result = none;
		return result;
	}
	if (edge != 2) {
		// The north edge: one row down (+1); any edge other than 0 here
		// would look one row up.
		int const inward = row + (edge != 0 ? -1 : 1);
		for (int step = 0; step < VisibleRect.Width; ++step) {
			int const at = (step + first) % VisibleRect.Width;
			CellStruct const cell = EdgeCell(*this, at, row);
			CellStruct const inner = EdgeCell(*this, at, inward);
			if (!IsWithinUsableArea(cell, true) && IsEdgeCellClear(cell, inner, speedType, zone, movementZone)) {
				*result = cell;
				return result;
			}
		}
		*result = none;
		return result;
	}

	// The south edge: for each column the first of 15 rows from 2 x Height
	// down that is outside the usable area and clear, the start standing
	// for the inner cell (VectorClass's constructor 0x42FCB0, then a
	// DynamicVectorClass<CellStruct> with a step of 10; AddItem inlined).
	DynamicVectorClass<CellStruct> found;
	for (int at = 0; at < VisibleRect.Width; ++at) {
		for (int down = 0; down < 15; ++down) {
			CellStruct const cell = EdgeCell(*this, at, down + VisibleRect.Height * 2);
			if (!IsWithinUsableArea(cell, true) && IsEdgeCellClear(cell, start, speedType, zone, movementZone)) {
				found.AddItem(cell);
				break;
			}
		}
	}
	CellStruct answer{InitialValues::g_8a03f8, InitialValues::g_8a03fa};
	if (IsZeroCell(start)) {
		if (found.Count > 0) {
			answer = found.Items[random.RandomRanged(0, found.Count - 1)];
		}
	} else {
		// The nearest to the start: the distance through Math::sqrt
		// (0x4CAC40), truncated (0x7C5F00) to a short; the first of equal
		// ones.
		int best = -1;
		for (int index = 0; index < found.Count; ++index) {
			CellStruct const & cell = found.Items[index];
			int const dx = static_cast<short>(start.X - cell.X);
			int const dy = static_cast<short>(start.Y - cell.Y);
			double const squared = static_cast<double>(dx) * dx + static_cast<double>(dy) * dy;
			int const distance = static_cast<short>(FPU::Ftol(Math::sqrt(squared)));
			if (best == -1 || distance < best) {
				answer = cell;
				best = distance;
			}
		}
	}
	*result = answer;
	return result;
}
