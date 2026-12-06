// The vector bodies the executable holds for SubzoneConnectionStruct (8
// bytes: a number and a flag) and WaypointClass (three words), called by
// their qualified names (each sits in a vtable only). Expected values by
// hand from the disassembly:
// - GetItem copies the element at `index` (0x40B120: the dword and the
//   byte at +4; 0x763F60: the three words).
// - operator== asks for equal capacities and every one of the Capacity
//   items equal: the SubzoneConnectionStruct one compares the first dword
//   of each item alone (0x40B140), the WaypointClass one all three words
//   (0x7640B0); a DynamicVectorClass's Count is not looked at.
// - SetCapacity (0x40B180): 0 calls slot 3 (+0x0C) and answers true;
//   otherwise IsInitialized off, a new block of capacity*8 bytes when no
//   buffer is given, every element of the block (new or the caller's)
//   built as {0, 0}, IsInitialized on; false for no block (nothing else
//   changed); else the min(old, new) items copied, the old storage freed
//   when owned, the block taken with the new capacity, owned when it was
//   not the caller's.
// - FindItemIndex answers 0 for a vector not initialized, else the index
//   of the first equal item among all Capacity of them (0x40B2A0: the
//   first dword; 0x764260: all three words), else -1.
// - GetItemIndex (0x40B2E0): 0 for a vector not initialized, else the byte
//   distance from Items shifted right by 3.
// - The deleting destructor (0x40B300): the storage freed when owned, then
//   the object with flag 1.
// The allocator is replaced to record what is freed and to refuse a block.
#include "map/mapclass.h"
#include "map/waypointpathclass.h"
#include "runtime/vectorclass.h"

#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <new>

namespace {

bool recording = false;
bool refuse = false;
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
	if (refuse) {
		return nullptr;
	}
	return std::malloc(size != 0 ? size : 1);
}

void operator delete(void * block) noexcept
{
	if (block == nullptr) {
		return;
	}
	if (recording && freedCount < 8) {
		freed[freedCount++] = block;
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

using Subzone = SubzoneConnectionStruct;
using SubzoneVector = VectorClass<Subzone>;

void Record()
{
	freedCount = 0;
	recording = true;
}

void StopRecording()
{
	recording = false;
}

bool Is(Subzone const & item, unsigned number, unsigned char flag)
{
	return item.unknown_dword_0 == number && item.unknown_byte_4 == flag;
}

void Fill(SubzoneVector & vector, int count, unsigned first, unsigned char flag)
{
	for (int i = 0; i < count; ++i) {
		vector.Items[i].unknown_dword_0 = first + static_cast<unsigned>(i);
		vector.Items[i].unknown_byte_4 = flag;
	}
}

// Slot 3 seen from SetCapacity: VectorClass's own Clear, counted.
struct CountingVector : SubzoneVector
{
	using SubzoneVector::SubzoneVector;
	void Clear() override
	{
		++Clears;
		SubzoneVector::Clear();
	}
	int Clears = 0;
};

// VERIFIES 0x40B120
void TestSubzoneGetItem()
{
	SubzoneVector vector(3, nullptr);
	Fill(vector, 3, 40, 1);
	vector.Items[2].unknown_byte_4 = 0;
	Subzone const second = vector.SubzoneVector::GetItem(1);
	Check("GetItem: the number and the flag of item 1", Is(second, 41, 1));
	Check("GetItem: item 2's flag", Is(vector.SubzoneVector::GetItem(2), 42, 0));
	// The same entry is slot 6 of DynamicVectorClass's vtable.
	DynamicVectorClass<Subzone> list;
	list.SetCapacity(2, nullptr);
	list.Items[1].unknown_dword_0 = 77;
	list.Items[1].unknown_byte_4 = 1;
	SubzoneVector const & base = list;
	Check("GetItem: through the DynamicVectorClass vtable", Is(base.GetItem(1), 77, 1));
}

// VERIFIES 0x40B140
void TestSubzoneEquality()
{
	SubzoneVector left(3, nullptr);
	SubzoneVector right(3, nullptr);
	Fill(left, 3, 10, 0);
	Fill(right, 3, 10, 1);
	Check("==: the numbers alone are compared (the flags differ)", left.SubzoneVector::operator==(right));
	right.Items[2].unknown_dword_0 = 99;
	Check("==: a different last number", !left.SubzoneVector::operator==(right));
	right.Items[2].unknown_dword_0 = 12;
	right.Items[0].unknown_dword_0 = 11;
	Check("==: a different first number", !left.SubzoneVector::operator==(right));
	SubzoneVector shorter(2, nullptr);
	Fill(shorter, 2, 10, 0);
	Check("==: a different capacity", !left.SubzoneVector::operator==(shorter));
	SubzoneVector none;
	SubzoneVector alsoNone;
	Check("==: two without storage", none.SubzoneVector::operator==(alsoNone));
	// Through DynamicVectorClass's vtable: the capacities and items, not
	// the counts.
	DynamicVectorClass<Subzone> a;
	DynamicVectorClass<Subzone> b;
	a.SetCapacity(2, nullptr);
	b.SetCapacity(2, nullptr);
	a.Count = 0;
	b.Count = 2;
	a.Items[0].unknown_dword_0 = b.Items[0].unknown_dword_0 = 5;
	SubzoneVector const & baseA = a;
	Check("==: a DynamicVectorClass's Count is not looked at", baseA.operator==(b));
}

// VERIFIES 0x40B180
void TestSubzoneSetCapacity()
{
	{
		// Zero: slot 3, true.
		CountingVector vector(2, nullptr);
		Subzone * const old = vector.Items;
		Record();
		bool const answer = vector.SubzoneVector::SetCapacity(0, nullptr);
		StopRecording();
		Check("SetCapacity 0: true", answer);
		Check("SetCapacity 0: slot 3 called once", vector.Clears == 1);
		Check("SetCapacity 0: the owned block freed", freedCount == 1 && freed[0] == old);
		Check("SetCapacity 0: nothing left", vector.Items == nullptr && vector.Capacity == 0 && !vector.IsAllocated);
	}
	{
		// Growing into a new block: the two kept, the new ones {0, 0}.
		SubzoneVector vector(2, nullptr);
		vector.Items[0] = Subzone{5, 1};
		vector.Items[1] = Subzone{6, 0};
		Subzone * const old = vector.Items;
		vector.IsInitialized = false;
		Record();
		bool const answer = vector.SubzoneVector::SetCapacity(4, nullptr);
		StopRecording();
		Check("grow: true", answer);
		Check("grow: the old block freed", freedCount == 1 && freed[0] == old);
		Check("grow: a block of its own", vector.Items != nullptr && vector.Capacity == 4 && vector.IsAllocated
			&& vector.IsInitialized);
		Check("grow: kept, then built empty", Is(vector.Items[0], 5, 1) && Is(vector.Items[1], 6, 0)
			&& Is(vector.Items[2], 0, 0) && Is(vector.Items[3], 0, 0));
	}
	{
		// Growing into the caller's buffer: the caller's elements are
		// built over, the kept ones copied on top.
		SubzoneVector vector(2, nullptr);
		vector.Items[0] = Subzone{1, 1};
		vector.Items[1] = Subzone{2, 1};
		Subzone * const old = vector.Items;
		Subzone buffer[5] = {{9, 1}, {9, 1}, {9, 1}, {9, 1}, {8, 1}};
		Record();
		bool const answer = vector.SubzoneVector::SetCapacity(4, buffer);
		StopRecording();
		Check("buffer: true", answer);
		Check("buffer: the old block freed", freedCount == 1 && freed[0] == old);
		Check("buffer: taken, not owned", vector.Items == buffer && vector.Capacity == 4 && !vector.IsAllocated);
		Check("buffer: the kept items", Is(buffer[0], 1, 1) && Is(buffer[1], 2, 1));
		Check("buffer: the rest built as {0, 0}", Is(buffer[2], 0, 0) && Is(buffer[3], 0, 0));
		Check("buffer: nothing past the capacity", Is(buffer[4], 8, 1));
	}
	{
		// Shrinking from a lent buffer to a new block: the first two kept,
		// the lent storage not freed.
		Subzone lent[3];
		SubzoneVector vector(3, lent);
		lent[0] = Subzone{1, 0};
		lent[1] = Subzone{2, 0};
		lent[2] = Subzone{3, 0};
		Record();
		bool const answer = vector.SubzoneVector::SetCapacity(2, nullptr);
		StopRecording();
		Check("shrink: true, nothing freed", answer && freedCount == 0);
		Check("shrink: a block of its own", vector.Items != lent && vector.Capacity == 2 && vector.IsAllocated);
		Check("shrink: the first two kept", Is(vector.Items[0], 1, 0) && Is(vector.Items[1], 2, 0));
		Check("shrink: the lent storage untouched", Is(lent[2], 3, 0));
	}
	{
		// From nothing: built, nothing copied or freed.
		SubzoneVector vector;
		Subzone buffer[2] = {{4, 1}, {4, 1}};
		Record();
		bool const answer = vector.SubzoneVector::SetCapacity(2, buffer);
		StopRecording();
		Check("from nothing: true, nothing freed", answer && freedCount == 0);
		Check("from nothing: the buffer built", vector.Items == buffer && vector.Capacity == 2
			&& Is(buffer[0], 0, 0) && Is(buffer[1], 0, 0));
	}
	{
		// No block: false, IsInitialized back on, the vector as it was.
		SubzoneVector vector(2, nullptr);
		vector.Items[0] = Subzone{3, 1};
		Subzone * const old = vector.Items;
		vector.IsInitialized = false;
		refuse = true;
		Record();
		bool const answer = vector.SubzoneVector::SetCapacity(5, nullptr);
		StopRecording();
		refuse = false;
		Check("no block: false", !answer);
		Check("no block: nothing freed", freedCount == 0);
		Check("no block: initialized", vector.IsInitialized);
		Check("no block: the storage kept", vector.Items == old && vector.Capacity == 2 && vector.IsAllocated
			&& Is(old[0], 3, 1));
	}
}

// VERIFIES 0x40B2A0
void TestSubzoneFindItemIndex()
{
	SubzoneVector vector(4, nullptr);
	Fill(vector, 4, 20, 1);
	vector.Items[3].unknown_dword_0 = 21; // a second 21
	Check("Find: by the number alone (the flag differs)", vector.SubzoneVector::FindItemIndex(Subzone{21, 0}) == 1);
	Check("Find: the first", vector.SubzoneVector::FindItemIndex(Subzone{20, 1}) == 0);
	Check("Find: absent", vector.SubzoneVector::FindItemIndex(Subzone{23, 1}) == -1);
	vector.Items[3].unknown_dword_0 = 30;
	Check("Find: the last of the capacity", vector.SubzoneVector::FindItemIndex(Subzone{30, 0}) == 3);
	vector.IsInitialized = false;
	Check("Find: 0 when not initialized, present or not", vector.SubzoneVector::FindItemIndex(Subzone{30, 0}) == 0
		&& vector.SubzoneVector::FindItemIndex(Subzone{99, 0}) == 0);
}

// VERIFIES 0x40B2E0
void TestSubzoneGetItemIndex()
{
	SubzoneVector vector(5, nullptr);
	Check("Index: the first", vector.SubzoneVector::GetItemIndex(&vector.Items[0]) == 0);
	Check("Index: the fourth", vector.SubzoneVector::GetItemIndex(&vector.Items[3]) == 3);
	Check("Index: one past the end", vector.SubzoneVector::GetItemIndex(vector.Items + 5) == 5);
	vector.IsInitialized = false;
	Check("Index: 0 when not initialized", vector.SubzoneVector::GetItemIndex(&vector.Items[3]) == 0);
}

// VERIFIES 0x40B300
void TestSubzoneDeletingDestructor()
{
	{
		SubzoneVector * const vector = new SubzoneVector(3, nullptr);
		Subzone * const items = vector->Items;
		void * const self = vector;
		Record();
		delete vector;
		StopRecording();
		Check("delete: the storage, then the object", freedCount == 2 && freed[0] == items && freed[1] == self);
	}
	{
		Subzone buffer[2] = {{1, 1}, {2, 1}};
		SubzoneVector * const vector = new SubzoneVector(2, buffer);
		void * const self = vector;
		Record();
		delete vector;
		StopRecording();
		Check("delete: a lent buffer is not freed", freedCount == 1 && freed[0] == self);
	}
	{
		SubzoneVector * const vector = new SubzoneVector;
		void * const self = vector;
		Record();
		delete vector;
		StopRecording();
		Check("delete: no storage, the object alone", freedCount == 1 && freed[0] == self);
	}
}

// --- WaypointClass -----------------------------------------------------------

using WaypointVector = VectorClass<WaypointClass>;

bool Same(WaypointClass const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Unknown_08 == z;
}

// VERIFIES 0x763F60
void TestWaypointGetItem()
{
	WaypointVector vector(3, nullptr);
	vector.Items[1] = WaypointClass(100, 200, 7);
	vector.Items[2] = WaypointClass(-5, 6, -1);
	Check("waypoint GetItem: item 1", Same(vector.WaypointVector::GetItem(1), 100, 200, 7));
	Check("waypoint GetItem: item 2", Same(vector.WaypointVector::GetItem(2), -5, 6, -1));
	DynamicVectorClass<WaypointClass> list;
	list.SetCapacity(2, nullptr);
	list.Items[0] = WaypointClass(1, 2, 3);
	WaypointVector const & base = list;
	Check("waypoint GetItem: through the DynamicVectorClass vtable", Same(base.GetItem(0), 1, 2, 3));
}

// VERIFIES 0x7640B0
void TestWaypointEquality()
{
	WaypointVector left(2, nullptr);
	WaypointVector right(2, nullptr);
	for (WaypointVector * vector : {&left, &right}) {
		vector->Items[0] = WaypointClass(1, 2, 3);
		vector->Items[1] = WaypointClass(4, 5, 6);
	}
	Check("waypoint ==: equal", left.WaypointVector::operator==(right));
	right.Items[1].X = 9;
	Check("waypoint ==: X differs", !left.WaypointVector::operator==(right));
	right.Items[1].X = 4;
	right.Items[1].Y = 9;
	Check("waypoint ==: Y differs", !left.WaypointVector::operator==(right));
	right.Items[1].Y = 5;
	right.Items[0].Unknown_08 = 9;
	Check("waypoint ==: the third word differs", !left.WaypointVector::operator==(right));
	right.Items[0].Unknown_08 = 3;
	WaypointVector longer(3, nullptr);
	longer.Items[0] = WaypointClass(1, 2, 3);
	longer.Items[1] = WaypointClass(4, 5, 6);
	Check("waypoint ==: a different capacity", !left.WaypointVector::operator==(longer));
	DynamicVectorClass<WaypointClass> a;
	DynamicVectorClass<WaypointClass> b;
	a.SetCapacity(1, nullptr);
	b.SetCapacity(1, nullptr);
	a.Items[0] = b.Items[0] = WaypointClass(7, 8, 9);
	a.Count = 1;
	b.Count = 0;
	WaypointVector const & baseA = a;
	Check("waypoint ==: a DynamicVectorClass's Count is not looked at", baseA.operator==(b));
}

// VERIFIES 0x764260
void TestWaypointFindItemIndex()
{
	WaypointVector vector(4, nullptr);
	vector.Items[0] = WaypointClass(1, 2, 3);
	vector.Items[1] = WaypointClass(1, 2, 4);
	vector.Items[2] = WaypointClass(1, 2, 4);
	vector.Items[3] = WaypointClass(0, 0, 0);
	Check("waypoint Find: all three words", vector.WaypointVector::FindItemIndex(WaypointClass(1, 2, 4)) == 1);
	Check("waypoint Find: the first", vector.WaypointVector::FindItemIndex(WaypointClass(1, 2, 3)) == 0);
	Check("waypoint Find: the last of the capacity", vector.WaypointVector::FindItemIndex(WaypointClass(0, 0, 0)) == 3);
	Check("waypoint Find: X differs", vector.WaypointVector::FindItemIndex(WaypointClass(9, 2, 3)) == -1);
	Check("waypoint Find: Y differs", vector.WaypointVector::FindItemIndex(WaypointClass(1, 9, 3)) == -1);
	Check("waypoint Find: the third word differs", vector.WaypointVector::FindItemIndex(WaypointClass(1, 2, 9)) == -1);
	vector.IsInitialized = false;
	Check("waypoint Find: 0 when not initialized", vector.WaypointVector::FindItemIndex(WaypointClass(9, 9, 9)) == 0);
}

} // namespace

int main()
{
	TestSubzoneGetItem();
	TestSubzoneEquality();
	TestSubzoneSetCapacity();
	TestSubzoneFindItemIndex();
	TestSubzoneGetItemIndex();
	TestSubzoneDeletingDestructor();
	TestWaypointGetItem();
	TestWaypointEquality();
	TestWaypointFindItemIndex();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
