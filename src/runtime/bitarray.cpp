#include "runtime/bitarray.h"

namespace {

// The byte of `bit` and its mask, as the executable computes them: a
// signed division by 8 and a signed remainder, the shift taken to its low
// five bits (shl) and the mask cut to a byte.
unsigned char Mask(int bit)
{
	int const shift = bit % 8;
	return static_cast<unsigned char>(1u << (static_cast<unsigned>(shift) & 31u));
}

} // namespace

// gamemd 0x54A900 BitArray::Set(void *, int, int) (?)
void BitArray::Set(void * array, int bit, int value)
{
	unsigned char * const byte = static_cast<unsigned char *>(array) + bit / 8;
	if (value != 0) {
		*byte = static_cast<unsigned char>(*byte | Mask(bit));
	} else {
		*byte = static_cast<unsigned char>(*byte & ~Mask(bit));
	}
}

// gamemd 0x54A950 BitArray::Get(void const *, int) (?)
bool BitArray::Get(void const * array, int bit)
{
	return (static_cast<unsigned char const *>(array)[bit / 8] & Mask(bit)) != 0;
}

// gamemd 0x54A990 BitArray::First_Set(void const *) (?)
int BitArray::First_Set(void const * array)
{
	unsigned char const * bytes = static_cast<unsigned char const *>(array);
	int skipped = 0;
	while (*bytes == 0) {
		++bytes;
		++skipped;
	}
	int bit = 0;
	while ((bytes[bit / 8] & Mask(bit)) == 0 && ++bit < 8) {
	}
	return bit + skipped * 8;
}

// gamemd 0x54A9E0 BitArray::First_Clear(void const *) (?)
int BitArray::First_Clear(void const * array)
{
	unsigned char const * bytes = static_cast<unsigned char const *>(array);
	int skipped = 0;
	while (*bytes == 0xFF) {
		++bytes;
		++skipped;
	}
	int bit = 0;
	while ((bytes[bit / 8] & Mask(bit)) != 0 && ++bit < 8) {
	}
	return bit + skipped * 8;
}
