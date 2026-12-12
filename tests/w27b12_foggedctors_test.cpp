// Three constructors of FoggedObjectClass and one vector body of its draw
// records (wave 27, batch b12). Expected values by hand from the
// disassembly:
// - 0x4D0980, the overlay's (location, overlay, frame): +0x24 the overlay,
//   +0x28 0, +0x2C the frame, kind 0x14 (Overlay), Location the whole
//   CoordStruct given (Z too); Level (+0x50) the target cell's level
//   (0x565730 handed the CoordStruct, +0x11B sign-extended); +0x54 -1,
//   +0x58 0; no draw records (a step of 10); +0x74 1. Then the cell's two
//   rectangles: B its picture's (0x47FB90) and A its shadow's (0x47FDE0);
//   Bounds (+0x40) is A when B is empty (a width or height of 0 or less),
//   B when A is, else their union from B (x and y the smaller, the extent
//   to A's far edge plus one where A reaches further right or down); then
//   moved by the view's TacticalPos (0x887324 +0xB0, +0xB4) and back by
//   DSurface::ViewBounds' corner (0x886FA0, 0x886FA4). The object joins
//   Array (AddItem in line: a full vector grows by its step when owned or
//   empty, else the object is left out) and Index under 74 * (y - 512 *
//   (x + y) - x) - kind + 0x7FFFFFFF of its cell (Add_Index in line: a
//   full table grows by its size, or to 10; IsSorted cleared).
// - 0x4D0C40, the smudge's (location, smudge, frame): +0x24 -1, +0x28 0,
//   +0x2C 0, kind 0x1D (Smudge), Level as above, +0x54 the smudge, +0x58
//   the frame, no records, +0x74 1; Location X and Y given, Z the cell's
//   level times the level height (0x8B3D68, 104); Bounds 60 by 30 at the
//   client point of that location (0x6D2140) less (30, 15), moved by
//   TacticalPos (not by ViewBounds). Array and Index as above.
// - 0x4D1370, the terrain object's: +0x24 -1, +0x28 0, +0x2C 0, kind 0x24
//   (Terrain), Location the object's (+0x9C), Level as above, +0x54 -1,
//   +0x58 0, +0x74 1; Bounds the object's slot 75 rectangle moved by
//   TacticalPos; Array; one draw record {the object's type (+0xC8), 0,
//   false, 0} (AddItem in line: the empty list grows to 10); Index.
// - 0x4D2980, VectorClass<DrawRecord>::GetItem (slot 6): the 16-byte record
//   at Items + index * 16 copied whole (type, frame, the flag byte, the
//   last word), unchecked.
// The scene is tests/w7l_cell_test.cpp's: cell (12, 7) at level 2, the view
// at (100, 40), ViewBounds' corner (0, 16); a plain overlay whose picture
// stores frame f at (4f + 1, 4f + 2), 4f + 3 by 4f + 4 and whose frame area
// is at (30, 251), so frame 1 lies at (35, 257, 7, 8) and its shadow (frame
// 4 / 2 + 1 = 3) at (43, 265, 15, 16). The height factor is 0.5 (a rise of
// 104 pixels for 208 leptons).
#include "foggedobject/foggedobjectclass.h"
#include "fakes.h"
#include "w12a_typerules.h"

#include "cell/cellclass.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "tactical/tacticalclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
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

struct Shape
{
	SHPStruct Header;
	SHPFrame Frames[8];
};

void Fill(Shape & shape, int frames)
{
	shape.Header.Type = 0;
	shape.Header.Width = 40;
	shape.Header.Height = 20;
	shape.Header.Frames = static_cast<short>(frames);
	for (int f = 0; f < 8; ++f) {
		shape.Frames[f].Left = static_cast<short>(4 * f + 1);
		shape.Frames[f].Top = static_cast<short>(4 * f + 2);
		shape.Frames[f].Width = static_cast<short>(4 * f + 3);
		shape.Frames[f].Height = static_cast<short>(4 * f + 4);
	}
}

// The keys by hand: 74 * (y - 512 * (x + y) - x) - kind + 0x7FFFFFFF.
// Cell (12, 7): 74 * -9733 = -720242. Cell (13, 7): 74 * -10246 = -758204.
int const KeyOverlay12 = 2146763385;  // - 20
int const KeySmudge12 = 2146763376;   // - 29
int const KeyTerrain12 = 2146763369;  // - 36
int const KeyOverlay13 = 2146725423;  // - 20
int const KeySmudge13 = 2146725414;   // - 29

// The last pair of Index is (key, object).
bool LastIndexed(int key, FoggedObjectClass * object)
{
	IndexClass<FoggedObjectClass *> const & index = FoggedObjectClass::Index;
	return index.IndexCount > 0 && index.IndexTable[index.IndexCount - 1].ID == key
		&& index.IndexTable[index.IndexCount - 1].Data == object && !index.IsSorted;
}

bool LastListed(FoggedObjectClass * object)
{
	return FoggedObjectClass::Array.Count > 0 && FoggedObjectClass::Array.Items[FoggedObjectClass::Array.Count - 1] == object;
}

bool NoRecords(FoggedObjectClass const & object)
{
	return object.DrawRecords.Count == 0 && object.DrawRecords.Capacity == 0 && object.DrawRecords.Items == nullptr
		&& object.DrawRecords.CapacityIncrement == 10;
}

std::vector<CellClass *> cells(0x200 * 16, nullptr);
CellClass home;   // (12, 7), level 2, the overlay
CellClass sunken; // (13, 7), level -3, nothing on it
Shape picture;
OverlayTypeClass * plainType = nullptr;
OverlayTypeClass * overlayItems[4];

// A tree whose slot 75 rectangle is given; it answers the buffer it was
// handed, as every override does.
struct Tree : FakeTerrain
{
	RectangleStruct * GetRenderDimensions(RectangleStruct * result) override
	{
		++Asked;
		*result = Render;
		return result;
	}
	RectangleStruct Render{};
	int Asked = 0;
};

void SetUp()
{
	static TacticalClass tactical{};
	tactical.TacticalPos = Point2D{100, 40};
	TacticalClass::Instance = &tactical;
	TacticalClass::HeightToPixelFactor = 0.5;
	DSurface::ViewBounds = RectangleStruct{0, 16, 640, 400};

	home.MapCoords = CellStruct{12, 7};
	home.Level = 2;
	home.Flags = 0;
	home.OverlayTypeIndex = 0;
	home.OverlayData = 1;
	sunken.MapCoords = CellStruct{13, 7};
	sunken.Level = -3;
	sunken.OverlayTypeIndex = -1;
	cells[7 * 0x200 + 12] = &home;
	cells[7 * 0x200 + 13] = &sunken;
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());

	Fill(picture, 4);
	plainType = new OverlayTypeClass(); // type objects are never deleted
	plainType->Image = &picture.Header;
	for (OverlayTypeClass *& item : overlayItems) {
		item = plainType;
	}
	OverlayTypeClass::Array.Items = overlayItems;
	OverlayTypeClass::Array.Count = 4;
	OverlayTypeClass::Array.Capacity = 4;
	OverlayTypeClass::Array.IsAllocated = false;
}

// VERIFIES 0x4D0980
void TestOverlay()
{
	// The first object made: the empty Index starts at 10 pairs.
	FoggedObjectClass::Index.IsSorted = true;
	int const listed = FoggedObjectClass::Array.Count;
	CoordStruct const where{3200, 1920, 77};
	FoggedObjectClass * const fogged = new FoggedObjectClass(FoggedObjectClass::OverlayTag{}, &where, 0x1B, 6);
	Check("overlay: the arguments", fogged->unknown_24 == 0x1B && fogged->unknown_2C == 6 && fogged->Owner == nullptr);
	Check("overlay: kind 0x14", static_cast<int>(fogged->CoveredType) == 0x14);
	Check("overlay: the location whole, Z too", fogged->Location.X == 3200 && fogged->Location.Y == 1920
		&& fogged->Location.Z == 77);
	Check("overlay: the cell's level", fogged->Level == 2);
	Check("overlay: the fixed words", fogged->unknown_54 == -1 && fogged->unknown_58 == 0 && fogged->unknown_74);
	Check("overlay: no draw records", NoRecords(*fogged));
	// B (35, 242, 7, 8) and A (43, 250, 15, 16) (placed from the cell's
	// corner): A reaches further right (58 > 42) and down (266 > 250):
	// width 43 - 35 + 15 + 1 = 24, height 266 - 242 + 1 = 25. Then + (100,
	// 40) - (0, 16).
	Check("overlay: the union, moved", Is(fogged->Bounds, 135, 266, 24, 25));
	Check("overlay: listed", FoggedObjectClass::Array.Count == listed + 1 && LastListed(fogged));
	Check("overlay: indexed under its key, unsorted", LastIndexed(KeyOverlay12, fogged));
	Check("overlay: the empty index grew to 10, the archive forgotten", FoggedObjectClass::Index.IndexCount == 1
		&& FoggedObjectClass::Index.IndexSize == 10 && FoggedObjectClass::Index.Archive == nullptr);
	delete fogged;

	// The shadow empty: the picture's rectangle.
	picture.Frames[3].Width = 0;
	FoggedObjectClass * const noShadow = new FoggedObjectClass(FoggedObjectClass::OverlayTag{}, &where, 0, 0);
	Check("overlay: no shadow, the picture", Is(noShadow->Bounds, 135, 266, 7, 8));
	delete noShadow;
	picture.Frames[3].Width = 15;
	picture.Frames[3].Height = -1;
	FoggedObjectClass * const flatShadow = new FoggedObjectClass(FoggedObjectClass::OverlayTag{}, &where, 0, 0);
	Check("overlay: a shadow of negative height, the picture", Is(flatShadow->Bounds, 135, 266, 7, 8));
	delete flatShadow;
	picture.Frames[3].Height = 16;
	// The picture empty: the shadow's.
	picture.Frames[1].Height = 0;
	FoggedObjectClass * const noPicture = new FoggedObjectClass(FoggedObjectClass::OverlayTag{}, &where, 0, 0);
	Check("overlay: no picture, the shadow", Is(noPicture->Bounds, 143, 274, 15, 16));
	delete noPicture;
	// The picture reaching further: (35, 242, 40, 30) holds the shadow, no
	// extra pixel (from the shadow it would be 41 by 31).
	picture.Frames[1].Width = 40;
	picture.Frames[1].Height = 30;
	FoggedObjectClass * const wide = new FoggedObjectClass(FoggedObjectClass::OverlayTag{}, &where, 0, 0);
	Check("overlay: the picture holds the shadow", Is(wide->Bounds, 135, 266, 40, 30));
	delete wide;
	// The shadow further left and up: (43 - 20, 250 - 20) = (23, 230, 15,
	// 16) against (35, 242, 7, 8): x 23, width 7 + 12 = 19 (right 42 >= 38),
	// y 230, height 8 + 12 = 20 (bottom 250 >= 246).
	Fill(picture, 4);
	picture.Frames[3].Left = static_cast<short>(13 - 20);
	picture.Frames[3].Top = static_cast<short>(14 - 20);
	FoggedObjectClass * const left = new FoggedObjectClass(FoggedObjectClass::OverlayTag{}, &where, 0, 0);
	Check("overlay: the shadow further left and up", Is(left->Bounds, 123, 254, 19, 20));
	delete left;
	Fill(picture, 4);

	// A cell with nothing: both empty, the zero rectangle moved; a negative
	// level kept signed.
	CoordStruct const low{13 * 256 + 5, 7 * 256 + 250, 0};
	FoggedObjectClass * const bare = new FoggedObjectClass(FoggedObjectClass::OverlayTag{}, &low, 3, 4);
	Check("overlay: a bare cell", Is(bare->Bounds, 100, 24, 0, 0));
	Check("overlay: the level sign-extended", bare->Level == -3);
	Check("overlay: the bare cell's key", LastIndexed(KeyOverlay13, bare));
	delete bare;

	// A full vector it may not grow (a caller's block): left out of Array,
	// indexed all the same.
	DynamicVectorClass<FoggedObjectClass *> & array = FoggedObjectClass::Array;
	FoggedObjectClass ** const savedItems = array.Items;
	int const savedCount = array.Count;
	int const savedCapacity = array.Capacity;
	bool const savedAllocated = array.IsAllocated;
	FoggedObjectClass * lent[1] = {nullptr};
	array.Items = lent;
	array.Count = 1;
	array.Capacity = 1;
	array.IsAllocated = false;
	FoggedObjectClass * const outside = new FoggedObjectClass(FoggedObjectClass::OverlayTag{}, &where, 0, 0);
	Check("overlay: a full lent vector leaves it out", array.Count == 1 && lent[0] == nullptr && array.Items == lent);
	Check("overlay: indexed all the same", LastIndexed(KeyOverlay12, outside));
	array.Items = savedItems;
	array.Count = savedCount;
	array.Capacity = savedCapacity;
	array.IsAllocated = savedAllocated;
	delete outside;
}

// VERIFIES 0x4D0C40
void TestSmudge()
{
	int const listed = FoggedObjectClass::Array.Count;
	int const indexed = FoggedObjectClass::Index.IndexCount;
	CoordStruct const where{3112, 1992, 999};
	FoggedObjectClass * const fogged = new FoggedObjectClass(FoggedObjectClass::SmudgeTag{}, &where, 5, 2);
	Check("smudge: the fixed words", fogged->unknown_24 == -1 && fogged->Owner == nullptr && fogged->unknown_2C == 0
		&& fogged->unknown_74);
	Check("smudge: kind 0x1D", static_cast<int>(fogged->CoveredType) == 0x1D);
	Check("smudge: the smudge and frame at +0x54, +0x58", fogged->unknown_54 == 5 && fogged->unknown_58 == 2);
	Check("smudge: the cell's level", fogged->Level == 2);
	Check("smudge: X and Y given, Z the level's height", fogged->Location.X == 3112 && fogged->Location.Y == 1992
		&& fogged->Location.Z == 208);
	Check("smudge: no draw records", NoRecords(*fogged));
	// Screen: x (3112 * 60) / 2 + (1992 * -60) / 2 = 33600, / 256 = 131;
	// y (3112 + 1992) * 15 = 76560, / 256 = 299, less the rise 104 = 195.
	// Client (31, 155); the box (1, 140, 60, 30); + (100, 40).
	Check("smudge: 60 by 30 about the client point, moved by the view only", Is(fogged->Bounds, 101, 180, 60, 30));
	Check("smudge: listed and indexed", FoggedObjectClass::Array.Count == listed + 1 && LastListed(fogged)
		&& FoggedObjectClass::Index.IndexCount == indexed + 1 && LastIndexed(KeySmudge12, fogged));
	delete fogged;

	// Level -3: Z -312, rise int(-156 + 0.5) = -155. Screen x (3456 * 60 -
	// 1920 * 60) / 2 / 256 = 180, y (3456 + 1920) * 15 / 256 = 315 + 155 =
	// 470; client (80, 430); the box (50, 415); + (100, 40).
	CoordStruct const low{13 * 256 + 128, 7 * 256 + 128, 0};
	FoggedObjectClass * const sunk = new FoggedObjectClass(FoggedObjectClass::SmudgeTag{}, &low, 0, 0);
	Check("smudge: a negative level", sunk->Level == -3 && sunk->Location.Z == -312);
	Check("smudge: below the ground", Is(sunk->Bounds, 150, 455, 60, 30));
	Check("smudge: the key of (13, 7)", LastIndexed(KeySmudge13, sunk));
	delete sunk;
}

// VERIFIES 0x4D1370
void TestTerrain()
{
	TerrainTypeClass * const treeType = new TerrainTypeClass(); // never deleted
	Tree * const tree = new Tree(); // never deleted (no game; it is not listed)
	tree->Type = treeType;
	tree->Location = CoordStruct{12 * 256 + 128, 7 * 256 + 128, 55};
	tree->Render = RectangleStruct{70, 150, 33, 44};
	int const listed = FoggedObjectClass::Array.Count;
	int const indexed = FoggedObjectClass::Index.IndexCount;
	FoggedObjectClass * const fogged = new FoggedObjectClass(tree);
	Check("terrain: the fixed words", fogged->unknown_24 == -1 && fogged->Owner == nullptr && fogged->unknown_2C == 0
		&& fogged->unknown_54 == -1 && fogged->unknown_58 == 0 && fogged->unknown_74);
	Check("terrain: kind 0x24", static_cast<int>(fogged->CoveredType) == 0x24);
	Check("terrain: the object's location and its cell's level", fogged->Location.X == 12 * 256 + 128
		&& fogged->Location.Y == 7 * 256 + 128 && fogged->Location.Z == 55 && fogged->Level == 2);
	Check("terrain: slot 75 asked once, moved by the view only", tree->Asked == 1
		&& Is(fogged->Bounds, 170, 190, 33, 44));
	Check("terrain: one record, the list grown to 10", fogged->DrawRecords.Count == 1
		&& fogged->DrawRecords.Capacity == 10 && fogged->DrawRecords.IsAllocated);
	if (fogged->DrawRecords.Count == 1) {
		FoggedObjectClass::DrawRecord const & record = fogged->DrawRecords.Items[0];
		Check("terrain: the record {type, 0, false, 0}", record.Type == treeType && record.Frame == 0
			&& !record.Flag08 && record.Unknown0C == 0);
	}
	Check("terrain: listed and indexed", FoggedObjectClass::Array.Count == listed + 1 && LastListed(fogged)
		&& FoggedObjectClass::Index.IndexCount == indexed + 1 && LastIndexed(KeyTerrain12, fogged));
	delete fogged;

	// On the sunken cell, a rectangle with negative corner.
	tree->Location = CoordStruct{13 * 256 + 1, 7 * 256 + 1, 0};
	tree->Render = RectangleStruct{-120, -50, 5, 6};
	FoggedObjectClass * const low = new FoggedObjectClass(tree);
	Check("terrain: the level sign-extended", low->Level == -3);
	Check("terrain: the rectangle moved", Is(low->Bounds, -20, -10, 5, 6));
	delete low;
}

// VERIFIES 0x4D2980
void TestGetItem()
{
	using Records = VectorClass<FoggedObjectClass::DrawRecord>;
	ObjectTypeClass * const a = reinterpret_cast<ObjectTypeClass *>(static_cast<std::uintptr_t>(0x7000));
	ObjectTypeClass * const b = reinterpret_cast<ObjectTypeClass *>(static_cast<std::uintptr_t>(0x7100));
	FoggedObjectClass::DrawRecord buffer[4];
	auto const fill = [&]() {
		buffer[0] = FoggedObjectClass::DrawRecord{a, 1, false, 9};
		buffer[1] = FoggedObjectClass::DrawRecord{b, 12, true, -7};
		buffer[2] = FoggedObjectClass::DrawRecord{a, 3, true, 0};
		buffer[3] = FoggedObjectClass::DrawRecord{nullptr, -4, false, 1000};
	};
	// (The constructor builds the records of a caller's block: filled after.)
	Records records(2, buffer + 1);
	fill();
	FoggedObjectClass::DrawRecord const first = records.Records::GetItem(0);
	Check("GetItem: all four fields of item 0", first.Type == b && first.Frame == 12 && first.Flag08
		&& first.Unknown0C == -7);
	FoggedObjectClass::DrawRecord const third = records.Records::GetItem(2);
	Check("GetItem: past the capacity, unchecked", third.Type == nullptr && third.Frame == -4 && !third.Flag08
		&& third.Unknown0C == 1000);
	FoggedObjectClass::DrawRecord const before = records.Records::GetItem(-1);
	Check("GetItem: index -1, unchecked", before.Type == a && before.Frame == 1 && !before.Flag08
		&& before.Unknown0C == 9);
	records.IsInitialized = false;
	Check("GetItem: the flag not read", records.Records::GetItem(1).Frame == 3);
	records.Items = nullptr;
	// Slot 6 of the DynamicVectorClass vtable: the same entry.
	DynamicVectorClass<FoggedObjectClass::DrawRecord> list(4, buffer);
	fill();
	list.Count = 0;
	Records const & base = list;
	Check("GetItem: through the DynamicVectorClass vtable, past Count", base.GetItem(1).Unknown0C == -7
		&& base.GetItem(1).Flag08);
	list.Items = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the overlay and terrain types tell the rules when they go (w12a_typerules.h)
	SetUp();
	TestOverlay();
	TestSmudge();
	TestTerrain();
	TestGetItem();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
