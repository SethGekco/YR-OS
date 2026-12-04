#include "runtime/bitvectorclass.h"

#include "runtime/bitarray.h"

#include <cstddef>
#include <cstring>

// The bytes are handed to BitArray::Set and Get (0x54A900, 0x54A950,
// __fastcalls: the array in ECX, the bit in EDX), the cached bit as a
// zero-extended byte.

// gamemd 0x74BBA0 BitVectorClass::BitVectorClass(unsigned int, unsigned char *) (?)
BitVectorClass::BitVectorClass(unsigned count, unsigned char * bytes) : BitCount(count)
{
	Bytes.SetCapacity(static_cast<int>((count + 7) >> 3), bytes); // slot 2
}

// gamemd 0x74BBF0 BitVectorClass::BitVectorClass(BitVectorClass const &) (?)
BitVectorClass::BitVectorClass(BitVectorClass const & other)
{
	CachedBit = other.CachedBit; // +0x04
	CachedIndex = other.CachedIndex; // +0x08
	Bytes = other.Bytes; // VectorClass<unsigned char>::operator= in line (0x478720's body)
	BitCount = other.BitCount; // +0x00, last
}

// gamemd 0x74BCA0 BitVectorClass::operator=(BitVectorClass const &) (?)
BitVectorClass & BitVectorClass::operator=(BitVectorClass const & other)
{
	if (CachedIndex != -1) {
		BitArray::Set(Bytes.Items, CachedIndex, CachedBit); // +0x10, +0x08, +0x04
		CachedIndex = -1;
	}
	CachedBit = other.CachedBit;
	CachedIndex = other.CachedIndex;
	Bytes = other.Bytes; // VectorClass<unsigned char>::operator= in line (0x478720's body)
	BitCount = other.BitCount;
	return *this;
}

// gamemd 0x74BD50 BitVectorClass::operator==(BitVectorClass const &) (?)
bool BitVectorClass::operator==(BitVectorClass const & other)
{
	Cache(static_cast<unsigned>(CachedIndex)); // 0x74BF40's body in line
	return BitCount == other.BitCount && Bytes == other.Bytes; // slot 1, 0x74BFF0
}

// gamemd 0x74BDC0 BitVectorClass::Resize(unsigned) (?)
bool BitVectorClass::Resize(unsigned count)
{
	if (CachedIndex != -1) {
		BitArray::Set(Bytes.Items, CachedIndex, CachedBit);
		CachedIndex = -1;
	}
	if (count == 0) {
		// Clear's body in line (its write-back finds nothing cached now).
		if (CachedIndex != -1) {
			BitArray::Set(Bytes.Items, CachedIndex, CachedBit);
			CachedIndex = -1;
		}
		BitCount = 0;
		Bytes.Clear(); // slot 3, 0x74C0E0
		return true;
	}
	unsigned const old = BitCount;
	bool const resized = Bytes.SetCapacity(static_cast<int>((count + 7) >> 3), nullptr); // slot 2, 0x74C030
	BitCount = count;
	if (resized) {
		for (unsigned bit = old; bit < count; ++bit) {
			if (static_cast<unsigned>(CachedIndex) != bit) {
				Cache(bit); // in line
			}
			CachedBit = false;
		}
	}
	return resized;
}

// gamemd 0x74BEA0 BitVectorClass::Clear() (?)
void BitVectorClass::Clear()
{
	if (CachedIndex != -1) {
		BitArray::Set(Bytes.Items, CachedIndex, CachedBit);
		CachedIndex = -1;
	}
	BitCount = 0;
	Bytes.Clear(); // slot 3
}

// gamemd 0x74BEE0 BitVectorClass::Reset() (?)
void BitVectorClass::Reset()
{
	CachedIndex = -1; // +0x08
	int const count = Bytes.Capacity; // +0x14
	if (count > 0) {
		std::memset(Bytes.Items, 0, static_cast<std::size_t>(count)); // +0x10
	}
}

// gamemd 0x74BF10 BitVectorClass::SetAll() (?)
void BitVectorClass::SetAll()
{
	CachedIndex = -1;
	int const count = Bytes.Capacity;
	if (count > 0) {
		std::memset(Bytes.Items, 0xFF, static_cast<std::size_t>(count));
	}
}

// gamemd 0x74BF40 BitVectorClass::Cache(unsigned) (?)
void BitVectorClass::Cache(unsigned index)
{
	int const wanted = index < BitCount ? static_cast<int>(index) : -1;
	if (wanted != CachedIndex) {
		if (CachedIndex != -1) {
			BitArray::Set(Bytes.Items, CachedIndex, CachedBit);
		}
		if (wanted != -1) {
			CachedBit = BitArray::Get(Bytes.Items, wanted);
		}
		CachedIndex = wanted;
	}
}
