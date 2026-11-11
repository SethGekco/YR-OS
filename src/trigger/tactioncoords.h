#pragma once

// Not game functions: the blocks the trigger action handlers repeat inline
// (the executable has no function for them).

#include "cell/cellclass.h"
#include "core/basicstructures.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"

namespace ActionCoords {

// The middle of `cell` on the ground there (MapClass::GetZPos, 0x578080),
// a bridge higher (the word at 0xB0E6D4) when the cell has one of the
// `bridgeFlags` (cell flags at +0x140): 0x100 or 0x400 in most handlers,
// 0x100 alone in the lightning storm, nuke and chemical missile ones. The
// executable looks the cell up once per flag.
inline CoordStruct GroundAt(CellStruct cell, unsigned bridgeFlags = 0x500)
{
	CoordStruct coords{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	coords.Z = MapClass::Instance.GetZPos(coords);
	if ((MapClass::Instance.GetCellAt(cell)->Flags & bridgeFlags) != 0) {
		coords.Z += InitialValues::g_b0e6d4;
	}
	return coords;
}

// The cell `coords` lies in, rounding toward zero (the handlers'
// (x + (x >> 31 & 0xFF)) >> 8; CoordStruct::Coord2Cell inlined).
inline CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
}

// The undefined waypoint cell (the two words at 0xB0E680).
inline CellStruct UndefinedCell()
{
	return CellStruct{InitialValues::g_b0e680, InitialValues::g_b0e682};
}

} // namespace ActionCoords
