// VERIFIES 0x5ADA40 (VectorClass<RectangleStruct>::VectorClass(int, RectangleStruct *))
// VERIFIES 0x5AD4D0 (VectorClass<RectangleStruct>::~VectorClass(), deleting)
// VERIFIES 0x5AD520 (DynamicVectorClass<RectangleStruct>::~DynamicVectorClass(), deleting)
// VERIFIES 0x5ACCC0 (VectorClass<RectangleStruct>::operator==(VectorClass<RectangleStruct> const &) const)
// VERIFIES 0x5ACD30 (VectorClass<RectangleStruct>::SetCapacity(int, RectangleStruct *))
// VERIFIES 0x5ACED0 (DynamicVectorClass<RectangleStruct>::SetCapacity(int, RectangleStruct *))
// VERIFIES 0x5ACE20 (VectorClass<RectangleStruct>::Clear())
// VERIFIES 0x5AC520 (DynamicVectorClass<RectangleStruct>::Clear())
// VERIFIES 0x5ACE50 (VectorClass<RectangleStruct>::FindItemIndex(RectangleStruct const &) const)
// VERIFIES 0x5ACFC0 (DynamicVectorClass<RectangleStruct>::FindItemIndex(RectangleStruct const &) const)
// VERIFIES 0x5ACEB0 (VectorClass<RectangleStruct>::GetItemIndex(RectangleStruct const *) const)
// VERIFIES 0x5AC550 (VectorClass<RectangleStruct>::GetItemIndex(RectangleStruct const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x5AC570 (VectorClass<RectangleStruct>::GetItem(int) const)
// VERIFIES 0x5AD740 (VectorClass<MapRegionClass *>::VectorClass(int, MapRegionClass * *))
// VERIFIES 0x5AD820 (VectorClass<CellClass *>::VectorClass(int, CellClass * *))
// VERIFIES 0x5AD9F0 (VectorClass<_WIN32_FIND_DATAA *>::VectorClass(int, _WIN32_FIND_DATAA * *))
// VERIFIES 0x5ADAB0 (VectorClass<double>::VectorClass(int, double *))
//
// The vectors of rectangles (the shell engine's dirty rectangles, the
// executable's TRect<int>) and four vector constructors of the random-map
// generator, wave 17b (middle range): each is the template body of
// runtime/vectorclass.h again, the rectangle's four fields copied and
// compared one by one. The storage checks are the shared ones of
// w9v_vectors.h; the rest by hand from the template bodies and the
// pseudocode (all four fields must match; FindItemIndex looks at the whole
// capacity in VectorClass, at Count in DynamicVectorClass).
#include "w9v_vectors.h"
#include "shell/msengine.h"

class CellClass;
class MapRegionClass;
struct _WIN32_FIND_DATAA;

namespace {

using w9v::Check;

RectangleStruct Rect(int n)
{
	return RectangleStruct{n, n + 1, n + 2, n + 3};
}

bool Same(RectangleStruct const & rect, int n)
{
	return rect.X == n && rect.Y == n + 1 && rect.Width == n + 2 && rect.Height == n + 3;
}

void TestRectangles()
{
	// Slots 0, 3 and 5 and the constructor (0x5ADA40, 0x5AD4D0, 0x5ACE20,
	// 0x5ACEB0), and DynamicVectorClass's slots 0, 2 (through AddItem), 3
	// and 5 (0x5AD520, 0x5ACED0, 0x5AC520, 0x5AC550).
	w9v::TestVectorStorage<RectangleStruct>("RectangleStruct");
	w9v::TestDynamicStorage<RectangleStruct>("RectangleStruct");

	// The constructor on a caller's block: kept, not owned.
	RectangleStruct block[3] = {Rect(10), Rect(20), Rect(30)};
	VectorClass<RectangleStruct> lent(3, block);
	Check("lent: the caller's block", lent.Items == block && lent.Capacity == 3 && !lent.IsAllocated
		&& lent.IsInitialized);
	VectorClass<RectangleStruct> none(0);
	Check("none: no storage", none.Items == nullptr && none.Capacity == 0 && !none.IsAllocated);

	// Slot 2 (0x5ACD30): the items that fit are copied, all four fields.
	VectorClass<RectangleStruct> vector;
	Check("SetCapacity(3)", vector.SetCapacity(3) && vector.Capacity == 3 && vector.IsAllocated);
	for (int i = 0; i < 3; ++i) {
		vector.Items[i] = Rect(i * 10);
	}
	Check("SetCapacity(2) keeps two", vector.SetCapacity(2) && vector.Capacity == 2 && Same(vector.Items[0], 0)
		&& Same(vector.Items[1], 10));
	Check("SetCapacity(4) keeps both", vector.SetCapacity(4) && vector.Capacity == 4 && Same(vector.Items[1], 10));
	vector.Items[2] = Rect(20);
	vector.Items[3] = Rect(10);

	// Slot 6 (0x5AC570): the whole rectangle.
	Check("GetItem", Same(vector.GetItem(2), 20) && Same(vector.GetItem(0), 0));

	// Slot 4 (0x5ACE50): the first with all four fields equal, among all
	// Capacity; 0 when not initialized.
	Check("FindItemIndex: the first equal", vector.FindItemIndex(Rect(10)) == 1 && vector.FindItemIndex(Rect(20)) == 2);
	RectangleStruct nearly = Rect(10);
	nearly.Height = 0;
	Check("FindItemIndex: the height differs", vector.FindItemIndex(nearly) == -1);
	nearly = Rect(10);
	nearly.X = 11;
	Check("FindItemIndex: the x differs", vector.FindItemIndex(nearly) == -1);
	vector.IsInitialized = false;
	Check("FindItemIndex: not initialized", vector.FindItemIndex(nearly) == 0);
	vector.IsInitialized = true;

	// Slot 1 (0x5ACCC0): the same capacity and every field of every item.
	VectorClass<RectangleStruct> twin;
	twin.SetCapacity(4);
	for (int i = 0; i < 4; ++i) {
		twin.Items[i] = vector.Items[i];
	}
	Check("operator==: equal", vector == twin && twin == vector);
	twin.Items[3].Width = 99;
	Check("operator==: one width differs", !(vector == twin));
	twin.Items[3] = vector.Items[3];
	twin.Items[0].Y = -1;
	Check("operator==: one y differs", !(vector == twin));
	twin.Items[0] = vector.Items[0];
	twin.SetCapacity(3);
	Check("operator==: another capacity", !(vector == twin));

	// DynamicVectorClass's slot 4 (0x5ACFC0): among Count only.
	DynamicVectorClass<RectangleStruct> list;
	list.AddItem(Rect(5));
	list.AddItem(Rect(6));
	list.AddItem(Rect(5));
	Check("list: FindItemIndex", list.FindItemIndex(Rect(5)) == 0 && list.FindItemIndex(Rect(6)) == 1);
	list.Count = 1;
	Check("list: FindItemIndex looks at Count", list.FindItemIndex(Rect(6)) == -1);
	RectangleStruct other = Rect(5);
	other.Width = 0;
	Check("list: all four fields", list.FindItemIndex(other) == -1);
	// Slot 2 (0x5ACED0) cuts the count.
	list.Count = 3;
	Check("list: SetCapacity(2) cuts the count", list.SetCapacity(2) && list.Count == 2 && Same(list.Items[1], 6));
}

template<class T>
void TestConstructor(char const * name)
{
	std::string const what = std::string("VectorClass<") + name + ">: ";
	int const before = w9v::blocksAlive;
	{
		VectorClass<T> owned(4);
		Check(what + "a block of its own", owned.Items != nullptr && owned.Capacity == 4 && owned.IsAllocated
			&& owned.IsInitialized && w9v::blocksAlive == before + 1);
		T block[2] = {};
		VectorClass<T> lent(2, block);
		Check(what + "a caller's block", lent.Items == block && lent.Capacity == 2 && !lent.IsAllocated
			&& lent.IsInitialized && w9v::blocksAlive == before + 1);
		VectorClass<T> empty(0, block);
		Check(what + "no capacity", empty.Items == nullptr && empty.Capacity == 0 && !empty.IsAllocated);
	}
	Check(what + "freed", w9v::blocksAlive == before);
}

} // namespace

int main()
{
	TestRectangles();
	// 0x5AD740, 0x5AD820, 0x5AD9F0, 0x5ADAB0
	TestConstructor<MapRegionClass *>("MapRegionClass *");
	TestConstructor<CellClass *>("CellClass *");
	TestConstructor<_WIN32_FIND_DATAA *>("_WIN32_FIND_DATAA *");
	TestConstructor<double>("double");
	return w9v::Finish();
}
