#pragma once

#include <cstddef>

// The compiler's helper that runs a constructor over an array of objects
// (MSVC's "vector constructor iterator"; 19 callers in the executable, each
// an array member or an array `new` of a class with a constructor). C++
// arrays construct their elements by themselves, so converted code only
// calls this where the original's order or count is visible.
namespace Runtime {

// Calls `construct` on `count` objects of `size` bytes each, starting at
// `base` and going up; nothing for a count of zero or less. In the
// executable the constructor is a thiscall function (the object in ECX).
void ConstructArray(void * base, std::size_t size, int count, void (*construct)(void * object));

// The matching "vector destructor iterator" (9 callers): calls `destroy`
// on the `count` objects of `size` bytes at `base`, from the last one
// down to the first; nothing for a count of zero or less. Also stdcall
// with a thiscall destructor in the executable.
void DestroyArray(void * base, std::size_t size, int count, void (*destroy)(void * object));

} // namespace Runtime
