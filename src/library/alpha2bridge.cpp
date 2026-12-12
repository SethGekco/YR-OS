#include "library/alpha2.h"

#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"

// Not game functions: library Alpha 2's rail bridges, TrainBridgeSet
// (alpha2.h).

namespace Library {
namespace Alpha2 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 2;
}

// The theater INI's TrainBridgeSet= and the first tile of that set.
int RailNumber = -1;
int RailFirst = -1;

// The rail bridges in hand, newest in the low bit.
unsigned Work = 0;

// The bridge overlays' numbers.
constexpr int RailAlongX = 0x3B; // RAILBRDG1
constexpr int RailAlongY = 0x3C; // RAILBRDG2

// Whether `offset` (a tile's number from its set's first, from 1) is a
// middle piece: whole, damaged near, far or both, along X or along Y (as
// gamemd tests it where it tells the kinds apart).
bool Is_Middle(int offset)
{
	int const middle1 = IsometricTileTypeClass::BridgeMiddle1;
	int const middle2 = IsometricTileTypeClass::BridgeMiddle2;
	return (offset >= middle1 && offset <= middle1 + 3) || (offset >= middle2 && offset <= middle2 + 3);
}

// gamemd's own two tests, in its order: the owner cell's overlay or the
// tile's middle piece.
bool Is_Concrete_High_Bridge(CellClass const * owner, CellClass const * at)
{
	return (owner != nullptr && (owner->OverlayTypeIndex == 0x18 || owner->OverlayTypeIndex == 0x19))
		|| Is_Middle(at->IsoTileTypeIndex - IsometricTileTypeClass::BridgeSet + 1);
}

bool Is_Wood_High_Bridge(CellClass const * owner, CellClass const * at)
{
	return (owner != nullptr && (owner->OverlayTypeIndex == 0xED || owner->OverlayTypeIndex == 0xEE))
		|| Is_Middle(at->IsoTileTypeIndex - IsometricTileTypeClass::WoodBridgeSet + 1);
}

} // namespace

void Read_Theater_Sets(CCINIClass & ini)
{
	RailNumber = In_Series() ? ini.ReadInteger("General", "TrainBridgeSet", -1) : -1;
	RailFirst = -1;
}

void Place_Theater_Set(int set, int first)
{
	if (RailNumber != -1 && set == RailNumber) {
		RailFirst = first;
	}
}

void Clear_Theater_Sets()
{
	RailFirst = -1;
}

int Rail_Bridge_Set()
{
	return In_Series() ? RailFirst : -1;
}

int Rail_Set_Of(CellClass const * cell)
{
	int const first = Rail_Bridge_Set();
	if (first == -1 || cell == nullptr) {
		return -1;
	}
	int const tile = cell->IsoTileTypeIndex;
	return tile >= first && tile < first + 16 ? first : -1;
}

bool Tile_Is_Rail_Bridge(CellClass const * cell)
{
	return Rail_Set_Of(cell) != -1;
}

bool Is_Rail_Overlay(int index)
{
	return In_Series() && (index == RailAlongX || index == RailAlongY);
}

bool Is_Rail_High_Bridge(CellClass const * owner, CellClass const * at)
{
	if (!In_Series()) {
		return false;
	}
	if (owner != nullptr && Is_Rail_Overlay(owner->OverlayTypeIndex)) {
		return true;
	}
	int const first = Rail_Bridge_Set();
	return first != -1 && Is_Middle(at->IsoTileTypeIndex - first + 1);
}

bool Rail_Takes_Hit(CellClass const * owner, CellClass const * at)
{
	return Is_Rail_High_Bridge(owner, at) && !Is_Concrete_High_Bridge(owner, at) && !Is_Wood_High_Bridge(owner, at);
}

bool Rail_Bridge_Near(CellStruct const & cell)
{
	if (Rail_Bridge_Set() == -1) {
		return false;
	}
	bool rail = false;
	bool concrete = false;
	for (int dy = -2; dy < 3; ++dy) {
		for (int dx = -2; dx < 3; ++dx) {
			CellStruct const at{static_cast<short>(cell.X + dx), static_cast<short>(cell.Y + dy)};
			CellClass const * const here = MapClass::Instance.GetCellAt(at);
			rail = rail || Tile_Is_Rail_Bridge(here);
			concrete = concrete || here->Tile_Is_Bridge();
		}
	}
	return rail && !concrete;
}

void Push_Rail_Work(bool rail)
{
	Work = Work << 1 | (rail ? 1u : 0u);
}

void Pop_Rail_Work()
{
	Work >>= 1;
}

int Work_Set(bool concrete, int set)
{
	return concrete && (Work & 1u) != 0 ? Rail_Bridge_Set() : set;
}

OverlayTypeClass * Work_Overlay(bool concrete, int direction)
{
	if (!concrete || (Work & 1u) == 0) {
		return nullptr;
	}
	int const index = direction == 2 ? RailAlongX : RailAlongY;
	return index < OverlayTypeClass::ArrayCount ? OverlayTypeClass::ArrayItems[index] : nullptr;
}

void Reset_Rail_Bridges()
{
	RailNumber = -1;
	RailFirst = -1;
	Work = 0;
}

} // namespace Alpha2
} // namespace Library
