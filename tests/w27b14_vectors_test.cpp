// Four VectorClass<T>::VectorClass(int, T *) bodies (wave 27, batch b14),
// one table of cases for each element type. Expected values by hand from
// the disassembly (the four bodies are alike): Items (+0x04) 0, Capacity
// (+0x08) the capacity, IsInitialized (+0x0C) 1, IsAllocated (+0x0D) 0,
// the vtable; a capacity of 0 ends there (the buffer is not looked at).
// Otherwise a given buffer is taken; without one, a block of capacity
// elements (operator new 0x7C8E17: `capacity` bytes for bool, capacity * 4
// for the 32-bit pointers, here capacity * sizeof(T)) is taken and
// IsAllocated set, also when the block is null.
// - 0x510920 VectorClass<bool> (no shift: the bytes are the count)
// - 0x5138F0 VectorClass<InfantryTypeClass const *>
// - 0x513940 VectorClass<UnitTypeClass const *>
// - 0x513990 VectorClass<AircraftTypeClass const *>
// The allocator is replaced to record what is asked.
// VERIFIES 0x510920
// VERIFIES 0x5138F0
// VERIFIES 0x513940
// VERIFIES 0x513990
#include "runtime/vectorclass.h"

#include <cstdio>
#include <cstdlib>
#include <new>

class InfantryTypeClass;
class UnitTypeClass;
class AircraftTypeClass;

namespace {

bool recording = false;
bool refuse = false;
std::size_t asked[8];
int askedCount = 0;

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		std::abort();
	}
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	if (recording && askedCount < 8) {
		asked[askedCount++] = size;
	}
	if (refuse) {
		return nullptr;
	}
	return std::malloc(size != 0 ? size : 1);
}

void operator delete(void * block) noexcept
{
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	std::free(block);
}

namespace {

int failures = 0;

void Check(char const * name, char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s: %s\n", name, what);
		++failures;
	}
}

template<class T>
bool Fields(VectorClass<T> const & vector, T const * items, int capacity, bool allocated)
{
	return vector.Items == items && vector.Capacity == capacity && vector.IsInitialized
		&& vector.IsAllocated == allocated;
}

template<class T>
void TestOne(char const * name, T const & sample)
{
	T buffer[3] = {sample, sample, sample};
	{
		askedCount = 0;
		recording = true;
		VectorClass<T> vector(0, nullptr);
		recording = false;
		Check(name, "0, none: empty, nothing asked", Fields(vector, static_cast<T const *>(nullptr), 0, false)
			&& askedCount == 0);
	}
	{
		askedCount = 0;
		recording = true;
		VectorClass<T> vector(0, buffer);
		recording = false;
		Check(name, "0, a buffer: the buffer not taken", Fields(vector, static_cast<T const *>(nullptr), 0, false)
			&& askedCount == 0);
	}
	{
		askedCount = 0;
		recording = true;
		VectorClass<T> vector(3, buffer);
		recording = false;
		Check(name, "3, a buffer: taken, not owned", Fields(vector, static_cast<T const *>(buffer), 3, false)
			&& askedCount == 0 && buffer[2] == sample);
		vector.Items = nullptr; // the buffer is the test's
	}
	{
		askedCount = 0;
		recording = true;
		VectorClass<T> vector(5, nullptr);
		recording = false;
		Check(name, "5, none: one block of five elements", askedCount == 1 && asked[0] == 5 * sizeof(T));
		Check(name, "5, none: the block owned", vector.Items != nullptr
			&& Fields(vector, static_cast<T const *>(vector.Items), 5, true));
	}
	{
		askedCount = 0;
		recording = true;
		refuse = true;
		VectorClass<T> vector(4, nullptr);
		refuse = false;
		recording = false;
		Check(name, "4, refused: four elements asked", askedCount == 1 && asked[0] == 4 * sizeof(T));
		Check(name, "4, refused: null items counted as owned, the capacity kept",
			Fields(vector, static_cast<T const *>(nullptr), 4, true));
	}
	{
		askedCount = 0;
		recording = true;
		VectorClass<T> vector(-1, buffer);
		recording = false;
		Check(name, "-1, a buffer: taken with capacity -1", Fields(vector, static_cast<T const *>(buffer), -1, false)
			&& askedCount == 0);
		vector.Items = nullptr;
		vector.Capacity = 0;
	}
}

} // namespace

int main()
{
	static_assert(sizeof(bool) == 1, "a bool is the byte the executable asks for");
	TestOne<bool>("VectorClass<bool>", true);
	InfantryTypeClass const * const infantry = reinterpret_cast<InfantryTypeClass const *>(0x1234);
	UnitTypeClass const * const unit = reinterpret_cast<UnitTypeClass const *>(0x2345);
	AircraftTypeClass const * const aircraft = reinterpret_cast<AircraftTypeClass const *>(0x3456);
	TestOne<InfantryTypeClass const *>("VectorClass<InfantryTypeClass const *>", infantry);
	TestOne<UnitTypeClass const *>("VectorClass<UnitTypeClass const *>", unit);
	TestOne<AircraftTypeClass const *>("VectorClass<AircraftTypeClass const *>", aircraft);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
