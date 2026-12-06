// IsometricTileClass's destructor body (0x543880, wave 27 batch b14; the
// deleting destructor 0x543B10 around it is pinned by
// tests/w24a_isotile_test.cpp), on the wave 10a world with the tile types
// of that test. Expected values by hand from the disassembly, in order:
// the four vtables; AnnounceExpiredPointer(this, true) (0x7258D0, seen by
// a listener of the object list, which finds the tile not yet in limbo);
// in a game (0xA8E9A0) and out of limbo (+0x81) Limbo's steps through the
// class's own slots (Deselect slot 84, Disappear(true) slot 55, Mark(Up)
// slot 73: the cells it shows lose it), InLimbo set and NeedsRedraw
// (+0x80) cleared; Disappear, ObjectClass's, announces the tile again; Type (+0xAC) cleared; one entry of the tile removed
// from IsometricTileClass::Array (0x87F750, the search through slot 4,
// the rest moved down) and one from the type-pointer list (0xB0F670,
// likewise); then ObjectClass's destructor (0x5F3B80), which removes one
// more from the type-pointer list. A tile listed more than once keeps its
// other entries (they are taken out by hand after the check). (ObjectClass's
// constructor lists every object once in the object list and once in the
// type-pointer list, the listener too.)
// VERIFIES 0x543880
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "isotile/isometrictileclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "object/pointerexpirednotification.h"

#include <cstdio>
#include <string>

using namespace W10a;

namespace {

TileFile Shared(4);

// A listener of the object list: what it was told, and whether the tile
// was in limbo then.
struct Listener : FakeObject
{
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		if (object == Watched) {
			++Told;
			Removed = removed;
			InLimboThen = static_cast<IsometricTileClass *>(object)->InLimbo;
		}
	}
	AbstractClass * Watched = nullptr;
	int Told = 0;
	bool Removed = false;
	bool InLimboThen = true;
};

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

int CountOf(DynamicVectorClass<AbstractClass *> const & list, AbstractClass * item)
{
	int count = 0;
	for (int i = 0; i < list.Count; ++i) {
		count += list.Items[i] == item ? 1 : 0;
	}
	return count;
}

int CountOf(DynamicVectorClass<IsometricTileClass *> const & list, IsometricTileClass * item)
{
	int count = 0;
	for (int i = 0; i < list.Count; ++i) {
		count += list.Items[i] == item ? 1 : 0;
	}
	return count;
}

void RemoveAll(DynamicVectorClass<AbstractClass *> & list, AbstractClass * item)
{
	for (int index = list.FindItemIndex(item); index != -1; index = list.FindItemIndex(item)) {
		list.RemoveItem(index);
	}
}

// Type 14's two cells shown at (5, 5) and (6, 5); a tile of it there, out
// of limbo and on the map.
IsometricTileClass * Placed(World & world)
{
	world.Reset();
	for (int x : {5, 6}) {
		CellClass & cell = world.At(x, 5);
		cell.IsoTileTypeIndex = 14;
		cell.SubTileIndex = static_cast<unsigned char>(x - 5);
		cell.Level = 4;
	}
	IsometricTileClass * const tile = new IsometricTileClass(14, CellStruct{0, 0});
	tile->InLimbo = false;
	tile->IsOnMap = true;
	tile->SetLocation(Centre(5, 5));
	return tile;
}

bool Shows(World & world)
{
	return world.At(5, 5).IsoTileTypeIndex == 14 && world.At(6, 5).IsoTileTypeIndex == 14;
}

bool Cleared(World & world)
{
	return world.At(5, 5).IsoTileTypeIndex == 0xFFFF && world.At(6, 5).IsoTileTypeIndex == 0xFFFF
		&& world.At(5, 5).Level == 2 && world.At(6, 5).Level == 3;
}

void TestDestructor(World & world)
{
	DynamicVectorClass<AbstractClass *> & objects = PointerExpiredNotification::NotifyInvalidObject.Array;
	DynamicVectorClass<AbstractClass *> & types = PointerExpiredNotification::NotifyInvalidType.Array;
	Listener & listener = *new Listener; // kept: listeners outlive the test
	Check("the listener listed by its constructor", CountOf(objects, &listener) == 1);

	// Outside a game: announced, unlisted, no limbo steps (the cells kept).
	Game::IsActive = false;
	{
		IsometricTileClass * const tile = Placed(world);
		listener.Watched = tile;
		listener.Told = 0;
		int const listed = IsometricTileClass::Array.Count;
		delete tile;
		Check("outside a game: announced once, removed", listener.Told == 1 && listener.Removed);
		Check("outside a game: unlisted", IsometricTileClass::Array.Count == listed - 1
			&& CountOf(IsometricTileClass::Array, tile) == 0);
		Check("outside a game: the cells kept", Shows(world));
	}

	// In a game, out of limbo: announced before the limbo steps and again
	// by ObjectClass::Disappear(true) (slot 55, 0x5F5280), removed both
	// times and out of limbo still; marked up (the cells lose the tile, their level down by its cells' heights
	// 2 and 1).
	Game::IsActive = true;
	{
		IsometricTileClass * const tile = Placed(world);
		listener.Watched = tile;
		listener.Told = 0;
		listener.InLimboThen = true;
		delete tile;
		Check("in a game: announced twice (Disappear's too), out of limbo then", listener.Told == 2
			&& listener.Removed && !listener.InLimboThen);
		Check("in a game: marked up", Cleared(world));
	}

	// In a game, in limbo: no limbo steps.
	{
		IsometricTileClass * const tile = Placed(world);
		tile->InLimbo = true;
		delete tile;
		Check("in a game, in limbo: the cells kept", Shows(world));
	}
	Game::IsActive = false;

	// Listed twice in the tile array (its constructor's and one more) and
	// three times in the type-pointer list (ObjectClass's constructor's and
	// two more): one entry from the array, two from the list (the tile's
	// own and ObjectClass's).
	{
		IsometricTileClass * const tile = new IsometricTileClass(14, CellStruct{0, 0});
		IsometricTileClass::Array.AddItem(tile);
		AbstractClass * const self = tile;
		types.AddItem(self);
		types.AddItem(self);
		Check("listed twice, three times", CountOf(IsometricTileClass::Array, tile) == 2 && CountOf(types, self) == 3);
		int const listed = IsometricTileClass::Array.Count;
		delete tile;
		Check("one entry from the tile array", IsometricTileClass::Array.Count == listed - 1
			&& CountOf(IsometricTileClass::Array, tile) == 1);
		Check("two entries from the type-pointer list", CountOf(types, self) == 1);
		IsometricTileClass::Array.RemoveItem(IsometricTileClass::Array.FindItemIndex(tile));
		RemoveAll(types, self);
	}

	// The entries after the tile's move down, in order.
	{
		IsometricTileClass * const first = new IsometricTileClass(14, CellStruct{0, 0});
		IsometricTileClass * const middle = new IsometricTileClass(14, CellStruct{0, 0});
		IsometricTileClass * const last = new IsometricTileClass(14, CellStruct{0, 0});
		int const at = IsometricTileClass::Array.FindItemIndex(middle);
		delete middle;
		Check("the rest moved down", IsometricTileClass::Array.Items[at - 1] == first
			&& IsometricTileClass::Array.Items[at] == last && IsometricTileClass::Array.FindItemIndex(last) == at);
		delete first;
		delete last;
	}

	listener.Watched = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	Shared.Images[0].unknown_28 = 2;
	Shared.Images[1].unknown_28 = 1;
	Shared.Images[2].unknown_28 = 3;
	Shared.Images[3].unknown_28 = 1;
	Check("the type array starts empty", IsometricTileTypeClass::Array.Count == 0);
	for (int i = 0; i < 16; ++i) {
		std::string const name = "W27BT" + std::to_string(i);
		// Tile types live on, as the executable's do.
		IsometricTileTypeClass * const type = new IsometricTileTypeClass(i, 0, 0, name.c_str(), false);
		type->Image = Shared.AsImage();
		type->CellsAcross = 2;
		type->CellsDown = 1;
	}
	TestDestructor(theWorld);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
