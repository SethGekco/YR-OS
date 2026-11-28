// The tile classes' constructors (wave 17a): IsometricTileTypeClass's
// (YRpp's five arguments) and IsometricTileClass's (a type index and a
// cell), on the wave 10a world. Expected values by hand from the
// disassembly.
// VERIFIES 0x5447C0
// VERIFIES 0x543780
#include "w10a_world.h"

#include "isotile/isometrictileclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "object/pointerexpirednotification.h"

#include <cstring>
#include <string>

using namespace W10a;

namespace {

bool Listed(IsometricTileTypeClass * type)
{
	return IsometricTileTypeClass::Array.FindItemIndex(type) != -1;
}

bool Notified(AbstractClass * object)
{
	return PointerExpiredNotification::NotifyInvalidType.Array.FindItemIndex(object) != -1;
}

void TestType()
{
	int const before = IsometricTileTypeClass::Array.Count;
	// The tile types live on, as the executable's do.
	IsometricTileTypeClass * const type = new IsometricTileTypeClass(7, 0x1BF, 0x302, "CLEAR01", false);
	Check("type: last in Array", IsometricTileTypeClass::Array.Count == before + 1
		&& IsometricTileTypeClass::Array.Items[before] == type);
	Check("type: on the invalid-type list", Notified(type));
	Check("type: the id and the name", std::strcmp(type->ID, "CLEAR01") == 0 && std::strcmp(type->Name, "CLEAR01") == 0);
	Check("type: index and marble madness 0xFFFF", type->ArrayIndex == 7 && type->MarbleMadnessTile == 0xFFFF
		&& type->NonMarbleMadnessTile == 0xFFFF && type->unknown_2A0 == 0);
	Check("type: the low bytes of the second and third", type->unknown_2DC == 0xBF && type->unknown_2EC == 0x02);
	Check("type: the -1 fields", type->ToSnowTheater == -1 && type->ToTemperateTheater == -1
		&& type->TileAnimIndex == -1 && type->TileAttachesTo == -1);
	Check("type: the zero fields", type->TileOffset.X == 0 && type->TileOffset.Y == 0 && type->TileZAdjust == 0
		&& type->NextVariant == nullptr && type->CellsAcross == 0 && type->CellsDown == 0 && type->unknown_308 == 0
		&& type->FileName[0] == 0);
	Check("type: one variant, placeable, burrowable", type->VariantCount == 1 && type->AllowToPlace
		&& type->AllowBurrowing && !type->AllowTiberium && !type->Morphable && !type->ShadowCaster
		&& !type->RequiredByRMG && !type->DemandLoad);
	Check("type: no cell colours, growing by ten", type->CellColors.Count == 0 && type->CellColors.Items == nullptr
		&& type->CellColors.CapacityIncrement == 10 && type->CellColors.IsInitialized);
	Check("type: the object type's flags", type->RadarInvisible && !type->Selectable && !type->LegalTarget
		&& type->Insignificant && type->Immune && !type->AllowCellContent);

	// Unlisted: on the notification list only.
	IsometricTileTypeClass * const hidden = new IsometricTileTypeClass(8, -65, 0, "HIDDEN", true);
	Check("type: unlisted", !Listed(hidden) && Notified(hidden) && IsometricTileTypeClass::Array.Count == before + 1);
	Check("type: -65's low byte", hidden->unknown_2DC == 0xBF);

	// The name: 48 characters at most; none for a null name (the id is
	// the object's address, ObjectTypeClass's).
	std::string const longName(60, 'N');
	IsometricTileTypeClass * const named = new IsometricTileTypeClass(9, 0, 0, longName.c_str(), true);
	Check("type: 48 characters of name, 24 of id", std::strlen(named->Name) == 48 && std::strlen(named->ID) == 24);
	IsometricTileTypeClass * const nameless = new IsometricTileTypeClass(10, 0, 0, nullptr, true);
	Check("type: null, no name", nameless->Name[0] == 0 && std::strlen(nameless->ID) == 8);
}

void TestTile()
{
	int const typeIndex = IsometricTileTypeClass::Array.Count;
	IsometricTileTypeClass * const type = new IsometricTileTypeClass(typeIndex, 0, 0, "TILE", false);
	int const before = IsometricTileClass::Array.Count;

	// On the map: the cell's centre on the ground, out of limbo, marked
	// down, then listed. The type has no picture, so the tile's own Mark
	// (0x543330, converted in wave 24a) refuses at once: not on the map,
	// and the tile is kept (with a picture it writes the cells and deletes
	// itself: tests/w24a_isotile_test.cpp).
	IsometricTileClass * const placed = new IsometricTileClass(typeIndex, CellStruct{5, 6});
	Check("tile: the type by index", placed->Type == type);
	Check("tile: at the cell's centre", placed->Location.X == 5 * 256 + 128 && placed->Location.Y == 6 * 256 + 128
		&& placed->Location.Z == 0);
	Check("tile: out of limbo, not on the map (no picture)", !placed->InLimbo && !placed->IsOnMap);
	Check("tile: listed", IsometricTileClass::Array.Count == before + 1 && IsometricTileClass::Array.Items[before] == placed);

	// The zero cell: left where ObjectClass's constructor put it.
	IsometricTileClass * const loose = new IsometricTileClass(typeIndex, CellStruct{0, 0});
	Check("tile: the zero cell, in limbo, off the map", loose->Type == type && loose->InLimbo && !loose->IsOnMap
		&& loose->Location.X == 0 && loose->Location.Y == 0);
	Check("tile: listed too", IsometricTileClass::Array.Count == before + 2 && IsometricTileClass::Array.Items[before + 1] == loose);
	// Row 0 is a real cell other than the zero one.
	IsometricTileClass * const edge = new IsometricTileClass(typeIndex, CellStruct{0, 3});
	Check("tile: (0, 3) placed", !edge->InLimbo && edge->Location.X == 128 && edge->Location.Y == 3 * 256 + 128);
}

} // namespace

int main()
{
	World world;
	TestType();
	TestTile();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_isotile: all passed\n");
	return 0;
}
