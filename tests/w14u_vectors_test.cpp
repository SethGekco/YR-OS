// VERIFIES 0x65A4A0 (VectorClass<RadBeam *>::~VectorClass(), deleting)
// VERIFIES 0x65A4F0 (DynamicVectorClass<RadBeam *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x65A240 (VectorClass<RadBeam *>::operator==(VectorClass<RadBeam *> const &) const)
// VERIFIES 0x65A280 (VectorClass<RadBeam *>::SetCapacity(int, RadBeam * *))
// VERIFIES 0x65A3C0 (DynamicVectorClass<RadBeam *>::SetCapacity(int, RadBeam * *))
// VERIFIES 0x65A330 (VectorClass<RadBeam *>::Clear())
// VERIFIES 0x65A1E0 (DynamicVectorClass<RadBeam *>::Clear())
// VERIFIES 0x65A360 (VectorClass<RadBeam *>::FindItemIndex(RadBeam * const &) const)
// VERIFIES 0x65A470 (DynamicVectorClass<RadBeam *>::FindItemIndex(RadBeam * const &) const)
// VERIFIES 0x65A3A0 (VectorClass<RadBeam *>::GetItemIndex(RadBeam * const *) const)
// VERIFIES 0x65A210 (VectorClass<RadBeam *>::GetItemIndex(RadBeam * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x65A230 (VectorClass<RadBeam *>::GetItem(int) const)
// VERIFIES 0x6CF560 (VectorClass<SwizzlePointerClass>::operator==(VectorClass<SwizzlePointerClass> const &) const)
// VERIFIES 0x6CF5A0 (VectorClass<SwizzlePointerClass>::SetCapacity(int, SwizzlePointerClass *))
// VERIFIES 0x6CF720 (DynamicVectorClass<SwizzlePointerClass>::SetCapacity(int, SwizzlePointerClass *))
// VERIFIES 0x6CF6C0 (VectorClass<SwizzlePointerClass>::FindItemIndex(SwizzlePointerClass const &) const)
// VERIFIES 0x6CF820 (DynamicVectorClass<SwizzlePointerClass>::FindItemIndex(SwizzlePointerClass const &) const)
// Wave 14b (upper): the vector functions the executable holds for RadBeam *
// and the remaining SwizzlePointerClass ones (w9v_vectors_7 pins the
// destructors, Clear and GetItemIndex of the latter). Each is the template
// body of runtime/vectorclass.h; the RadBeam * checks are the shared ones
// of w9v_vectors.h. SwizzlePointerClass equality is the saved id alone
// (the executable compares the first dword of each element), so the checks
// below pair equal ids with different pointers. Expected values by hand
// from the asm of each function.
#include "w9v_vectors.h"

#include "swizzle/swizzlemanagerclass.h"

class RadBeam;

namespace {

using w9v::Check;

void * Pointer(int n)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x2000 + n * 0x10));
}

void TestSwizzleVector()
{
	std::string const what = "VectorClass<SwizzlePointerClass>: ";

	// 0x6CF5A0: an owned block, then a bigger one with the items copied.
	VectorClass<SwizzlePointerClass> vector;
	Check(what + "SetCapacity(3) owns three items", vector.SetCapacity(3) && vector.Items != nullptr
		&& vector.Capacity == 3 && vector.IsAllocated && vector.IsInitialized);
	for (int i = 0; i < 3; ++i) {
		vector.Items[i] = SwizzlePointerClass{static_cast<std::uintptr_t>(0x100 + i), Pointer(i)};
	}
	Check(what + "SetCapacity(5) keeps both fields of the items", vector.SetCapacity(5) && vector.Capacity == 5
		&& vector.Items[0].ID == 0x100 && vector.Items[0].Pointer == Pointer(0) && vector.Items[2].ID == 0x102
		&& vector.Items[2].Pointer == Pointer(2));
	vector.Items[3] = SwizzlePointerClass{0x101, Pointer(7)};
	vector.Items[4] = SwizzlePointerClass{0x104, Pointer(4)};

	// 0x6CF6C0: the first item with the same id, whatever its pointer.
	Check(what + "FindItemIndex matches the id alone",
		vector.FindItemIndex(SwizzlePointerClass{0x101, Pointer(9)}) == 1
		&& vector.FindItemIndex(SwizzlePointerClass{0x104, nullptr}) == 4);
	Check(what + "FindItemIndex answers -1 for an unknown id",
		vector.FindItemIndex(SwizzlePointerClass{0x200, Pointer(1)}) == -1);
	vector.IsInitialized = false;
	Check(what + "FindItemIndex of an uninitialized vector answers 0",
		vector.FindItemIndex(SwizzlePointerClass{0x200, Pointer(1)}) == 0);
	vector.IsInitialized = true;

	// 0x6CF560: equal capacities and equal ids; pointers are not compared.
	VectorClass<SwizzlePointerClass> other;
	other.SetCapacity(5);
	for (int i = 0; i < 5; ++i) {
		other.Items[i] = SwizzlePointerClass{vector.Items[i].ID, Pointer(20 + i)};
	}
	Check(what + "operator== ignores the pointers", vector == other && other == vector);
	other.Items[4].ID = 0x105;
	Check(what + "operator== with one id different", !(vector == other));
	other.Items[4].ID = 0x104;
	other.SetCapacity(4);
	Check(what + "operator== with different capacities", !(vector == other) && !(other == vector));

	// A caller's block: the items that fit are copied in, not owned.
	SwizzlePointerClass block[2] = {{0x900, nullptr}, {0x901, nullptr}};
	Check(what + "SetCapacity(2, block) copies into the block", vector.SetCapacity(2, block) && vector.Items == block
		&& vector.Capacity == 2 && !vector.IsAllocated && block[0].ID == 0x100 && block[1].Pointer == Pointer(1));
	vector.Clear();
}

void TestSwizzleDynamic()
{
	std::string const what = "DynamicVectorClass<SwizzlePointerClass>: ";

	// 0x6CF720: an owned block that counts nothing yet.
	DynamicVectorClass<SwizzlePointerClass> list;
	Check(what + "SetCapacity(4) owns four items and counts none", list.SetCapacity(4) && list.Items != nullptr
		&& list.Capacity == 4 && list.IsAllocated && list.Count == 0);
	list.Items[0] = SwizzlePointerClass{0x10, Pointer(0)};
	list.Items[1] = SwizzlePointerClass{0x11, Pointer(1)};
	list.Items[2] = SwizzlePointerClass{0x10, Pointer(2)};
	list.Items[3] = SwizzlePointerClass{0x13, Pointer(3)};
	list.Count = 3;

	// 0x6CF820: the first counted item with the same id.
	Check(what + "FindItemIndex matches the id alone",
		list.FindItemIndex(SwizzlePointerClass{0x10, Pointer(2)}) == 0
		&& list.FindItemIndex(SwizzlePointerClass{0x11, nullptr}) == 1);
	Check(what + "FindItemIndex looks at Count items only",
		list.FindItemIndex(SwizzlePointerClass{0x13, Pointer(3)}) == -1);
	list.Count = 4;
	Check(what + "FindItemIndex reaches the last counted item",
		list.FindItemIndex(SwizzlePointerClass{0x13, nullptr}) == 3);

	// 0x6CF720: growing keeps the count and the items, shrinking cuts both.
	Check(what + "SetCapacity(6) keeps the items and the count", list.SetCapacity(6) && list.Capacity == 6
		&& list.Count == 4 && list.Items[3].ID == 0x13 && list.Items[3].Pointer == Pointer(3));
	SwizzlePointerClass block[2] = {};
	Check(what + "SetCapacity(2, block) cuts the count", list.SetCapacity(2, block) && list.Items == block
		&& list.Capacity == 2 && list.Count == 2 && !list.IsAllocated && block[1].ID == 0x11
		&& block[1].Pointer == Pointer(1));
	list.Clear();

	// AddItem grows through 0x6CF720.
	DynamicVectorClass<SwizzlePointerClass> grown;
	bool added = true;
	for (int i = 0; i < 11; ++i) {
		added = grown.AddItem(SwizzlePointerClass{static_cast<std::uintptr_t>(i), Pointer(i)}) && added;
	}
	Check(what + "eleven AddItem calls grow the list twice", added && grown.Count == 11 && grown.Capacity == 20
		&& grown.Items[10].ID == 10 && grown.Items[10].Pointer == Pointer(10));
}

} // namespace

int main()
{
	using namespace w9v;

	// 0x65A230, 0x65A240, 0x65A280, 0x65A330, 0x65A360, 0x65A3A0, 0x65A4A0
	TestVector<RadBeam *>("RadBeam *");
	// 0x65A1E0, 0x65A210, 0x65A3C0, 0x65A470, 0x65A4F0
	TestDynamic<RadBeam *>("RadBeam *");
	// 0x6CF560, 0x6CF5A0, 0x6CF6C0
	TestSwizzleVector();
	// 0x6CF720, 0x6CF820
	TestSwizzleDynamic();

	return Finish();
}
