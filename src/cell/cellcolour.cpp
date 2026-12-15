// CellClass: the colour a cell shows on the radar and the preview. From the
// disassembly: the pseudocode drops most arguments.
#include "cell/cellclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "house/houseclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "lighting/lightconvertclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"

// gamemd 0x47BDB0 CellClass::GetColour(bool *, bool) (?)
unsigned CellClass::GetColour(bool * flag, bool terrainOnly)
{
	*flag = false;
	// A building standing here gives its owner's colour, unless the caller
	// wants the ground or the building does not show.
	BuildingClass * const building = static_cast<BuildingClass *>(FindObjectOfType(AbstractType::Building, false));
	if (!terrainOnly && building != nullptr && !building->Type->Invisible // +0x520; +0xC9A
		&& !building->Type->InvisibleInGame                               // +0x1701
		&& building->VisualCharacter(0, nullptr) != 5) {                  // slot 26
		ColorScheme const * const scheme = ColorScheme::Array.Items[building->Owner->ColorSchemeIndex]; // 0xB054D4; +0x21C, +0x16054
		int const index = scheme->unknown_314;
		ConvertClass const * const convert = scheme->LightConvert; // +0x30C
		unsigned pixel;
		if (convert->BytesPerPixel == 1) { // +0x04
			pixel = static_cast<unsigned char const *>(convert->PaletteData)[index]; // +0x174
		} else {
			pixel = static_cast<unsigned short const *>(convert->PaletteData)[index];
		}
		// (A black pixel only makes the compiled-out debug print 0x4068E0
		// name the building's type.)
		return pixel << 16 | pixel;
	}

	// A bridge head: the colour of frame 0 of overlay type 0x18 (the
	// bridge), or that type's radar colour when the frame gives black.
	if ((Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // +0x140, 0x100
		OverlayTypeClass * const bridge = OverlayTypeClass::ArrayItems[0x18]; // 0xA83D84 + 0x60
		ColorStruct color;
		bridge->GetFrameColor(&color, 0);
		unsigned pixel = Drawing::RGB_To_Int(color.R, color.G, color.B);
		if (pixel == 0) {
			color = bridge->RadarColor; // +0x2B6
			pixel = Drawing::RGB_To_Int(color.R, color.G, color.B);
		}
		return pixel << 16 | pixel;
	}

	// The ground: the two colours of the cell's piece of its tile at the
	// cell's brightness level. A cell without a tile shows the clear tile.
	int const tileIndex = IsoTileTypeIndex; // +0x38
	IsometricTileTypeClass * const tile
		= IsometricTileTypeClass::Array.Items[tileIndex == 0xFFFF ? IsometricTileTypeClass::ClearTile : tileIndex]; // 0xA8ED2C, 0xAA10B0
	int variant = 0;
	if (tileIndex == 0xFFFF) {
		variant = GetTileVariant(IsometricTileTypeClass::ClearTile, tile->VariantCount); // +0x2F0
	} else if (tile->VariantCount > 1) {
		if (tile->GetCellFlag4(static_cast<unsigned char>(SubTileIndex))) { // +0x11A
			variant = static_cast<int>((Flags >> 13) & 1);
		} else {
			variant = GetTileVariant(tileIndex, tile->VariantCount);
		}
	}
	IsometricTileTypeClass * const shown = tile->GetVariant(variant);
	// The sub-tile is the byte at +0x11A, the level the signed byte at
	// +0x11B. The tile has colours for the levels 0 to 12 only (a block of
	// 0x34 bytes a sub-tile); for the levels 13 and 14 the executable reads
	// the eight bytes behind the block, whatever lies there, and for a
	// piece the tile does not have it reads through a null block.
	int level = Level;
	if constexpr (Fixes::Enabled) {
		// FIX CellColourLevelBound: the executable reads the colours of a
		// level above 12 (13 and 14) behind the tile's block of 13 levels
		// (heap garbage C++ cannot reproduce); this shows the colours of
		// level 12, the brightest the tile has, and a level below 0 those
		// of level 0.
		if (level > 12) {
			level = 12;
		}
		if (level < 0) {
			level = 0;
		}
	}
	unsigned short const * const colors = shown->GetCellColors(static_cast<unsigned char>(SubTileIndex), level);
	if constexpr (Fixes::Enabled) {
		// FIX CellColourNoBlock: the executable reads the two colours
		// through the answer unchecked (through a null block, at most a
		// level's offset past it, for a piece the tile does not have: a
		// fault); this shows black then.
		if (colors == nullptr) {
			return 0;
		}
	}
	return static_cast<unsigned>(colors[0]) << 16 | colors[1]; // unchecked
}

#include "animtype/animtypeclass.h"
#include "color/colorstruct.h"
#include "graphics/shpstruct.h"
#include "overlay/overlayclass.h"
#include "scenario/scenarioclass.h"
#include "theater/theater.h"

// gamemd 0x47C060 CellClass::GetRadarColors(ColorStruct *, ColorStruct *) (?)
void CellClass::GetRadarColors(ColorStruct * left, ColorStruct * right)
{
	// A tree.
	// LIBRARY Delta3 RadarInvisible= (Phobos 0.3): not a hidden one.
	if (FindObjectOfType(AbstractType::Terrain, false) != nullptr // 0x24
		&& !(Library::Points && Library::Delta3::Radar_Hidden_Terrain(this))) {
		*left = ColorStruct{0xC8, 0xC8, 0xA0};
		*right = ColorStruct{0xC8, 0xC8, 0xA0};
		if constexpr (Library::Points) {
			// LIBRARY Delta3 MinimapColor= (Phobos 0.3).
			Library::Delta3::Terrain_Radar_Color(this, left, right);
		}
		return;
	}
	// A bridge head: frame 0 of the bridge overlay.
	if ((Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // +0x140, 0x100
		ColorStruct color;
		ColorStruct const * const frame = OverlayTypeClass::ArrayItems[0x18]->GetFrameColor(&color, 0); // 0xA83D84 + 0x60
		*left = *frame;
		*right = *frame;
		return;
	}

	int const tileIndex = IsoTileTypeIndex; // +0x38
	int const overlay = OverlayTypeIndex;    // +0x44
	// Quirk kept: meant to pass over the overlays 0x64, 0x65, 0xE7 and
	// 0xE8 as well, the test compares 0x64 / 0x65 with -1, 0xE7 and 0xE8
	// (never equal), so only -1 and 0xEF reach the ground.
	if (overlay != -1 && overlay != 0xEF) {
		OverlayTypeClass * const type = OverlayTypeClass::ArrayItems[overlay];
		if (!type->Tiberium) { // +0x2A9
			// The low bridges show frame 1.
			bool const lowBridge = (overlay >= 0x4A && overlay <= 0x63) || (overlay >= 0xCD && overlay <= 0xE6);
			ColorStruct color;
			ColorStruct const * const frame = type->GetFrameColor(&color, lowBridge ? 1 : OverlayData); // +0x11E
			*left = *frame;
			*right = *frame;
			return;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta3 MinimapColor= on Tiberiums (Phobos 0.3).
			if (Library::Delta3::Ore_Radar_Color(overlay, left, right)) {
				return;
			}
		}
		if (type->CellAnim != nullptr) { // +0x29C
			ColorStruct color;
			ColorStruct const * const pixel = type->CellAnim->GetImage()->GetColor(&color, OverlayData); // slot 39
			*left = *pixel;
			*right = *pixel;
			return;
		}
		if (OverlayClass::GetTiberiumType(overlay) != -1) {
			*left = ColorStruct{0xAA, 0xAA, 0x82};
			*right = ColorStruct{0xAA, 0xAA, 0x82};
			return;
		}
	}

	// The ground: the tile's variant as GetColour picks it.
	ColorStruct const missing{0x3C, 0x3C, 0x3C};
	int const listed = tileIndex == 0xFFFF ? IsometricTileTypeClass::ClearTile : tileIndex; // 0xAA10B0
	// The executable reads the tile at the index unchecked.
	if constexpr (Fixes::Enabled) {
		// FIX CellRadarColorBadTile: the executable reads the tile type at
		// a tile index outside IsometricTileTypeClass::Array (whatever lies
		// there), the piece through a tile with no file (null) and a piece
		// past the file's cells (garbage; C++ cannot reproduce the file's
		// bytes there); this shows each as a missing piece.
		if (listed < 0 || listed >= IsometricTileTypeClass::Array.Count) {
			*left = missing;
			*right = missing;
			return;
		}
	}
	IsometricTileTypeClass * const tile = IsometricTileTypeClass::Array.Items[listed]; // 0xA8ED2C
	int variant = 0;
	if (tileIndex == 0xFFFF) {
		variant = GetTileVariant(IsometricTileTypeClass::ClearTile, tile->VariantCount); // +0x2F0
	} else if (tile->VariantCount > 1) {
		if (tile->GetCellFlag4(static_cast<unsigned char>(SubTileIndex))) { // +0x11A
			variant = static_cast<int>((Flags >> 13) & 1);
		} else {
			variant = GetTileVariant(tileIndex, tile->VariantCount);
		}
	}
	IsometricTileTypeClass * const shown = tile->GetVariant(variant);
	if (shown->Image == nullptr && shown->DemandLoad) { // +0xA4, +0x2F4
		shown->HasTileFile();
	}
	// The piece is read through the file unchecked (through null without
	// one, past the cells for a piece the file lacks); a null piece is a
	// missing one.
	IsoTileFile const * const file = reinterpret_cast<IsoTileFile const *>(shown->Image); // +0xA4
	int const piece = static_cast<unsigned char>(SubTileIndex); // +0x11A
	IsoTileCellImage const * cell = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX CellRadarColorBadTile (as above): no file, or a piece past
		// the file's cells, is a missing piece.
		cell = file != nullptr && piece < file->CellsAcross * file->CellsDown ? file->Cell(piece) : nullptr;
	} else {
		cell = file->Cell(piece); // +0x10 + piece * 4, unchecked
	}
	if (cell == nullptr) {
		*left = missing;
		*right = missing;
		return;
	}
	ColorStruct const first{cell->FirstColor[0], cell->FirstColor[1], cell->FirstColor[2]}; // +0x2B
	ColorStruct scaled;
	ScaleColor(&scaled, &first, Theater::Array[ScenarioClass::Instance->Theater].RadarTerrainBrightness); // 0x7E1BD0; +0x1258
	ColorStruct const halved{static_cast<unsigned char>(scaled.R >> 1), static_cast<unsigned char>(scaled.G >> 1),
		static_cast<unsigned char>(scaled.B >> 1)};
	*left = halved;
	*right = halved;
}
