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
