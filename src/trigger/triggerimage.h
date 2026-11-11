#pragma once

// Not game functions: helpers for the saved-game images of the trigger
// classes (AbstractClass::Pack_Image / Unpack_Image): 32-bit words at their
// original offsets, pointers as the four bytes a saved game holds (the low
// 32 bits of the address; the swizzle manager replaces them after a load).

#include <cstdint>
#include <cstring>

namespace TriggerImage {

inline void Put32(unsigned char * image, int offset, unsigned value)
{
	image[offset] = static_cast<unsigned char>(value);
	image[offset + 1] = static_cast<unsigned char>(value >> 8);
	image[offset + 2] = static_cast<unsigned char>(value >> 16);
	image[offset + 3] = static_cast<unsigned char>(value >> 24);
}

inline unsigned Get32(unsigned char const * image, int offset)
{
	return static_cast<unsigned>(image[offset]) | static_cast<unsigned>(image[offset + 1]) << 8
		| static_cast<unsigned>(image[offset + 2]) << 16 | static_cast<unsigned>(image[offset + 3]) << 24;
}

inline void Put16(unsigned char * image, int offset, unsigned value)
{
	image[offset] = static_cast<unsigned char>(value);
	image[offset + 1] = static_cast<unsigned char>(value >> 8);
}

inline unsigned Get16(unsigned char const * image, int offset)
{
	return static_cast<unsigned>(image[offset]) | static_cast<unsigned>(image[offset + 1]) << 8;
}

inline unsigned IdOf(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

template<class T>
T * FromId(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

} // namespace TriggerImage
