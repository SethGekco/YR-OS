// Wave 23b (middle range): MapClass's deleting destructor (0x588BF0, slot
// 4 of the vtable 0x7ED404): the destructor (0x5652C0) runs, then the
// object is freed. Here that is `delete` of a map: the block the
// destructor frees (LevelAndPassability) and the map's own block are
// seen through this test's operator delete, in that order. Expected values
// by hand from the disassembly.
// VERIFIES 0x588BF0
#include "map/mapclass.h"

#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

bool Recording = false;
void * Freed[64];
int FreedCount = 0;

int Index_Of(void const * pointer)
{
	for (int i = 0; i < FreedCount; ++i) {
		if (Freed[i] == pointer) {
			return i;
		}
	}
	return -1;
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size == 0 ? 1 : size);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}
void * operator new[](std::size_t size) { return ::operator new(size); }
void * operator new(std::size_t size, std::nothrow_t const &) noexcept { return std::malloc(size == 0 ? 1 : size); }
void * operator new[](std::size_t size, std::nothrow_t const &) noexcept { return std::malloc(size == 0 ? 1 : size); }
void operator delete(void * pointer) noexcept
{
	if (Recording && pointer != nullptr && FreedCount < 64) {
		Freed[FreedCount++] = pointer;
	}
	std::free(pointer);
}
void operator delete[](void * pointer) noexcept { ::operator delete(pointer); }
void operator delete(void * pointer, std::size_t) noexcept { ::operator delete(pointer); }
void operator delete[](void * pointer, std::size_t) noexcept { ::operator delete(pointer); }

int main()
{
	int failures = 0;
	MapClass * const map = new MapClass;
	map->LevelAndPassability = static_cast<CellLevelPassabilityStruct *>(::operator new(16 * 4));
	void * const entries = map->LevelAndPassability;
	FreedCount = 0;
	Recording = true;
	delete map;
	Recording = false;
	int const body = Index_Of(entries);
	int const self = Index_Of(map);
	if (body < 0 || self < 0 || body > self) {
		std::printf("FAIL: the destructor's block (%d), then the map (%d)\n", body, self);
		++failures;
	}
	if (failures == 0) {
		std::printf("w23m_mapdelete: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
