// VERIFIES 0x47FF80 (CellClass::GetTileRect)
// VERIFIES 0x480110 (CellClass::GetOverlayDrawOffset)
// VERIFIES 0x47FB90 (CellClass::GetContainingRect)
// VERIFIES 0x47FDE0 (CellClass::ShapeRect)
// VERIFIES 0x486E70 (CellClass::MarkForRedraw)
//
// Expected values worked out by hand. The tile rectangle is placed from
// the corner of cell (12, 7) (its centre through the divide-by-256 idiom
// and back), leptons (3072, 1792): screen x = (3072 * 30 - 1792 * 30) /
// 256 = 150, screen y = (3072 * 15 + 1792 * 15) / 256 = 285. With the view
// at (100, 40) the client position is (50, 245); the rectangle starts 30
// left of it and, with the view's top at 16, at y 261 less 15 per level.
//
// The overlay rectangles, also by hand, at level 2. The draw offset is
// (30, 16 - 30 + 15 = 1) plus the overlay's own (0 for a plain type, -12
// for walls, ore and crates), so an overlay picture of 40 by 20 has its
// frame area at (50 + 30 - 30 - 20, 245 + 1 - 10) = (30, 236) (the client
// position of the cell's corner, as for the tile) and each
// frame's stored rectangle is offset by that. The test shapes store frame
// f at (4f + 1, 4f + 2), 4f + 3 by 4f + 4; the ore shapes of overlay type
// k store every frame f at (k, f), 3 by 4.
#include "cell/cellclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "radar/radarclass.h"
#include "tactical/tacticalclass.h"
#include "types/tiberiumclass.h"
#include "w12a_typerules.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A tile file in memory: the header, then one pointer per cell.
struct TileFile
{
	IsoTileFile Header;
	IsoTileCellImage * Cells[4];
};

// A shape in memory, laid out as its file is: the header, then the frames'
// headers.
struct Shape
{
	SHPStruct Header;
	SHPFrame Frames[24];
};

void Fill(Shape & shape, int frames)
{
	shape.Header.Type = 0;
	shape.Header.Width = 40;
	shape.Header.Height = 20;
	shape.Header.Frames = static_cast<short>(frames);
	for (int f = 0; f < 24; ++f) {
		shape.Frames[f].Left = static_cast<short>(4 * f + 1);
		shape.Frames[f].Top = static_cast<short>(4 * f + 2);
		shape.Frames[f].Width = static_cast<short>(4 * f + 3);
		shape.Frames[f].Height = static_cast<short>(4 * f + 4);
	}
}

bool Is(RectangleStruct const & rect, int x, int y, int width, int height)
{
	if (rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height) {
		return true;
	}
	std::printf("  got {%d, %d, %d, %d}\n", rect.X, rect.Y, rect.Width, rect.Height);
	return false;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the overlay types' destructors tell the rules (w12a_typerules.h)
	static TacticalClass tactical{};
	tactical.TacticalPos = Point2D{100, 40};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 16, 640, 400};

	static IsometricTileTypeClass plain;
	static IsometricTileTypeClass tall;
	DynamicVectorClass<IsometricTileTypeClass *> & tiles = IsometricTileTypeClass::Array;
	IsometricTileTypeClass ** const savedItems = tiles.Items;
	int const savedCount = tiles.Count;
	int const savedCapacity = tiles.Capacity;
	bool const savedAllocated = tiles.IsAllocated;
	IsometricTileTypeClass * items[2] = {&plain, &tall};
	tiles.Items = items;
	tiles.Count = 2;
	tiles.Capacity = 2;
	tiles.IsAllocated = false;

	static CellClass cell;
	cell.MapCoords = CellStruct{12, 7};
	RectangleStruct rect{-1, -1, -1, -1};

	// No tile.
	cell.IsoTileTypeIndex = 0xFFFF;
	cell.Level = 0;
	Check("no tile: the result pointer is answered", cell.GetTileRect(&rect) == &rect);
	Check("no tile: 60 by 30 at the cell", Is(rect, 20, 261, 60, 30));
	cell.Level = 2;
	cell.GetTileRect(&rect);
	Check("no tile: 15 up per level", Is(rect, 20, 231, 60, 30));
	cell.Level = -1;
	cell.GetTileRect(&rect);
	Check("no tile: the level is signed", Is(rect, 20, 276, 60, 30));
	cell.Level = 2;

	// A tile index out of range: the plain rectangle.
	cell.IsoTileTypeIndex = 2;
	cell.GetTileRect(&rect);
	Check("index at the count: plain", Is(rect, 20, 231, 60, 30));
	cell.IsoTileTypeIndex = -1;
	cell.GetTileRect(&rect);
	Check("negative index: plain", Is(rect, 20, 231, 60, 30));

	// A tile without a file: the rectangle never filled in (the corner's
	// leptons, empty).
	cell.IsoTileTypeIndex = 0;
	cell.GetTileRect(&rect);
	Check("no tile file: an empty rectangle at the corner's leptons", Is(rect, 3072, 1792, 0, 0));

	// A tile with a file.
	static IsoTileCellImage flat{};
	static IsoTileCellImage risen{};
	risen.Flags = 1;
	risen.Y = 50;
	risen.ExtraY = 12;
	static IsoTileCellImage sunk{};
	sunk.Flags = 1;
	sunk.Y = 5;
	sunk.ExtraY = 9;
	static IsoTileCellImage unflagged{};
	unflagged.Flags = 2;
	unflagged.Y = 50;
	unflagged.ExtraY = 12;
	static TileFile file{};
	file.Header.CellsAcross = 2;
	file.Header.CellsDown = 2;
	file.Header.CellWidth = 60;
	file.Header.CellHeight = 30;
	file.Cells[0] = &flat;
	file.Cells[1] = &risen;
	file.Cells[2] = &sunk;
	file.Cells[3] = &unflagged;
	tall.Image = reinterpret_cast<SHPStruct *>(&file);
	cell.IsoTileTypeIndex = 1;

	cell.SubTileIndex = 0;
	cell.GetTileRect(&rect);
	Check("flat cell of the tile: plain", Is(rect, 20, 231, 60, 30));
	cell.SubTileIndex = 1;
	cell.GetTileRect(&rect);
	Check("extra picture rising 38: 38 higher and taller", Is(rect, 20, 193, 60, 68));
	cell.SubTileIndex = 2;
	cell.GetTileRect(&rect);
	Check("extra picture below the cell's: no rise", Is(rect, 20, 231, 60, 30));
	cell.SubTileIndex = 3;
	cell.GetTileRect(&rect);
	Check("only bit 0 marks an extra picture", Is(rect, 20, 231, 60, 30));

	// The sub-tile is held to the last cell (not wrapped), and read as an
	// unsigned byte.
	file.Cells[3] = &risen;
	file.Cells[1] = &flat;
	cell.SubTileIndex = 9;
	cell.GetTileRect(&rect);
	Check("a sub-tile past the end reads the last cell", Is(rect, 20, 193, 60, 68));
	cell.SubTileIndex = static_cast<char>(0xC1); // 193; wrapped it would be cell 1
	cell.GetTileRect(&rect);
	Check("a sub-tile above 127 is not negative", Is(rect, 20, 193, 60, 68));

	// ---- The overlay's rectangles. ----
	cell.IsoTileTypeIndex = 0xFFFF;
	cell.SubTileIndex = 0;
	cell.Level = 2;

	static OverlayTypeClass plainType;
	static OverlayTypeClass wallType;
	wallType.Wall = true;
	static OverlayTypeClass crateType;
	crateType.Crate = true;
	static OverlayTypeClass bareType; // no picture
	static OverlayTypeClass rubbleType;
	rubbleType.IsRubble = true;
	static OverlayTypeClass strayOre; // ore no TiberiumClass owns
	strayOre.Tiberium = true;
	static OverlayTypeClass oreTypes[25]; // overlay types 10 to 34
	static Shape oreShapes[25];
	static Shape shape;
	Fill(shape, 4);
	static Shape bridgeShape;
	Fill(bridgeShape, 24);
	static OverlayTypeClass bridgeType;
	plainType.Image = &shape.Header;
	wallType.Image = &shape.Header;
	crateType.Image = &shape.Header;
	strayOre.Image = &shape.Header;
	bridgeType.Image = &bridgeShape.Header;
	for (int k = 0; k < 25; ++k) {
		oreTypes[k].Tiberium = true;
		oreTypes[k].ArrayIndex = 10 + k;
		Fill(oreShapes[k], 4);
		for (int f = 0; f < 4; ++f) {
			oreShapes[k].Frames[f].Left = static_cast<short>(k);
			oreShapes[k].Frames[f].Top = static_cast<short>(f);
			oreShapes[k].Frames[f].Width = 3;
			oreShapes[k].Frames[f].Height = 4;
		}
		oreTypes[k].Image = &oreShapes[k].Header;
	}
	static OverlayTypeClass * overlayItems[0xF0];
	for (OverlayTypeClass *& item : overlayItems) {
		item = &plainType;
	}
	overlayItems[1] = &wallType;
	overlayItems[2] = &crateType;
	overlayItems[3] = &bareType;
	overlayItems[4] = &rubbleType;
	overlayItems[5] = &strayOre;
	overlayItems[6] = &bridgeType;
	for (int k = 0; k < 25; ++k) {
		overlayItems[10 + k] = &oreTypes[k];
	}
	DynamicVectorClass<OverlayTypeClass *> & overlays = OverlayTypeClass::Array;
	OverlayTypeClass ** const savedOverlayItems = overlays.Items;
	int const savedOverlayCount = overlays.Count;
	int const savedOverlayCapacity = overlays.Capacity;
	bool const savedOverlayAllocated = overlays.IsAllocated;
	overlays.Items = overlayItems;
	overlays.Count = 0xF0;
	overlays.Capacity = 0xF0;
	overlays.IsAllocated = false;

	// One ore: 5 flat overlay types from 10 on, then 20 slope ones (5 per
	// ramp direction).
	static TiberiumClass ore;
	ore.ArrayIndex = 0;
	ore.Image = &oreTypes[0];
	ore.NumImages = 5;
	ore.NumSlopes = 20;
	TiberiumClass * ores[1] = {&ore};
	TiberiumClass ** const savedOres = TiberiumClass::Array.Items;
	int const savedOreCount = TiberiumClass::Array.Count;
	TiberiumClass::Array.Items = ores;
	TiberiumClass::Array.Count = 1;

	// GetOverlayDrawOffset
	{
		Point2D offset{-1, -1};
		cell.OverlayTypeIndex = 0;
		cell.Flags = 0;
		cell.OverlayData = 0;
		Check("offset: the result pointer is answered", cell.GetOverlayDrawOffset(&offset) == &offset);
		Check("offset: a plain overlay at level 2", offset.X == 30 && offset.Y == 1);
		cell.Level = 0;
		cell.GetOverlayDrawOffset(&offset);
		Check("offset: at level 0", offset.X == 30 && offset.Y == 31);
		cell.Level = -1;
		cell.GetOverlayDrawOffset(&offset);
		Check("offset: the level is signed", offset.X == 30 && offset.Y == 46);
		cell.Level = 2;
		cell.OverlayTypeIndex = 1;
		cell.GetOverlayDrawOffset(&offset);
		Check("offset: a wall sits 12 higher", offset.X == 30 && offset.Y == -11);
		cell.OverlayTypeIndex = 0x7E;
		cell.GetOverlayDrawOffset(&offset);
		Check("offset: overlay 0x7E one higher", offset.X == 30 && offset.Y == 0);
		cell.OverlayTypeIndex = 0xEF;
		cell.GetOverlayDrawOffset(&offset);
		Check("offset: overlay 0xEF 15 higher", offset.X == 30 && offset.Y == -14);
		cell.Flags = 0x80; // BridgeOwner
		cell.GetOverlayDrawOffset(&offset);
		Check("offset: under a bridge flag 16 higher, and 0xEF does not count", offset.X == 30 && offset.Y == -15);
		cell.OverlayTypeIndex = 0;
		cell.OverlayData = 8;
		cell.GetOverlayDrawOffset(&offset);
		Check("offset: bridge flag, frame 8", offset.Y == -15);
		cell.OverlayData = 9;
		cell.GetOverlayDrawOffset(&offset);
		Check("offset: bridge flag, frame 9: 15 more", offset.Y == -30);
		cell.OverlayData = 17;
		cell.GetOverlayDrawOffset(&offset);
		Check("offset: bridge flag, frame 17", offset.Y == -30);
		cell.OverlayData = 18;
		cell.GetOverlayDrawOffset(&offset);
		Check("offset: bridge flag, frame 18", offset.Y == -15);
		cell.Flags = 0;
		cell.GetOverlayDrawOffset(&offset);
		Check("offset: the frame does not matter without the flag", offset.Y == 1);
	}

	// GetContainingRect
	{
		cell.Flags = 0;
		cell.OverlayTypeIndex = -1;
		cell.OverlayData = 1;
		rect = RectangleStruct{-1, -1, -1, -1};
		Check("containing: the result pointer is answered", cell.GetContainingRect(&rect) == &rect);
		Check("containing: no overlay, an empty rectangle", Is(rect, 0, 0, 0, 0));
		cell.OverlayTypeIndex = 0;
		cell.GetContainingRect(&rect);
		Check("containing: frame 1 of a plain overlay", Is(rect, 35, 242, 7, 8));
		cell.OverlayData = 3;
		cell.GetContainingRect(&rect);
		Check("containing: frame 3", Is(rect, 43, 250, 15, 16));
		cell.OverlayData = 4;
		cell.GetContainingRect(&rect);
		Check("containing: a frame the picture does not have", Is(rect, 30, 236, 0, 0));
		cell.OverlayData = 1;
		cell.OverlayTypeIndex = 2;
		cell.GetContainingRect(&rect);
		Check("containing: a crate shows frame 0, 12 higher", Is(rect, 31, 226, 3, 4));
		cell.OverlayTypeIndex = 3;
		rect = RectangleStruct{-1, -1, -1, -1};
		cell.GetContainingRect(&rect);
		Check("containing: a type without a picture", Is(rect, 0, 0, 0, 0));

		// Rubble: the picture and frame come from the building type.
		static BuildingTypeClass ruin;
		cell.OverlayTypeIndex = 4;
		cell.Rubble = nullptr;
		rect = RectangleStruct{-1, -1, -1, -1};
		cell.GetContainingRect(&rect);
		Check("containing: rubble of no building", Is(rect, 0, 0, 0, 0));
		cell.Rubble = &ruin;
		ruin.LeaveRubble = false;
		ruin.Rubble = &shape.Header;
		rect = RectangleStruct{-1, -1, -1, -1};
		cell.GetContainingRect(&rect);
		Check("containing: a building that leaves no rubble", Is(rect, 0, 0, 0, 0));
		ruin.LeaveRubble = true;
		cell.OverlayData = 2;
		cell.GetContainingRect(&rect);
		Check("containing: the rubble shape's frame 0, whatever the cell's frame", Is(rect, 31, 238, 3, 4));
		ruin.Rubble = nullptr;
		ruin.Image = &bridgeShape.Header;
		cell.GetContainingRect(&rect);
		Check("containing: frame 3 of the building's own picture", Is(rect, 43, 250, 15, 16));
		ruin.Image = nullptr;
		cell.Rubble = nullptr;

		// Ore: 12 * 7 = 84, and 84 % 5 = 4: the fifth flat type (14), or
		// the fifth of the ramp's five slope types (15 + (3 - 1) * 5 + 4 =
		// 29 for ramp 3). The frame area is at (30, 239).
		cell.OverlayTypeIndex = 11;
		cell.OverlayData = 2;
		cell.SlopeIndex = 0;
		cell.GetContainingRect(&rect);
		Check("containing: flat ore shows the type its position picks", Is(rect, 34, 226, 3, 4));
		cell.SlopeIndex = 3;
		cell.GetContainingRect(&rect);
		Check("containing: ore on ramp 3", Is(rect, 49, 226, 3, 4));
		cell.SlopeIndex = 1;
		cell.OverlayData = 0;
		cell.GetContainingRect(&rect);
		Check("containing: ore on ramp 1, frame 0", Is(rect, 39, 224, 3, 4));
		cell.SlopeIndex = 0;
		cell.OverlayData = 2;
		cell.OverlayTypeIndex = 5;
		cell.GetContainingRect(&rect);
		Check("containing: ore no kind owns is drawn as the first kind's", Is(rect, 34, 226, 3, 4));
	}

	// ShapeRect
	{
		cell.Flags = 0;
		cell.SlopeIndex = 0;
		cell.OverlayTypeIndex = -1;
		cell.OverlayData = 1;
		rect = RectangleStruct{-1, -1, -1, -1};
		Check("shadow: the result pointer is answered", cell.ShapeRect(&rect) == &rect);
		Check("shadow: no overlay, an empty rectangle", Is(rect, 0, 0, 0, 0));
		cell.OverlayTypeIndex = 3;
		rect = RectangleStruct{-1, -1, -1, -1};
		cell.ShapeRect(&rect);
		Check("shadow: a type without a picture", Is(rect, 0, 0, 0, 0));
		cell.OverlayTypeIndex = 0;
		cell.ShapeRect(&rect);
		Check("shadow: frame 1's shadow is frame 3 of 4", Is(rect, 43, 250, 15, 16));
		cell.OverlayData = 2;
		cell.ShapeRect(&rect);
		Check("shadow: no frame that far on", Is(rect, 30, 236, 0, 0));
		cell.OverlayTypeIndex = 2;
		cell.ShapeRect(&rect);
		Check("shadow: a crate's is frame 2, 12 higher", Is(rect, 39, 234, 11, 12));
		// Ore: the type's own picture, not the one the position picks.
		cell.OverlayTypeIndex = 11;
		cell.OverlayData = 1;
		cell.ShapeRect(&rect);
		Check("shadow: ore uses its own type's picture", Is(rect, 31, 227, 3, 4));
		// A bridge piece: 24 frames, so frame f's shadow is frame 12 + f;
		// frames 9 to 17 sit 15 left and 7 lower (and 31 higher by the
		// draw offset).
		cell.OverlayTypeIndex = 6;
		cell.Flags = 0x80;
		cell.OverlayData = 8;
		cell.ShapeRect(&rect);
		Check("shadow: bridge flag, frame 8", Is(rect, 111, 302, 83, 84));
		cell.OverlayData = 9;
		cell.ShapeRect(&rect);
		Check("shadow: bridge flag, frame 9 is moved", Is(rect, 100, 298, 87, 88));
		cell.Flags = 0;
		cell.ShapeRect(&rect);
		Check("shadow: frame 9 without the flag", Is(rect, 115, 322, 87, 88));
	}

	// A picture that is a reference to a file: GetContainingRect loads it,
	// ShapeRect reads it without (through the shared scratch block).
	{
		std::remove("w7l_cell.tmp");
		std::FILE * const file = std::fopen("w7l_cell.tmp", "wb");
		Check("the shape file can be written", file != nullptr);
		if (file != nullptr) {
			std::fwrite(&shape, 1, 8 + 4 * 0x18, file);
			std::fclose(file);
		}
		SHPReference * const reference = new SHPReference("w7l_cell.tmp");
		static OverlayTypeClass fileType;
		fileType.Image = reference;
		overlayItems[7] = &fileType;
		cell.Flags = 0;
		cell.OverlayTypeIndex = 7;
		cell.OverlayData = 1;
		cell.ShapeRect(&rect);
		Check("shadow: a picture on file", Is(rect, 43, 250, 15, 16));
		Check("shadow: the picture is not loaded", !reference->Loaded);
		cell.GetContainingRect(&rect);
		Check("containing: a picture on file", Is(rect, 35, 242, 7, 8));
		Check("containing: the picture is loaded", reference->Loaded);
		std::remove("w7l_cell.tmp");
		overlayItems[7] = &plainType;
	}

	// MarkForRedraw
	{
		DynamicVectorClass<DirtyAreaStruct> & areas = Drawing::DirtyAreas;
		int const savedAreas = areas.Count;
		RadarClass & radar = RadarClass::Instance;
		int const savedQueued = radar.unknown_cells_1224.Count;
		bool const savedDirty = radar.unknown_bool_14D9;
		DSurface::ViewBounds = RectangleStruct{8, 16, 640, 400};

		// Tile {20, 231, 60, 30}, overlay {35, 242, 7, 8} inside it, shadow
		// {43, 250, 15, 16} reaching 5 below: the union's quirk makes that
		// 6. The view's corner (8, 16) comes off.
		cell.Flags = 0;
		cell.OverlayTypeIndex = 0;
		cell.OverlayData = 1;
		areas.Count = 0;
		radar.unknown_cells_1224.Count = 0;
		radar.unknown_bool_14D9 = false;
		cell.MarkForRedraw();
		Check("redraw: one area", areas.Count == 1);
		Check("redraw: tile, overlay and shadow together", areas.Count == 1 && Is(areas.Items[0].Rect, 12, 215, 60, 36) && !areas.Items[0].alphabool10);
		Check("redraw: the cell is queued for the radar", radar.unknown_cells_1224.Count == 1 && radar.unknown_cells_1224.Items[0].X == 12
			&& radar.unknown_cells_1224.Items[0].Y == 7 && radar.unknown_bool_14D9);

		// No overlay: the tile alone.
		cell.OverlayTypeIndex = -1;
		areas.Count = 0;
		cell.MarkForRedraw();
		Check("redraw: the tile alone", areas.Count == 1 && Is(areas.Items[0].Rect, 12, 215, 60, 30));
		Check("redraw: a queued cell is not queued twice", radar.unknown_cells_1224.Count == 1);

		// A tile without a file has no rectangle: overlay {35, 242, 7, 8}
		// and shadow {43, 250, 15, 16}, each one pixel over by the quirk:
		// 43 + 15 - 35 + 1 = 24 wide, 250 + 16 - 242 + 1 = 25 high.
		cell.IsoTileTypeIndex = 0;
		cell.OverlayTypeIndex = 0;
		areas.Count = 0;
		cell.MarkForRedraw();
		Check("redraw: overlay and shadow without a tile", areas.Count == 1 && Is(areas.Items[0].Rect, 27, 226, 24, 25));

		// Nothing at all: the empty rectangle, moved by the view's corner,
		// is still handed on.
		cell.OverlayTypeIndex = -1;
		areas.Count = 0;
		cell.MarkForRedraw();
		Check("redraw: nothing to draw", areas.Count == 1 && Is(areas.Items[0].Rect, -8, -16, 0, 0));
		cell.IsoTileTypeIndex = 0xFFFF;

		areas.Count = savedAreas;
		radar.unknown_cells_1224.Count = savedQueued;
		radar.unknown_bool_14D9 = savedDirty;
		DSurface::ViewBounds = RectangleStruct{0, 16, 640, 400};
	}

	cell.OverlayTypeIndex = -1;
	TiberiumClass::Array.Items = savedOres;
	TiberiumClass::Array.Count = savedOreCount;
	overlays.Items = savedOverlayItems;
	overlays.Count = savedOverlayCount;
	overlays.Capacity = savedOverlayCapacity;
	overlays.IsAllocated = savedOverlayAllocated;

	tall.Image = nullptr;
	tiles.Items = savedItems;
	tiles.Count = savedCount;
	tiles.Capacity = savedCapacity;
	tiles.IsAllocated = savedAllocated;
	DSurface::ViewBounds = savedView;
	TacticalClass::Instance = savedTactical;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
