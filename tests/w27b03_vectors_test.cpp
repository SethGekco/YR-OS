// Two vector bodies (wave 27, batch b03). Expected values by hand from the
// disassembly:
// - 0x42F670, DynamicVectorClass<CellStruct>::DynamicVectorClass(int, T *)
//   (BaseClass's loading code and SidebarClass's no-init constructor):
//   Items (+0x04) 0, Capacity (+0x08) the capacity, IsInitialized (+0x0C)
//   1, IsAllocated (+0x0D) 0; a capacity of 0 ends there (the buffer is not
//   looked at). Otherwise the buffer is taken when given; without one, a
//   block of capacity * 4 bytes (operator new) is taken and IsAllocated
//   set, also when the block is null. Then Count (+0x10) 0 and
//   CapacityIncrement (+0x14) 10.
// - 0x49F9D0, VectorClass<int>::~VectorClass() (HouseClass's destructor,
//   for its twelve counters): Items freed (operator delete) when it is not
//   null and IsAllocated is set; nothing freed otherwise (no call at all
//   for null Items). IsInitialized is not read. (The fields it clears
//   after, Items, IsAllocated and Capacity, belong to an object that has
//   ended and are not checked.)
// The allocator is replaced to record what is asked, given and freed.
#include "runtime/vectorclass.h"

#include "core/basicstructures.h"
#include "runtime/structures.h"

#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

bool recording = false;
bool refuse = false;
std::size_t asked[8];
int askedCount = 0;
void * freed[8];
int freedCount = 0;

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
	if (recording && freedCount < 8) {
		freed[freedCount++] = block; // null calls recorded too
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Record()
{
	askedCount = 0;
	freedCount = 0;
	recording = true;
}

void StopRecording()
{
	recording = false;
}

using Cells = DynamicVectorClass<CellStruct>;

bool Fields(Cells const & cells, CellStruct const * items, int capacity, bool allocated)
{
	return cells.Items == items && cells.Capacity == capacity && cells.IsInitialized
		&& cells.IsAllocated == allocated && cells.Count == 0 && cells.CapacityIncrement == 10;
}

void TestConstructor()
{
	// VERIFIES 0x42F670
	CellStruct buffer[3] = {CellStruct{1, 2}, CellStruct{3, 4}, CellStruct{5, 6}};
	{
		Record();
		Cells cells(0, nullptr);
		StopRecording();
		Check("0, none: empty, nothing allocated", Fields(cells, nullptr, 0, false) && askedCount == 0);
	}
	{
		Record();
		Cells cells(0, buffer);
		StopRecording();
		Check("0, a buffer: the buffer not taken", Fields(cells, nullptr, 0, false) && askedCount == 0);
	}
	{
		Record();
		Cells cells(3, buffer);
		StopRecording();
		Check("3, a buffer: taken, not owned", Fields(cells, buffer, 3, false) && askedCount == 0);
		Check("3, a buffer: its cells kept", buffer[2].X == 5 && buffer[2].Y == 6);
		cells.Items = nullptr; // the buffer is the test's
	}
	{
		Record();
		Cells cells(5, nullptr);
		StopRecording();
		Check("5, none: one block of 20 bytes", askedCount == 1 && asked[0] == 20);
		Check("5, none: the block owned", cells.Items != nullptr && Fields(cells, cells.Items, 5, true));
	}
	{
		Record();
		refuse = true;
		Cells cells(4, nullptr);
		refuse = false;
		StopRecording();
		Check("4, refused: 16 bytes asked", askedCount == 1 && asked[0] == 16);
		Check("4, refused: null items counted as owned, capacity kept", Fields(cells, nullptr, 4, true));
	}
	{
		Record();
		Cells cells(-1, buffer);
		StopRecording();
		Check("-1, a buffer: taken with capacity -1", Fields(cells, buffer, -1, false) && askedCount == 0);
		cells.Items = nullptr;
		cells.Capacity = 0;
	}
}

void TestDestructor()
{
	// VERIFIES 0x49F9D0
	using Ints = VectorClass<int>;
	alignas(Ints) unsigned char storage[sizeof(Ints)];
	{
		Ints * const ints = new (storage) Ints(4, nullptr);
		int * const items = ints->Items;
		Record();
		ints->~Ints();
		StopRecording();
		Check("owned: the block freed once", freedCount == 1 && freed[0] == items);
	}
	{
		int lent[2] = {7, 8};
		Ints * const ints = new (storage) Ints(2, lent);
		Record();
		ints->~Ints();
		StopRecording();
		Check("lent: nothing freed", freedCount == 0 && lent[0] == 7 && lent[1] == 8);
	}
	{
		Ints * const ints = new (storage) Ints(0, nullptr);
		ints->IsAllocated = true;
		Record();
		ints->~Ints();
		StopRecording();
		Check("null items, owned: no call", freedCount == 0);
	}
	{
		Ints * const ints = new (storage) Ints(3, nullptr);
		int * const items = ints->Items;
		ints->IsInitialized = false;
		Record();
		ints->~Ints();
		StopRecording();
		Check("not initialized: still freed", freedCount == 1 && freed[0] == items);
	}
	{
		// A house's counter: grown storage, freed by the same body.
		alignas(CounterClass) unsigned char counterStorage[sizeof(CounterClass)];
		CounterClass * const counter = new (counterStorage) CounterClass;
		counter->Increment(2);
		int * const items = counter->Items;
		Record();
		counter->~CounterClass();
		StopRecording();
		Check("counter: its block freed once", items != nullptr && freedCount == 1 && freed[0] == items);
	}
}

} // namespace

int main()
{
	TestConstructor();
	TestDestructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
