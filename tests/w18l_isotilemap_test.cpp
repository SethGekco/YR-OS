// IsometricTileTypeClass's tile files for a map (wave 18, lower range):
// the use counts the map's cells give the tiles, the files read and freed,
// and the counts emptied.
//
// Expected values by hand from the disassembly, on the wave 10a world (16
// by 16 cells, all without a tile). The cells the map's walk visits are
// collected first with the walk itself (MapClass::CellIteratorNext, the
// converted callee) and four of them are given tiles; every other visited
// cell counts for the clear tile. The variant of a cell whose tile has no
// flag 4 is CellClass::GetTileVariant's answer (asked again by the test).
// The tile files are written to the working directory: one cell each, the
// first with flag 4 on its cell picture. Game::CallBack (a seam) is
// counted, not checked: the system clock decides when it runs. Debug::Log
// leaves nothing to read.
// VERIFIES 0x546DA0
// VERIFIES 0x547110
#include "w12n_common.h"
#include "w19l_callbackprobe.h"

#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "runtime/pending.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <vector>

using namespace W12n;

namespace {

void PutDword(std::vector<unsigned char> & bytes, std::size_t at, unsigned value)
{
	bytes[at] = static_cast<unsigned char>(value);
	bytes[at + 1] = static_cast<unsigned char>(value >> 8);
	bytes[at + 2] = static_cast<unsigned char>(value >> 16);
	bytes[at + 3] = static_cast<unsigned char>(value >> 24);
}

// A tile file of one 60 x 30 cell whose picture's header starts at 0x14
// with `flags`; 0x48 bytes.
void WriteTileFile(char const * name, unsigned flags)
{
	std::vector<unsigned char> bytes(0x48, 0);
	PutDword(bytes, 0x00, 1);
	PutDword(bytes, 0x04, 1);
	PutDword(bytes, 0x08, 60);
	PutDword(bytes, 0x0C, 30);
	PutDword(bytes, 0x10, 0x14);
	PutDword(bytes, 0x14 + 0x24, flags);
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write %s\n", name);
		++failures;
		return;
	}
	std::fwrite(bytes.data(), 1, bytes.size(), file);
	std::fclose(file);
}

char const Plain[] = "w18l_isoa.tmp";
char const Flagged[] = "w18l_isof.tmp";

void Tile(IsometricTileTypeClass & tile, char const * file, int variants)
{
	tile.DemandLoad = true;
	std::strcpy(tile.FileName, file);
	tile.VariantCount = variants;
}

bool Loaded(IsometricTileTypeClass const & tile)
{
	return tile.Image != nullptr && tile.ImageAllocated;
}

bool Empty(IsometricTileTypeClass const & tile)
{
	return tile.Image == nullptr && !tile.ImageAllocated;
}

void TestTiles()
{
	WriteTileFile(Plain, 0);
	WriteTileFile(Flagged, 4);

	// The tiles: 0 clear; 1 rock, two variants, its file with flag 4; 2
	// road, wanted by the map generator; 3 unused with a file of its own
	// already; 4 no file name; 5 not loaded on demand; 6 two variants
	// without flag 4.
	IsometricTileTypeClass clear;
	IsometricTileTypeClass rock;
	IsometricTileTypeClass rockB;
	IsometricTileTypeClass road;
	IsometricTileTypeClass unused;
	IsometricTileTypeClass nameless;
	IsometricTileTypeClass fixed;
	IsometricTileTypeClass sand;
	IsometricTileTypeClass sandB;
	Tile(clear, Plain, 1);
	Tile(rock, Flagged, 2);
	Tile(rockB, Plain, 2);
	rock.NextVariant = &rockB;
	Tile(road, Plain, 1);
	road.RequiredByRMG = true;
	Tile(unused, Plain, 1);
	unused.Image = static_cast<SHPStruct *>(::operator new(16));
	unused.ImageAllocated = true;
	Tile(nameless, "", 1);
	Tile(fixed, Plain, 1);
	fixed.DemandLoad = false;
	Tile(sand, Plain, 2);
	Tile(sandB, Plain, 2);
	sand.NextVariant = &sandB;

	IsometricTileTypeClass * items[7] = {&clear, &rock, &road, &unused, &nameless, &fixed, &sand};
	LentArray<IsometricTileTypeClass *> lent(IsometricTileTypeClass::Array, items, 7);
	int const savedClear = IsometricTileTypeClass::ClearTile;
	IsometricTileTypeClass::ClearTile = 0;
	int callbacks = 0;
	CallBackProbe::Probe callback([&]() { ++callbacks; });

	// The visited cells.
	MapClass & map = MapClass::Instance;
	std::vector<CellClass *> visited;
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		visited.push_back(cell);
	}
	int const n = static_cast<int>(visited.size());
	if (n < 6) {
		std::printf("FAIL the walk visits %d cells\n", n);
		++failures;
		return;
	}
	// Rock with bit 13: its second variant; rock without: the first; sand:
	// GetTileVariant's variant (above 1: taken modulo 2); an index past
	// the array: the clear tile.
	visited[0]->IsoTileTypeIndex = 1;
	visited[0]->Flags = 1u << 13;
	visited[1]->IsoTileTypeIndex = 1;
	visited[1]->Flags = 0;
	visited[2]->IsoTileTypeIndex = 6;
	visited[3]->IsoTileTypeIndex = 999;
	int const sandVariant = visited[2]->GetTileVariant(6, 2) % 2;
	IsometricTileTypeClass & sandUsed = sandVariant == 1 ? sandB : sand;
	IsometricTileTypeClass & sandIdle = sandVariant == 1 ? sand : sandB;

	IsometricTileTypeClass::LoadMapTiles(false, false);
	CheckIs("counts: the clear tile, every other cell", clear.unknown_308, n - 3);
	Check("counts: rock, one cell each variant", rock.unknown_308 == 1 && rockB.unknown_308 == 1);
	Check("counts: sand, the variant GetTileVariant picks", sandUsed.unknown_308 == 1 && sandIdle.unknown_308 == 0);
	Check("counts: the rest none", road.unknown_308 == 0 && unused.unknown_308 == 0 && nameless.unknown_308 == 0
		&& fixed.unknown_308 == 0);
	// Files: the used tiles' read (rock's and sand's already while their
	// flag 4 was asked), the unused ones' freed, nothing for no name or no
	// demand loading.
	Check("files: clear, rock and its variant read", Loaded(clear) && Loaded(rock) && Loaded(rockB));
	// Sand's first file was read for its flag; it is freed again when the
	// cell shows the second variant.
	Check("files: sand's first kept only when used", sandVariant == 1 ? Empty(sand) : Loaded(sand));
	Check("files: sand's second only when used", sandVariant == 1 ? Loaded(sandB) : Empty(sandB));
	Check("files: the unused tile's freed", Empty(unused));
	Check("files: the generator's tile not read", Empty(road));
	Check("files: no name, no demand: untouched", Empty(nameless) && Empty(fixed));

	// Again for the map generator: the counts are not emptied first, the
	// generator's tile is read.
	IsometricTileTypeClass::LoadMapTiles(false, true);
	CheckIs("rmg: counts added again", clear.unknown_308, 2 * (n - 3));
	Check("rmg: rock doubled", rock.unknown_308 == 2 && rockB.unknown_308 == 2);
	Check("rmg: the generator's tile read", Loaded(road));

	// Emptied along the chains.
	IsometricTileTypeClass::ClearUseCounts();
	Check("clear: every count 0, the variants' too", clear.unknown_308 == 0 && rock.unknown_308 == 0
		&& rockB.unknown_308 == 0 && sand.unknown_308 == 0 && sandB.unknown_308 == 0 && road.unknown_308 == 0);

	// All: no counting, every file read, none freed.
	visited[0]->IsoTileTypeIndex = 3;
	IsometricTileTypeClass::LoadMapTiles(true, false);
	Check("all: nothing counted", clear.unknown_308 == 0 && unused.unknown_308 == 0 && rock.unknown_308 == 0);
	Check("all: every file read", Loaded(clear) && Loaded(rock) && Loaded(rockB) && Loaded(road) && Loaded(unused)
		&& Loaded(sand) && Loaded(sandB));
	Check("all: no name, no demand: untouched", Empty(nameless) && Empty(fixed));

	// Without the generator: its tile is freed now; the cell given tile 3
	// keeps that one.
	IsometricTileTypeClass::LoadMapTiles(false, false);
	CheckIs("again: tile 3 used once", unused.unknown_308, 1);
	Check("again: the generator's tile freed, tile 3 kept", Empty(road) && Loaded(unused));
	Check("again: rock's second variant now unused and freed", rock.unknown_308 == 1 && Empty(rockB));
	std::printf("w18l_isotilemap: %d callback(s) while loading\n", callbacks);

	for (CellClass * cell : visited) {
		cell->IsoTileTypeIndex = 0xFFFF;
		cell->Flags = 0;
	}
	IsometricTileTypeClass::ClearTile = savedClear;
	// The variants are locals: cut the links, or the first tile's
	// destructor (real since wave 20a) deletes them.
	rock.NextVariant = nullptr;
	sand.NextVariant = nullptr;
	std::remove(Plain);
	std::remove(Flagged);
}

} // namespace

int main()
{
	World world;
	TestTiles();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_isotilemap: all passed\n");
	return 0;
}
