// MapClass: the ends of a low bridge, as the path finder asks for them.

#include "map/mapclass.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

namespace {

// 0xABD480: the "no cell" value.
CellStruct const NoBridgeEnd{InitialValues::g_abd480, InitialValues::g_abd482};

bool SameCell(CellStruct const & left, CellStruct const & right)
{
	return left.X == right.X && left.Y == right.Y;
}

// A cell past a bridge head that ends the bridge: a bridge tile (concrete
// or wood) not of Rock land.
bool IsBridgeEnd(CellClass const * cell)
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): a rail bridge tile too.
		if (Library::Alpha2::Tile_Is_Rail_Bridge(cell) && cell->Land != LandType::Rock) {
			return true;
		}
	}
	return (cell->Tile_Is_Bridge() || cell->Tile_Is_WoodBridge()) // 0x486750, 0x486770
		&& cell->Land != LandType::Rock; // +0xEC
}

bool OnBridgeHead(CellClass const * cell)
{
	return (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0; // +0x140, 0x100
}

// Walks from `start` (on a bridge head) both ways along the bridge, in
// step, until both walks are off the bridge heads. The first direction is
// East for a bridge along X (flag 0x800), else South; the second is the
// opposite. Each end found past the heads is kept (NoCell when none).
// Returns the first direction. (In line in both functions.)
int WalkBridge(CellClass * start, CellStruct & first, CellStruct & second)
{
	int const forward = (start->Flags & 0x800) != 0 ? 2 : 4;
	int const backward = (forward - 4) & 7;
	first = NoBridgeEnd;
	second = NoBridgeEnd;
	CellClass * a = start;
	CellClass * b = start;
	do {
		if (OnBridgeHead(a)) {
			a = a->GetNeighbourCell(static_cast<FacingType>(forward)); // 0x481810
			if (!OnBridgeHead(a) && IsBridgeEnd(a)) {
				first = a->MapCoords; // +0x24
			}
		}
		if (OnBridgeHead(b)) {
			b = b->GetNeighbourCell(static_cast<FacingType>(backward));
			if (!OnBridgeHead(b) && IsBridgeEnd(b)) {
				second = b->MapCoords;
			}
		}
	} while (OnBridgeHead(a) || OnBridgeHead(b));
	return forward;
}

// The distance of two cells as the bridge functions measure it: the
// differences as 16-bit numbers, the game's square root, truncated, kept
// as a 16-bit number.
short CellDistance(CellStruct const & to, CellStruct const & from)
{
	int const dx = static_cast<short>(to.X - from.X);
	int const dy = static_cast<short>(to.Y - from.Y);
	double const squares = static_cast<double>(dx) * static_cast<double>(dx) + static_cast<double>(dy) * static_cast<double>(dy);
	return static_cast<short>(FPU::Ftol(Math::sqrt(squares))); // 0x4CAC40, 0x7C5F00
}

CellStruct Offset(CellStruct const & cell, CellStruct const & by)
{
	return CellStruct{static_cast<short>(cell.X + by.X), static_cast<short>(cell.Y + by.Y)};
}

} // namespace

// gamemd 0x5835D0 MapClass::NearerBridgeEnd(CellStruct *, CellStruct const *, CellStruct const *) const (?)
CellStruct * MapClass::NearerBridgeEnd(CellStruct * result, CellStruct const * cell, CellStruct const * from) const
{
	CellClass * const start = Instance.GetCellAt(*cell); // in line, the global map's cells
	if (!OnBridgeHead(start)) {
		*result = start->MapCoords;
		return result;
	}
	CellStruct first;
	CellStruct second;
	WalkBridge(start, first, second);
	CellStruct pick = NoBridgeEnd;
	if (Instance.IsWithinUsableArea(first, true)) { // 0x578460 on 0x87F7E8
		pick = first;
	}
	if (!Instance.IsWithinUsableArea(second, true)) {
		*result = pick;
		return result;
	}
	if (SameCell(pick, NoBridgeEnd)) {
		*result = second;
		return result;
	}
	// The second end only when strictly nearer. (The executable measures
	// from `first` itself, which `pick` is here.)
	short const toSecond = CellDistance(second, *from);
	short const toFirst = CellDistance(first, *from);
	*result = toSecond < toFirst ? second : pick;
	return result;
}

// gamemd 0x583180 MapClass::BridgeExitFor(CellStruct *, CellClass *, bool) (?)
CellStruct * MapClass::BridgeExitFor(CellStruct * result, CellClass * cell, bool onBridge)
{
	if (!onBridge || !OnBridgeHead(cell)) {
		*result = cell->MapCoords;
		return result;
	}
	CellStruct const & at = cell->MapCoords;
	int const index = Instance.FindZoneConnection(at, 2, 0); // 0x56DA10 on 0x87F7E8
	if (index == -1) {
		CellStruct end;
		NearerBridgeEnd(&end, &at, &at); // 0x5835D0
		if (!SameCell(end, NoBridgeEnd)) {
			*result = end;
			return result;
		}
		// The executable goes on with connection -1: it reads the 16 bytes
		// before ZoneConnections' storage and answers from them. Here the
		// cell answers itself, as off a bridge.
		*result = at;
		return result;
	}
	ZoneConnectionClass const & connection = Instance.ZoneConnections.Items[index]; // +0x54 on 0x87F7E8
	// The cell's lane: its offset from the From cell across the bridge.
	CellStruct const lane = (cell->Flags & 0x800) != 0
		? CellStruct{0, static_cast<short>(at.Y - connection.FromMapCoords.Y)}
		: CellStruct{static_cast<short>(at.X - connection.FromMapCoords.X), 0};
	CellStruct const from = Offset(connection.FromMapCoords, lane);
	CellStruct const to = Offset(connection.ToMapCoords, lane);
	if (connection.unknown_bool_08) { // +0x08
		short const toFrom = CellDistance(from, at);
		short const toTo = CellDistance(to, at);
		*result = toFrom < toTo ? from : to;
		return result;
	}
	int const direction = connection.FromMapCoords.X != connection.ToMapCoords.X ? 2 : 4;
	CellClass * end = cell;
	while (OnBridgeHead(end)) {
		end = end->GetNeighbourCell(static_cast<FacingType>(direction)); // 0x481810
	}
	*result = IsBridgeEnd(end) ? to : from;
	return result;
}

// gamemd 0x5833F0 MapClass::BridgeEndToward(CellStruct *, CellStruct const *, CellStruct const *) const (?)
CellStruct * MapClass::BridgeEndToward(CellStruct * result, CellStruct const * cell, CellStruct const * from) const
{
	int const index = Instance.FindZoneConnection(*cell, 1, 0); // 0x56DA10 on 0x87F7E8
	if (index == -1) {
		CellStruct end;
		NearerBridgeEnd(&end, cell, from); // 0x5835D0, on this map
		*result = SameCell(end, NoBridgeEnd) ? *cell : end;
		return result;
	}
	ZoneConnectionClass const & connection = Instance.ZoneConnections.Items[index]; // +0x54 on 0x87F7E8
	if (connection.unknown_bool_08) { // +0x08
		short const toFrom = CellDistance(*from, connection.FromMapCoords);
		short const toTo = CellDistance(*from, connection.ToMapCoords);
		*result = toFrom < toTo ? connection.FromMapCoords : connection.ToMapCoords;
		return result;
	}
	int const direction = connection.FromMapCoords.X != connection.ToMapCoords.X ? 2 : 4;
	CellClass * end = Instance.GetCellAt(*cell); // in line, the global map's cells
	while (OnBridgeHead(end)) {
		end = end->GetNeighbourCell(static_cast<FacingType>(direction)); // 0x481810
	}
	*result = IsBridgeEnd(end) ? connection.ToMapCoords : connection.FromMapCoords;
	return result;
}

// gamemd 0x583820 MapClass::BridgeEndInZone(CellStruct *, CellStruct const *, int, int) const (?)
CellStruct * MapClass::BridgeEndInZone(CellStruct * result, CellStruct const * cell, int index, int zone) const
{
	CellClass * const start = Instance.GetCellAt(*cell); // in line, the global map's cells
	if (!OnBridgeHead(start)) {
		*result = start->MapCoords;
		return result;
	}
	CellStruct first;
	CellStruct second;
	int const forward = WalkBridge(start, first, second);
	CellStruct const & left = Unsorted::AdjacentCell[(forward + 2) & 7]; // 0x89F688
	CellStruct const & right = Unsorted::AdjacentCell[(forward - 2) & 7];
	CellStruct const candidates[6] = {
		first, Offset(first, left), Offset(first, right),
		second, Offset(second, left), Offset(second, right),
	};
	for (CellStruct const & candidate : candidates) {
		if (!Instance.IsWithinUsableArea(candidate, true)) { // 0x578460 on 0x87F7E8
			continue;
		}
		// This map's per-cell words (GetLevelAndPassabilityIndex in line).
		int const at = GetLevelAndPassabilityIndex(candidate);
		// The word `index` of the cell's 10-byte entry (+0x70), unchecked as
		// in the executable (its callers pass 0..3).
		short const * const words = reinterpret_cast<short const *>(LevelAndPassabilityStruct2pointer_70 + at);
		if (words[index] == zone) {
			*result = candidate;
			return result;
		}
	}
	*result = NoBridgeEnd;
	return result;
}

namespace {

// For the 16 tiles of a high bridge set: the cell, from the tile's first,
// where IsLinkedBridgeDestroyed starts (0x82AA04 X, 0x82AA24 Y) and the
// direction it steps in past a connection (0x82AA44; -1 none). Copied from
// the executable's data.
short const HighPieceX[16] = {1, 1, 0, 2, 2, 2, 0, 0, 0, 0, 0, 2, 2, 2, 2, 2};
short const HighPieceY[16] = {2, 2, 2, 1, 1, 0, 2, 2, 2, 2, 2, 0, 0, 0, 0, 0};
int const HighPieceDirection[16] = {2, 2, 6, 4, 4, 0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

// One walk of IsLinkedBridgeDestroyed along a low bridge: from `cell`'s
// position (read when the walk starts: for InvalidCell it is the last
// position looked up), on while the cell holds an overlay of the kind from
// `base`; true at a destroyed section (base + 26, + 27). The executable
// looks each cell up twice (GetCellAt on 0x87F7E8, then in line), the same
// cell both times.
bool WalkFindsGap(CellClass const * cell, int base, short dx, short dy)
{
	CellStruct at = cell->MapCoords; // +0x24
	for (;;) {
		int const overlay = MapClass::Instance.GetCellAt(at)->OverlayTypeIndex; // 0x5657A0; +0x44
		if (overlay < base || overlay > base + 27) {
			return false;
		}
		if (overlay == base + 26 || overlay == base + 27) {
			return true;
		}
		at.X = static_cast<short>(at.X + dx);
		at.Y = static_cast<short>(at.Y + dy);
	}
}

} // namespace

// gamemd 0x587410 MapClass::IsLinkedBridgeDestroyed(CellStruct const &) const
bool MapClass::IsLinkedBridgeDestroyed(CellStruct const & cell) const
{
	CellClass * found = nullptr;
	bool high = false;     // the last found is a high bridge tile
	bool concrete = false; // the last low bridge found is concrete
	int piece = -1;        // the high tile's number within its set
	for (int dy = -2; dy < 3; ++dy) {
		for (int dx = -2; dx < 3; ++dx) {
			CellStruct const at{static_cast<short>(cell.X + dx), static_cast<short>(cell.Y + dy)};
			// In line from the global map's cells (0x87F924), InvalidCell
			// with its position set for none.
			CellClass * const here = Instance.GetCellAt(at);
			int const tile = here->IsoTileTypeIndex; // +0x38
			int const woodSet = IsometricTileTypeClass::WoodBridgeSet; // 0xABAD1C
			int const concreteSet = IsometricTileTypeClass::BridgeSet; // 0xAA0E28
			if (tile >= woodSet && tile < woodSet + 16) {
				high = true;
				piece = tile - woodSet;
				found = here;
			} else if (tile >= concreteSet && tile < concreteSet + 16) {
				high = true;
				piece = tile - concreteSet;
				found = here;
			} else {
				int const overlay = Instance.GetCellAt(at)->OverlayTypeIndex; // 0x5657A0; +0x44
				if (overlay >= 0x4A && overlay <= 0x65) {
					high = false;
					concrete = false;
					found = here;
				} else if (overlay >= 0xCD && overlay <= 0xE8) {
					high = false;
					concrete = true;
					found = here;
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Alpha2 TrainBridgeSet (1.05): a tile of the rail
				// set is a high bridge tile too (a tile before an overlay,
				// as for the two kinds).
				int const rail = Library::Alpha2::Rail_Set_Of(here);
				if (rail != -1 && !(tile >= woodSet && tile < woodSet + 16)
					&& !(tile >= concreteSet && tile < concreteSet + 16)) {
					high = true;
					piece = tile - rail;
					found = here;
				}
			}
		}
	}

	if (high) {
		IsometricTileTypeClass const * const type = IsometricTileTypeClass::Array.Items[found->IsoTileTypeIndex]; // 0xA8ED2C
		int const across = type->CellsAcross; // +0x2E4
		if (across == 0) {
			// The executable divides by zero (a fault); a tile no cell
			// across has no bridge to follow here.
			return false;
		}
		int const sub = static_cast<unsigned char>(found->SubTileIndex); // +0x11A
		CellStruct const origin{
			static_cast<short>(found->MapCoords.X - sub % across),
			static_cast<short>(found->MapCoords.Y - sub / across)};
		int const direction = HighPieceDirection[piece];
		CellStruct compared{
			static_cast<short>(origin.X + HighPieceX[piece]),
			static_cast<short>(origin.Y + HighPieceY[piece])};
		if (direction == -1) {
			return false;
		}
		CellStruct searched = compared;
		for (;;) {
			int const index = FindZoneConnection(searched, 3, 0); // 0x56DA10
			if (index < 0) {
				return false;
			}
			ZoneConnectionClass const & connection = ZoneConnections.Items[index]; // +0x54
			if (!connection.unknown_bool_08) { // +0x08
				return true;
			}
			// Quirk kept: the end compared is the one the last connection
			// led to, not the cell searched (one step past it).
			if (SameCell(connection.FromMapCoords, compared)) {
				compared = connection.ToMapCoords;
			} else if (SameCell(connection.ToMapCoords, compared)) {
				compared = connection.FromMapCoords;
			} else {
				return true;
			}
			searched = compared + Unsorted::AdjacentCell[direction & 7]; // 0x42D510; 0x89F688
		}
	}

	if (found == nullptr) {
		return false;
	}
	int const overlay = found->OverlayTypeIndex; // +0x44
	int const base = concrete ? 0xCD : 0x4A;
	int const number = overlay - base;
	bool const alongX = (number >= 0 && number <= 8) || (number >= 18 && number <= 21) || number == 26;
	if (alongX) {
		return WalkFindsGap(found, base, -1, 0) || WalkFindsGap(found, base, 1, 0);
	}
	return WalkFindsGap(found, base, 0, 1) || WalkFindsGap(found, base, 0, -1);
}
