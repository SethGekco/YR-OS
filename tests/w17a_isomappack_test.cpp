// The map's packed tile sections (wave 17a): the tile index adjustment for
// tile sets that grew (IsometricTileTypeClass::Adjust_Tile_Index), the
// [IsoMapPack5] writer and the readers of the five formats. Expected values
// by hand from the disassembly. The packed streams are made with the
// converted LCWPipe / LZOPipe (packing) and read back with LZOStraw; the
// map is the full 512 x 512 layout with a few real cells (the CellClass
// constructor is real).
// VERIFIES 0x544E30
// VERIFIES 0x56B3F0
// VERIFIES 0x56B5A0
// VERIFIES 0x56B780
// VERIFIES 0x56B8A0
// VERIFIES 0x56B9A0
// VERIFIES 0x56BAC0
#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "runtime/lcwpipe.h"
#include "runtime/lzopipe.h"
#include "runtime/pipe.h"
#include "runtime/straw.h"

#include <cstdio>
#include <cstring>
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

using Bytes = std::vector<unsigned char>;

// A straw over bytes in memory.
class MemStraw : public Straw
{
public:
	explicit MemStraw(Bytes data) : Data(std::move(data)) {}

	int Get(void * buffer, int length) override
	{
		int const left = static_cast<int>(Data.size()) - At;
		int const count = length < left ? length : left;
		if (count > 0) {
			std::memcpy(buffer, Data.data() + At, static_cast<size_t>(count));
			At += count;
		}
		return count;
	}

	Bytes Data;
	int At = 0;
};

// A pipe that keeps what is put into it.
class Sink : public Pipe
{
public:
	int Put(void const * source, int length) override
	{
		auto const * bytes = static_cast<unsigned char const *>(source);
		Data.insert(Data.end(), bytes, bytes + length);
		return length;
	}

	Bytes Data;
};

// `raw` packed as the readers expect it.
template <typename Packer>
Bytes Pack(Bytes const & raw)
{
	Sink sink;
	Packer packer(0, 0x2000);
	packer.Put_To(&sink);
	packer.Put(raw.data(), static_cast<int>(raw.size()));
	packer.Flush();
	return sink.Data;
}

// `packed` unpacked by an LZOStraw.
Bytes UnpackLZO(Bytes const & packed)
{
	MemStraw source(packed);
	LZOStraw unpack(1, 0x2000);
	unpack.Get_From(&source);
	Bytes out(4096);
	int const got = unpack.Get(out.data(), static_cast<int>(out.size()));
	out.resize(static_cast<size_t>(got > 0 ? got : 0));
	return out;
}

void Short(Bytes & out, int value)
{
	out.push_back(static_cast<unsigned char>(value & 0xFF));
	out.push_back(static_cast<unsigned char>((value >> 8) & 0xFF));
}

void Int(Bytes & out, int value)
{
	Short(out, value & 0xFFFF);
	Short(out, (value >> 16) & 0xFFFF);
}

// The full layout with no cells; Put places a real cell.
struct World
{
	World()
		: Pointers(0x40000, nullptr), SavedItems(MapClass::Instance.Cells.Items),
		  SavedCapacity(MapClass::Instance.Cells.Capacity), SavedRect(MapClass::Instance.MapRect)
	{
		MapClass::Instance.Cells.Items = Pointers.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Pointers.size());
		MapClass::Instance.MapRect = RectangleStruct{0, 0, 10, 10};
	}

	~World()
	{
		for (CellClass * cell : Made) {
			delete cell;
		}
		MapClass::Instance.Cells.Items = SavedItems;
		MapClass::Instance.Cells.Capacity = SavedCapacity;
		MapClass::Instance.MapRect = SavedRect;
	}

	CellClass * Put(int x, int y, int index = -1)
	{
		auto * const cell = new CellClass;
		cell->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		Pointers[static_cast<size_t>(index >= 0 ? index : y * 512 + x)] = cell;
		Made.push_back(cell);
		return cell;
	}

	World(World const &) = delete;
	World & operator=(World const &) = delete;

	std::vector<CellClass *> Pointers;
	std::vector<CellClass *> Made;
	CellClass ** SavedItems;
	int SavedCapacity;
	RectangleStruct SavedRect;
};

// Lends TileInserts `inserts` for the scope.
struct Inserts
{
	explicit Inserts(std::vector<IsometricTileTypeClass::TileInsertType *> list) : List(std::move(list))
	{
		auto & vector = IsometricTileTypeClass::TileInserts;
		SavedItems = vector.Items;
		SavedCount = vector.Count;
		vector.Items = List.data();
		vector.Count = static_cast<int>(List.size());
	}

	~Inserts()
	{
		auto & vector = IsometricTileTypeClass::TileInserts;
		vector.Items = SavedItems;
		vector.Count = SavedCount;
	}

	std::vector<IsometricTileTypeClass::TileInsertType *> List;
	IsometricTileTypeClass::TileInsertType ** SavedItems;
	int SavedCount;
};

void TestAdjust()
{
	IsometricTileTypeClass::TileInsertType first{10, 5};
	IsometricTileTypeClass::TileInsertType second{20, 3};
	{
		Inserts lent({&first, &second});
		auto const adjust = IsometricTileTypeClass::Adjust_Tile_Index;
		Check("adjust: 0xFFFF as it is", adjust(0xFFFF) == 0xFFFF);
		Check("adjust: below the first insert", adjust(9) == 9);
		Check("adjust: at the first", adjust(10) == 15);
		Check("adjust: between", adjust(19) == 24);
		Check("adjust: at the second (the saved index compared)", adjust(20) == 28);
		Check("adjust: past both", adjust(100) == 108);
		Check("adjust: negative passes no insert", adjust(-1) == -1);
	}
	{
		// Out of order: the walk stops at the first insert past the index.
		IsometricTileTypeClass::TileInsertType early{5, 2};
		Inserts lent({&first, &early});
		Check("adjust: stops at the first insert past it", IsometricTileTypeClass::Adjust_Tile_Index(7) == 7);
		Check("adjust: both when past both", IsometricTileTypeClass::Adjust_Tile_Index(12) == 19);
	}
	{
		Inserts lent({});
		Check("adjust: no inserts", IsometricTileTypeClass::Adjust_Tile_Index(42) == 42);
	}
}

void TestWrite()
{
	World world;
	// Written: a tile (6,6); no tile but level 1 (8,5); at the far edge
	// (15,15: X + Y = Width + 2 * Height).
	CellClass * const tiled = world.Put(6, 6);
	tiled->IsoTileTypeIndex = 7;
	tiled->SubTileIndex = 2;
	tiled->Level = 3;
	tiled->IsIceGrowthAllowed = true;
	CellClass * const raised = world.Put(8, 5);
	raised->Level = 1;
	CellClass * const edge = world.Put(15, 15);
	edge->IsoTileTypeIndex = 9;
	edge->SubTileIndex = 4;
	edge->Level = 5;
	// Passed over: no tile and level 0; no tile and level -1 (signed); the
	// diamond's four sides; the vector's first entry (a cell that would
	// pass otherwise); InvalidCell in the vector.
	world.Put(7, 5);
	world.Put(9, 5)->Level = -1;
	world.Put(3, 3)->IsoTileTypeIndex = 4;
	world.Put(25, 5)->IsoTileTypeIndex = 4;
	world.Put(5, 25)->IsoTileTypeIndex = 4;
	world.Put(16, 16)->IsoTileTypeIndex = 4;
	world.Put(6, 7, 0)->IsoTileTypeIndex = 4;
	MapClass::InvalidCell.MapCoords = CellStruct{6, 8};
	MapClass::InvalidCell.IsoTileTypeIndex = 4;
	world.Pointers[5] = &MapClass::InvalidCell;

	Sink sink;
	int const answer = MapClass::Instance.Write_IsoMapPack5(&sink);
	world.Pointers[5] = nullptr;
	MapClass::InvalidCell.IsoTileTypeIndex = 0xFFFF;
	Check("write: the answer is every byte the sink took", answer == static_cast<int>(sink.Data.size()) && answer > 0);
	Check("write: the pipe unchained from the sink", sink.ChainFrom == nullptr);

	Bytes expected;
	Short(expected, 8);
	Short(expected, 5);
	Int(expected, 0xFFFF);
	expected.insert(expected.end(), {0, 1, 0});
	Short(expected, 6);
	Short(expected, 6);
	Int(expected, 7);
	expected.insert(expected.end(), {2, 3, 1});
	Short(expected, 15);
	Short(expected, 15);
	Int(expected, 9);
	expected.insert(expected.end(), {4, 5, 0});
	Int(expected, 0);
	Bytes const raw = UnpackLZO(sink.Data);
	Check("write: three entries in cell order and the end mark", raw == expected);
}

// The entries of the list formats (6 bytes after the position; 7 with
// `ice`): (6,6) tile 12, sub 3, level 4 (ice 1); a position the map lacks
// (40,40) with bytes to drop; (8,5) no tile, level 1; the end mark.
Bytes ListEntries(bool ice)
{
	Bytes raw;
	Short(raw, 6);
	Short(raw, 6);
	Int(raw, 12);
	raw.insert(raw.end(), {3, 4});
	if (ice) {
		raw.push_back(1);
	}
	Short(raw, 40);
	Short(raw, 40);
	raw.insert(raw.end(), {0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA});
	if (ice) {
		raw.push_back(0xAA);
	}
	Short(raw, 8);
	Short(raw, 5);
	Int(raw, 0xFFFF);
	raw.insert(raw.end(), {0, 1});
	if (ice) {
		raw.push_back(0);
	}
	Int(raw, 0);
	return raw;
}

void CheckList(char const * name, CellClass const * tiled, CellClass const * raised, bool ice)
{
	char what[96];
	std::snprintf(what, sizeof what, "%s: the tile adjusted (12 + 5), sub, level", name);
	Check(what, tiled->IsoTileTypeIndex == 17 && tiled->SubTileIndex == 3 && tiled->Level == 4);
	std::snprintf(what, sizeof what, "%s: the bytes of the missing position dropped", name);
	Check(what, raised->IsoTileTypeIndex == 0xFFFF && raised->SubTileIndex == 0 && raised->Level == 1);
	std::snprintf(what, sizeof what, "%s: ice growth", name);
	Check(what, tiled->IsIceGrowthAllowed == ice && !raised->IsIceGrowthAllowed);
	std::snprintf(what, sizeof what, "%s: InvalidCell constructed afresh (upper flags kept)", name);
	Check(what, MapClass::InvalidCell.IsoTileTypeIndex == 0xFFFF && MapClass::InvalidCell.MapCoords.X == 0
		&& MapClass::InvalidCell.MapCoords.Y == 0 && MapClass::InvalidCell.Flags == 0xFF800000u);
}

// A reader of the list formats over `source`.
using ListReader = bool (MapClass::*)(Straw *);

void TestList(char const * name, ListReader reader, Bytes const & stream, bool ice)
{
	IsometricTileTypeClass::TileInsertType insert{10, 5};
	Inserts lent({&insert});
	World world;
	CellClass * const tiled = world.Put(6, 6);
	CellClass * const raised = world.Put(8, 5);
	tiled->IsIceGrowthAllowed = false;
	raised->IsIceGrowthAllowed = false;
	MapClass::InvalidCell.IsoTileTypeIndex = 77;
	MapClass::InvalidCell.Flags = 0xFF800001u;
	MemStraw source(stream);
	bool const answer = (MapClass::Instance.*reader)(&source);
	char what[96];
	std::snprintf(what, sizeof what, "%s: true", name);
	Check(what, answer);
	CheckList(name, tiled, raised, ice);
	MapClass::InvalidCell.Flags = 0;
}

void TestLists()
{
	TestList("pack2 (LCW)", &MapClass::Read_IsoMapPack2, Pack<LCWPipe>(ListEntries(false)), false);
	TestList("pack3 (plain)", &MapClass::Read_IsoMapPack3, ListEntries(false), false);
	TestList("pack4 (LZO)", &MapClass::Read_IsoMapPack4, Pack<LZOPipe>(ListEntries(false)), false);
	TestList("pack5 (LZO)", &MapClass::Read_IsoMapPack5, Pack<LZOPipe>(ListEntries(true)), true);

	// A source that runs dry without the end mark: the position is cleared
	// before each read, so the list ends.
	{
		World world;
		CellClass * const tiled = world.Put(6, 6);
		Bytes raw;
		Short(raw, 6);
		Short(raw, 6);
		Int(raw, 3);
		raw.insert(raw.end(), {1, 2});
		MemStraw source(raw);
		Check("pack3 dry: ends", MapClass::Instance.Read_IsoMapPack3(&source));
		Check("pack3 dry: the entry read", tiled->IsoTileTypeIndex == 3 && tiled->SubTileIndex == 1 && tiled->Level == 2);
		MemStraw empty(Bytes{});
		Check("pack3 empty: ends at once", MapClass::Instance.Read_IsoMapPack3(&empty));
	}

	// Round trip: what Write_IsoMapPack5 writes, Read_IsoMapPack5 reads.
	{
		Sink sink;
		{
			World world;
			CellClass * const cell = world.Put(9, 9);
			cell->IsoTileTypeIndex = 21;
			cell->SubTileIndex = 6;
			cell->Level = 2;
			cell->IsIceGrowthAllowed = true;
			MapClass::Instance.Write_IsoMapPack5(&sink);
		}
		World world;
		CellClass * const cell = world.Put(9, 9);
		MemStraw source(sink.Data);
		MapClass::Instance.Read_IsoMapPack5(&source);
		Check("round trip", cell->IsoTileTypeIndex == 21 && cell->SubTileIndex == 6 && cell->Level == 2
			&& cell->IsIceGrowthAllowed);
	}
}

void TestFirst()
{
	IsometricTileTypeClass::TileInsertType insert{10, 5};
	Inserts lent({&insert});
	World world;
	CellClass * const tiled = world.Put(6, 6);      // step 6 * 128 + 6
	CellClass * const none = world.Put(127, 127);   // the last step
	CellClass * const outside = world.Put(6, 200);  // not one of the 128 x 128
	outside->IsoTileTypeIndex = 55;
	outside->Level = 9;
	MapClass::InvalidCell.IsoTileTypeIndex = 77;

	Bytes raw(0x10000, 0);
	int const step = 6 * 128 + 6;
	raw[static_cast<size_t>(2 * step)] = 12;
	raw[static_cast<size_t>(2 * 0x3FFF)] = 0xFF;
	raw[static_cast<size_t>(2 * 0x3FFF + 1)] = 0xFF;
	raw[static_cast<size_t>(0x8000 + step)] = 3;
	raw[static_cast<size_t>(0xC000 + step)] = 4;
	raw[static_cast<size_t>(0xC000 + 0x3FFF)] = 0xFE;
	MemStraw source(Pack<LCWPipe>(raw));
	Check("pack1: true", MapClass::Instance.Read_IsoMapPack(&source));
	Check("pack1: the tile (2 bytes, adjusted), sub, level", tiled->IsoTileTypeIndex == 17 && tiled->SubTileIndex == 3
		&& tiled->Level == 4);
	Check("pack1: 0xFFFF stays", none->IsoTileTypeIndex == 0xFFFF && none->Level == -2);
	Check("pack1: rows past 127 untouched", outside->IsoTileTypeIndex == 55 && outside->Level == 9);
	Check("pack1: InvalidCell constructed afresh", MapClass::InvalidCell.IsoTileTypeIndex == 0xFFFF);

	// A short stream: the tile words not read keep 0xFFFF; the cell before
	// the cut gets its word.
	Bytes cut(2 * step + 2, 0);
	cut[static_cast<size_t>(2 * step)] = 30;
	tiled->IsoTileTypeIndex = 1;
	none->IsoTileTypeIndex = 1;
	MemStraw shortSource(Pack<LCWPipe>(cut));
	MapClass::Instance.Read_IsoMapPack(&shortSource);
	Check("pack1 short: the last word read", tiled->IsoTileTypeIndex == 35);
	Check("pack1 short: past the end 0xFFFF", none->IsoTileTypeIndex == 0xFFFF);
}

} // namespace

int main()
{
	TestAdjust();
	TestWrite();
	TestLists();
	TestFirst();
	MapClass::InvalidCell.MapCoords = CellStruct{0, 0};
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_isomappack: all passed\n");
	return 0;
}
