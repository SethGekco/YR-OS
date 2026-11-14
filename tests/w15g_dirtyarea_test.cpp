// The vectors of DirtyAreaStruct and the emptying of Drawing::DirtyAreas
// (wave 15g). Expected values by hand from the disassembly: the element
// is compared in all five fields, new storage is zeroed (a caller's
// buffer as well), the dynamic SetCapacity cuts the count.
// VERIFIES 0x6DC540
// VERIFIES 0x6DC5E0
// VERIFIES 0x6DC660
// VERIFIES 0x6DC7B0
// VERIFIES 0x6DC850
// VERIFIES 0x6DC970
// VERIFIES 0x6DA980
#include "drawing/drawing.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

DirtyAreaStruct Area(int x, int y, int w, int h, bool alpha)
{
	return DirtyAreaStruct{RectangleStruct{x, y, w, h}, alpha};
}

bool Zero(DirtyAreaStruct const & area)
{
	return area.Rect.X == 0 && area.Rect.Y == 0 && area.Rect.Width == 0 && area.Rect.Height == 0 && !area.alphabool10;
}

void TestVectors()
{
	DynamicVectorClass<DirtyAreaStruct> areas;
	areas.AddItem(Area(1, 2, 3, 4, false));
	areas.AddItem(Area(5, 6, 7, 8, true));
	Check("grown by 10, zeroed past the count", areas.Capacity == 10 && areas.Count == 2 && Zero(areas.Items[2])
		&& Zero(areas.Items[9]));
	DirtyAreaStruct const got = areas.GetItem(1);
	Check("get item", got.Rect.X == 5 && got.Rect.Height == 8 && got.alphabool10);

	// Find: all five fields; the dynamic one over the count, the plain one
	// over the capacity.
	Check("find: equal", areas.FindItemIndex(Area(5, 6, 7, 8, true)) == 1);
	Check("find: the flag differs", areas.FindItemIndex(Area(5, 6, 7, 8, false)) == -1);
	Check("find: a field differs", areas.FindItemIndex(Area(1, 2, 3, 5, false)) == -1);
	Check("find: past the count, not in the dynamic one", areas.FindItemIndex(Area(0, 0, 0, 0, false)) == -1);
	VectorClass<DirtyAreaStruct> & plain = areas;
	Check("find (VectorClass): over the capacity", plain.VectorClass<DirtyAreaStruct>::FindItemIndex(Area(0, 0, 0, 0, false)) == 2);

	// Equality: the capacity and every element.
	DynamicVectorClass<DirtyAreaStruct> other(10, nullptr);
	other.Items[0] = Area(1, 2, 3, 4, false);
	other.Items[1] = Area(5, 6, 7, 8, true);
	Check("equal", static_cast<VectorClass<DirtyAreaStruct> &>(other) == plain);
	other.Items[1].alphabool10 = false;
	Check("unequal: the flag", !(static_cast<VectorClass<DirtyAreaStruct> &>(other) == plain));
	other.Items[1].alphabool10 = true;
	other.SetCapacity(11, nullptr);
	Check("unequal: the capacity", !(static_cast<VectorClass<DirtyAreaStruct> &>(other) == plain));

	// A caller's buffer is zeroed and taken, not owned.
	DirtyAreaStruct buffer[3];
	for (DirtyAreaStruct & entry : buffer) {
		entry = Area(9, 9, 9, 9, true);
	}
	areas.SetCapacity(3, buffer);
	Check("buffer: taken, the two kept", areas.Items == buffer && !areas.IsAllocated && areas.Capacity == 3
		&& areas.Count == 2 && buffer[1].Rect.X == 5 && Zero(buffer[2]));
	// Shrunk: the dynamic one cuts the count, the plain one does not.
	areas.SetCapacity(1, nullptr);
	Check("shrink: the count cut", areas.Capacity == 1 && areas.Count == 1 && areas.IsAllocated
		&& areas.Items[0].Rect.X == 1);
	areas.AddItem(Area(2, 2, 2, 2, false));
	plain.VectorClass<DirtyAreaStruct>::SetCapacity(1, nullptr);
	Check("shrink (VectorClass): the count kept", areas.Capacity == 1 && areas.Count == 2);
	plain.VectorClass<DirtyAreaStruct>::SetCapacity(0, nullptr);
	Check("capacity 0: cleared", areas.Items == nullptr && areas.Capacity == 0 && areas.Count == 0);
}

void TestClear()
{
	DynamicVectorClass<DirtyAreaStruct> & areas = Drawing::DirtyAreas;
	areas.Clear();
	areas.AddItem(Area(1, 1, 1, 1, false));
	areas.AddItem(Area(2, 2, 2, 2, true));
	areas.AddItem(Area(3, 3, 3, 3, false));
	DirtyAreaStruct * const storage = areas.Items;
	int const capacity = areas.Capacity;
	Drawing::ClearDirtyAreas();
	Check("clear: no area left, the storage kept", areas.Count == 0 && areas.Items == storage
		&& areas.Capacity == capacity);
	Drawing::ClearDirtyAreas();
	Check("clear: again, nothing", areas.Count == 0);
	areas.Clear();
}

} // namespace

int main()
{
	TestVectors();
	TestClear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
