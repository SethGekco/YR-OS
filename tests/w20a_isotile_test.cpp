// The tile type's destructor (wave 20a): IsometricTileTypeClass::
// ~IsometricTileTypeClass (0x544A70) and the deleting variant in its
// vtable (0x54A170). The test's own operator delete notes the watched
// blocks as they are freed, in order; a listener on the invalid-type
// notification list notes the types announced. Expected values by hand
// from the disassembly: the type announces itself first (while still in
// Array), then deletes its next variant (which takes the rest of the
// chain), leaves Array and the notification list, and frees its cell
// colour blocks from the last place down.
// VERIFIES 0x544A70
// VERIFIES 0x54A170
#include "w12a_typerules.h"

#include "abstract/abstractclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "object/pointerexpirednotification.h"

#include <cstdio>
#include <cstdlib>
#include <new>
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

// The blocks the test watches, and the order they went in (slots).
void const * Watched[8] = {};
int Order[16] = {};
int OrderCount = 0;

void Watch(int slot, void const * pointer)
{
	Watched[slot] = pointer;
}

void Unwatch()
{
	for (void const *& pointer : Watched) {
		pointer = nullptr;
	}
	OrderCount = 0;
}

void Note(void * pointer)
{
	for (int i = 0; i < 8; ++i) {
		if (pointer != nullptr && pointer == Watched[i] && OrderCount < 16) {
			Order[OrderCount++] = i;
		}
	}
}

bool FreedInOrder(std::vector<int> const & expected)
{
	if (OrderCount != static_cast<int>(expected.size())) {
		return false;
	}
	for (int i = 0; i < OrderCount; ++i) {
		if (Order[i] != expected[static_cast<std::size_t>(i)]) {
			return false;
		}
	}
	return true;
}

// What the notification list was told: the object, whether removed, and
// whether it was still in Array then.
struct Heard
{
	AbstractClass * Object;
	bool Removed;
	bool Listed;
};

class Listener : public AbstractClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::None; }
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		bool listed = false;
		for (int i = 0; i < IsometricTileTypeClass::Array.Count; ++i) {
			listed = listed || static_cast<AbstractClass *>(IsometricTileTypeClass::Array.Items[i]) == object;
		}
		Log.push_back(Heard{object, removed, listed});
	}
	std::vector<Heard> Log;
};

bool Listening(AbstractClass * object)
{
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	for (int i = 0; i < listeners.Count; ++i) {
		if (listeners.Items[i] == object) {
			return true;
		}
	}
	return false;
}

bool Listed(IsometricTileTypeClass * tile)
{
	for (int i = 0; i < IsometricTileTypeClass::Array.Count; ++i) {
		if (IsometricTileTypeClass::Array.Items[i] == tile) {
			return true;
		}
	}
	return false;
}

void Listen(Listener & ear)
{
	AbstractClass * const listener = &ear;
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(listener);
}

void StopListening(Listener & ear)
{
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	AbstractClass * const listener = &ear;
	int const index = listeners.FindItemIndex(listener);
	if (index != -1) {
		listeners.RemoveItem(index);
	}
}

unsigned short * Block()
{
	return static_cast<unsigned short *>(::operator new(0x34));
}

// A listed tile with two variants (not listed) and three cell colour
// places, the middle one empty; another type whose variant the tile is.
void TestDeleting()
{
	IsometricTileTypeClass * const holder = new IsometricTileTypeClass(0, -65, 0, "holder", true);
	IsometricTileTypeClass * const tile = new IsometricTileTypeClass(1, -65, 0, "tile", false);
	IsometricTileTypeClass * const variant = new IsometricTileTypeClass(1, -65, 0, "variant", true);
	IsometricTileTypeClass * const last = new IsometricTileTypeClass(1, -65, 0, "last", true);
	tile->NextVariant = variant;
	variant->NextVariant = last;
	holder->NextVariant = tile;
	unsigned short * const first = Block();
	unsigned short * const third = Block();
	tile->CellColors.AddItem(first);
	tile->CellColors.AddItem(nullptr);
	tile->CellColors.AddItem(third);
	Listener ear;
	Listen(ear);
	int const listed = IsometricTileTypeClass::Array.Count;
	int const listeners = PointerExpiredNotification::NotifyInvalidType.Array.Count;
	Check("set up: the tile listed, all four listening", Listed(tile) && !Listed(variant) && Listening(tile)
		&& Listening(variant) && Listening(last) && Listening(holder));
	Watch(0, tile);
	Watch(1, variant);
	Watch(2, last);
	Watch(3, first);
	Watch(4, third);

	delete tile; // slot 8 with 1: 0x54A170, which runs 0x544A70

	std::vector<Heard> const & log = ear.Log;
	Check("announced: the tile first (still listed), then its variants, each removed", log.size() == 3
		&& log[0].Object == tile && log[0].Removed && log[0].Listed && log[1].Object == variant && log[1].Removed
		&& log[2].Object == last && log[2].Removed);
	Check("the other type's link to the tile cleared by the announcement", holder->NextVariant == nullptr);
	Check("Array: the tile gone, the rest kept", IsometricTileTypeClass::Array.Count == listed - 1 && !Listed(tile));
	Check("notification list: the three gone", PointerExpiredNotification::NotifyInvalidType.Array.Count == listeners - 3
		&& !Listening(tile) && !Listening(variant) && !Listening(last) && Listening(holder) && Listening(&ear));
	// The chain's blocks go first (the last variant's inside its
	// predecessor's destructor), then the colours from the last place
	// down, then the tile's own block.
	Check("freed: the variants, the colours from the last, the tile", FreedInOrder({2, 1, 4, 3, 0}));
	Unwatch();

	ear.Log.clear();
	Watch(0, holder);
	delete holder;
	Check("a type without variants or colours: itself announced and freed", log.size() == 1
		&& log[0].Object == holder && log[0].Removed && !log[0].Listed && FreedInOrder({0}));
	Unwatch();
	StopListening(ear);
}

// The plain destructor (0x544A70) of a type made without joining any
// list: it still announces itself and frees its colours, its own storage
// left alone.
void TestPlain()
{
	Listener ear;
	Listen(ear);
	unsigned short * const block = Block();
	int const listed = IsometricTileTypeClass::Array.Count;
	{
		IsometricTileTypeClass tile;
		tile.CellColors.AddItem(nullptr);
		tile.CellColors.AddItem(block);
		Watch(0, &tile);
		Watch(1, block);
	}
	Check("plain: announced once, removed", ear.Log.size() == 1 && ear.Log[0].Removed && !ear.Log[0].Listed);
	Check("plain: the colour freed, the storage not", FreedInOrder({1}));
	Check("plain: Array untouched", IsometricTileTypeClass::Array.Count == listed);
	Unwatch();
	StopListening(ear);
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void operator delete(void * pointer) noexcept
{
	Note(pointer);
	std::free(pointer);
}

void operator delete(void * pointer, std::size_t) noexcept
{
	Note(pointer);
	std::free(pointer);
}

int main()
{
	RulesToTheEnd(); // type destructors announce themselves to the rules
	TestDeleting();
	TestPlain();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
