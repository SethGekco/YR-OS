// The random-map dialog's destructor (MapSeedClass::~MapSeedClass,
// 0x5AC270) and the load dialog's destructor proper it runs
// (LoadOptionsClass::~LoadOptionsClass, 0x558790), wave 15b, middle range:
// every file entry is deleted. The test's own operator delete records
// what is freed. Expected values by hand from the disassembly.
#include "mapseed/mapseedclass.h"
#include "ui/loadoptionsclass.h"

#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The pointers the test watches and whether each went.
void const * Watched[4] = {};
bool Freed[4] = {};

void Watch(int slot, void const * pointer)
{
	Watched[slot] = pointer;
	Freed[slot] = false;
}

void Note(void * pointer)
{
	for (int i = 0; i < 4; ++i) {
		if (pointer != nullptr && pointer == Watched[i]) {
			Freed[i] = true;
		}
	}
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

namespace {

void TestOnTheStack()
{
	FileEntryClass * const first = new FileEntryClass;
	FileEntryClass * const second = new FileEntryClass;
	Watch(0, first);
	Watch(1, second);
	{
		MapSeedClass seed;
		seed.FileEntries.AddItem(first);
		seed.FileEntries.AddItem(second);
		Check("on the stack: two entries", seed.FileEntries.Count == 2);
	}
	Check("on the stack: the entries deleted", Freed[0] && Freed[1]);
}

void TestDeleted()
{
	MapSeedClass * const seed = new MapSeedClass;
	FileEntryClass * const entry = new FileEntryClass;
	seed->FileEntries.AddItem(entry);
	Watch(0, entry);
	Watch(1, seed);
	Watch(2, nullptr);
	LoadOptionsClass * const dialog = seed;
	delete dialog; // slot 0, flag 1
	Check("deleted: the entry and the dialog", Freed[0] && Freed[1]);

	// No entries: nothing but the dialog.
	MapSeedClass * const empty = new MapSeedClass;
	Watch(0, empty);
	delete empty;
	Check("deleted: an empty one", Freed[0]);
}

} // namespace

int main()
{
	// VERIFIES 0x5AC270
	// VERIFIES 0x558790
	TestOnTheStack();
	TestDeleted();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
