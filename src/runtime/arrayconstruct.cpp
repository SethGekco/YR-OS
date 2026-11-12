#include "runtime/arrayconstruct.h"

// gamemd 0x4068F0 Runtime::ConstructArray(void *, unsigned, int, void (*)(void *)) (?)
void Runtime::ConstructArray(void * base, std::size_t size, int count, void (*construct)(void * object))
{
	// stdcall with four stack arguments: `dec count; js out`, then one call
	// per object.
	char * object = static_cast<char *>(base);
	if (static_cast<int>(static_cast<unsigned>(count) - 1u) >= 0) {
		do {
			construct(object);
			object += size;
			--count;
		} while (count != 0);
	}
}

// gamemd 0x40AFD0 Runtime::DestroyArray(void *, unsigned, int, void (*)(void *)) (?)
void Runtime::DestroyArray(void * base, std::size_t size, int count, void (*destroy)(void * object))
{
	// The end (base + size * count) first, then `dec count; js out` and one
	// call per object, stepping back by `size` before each.
	if (static_cast<int>(static_cast<unsigned>(count) - 1u) >= 0) {
		char * object = static_cast<char *>(base) + size * static_cast<std::size_t>(count);
		for (int left = count; left != 0; --left) {
			object -= size;
			destroy(object);
		}
	}
}
