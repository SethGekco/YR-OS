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
#include "lighting/lightconvertclass.h"
#include "overlaytype/overlaytypeclass.h"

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
	// +0x11B. Decision: the tile has colours for the levels 0 to 12 only
	// (a block of 0x34 bytes a sub-tile); for the levels 13 and 14 the
	// executable reads the eight bytes behind the block, whatever lies
	// there. Here a level above 12 shows the colours of level 12, the
	// brightest the tile has, and a level below 0 those of level 0; a
	// piece the tile does not have (a null block the executable reads
	// through) is black.
	int level = Level;
	if (level > 12) {
		level = 12;
	}
	if (level < 0) {
		level = 0;
	}
	unsigned short const * const colors = shown->GetCellColors(static_cast<unsigned char>(SubTileIndex), level);
	if (colors == nullptr) {
		return 0;
	}
	return static_cast<unsigned>(colors[0]) << 16 | colors[1];
}
