#pragma once

#include <cstddef>
#include <new>

// Platform shim, not a conversion: VC6's array new and delete as the
// executable's code has them (`new T[count]`, `new (block) T[count]` and
// `delete[] items`), which tools/vc6/translate.py writes back in the VC6
// copy. GCC's own forms differ where it matters here: its array new
// throws for a count below 0 (VC6 asks the allocator for the wrapped size,
// or for a caller's block builds nothing), and it calls the array
// operator new rather than the allocator the game's operator new
// (0x7C8E17) stands behind.
//
// Here the block comes from the nothrow operator new: null when it cannot
// be had, as for a count below 0, whose size is more than there is. Each
// element is then default-initialized (T's constructor, if it has one); a
// count of 0 or less builds nothing. VC6 also puts the count in front of
// the block for a type with a destructor; here the caller passes the count
// to Platform_DeleteArray instead, which destroys the elements (the last
// first, as VC6's vector destructor does) and gives the block back.
template<class T>
T * Platform_NewArray(int count)
{
	T * const block = static_cast<T *>(::operator new(static_cast<std::size_t>(count) * sizeof(T), std::nothrow));
	if (block != nullptr) {
		for (int i = 0; i < count; ++i) {
			::new (static_cast<void *>(block + i)) T;
		}
	}
	return block;
}

// `new (block) T[count]`: the elements built in a block the caller owns.
template<class T>
T * Platform_PlaceArray(T * block, int count)
{
	for (int i = 0; i < count; ++i) {
		::new (static_cast<void *>(block + i)) T;
	}
	return block;
}

// `delete[] items` for a block of `count` elements from Platform_NewArray.
template<class T>
void Platform_DeleteArray(T * items, int count)
{
	if (items != nullptr) {
		for (int i = count; i-- > 0;) {
			items[i].~T();
		}
		::operator delete(items);
	}
}
