// IsometricTileTypeClass's slots 32 and 35 (0x549AA0 SpawnAtMapCoords,
// 0x549AE0 CreateObject) and the empty CellClass::ChainReaction
// (0x489270; wave 21b lower range), on the wave 10a world. Expected values
// by hand from the disassembly.
// VERIFIES 0x549AA0
// VERIFIES 0x549AE0
// VERIFIES 0x489270
#include "w10a_world.h"

#include "cell/cellclass.h"
#include "isotile/isometrictileclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "runtime/fixes.h"

#include <cstring>

using namespace W10a;

namespace {

void TestSpawn(World & world)
{
	world.Reset();
	// Tile types live on, as the executable's do; this one is listed at the
	// index it says.
	int const typeIndex = IsometricTileTypeClass::Array.Count;
	IsometricTileTypeClass * const type = new IsometricTileTypeClass(typeIndex, 0, 0, "W21LSPAWN", false);
	int const before = IsometricTileClass::Array.Count;

	// A tile of the type's own index at the cell's centre, out of limbo
	// but not on the map (the type has no picture: the tile's Mark,
	// 0x543330 since wave 24a, refuses and keeps the tile); the
	// owner is not asked.
	CellStruct cell{5, 6};
	bool const spawned = type->SpawnAtMapCoords(&cell, nullptr);
	Check("spawn: true", spawned);
	Check("spawn: one tile listed", IsometricTileClass::Array.Count == before + 1);
	if (IsometricTileClass::Array.Count == before + 1) {
		IsometricTileClass * const tile = IsometricTileClass::Array.Items[before];
		Check("spawn: the type", tile->Type == type);
		Check("spawn: at the cell's centre", tile->Location.X == 5 * 256 + 128
			&& tile->Location.Y == 6 * 256 + 128 && tile->Location.Z == 0);
		Check("spawn: out of limbo, not on the map (no picture)", !tile->InLimbo && !tile->IsOnMap);
	}

	// The zero cell: a tile all the same, left in limbo.
	CellStruct zero{0, 0};
	Check("spawn at the zero cell: true", type->SpawnAtMapCoords(&zero, nullptr));
	Check("spawn at the zero cell: listed, in limbo", IsometricTileClass::Array.Count == before + 2
		&& IsometricTileClass::Array.Items[before + 1]->InLimbo);
}

void TestCreate(World & world)
{
	world.Reset();
	int const typeIndex = IsometricTileTypeClass::Array.Count;
	IsometricTileTypeClass * const type = new IsometricTileTypeClass(typeIndex, 0, 0, "W21LMAKE", false);
	int const before = IsometricTileClass::Array.Count;

	// Not demand-loaded: no load, a tile at the zero cell (0xAA105C), in
	// limbo, off the map.
	type->CellsAcross = 5;
	ObjectClass * const object = type->CreateObject(nullptr);
	Check("create: an object", object != nullptr);
	Check("create: a listed tile of the type", IsometricTileClass::Array.Count == before + 1
		&& IsometricTileClass::Array.Items[before] == object
		&& IsometricTileClass::Array.Items[before]->Type == type);
	Check("create: in limbo at nowhere", object->InLimbo && !object->IsOnMap
		&& object->Location.X == 0 && object->Location.Y == 0 && object->Location.Z == 0);
	Check("create: not loaded", !type->ImageAllocated && type->CellsAcross == 5);

	// Demand-loaded with an image already: no load.
	type->DemandLoad = true;
	alignas(4) unsigned char bytes[16] = {}; // SHPStruct is opaque; never read here
	SHPStruct * const image = reinterpret_cast<SHPStruct *>(bytes);
	type->Image = image;
	type->CreateObject(nullptr);
	Check("create, image there: not loaded", !type->ImageAllocated && type->CellsAcross == 5
		&& type->Image == image);
	Check("create, image there: a tile", IsometricTileClass::Array.Count == before + 2);

	// Demand-loaded without one: LoadTileFile (0x547020) first. The file
	// is not there: the executable reads a header past the empty block
	// (garbage); under FIX IsoTileFileBounds no image, the cell counts 0,
	// the block marked owned.
	if constexpr (Fixes::Enabled) {
		type->Image = nullptr;
		std::strcpy(type->FileName, "W21LNONE.TEM");
		type->CreateObject(nullptr);
		Check("create, no image: loaded (fix)", type->ImageAllocated && type->CellsAcross == 0 && type->CellsDown == 0);
		Check("create, no image: a tile (fix)", IsometricTileClass::Array.Count == before + 3);
	}
}

void TestChainReaction(World & world)
{
	world.Reset();
	CellClass & cell = world.At(4, 4);
	cell.OverlayTypeIndex = 3;
	cell.OverlayData = 2;
	unsigned char before[sizeof(CellClass)];
	std::memcpy(before, &cell, sizeof(CellClass));
	CellStruct const coords{4, 4};
	CellClass::ChainReaction(&coords);
	Check("chain reaction: the cell unchanged", std::memcmp(before, &cell, sizeof(CellClass)) == 0);
	CellClass::ChainReaction(nullptr);
	Check("chain reaction: null asks nothing", true);
}

} // namespace

int main()
{
	static World world;
	TestSpawn(world);
	TestCreate(world);
	TestChainReaction(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
