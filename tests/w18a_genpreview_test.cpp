// The preview picture made from the map, written into an INI, and the
// colour blend it mixes ore and trees in with (wave 18a). Expected values:
// BlendColors and the PreviewPack round trip by hand from the
// disassembly; the generated picture (its corner, size, every pixel and
// the waypoint square) from a Python model of the same arithmetic,
// re/briefs/w18a-tools/w18a_genpreview_model.py (it reuses the cell walk,
// usable-area test and pixel places of w17s_drawmap_model.py), with the
// overlay pixels checked by hand (0x4418 = 0x40, 0x80, 0xC0 packed 5:6:5;
// 0xE780 = 0xFFC0 quartered; 0x7BE0 and 0xBE23 the 50 percent mixes).
// VERIFIES 0x641140
// VERIFIES 0x6418B0
// VERIFIES 0x4BF650
#include "scenario/previewclass.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "fakes.h"
#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "w13s_ddraw.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

// ---- 0x4BF650 ---------------------------------------------------------------------

void TestBlend()
{
	unsigned const a = 0xABCDFFC0u;
	unsigned const b = 0x1234118Du;
	Check("blend 0: the second's low word under the first's high word",
		Drawing::BlendColors(a, b, 0) == 0xABCD118Du);
	Check("blend 25: the first quartered", Drawing::BlendColors(a, b, 25) == 0xE780u);
	Check("blend 75: the same", Drawing::BlendColors(a, b, 75) == 0xE780u);
	// (0xFFC0 >> 1) & 0x7BEF = 0x7BE0; (0x118D >> 1) & 0x7BEF = 0x08C6.
	Check("blend 50: both halved and added", Drawing::BlendColors(a, b, 50) == 0x84A6u);
	Check("blend 100: the first", Drawing::BlendColors(a, b, 100) == a);
	Check("blend 30: the first", Drawing::BlendColors(a, b, 30) == a);
	Check("blend 101: the first", Drawing::BlendColors(a, b, 101) == a);
	Check("blend -25: the first (an unsigned compare)", Drawing::BlendColors(a, b, -25) == a);
}

// ---- surfaces ---------------------------------------------------------------------

struct MakingDirectDraw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void *) override
	{
		Made.push_back(std::make_unique<FakeDDSurface>(static_cast<int>(desc->Width), static_cast<int>(desc->Height)));
		*surface = Made.back().get();
		return Platform::DD_OK;
	}

	std::vector<std::unique_ptr<FakeDDSurface>> Made;
};

MakingDirectDraw directDraw;

FakeDDSurface & Fake(DSurface * surface)
{
	return *static_cast<FakeDDSurface *>(surface->VideoSurfacePtr);
}

// The memory surface standing in for DSurface::Alternate, counting its
// locks.
struct Alternate : BSurface
{
	Alternate()
		: BSurface(64, 64, 2, nullptr)
	{
	}

	void * Lock(int x, int y) override
	{
		++Locks;
		return BSurface::Lock(x, y);
	}

	bool Unlock() override
	{
		++Unlocks;
		return BSurface::Unlock();
	}

	int Locks = 0;
	int Unlocks = 0;
};

// ---- the map -------------------------------------------------------------------

// From the model: a picture of 4 by 9, the corner column 255, row 5.
unsigned short const expected[9][4] = {
	{0x4418, 0x4418, 0x114A, 0x114B},
	{0xE780, 0xE780, 0x7BE0, 0xBE23},
	{0xE780, 0xE780, 0x8410, 0x8410},
	{0x220C, 0x220C, 0x1210, 0x1211},
	{0x8410, 0x8410, 0x1252, 0x1253},
	{0x1292, 0x1293, 0x1294, 0x1295},
	{0x12D4, 0x12D5, 0x12D6, 0x12D7},
	{0x1316, 0xF000, 0xF000, 0xF000},
	{0x1358, 0xF000, 0xF000, 0xF000},
};

bool IsExpected(DSurface * surface)
{
	if (surface == nullptr || surface->Width != 4 || surface->Height != 9) {
		return false;
	}
	FakeDDSurface & fake = Fake(surface);
	for (int y = 0; y < 9; ++y) {
		for (int x = 0; x < 4; ++x) {
			if (fake.Word(x, y) != expected[y][x]) {
				std::printf("  pixel (%d, %d): 0x%04X, expected 0x%04X\n", x, y, fake.Word(x, y), expected[y][x]);
				return false;
			}
		}
	}
	return true;
}

// Cells 0..15 by 0..15 (MapRect 0, 0, 4, 11; VisibleRect 1, 2, 30, 30): 18
// usable cells reach the picture. Every cell shows tile 20, its piece the
// cell's y and its level x % 13: the colours 0x1000 + 0x40 * piece + 2 *
// level and one more. The overlays, the tree and the other object are on
// cells the picture shows.
struct Map
{
	Map()
		: Pointers(0x40000, nullptr)
		, Storage(256)
	{
		MapClass & map = MapClass::Instance;
		SavedItems = map.Cells.Items;
		SavedCapacity = map.Cells.Capacity;
		SavedMapRect = map.MapRect;
		SavedVisible = map.VisibleRect;
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				CellClass & cell = At(x, y);
				cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
				cell.IsoTileTypeIndex = 20;
				cell.SubTileIndex = static_cast<char>(y);
				cell.Level = static_cast<char>(x % 13);
				Pointers[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
			}
		}
		map.Cells.Items = Pointers.data();
		map.Cells.Capacity = static_cast<int>(Pointers.size());
		map.MapRect = RectangleStruct{0, 0, 4, 11};
		map.VisibleRect = RectangleStruct{1, 2, 30, 30};
		TacticalClass::Instance = &Tactical;

		for (int piece = 0; piece < 16; ++piece) {
			for (int i = 0; i < 26; ++i) {
				Blocks[piece][i] = static_cast<unsigned short>(0x1000 + 0x40 * piece + i);
			}
			Pieces[piece] = Blocks[piece];
		}
		Tile.CellColors.Items = Pieces;
		Tile.CellColors.Count = 16;
		Tile.CellColors.Capacity = 16;
		if constexpr (!Fixes::Enabled) {
			// Pieces 16 to 20 black: the executable reads the colours of a
			// piece the tile lacks past the list (garbage), which FIX
			// IsoTileCellColorsBound shows black.
			for (int piece = 16; piece < 21; ++piece) {
				Pieces[piece] = Black;
			}
			Tile.CellColors.Count = 21;
			Tile.CellColors.Capacity = 21;
		}
		Tile.VariantCount = 1;
		TileItems[20] = &Tile;
		SavedTiles = {IsometricTileTypeClass::Array.Items, IsometricTileTypeClass::Array.Count,
			IsometricTileTypeClass::Array.Capacity, IsometricTileTypeClass::Array.IsAllocated};
		IsometricTileTypeClass::Array.Items = TileItems;
		IsometricTileTypeClass::Array.Count = 21;
		IsometricTileTypeClass::Array.Capacity = 21;
		IsometricTileTypeClass::Array.IsAllocated = false;

		// Overlay types: 0 plain with a radar colour, 1 plain and black,
		// 2 ore with a radar colour, 3 ore and black; no pictures (their
		// frame colour black).
		Overlays[0].RadarColor = ColorStruct{0x40, 0x80, 0xC0};
		Overlays[2].Tiberium = true;
		Overlays[2].RadarColor = ColorStruct{0xF8, 0xF8, 0x00};
		Overlays[3].Tiberium = true;
		for (int i = 0; i < 4; ++i) {
			OverlayItems[i] = &Overlays[i];
		}
		SavedOverlays = {OverlayTypeClass::Array.Items, OverlayTypeClass::Array.Count, OverlayTypeClass::Array.Capacity,
			OverlayTypeClass::Array.IsAllocated};
		OverlayTypeClass::Array.Items = OverlayItems;
		OverlayTypeClass::Array.Count = 4;
		OverlayTypeClass::Array.Capacity = 4;
		OverlayTypeClass::Array.IsAllocated = false;
		Lay(4, 5, 0, 0);
		Lay(5, 5, 1, 0);
		Lay(5, 6, 2, 0);
		Lay(6, 6, 2, 3);
		Lay(6, 7, 2, 7);
		Lay(7, 7, 3, 0);
		TreeType.RadarColor = ColorStruct{0x20, 0x40, 0x60};
		Tree.Type = &TreeType;
		At(7, 8).FirstObject = &Tree;
		At(8, 8).FirstObject = &Other;
		At(8, 9).SubTileIndex = 20; // a piece the tile lacks (under Fixes) or with black colours: black

		ScenarioClass::Instance = &Scenario;
		for (CellStruct & waypoint : Scenario.Waypoints) {
			waypoint = CellStruct{0, 0};
		}
		// Only waypoint 6: the first eight are each asked.
		Scenario.Waypoints[6] = CellStruct{13, 13};
	}

	~Map()
	{
		At(7, 8).FirstObject = nullptr;
		At(8, 8).FirstObject = nullptr;
		Tree.Type = nullptr;
		MapClass & map = MapClass::Instance;
		map.Cells.Items = SavedItems;
		map.Cells.Capacity = SavedCapacity;
		map.MapRect = SavedMapRect;
		map.VisibleRect = SavedVisible;
		Tile.CellColors.Items = nullptr;
		Tile.CellColors.Count = 0;
		Tile.CellColors.Capacity = 0;
		IsometricTileTypeClass::Array.Items = SavedTiles.Items;
		IsometricTileTypeClass::Array.Count = SavedTiles.Count;
		IsometricTileTypeClass::Array.Capacity = SavedTiles.Capacity;
		IsometricTileTypeClass::Array.IsAllocated = SavedTiles.IsAllocated;
		OverlayTypeClass::Array.Items = SavedOverlays.Items;
		OverlayTypeClass::Array.Count = SavedOverlays.Count;
		OverlayTypeClass::Array.Capacity = SavedOverlays.Capacity;
		OverlayTypeClass::Array.IsAllocated = SavedOverlays.IsAllocated;
		SavedTiles.Items = nullptr;
		SavedOverlays.Items = nullptr;
		ScenarioClass::Instance = nullptr;
		TacticalClass::Instance = nullptr;
	}

	CellClass & At(int x, int y) { return Storage[static_cast<std::size_t>(y * 16 + x)]; }

	void Lay(int x, int y, int type, int data)
	{
		At(x, y).OverlayTypeIndex = type;
		At(x, y).OverlayData = static_cast<unsigned char>(data);
	}

	std::vector<CellClass *> Pointers;
	std::vector<CellClass> Storage;
	CellClass ** SavedItems = nullptr;
	int SavedCapacity = 0;
	RectangleStruct SavedMapRect{};
	RectangleStruct SavedVisible{};
	TacticalClass Tactical{};
	unsigned short Blocks[16][26] = {};
	unsigned short Black[26] = {};
	unsigned short * Pieces[21] = {};
	IsometricTileTypeClass Tile;
	IsometricTileTypeClass * TileItems[21] = {};
	struct
	{
		IsometricTileTypeClass ** Items;
		int Count;
		int Capacity;
		bool IsAllocated;
	} SavedTiles{};
	OverlayTypeClass Overlays[4];
	OverlayTypeClass * OverlayItems[4] = {};
	struct
	{
		OverlayTypeClass ** Items;
		int Count;
		int Capacity;
		bool IsAllocated;
	} SavedOverlays{};
	TerrainTypeClass TreeType;
	TerrainClass Tree;
	FakeObject Other{AbstractType::Unit};
	ScenarioClass Scenario;
};

void TestGenerate()
{
	auto const map = std::make_unique<Map>();
	PreviewClass preview;
	preview.ImageSurface = new DSurface(2, 2, true, false);
	FakeDDSurface & old = Fake(preview.ImageSurface);
	preview.GeneratePreviewImage();
	Check("generate: the old picture gone", old.Releases == 1);
	Check("generate: 4 by 9, every pixel as the model has it", IsExpected(preview.ImageSurface));
	Check("generate: the picture unlocked", preview.ImageSurface != nullptr && preview.ImageSurface->LockLevel == 0);
}

// ---- 0x6418B0 ---------------------------------------------------------------------

std::string Value(INIClass & ini, char const * section, char const * key)
{
	char buffer[128] = {};
	ini.ReadString(section, key, "", buffer, sizeof buffer);
	return buffer;
}

void TestWritePack()
{
	Alternate alternate;
	DSurface::Alternate = &alternate;

	// A picture of 3 by 2: the Size, the block, the round trip; the picture
	// kept.
	{
		PreviewClass preview;
		preview.ImageSurface = new DSurface(3, 2, true, false);
		FakeDDSurface & fake = Fake(preview.ImageSurface);
		unsigned short const pixels[6] = {0xF800, 0x07E0, 0x001F, 0x1234, 0x8410, 0xFFFF};
		for (int i = 0; i < 6; ++i) {
			fake.Word(i % 3, i / 3) = pixels[i];
		}
		INIClass ini;
		ini.WriteString("Preview", "Old", "1");
		ini.WriteString("PreviewPack", "99", "junk");
		Check("write: true", preview.WritePreviewPack(ini));
		Check("write: [Preview] cleared, its Size", Value(ini, "Preview", "Old").empty()
			&& Value(ini, "Preview", "Size") == "0,0,3,2");
		Check("write: the old block cleared", Value(ini, "PreviewPack", "99").empty()
			&& !Value(ini, "PreviewPack", "1").empty());
		Check("write: the picture kept", preview.ImageSurface != nullptr && fake.Releases == 0
			&& preview.ImageSurface->LockLevel == 0);
		Check("write: the Alternate locked twice, unlocked twice", alternate.Locks == 2 && alternate.Unlocks == 2);

		PreviewClass back;
		Check("write: read back", back.ReadPreviewPack(ini));
		bool same = back.ImageSurface != nullptr && back.ImageSurface->Width == 3 && back.ImageSurface->Height == 2;
		for (int i = 0; same && i < 6; ++i) {
			same = Fake(back.ImageSurface).Word(i % 3, i / 3) == pixels[i];
		}
		Check("write: the same pixels", same);
	}

	// No picture: one is made from the map, written and deleted.
	{
		auto const map = std::make_unique<Map>();
		PreviewClass preview;
		INIClass ini;
		alternate.Locks = alternate.Unlocks = 0;
		Check("made: true", preview.WritePreviewPack(ini));
		Check("made: deleted again", preview.ImageSurface == nullptr);
		Check("made: its Size", Value(ini, "Preview", "Size") == "0,0,4,9");
		PreviewClass back;
		back.ReadPreviewPack(ini);
		Check("made: read back, the model's picture", IsExpected(back.ImageSurface));
	}

	// An empty picture: nothing packed, false; the block cleared, not
	// written; the Alternate locked once.
	{
		PreviewClass preview;
		preview.ImageSurface = new DSurface(0, 0, true, false);
		INIClass ini;
		ini.WriteString("PreviewPack", "1", "junk");
		alternate.Locks = alternate.Unlocks = 0;
		Check("empty: false", !preview.WritePreviewPack(ini));
		Check("empty: Size 0 by 0", Value(ini, "Preview", "Size") == "0,0,0,0");
		Check("empty: no block", Value(ini, "PreviewPack", "1").empty());
		Check("empty: one lock", alternate.Locks == 1 && alternate.Unlocks == 1);
	}
	DSurface::Alternate = nullptr;
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass; // the dying types tell it
	Platform::DirectDraw = &directDraw;
	DSurface::WindowedMode = true;
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	Drawing::HalfbrightMask = 0x7BEF;
	Drawing::QuarterbrightMask = 0x39E7;

	TestBlend();
	TestGenerate();
	TestWritePack();

	DSurface::WindowedMode = false;
	Platform::DirectDraw = nullptr;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w18a_genpreview: all passed\n");
	return 0;
}
