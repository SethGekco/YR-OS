// CellClass: the cell's tile, its cliff shadow and its blank tile drawn
// (wave 19b; converted from the disassembly, which shows the cell in ECX
// and the tile type in ECX of the calls the pseudocode leaves hidden).

#include "cell/cellclass.h"

#include "game/globals.h"
#include "graphics/surface.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "lighting/lightconvertclass.h"
#include "runtime/fixes.h"
#include "smudge/smudgetypeclass.h"

int CellClass::TilesDrawn = 0;

// gamemd 0x480350 CellClass::DrawTile(Point2D const *, RectangleStruct const *, bool) (?)
void CellClass::DrawTile(Point2D const * where, RectangleStruct const * clip, bool skip)
{
	if (skip) {
		return;
	}
	if (LightConvert == nullptr) { // +0x34
		InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000); // 0x483E30
	}
	int variant = 0;
	int subTile;
	IsometricTileTypeClass * type;
	if (IsoTileTypeIndex == 0xFFFF) { // +0x38
		subTile = 0;
		int const clear = IsometricTileTypeClass::ClearTile; // 0xAA10B0
		type = IsometricTileTypeClass::Array.Items[clear]; // 0xA8ED2C, not checked
		variant = GetTileVariant(clear, type->VariantCount); // +0x2F0; 0x4814F0
	} else {
		type = IsometricTileTypeClass::Array.Items[IsoTileTypeIndex]; // not checked
		subTile = static_cast<unsigned char>(SubTileIndex); // +0x11A
		if (type->VariantCount > 1) {
			if (type->GetCellFlag4(subTile)) { // 0x5471F0
				variant = static_cast<int>((Flags >> 13) & 1); // +0x140
			} else {
				variant = GetTileVariant(IsoTileTypeIndex, type->VariantCount); // read again
			}
		}
	}
	++TilesDrawn; // 0xA83ECC
	int const x = where->X;
	int const y = where->Y - Level * 15; // +0x11B, signed
	if (type->GetImage() != nullptr) { // slot 39
		type->DrawCell(LightConvert, subTile, DSurface::Temp, x, DSurface::ViewBounds.Y + y, *clip, Level,
			static_cast<short>(Intensity_Terrain), true, variant, false, false, false, 0); // +0x10C signed; 0x887314, 0x886FA4; 0x547CF0
	}
	if (SmudgeTypeIndex != -1) { // +0x48
		Point2D const point{x + 30 - clip->X, DSurface::ViewBounds.Y + y - clip->Y};
		SmudgeTypeClass::Array.Items[SmudgeTypeIndex]->DrawIt(&point, clip, SmudgeData,
			Level * Unsorted::LevelHeight, &MapCoords); // 0xA8EC1C, not checked; +0x11F, 0x89E7C0, +0x24; slot 40
	}
}

// gamemd 0x4802A0 CellClass::DrawTileExtra(Point2D const *, RectangleStruct const *) (?)
void CellClass::DrawTileExtra(Point2D const * where, RectangleStruct const * clip)
{
	int subTile;
	IsometricTileTypeClass * type;
	if (IsoTileTypeIndex == 0xFFFF) { // +0x38
		subTile = 0;
		type = IsometricTileTypeClass::Array.Items[IsometricTileTypeClass::ClearTile]; // 0xA8ED2C, 0xAA10B0
	} else {
		subTile = static_cast<unsigned char>(SubTileIndex); // +0x11A
		type = IsometricTileTypeClass::Array.Items[IsoTileTypeIndex]; // not checked
		if (type->VariantCount > 1) { // +0x2F0
			type->GetCellFlag4(subTile); // 0x5471F0; the answer dropped
		}
	}
	if (type->ShadowCaster) { // +0x2E1
		int const raise = Level * 15; // +0x11B, signed
		type->DrawCliffShadow(subTile, DSurface::Temp, where->X, where->Y - raise, *clip, 0x3A - raise); // 0x887314; 0x547230
	}
}

// gamemd 0x480180 CellClass::DrawBlankTile(Point2D const *, RectangleStruct const *) (?)
void CellClass::DrawBlankTile(Point2D const * where, RectangleStruct const * clip)
{
	// The executable reads both first places unchecked.
	if constexpr (Fixes::Enabled) {
		// FIX CellBlankTileEmptyVectors: the executable reads the first place
		// of the tile types and of the LightConvertClass vector unchecked
		// (past an empty one); this draws nothing when either is empty.
		if (IsometricTileTypeClass::Array.Count <= 0 || LightConvertClass::Array.Count <= 0) {
			return;
		}
	}
	IsometricTileTypeClass * const type = IsometricTileTypeClass::Array.Items[0]; // 0xA8ED2C
	type->DrawCell(LightConvertClass::Array.Items[0], 0, DSurface::Temp, where->X, where->Y, *clip, Level,
		static_cast<short>(Intensity_Terrain), true, 0, false, true, false, 0); // 0x87F69C, 0x887314; +0x11B, +0x10C signed; 0x547CF0
}
