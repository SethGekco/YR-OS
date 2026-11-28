// VERIFIES 0x69C580
// VERIFIES 0x69C970
// VERIFIES 0x69CB50
// VERIFIES 0x69CD00
// VERIFIES 0x628410
// VERIFIES 0x6285A0
// VERIFIES 0x628860
// VERIFIES 0x6288F0
// VERIFIES 0x628BB0
// VERIFIES 0x628690
// VERIFIES 0x6525A0
// VERIFIES 0x68C2B0
// VERIFIES 0x69D870
// VERIFIES 0x6C6400
// VERIFIES 0x6CF8F0
//
// Vector bodies of 0x600000-0x6DFFFF (wave 22u, fork B2): the Wstring
// vectors' GetItem, operator== and FindItemIndex (through Wstring's own
// operators); the colour searches (each element by its three bytes, a
// deliberate change from the executable's endless-loop compare); the
// palette table's buckets (GetItem, both SetCapacity bodies with every
// element of the new block made empty first, the deleting destructor);
// IndexClass<ObjectClass *>'s growth; VectorClass<CellStruct>'s
// assignment; VectorClass<HouseClass *>'s constructor;
// DynamicVectorClass<unsigned long>::AddItem; and the swizzle pointers'
// constructor zeroing its block. Expected values by hand from the
// disassembly.
#include "color/colorstruct.h"
#include "convert/colorscheme.h"
#include "core/basicstructures.h"
#include "runtime/hashstring.h"
#include "runtime/hashtable.h"
#include "runtime/indexclass.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"
#include "swizzle/swizzlemanagerclass.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstring>
#include <memory>

class HouseClass;
class ObjectClass;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using SchemeEntry = HashObject<HashString, SchemeNode *>;

bool Same(Wstring const & text, char const * expected)
{
	if (expected == nullptr) {
		return text.Buffer == nullptr;
	}
	return text.Buffer != nullptr && std::strcmp(text.Buffer, expected) == 0;
}

void TestWstrings()
{
	VectorClass<Wstring> a(3);
	a.Items[0] = "one";
	a.Items[1] = "Two";
	// Items[2] stays null.
	Wstring const item = a.GetItem(1);
	Check("wstring: GetItem copies", Same(item, "Two") && item.Buffer != a.Items[1].Buffer);
	Check("wstring: GetItem of a null item", Same(a.GetItem(2), nullptr));

	VectorClass<Wstring> b(3);
	b.Items[0] = "one";
	b.Items[1] = "Two";
	Check("wstring: == same texts, both nulls", a == b);
	b.Items[1] = "two";
	Check("wstring: == case counts", !(a == b));
	b.Items[1] = "Two";
	b.Items[2] = "";
	Check("wstring: == null against empty", !(a == b));
	VectorClass<Wstring> c(2);
	Check("wstring: == capacities differ", !(a == c));

	Check("wstring: FindItemIndex", a.FindItemIndex(Wstring("Two")) == 1);
	Check("wstring: FindItemIndex of null finds the null item", a.FindItemIndex(Wstring()) == 2);
	Check("wstring: FindItemIndex missing", a.FindItemIndex(Wstring("three")) == -1);
	a.IsInitialized = false;
	Check("wstring: FindItemIndex not initialized is 0", a.FindItemIndex(Wstring("Two")) == 0);
	a.IsInitialized = true;

	DynamicVectorClass<Wstring> d(4, nullptr);
	d.AddItem(Wstring("x"));
	d.AddItem(Wstring("y"));
	Check("wstring: dynamic FindItemIndex", d.FindItemIndex(Wstring("y")) == 1);
	// Only the counted items: the two empty slots past Count are null.
	Check("wstring: dynamic FindItemIndex past Count", d.FindItemIndex(Wstring()) == -1);
}

void TestColours()
{
	HSVColor block[3] = {{1, 2, 3}, {4, 5, 6}, {1, 2, 4}};
	VectorClass<HSVColor> list(3, block);
	HSVColor const wanted{1, 2, 4};
	list.IsInitialized = false;
	Check("hsv: FindItemIndex not initialized is 0", list.FindItemIndex(wanted) == 0);
	list.IsInitialized = true;
	DynamicVectorClass<HSVColor> dynamic(4, nullptr);
	Check("hsv: dynamic FindItemIndex of none", dynamic.FindItemIndex(wanted) == -1);
	// FIX HsvSearchHangs: the executable's comparison is `jmp $`, so a
	// search over any element hangs by default.
	if constexpr (Fixes::Enabled) {
		Check("hsv: FindItemIndex by three bytes", list.FindItemIndex(wanted) == 2);
		Check("hsv: FindItemIndex missing", list.FindItemIndex(HSVColor{9, 9, 9}) == -1);
		dynamic.AddItem(HSVColor{4, 5, 6});
		dynamic.AddItem(HSVColor{1, 2, 4});
		Check("hsv: dynamic FindItemIndex", dynamic.FindItemIndex(wanted) == 1);
		Check("hsv: dynamic FindItemIndex past Count", dynamic.FindItemIndex(HSVColor{}) == -1);
	}
}

SchemeEntry Entry(char const * key, std::uintptr_t value)
{
	SchemeEntry entry{HashString(key), reinterpret_cast<SchemeNode *>(value)};
	return entry;
}

void TestBuckets()
{
	VectorClass<SchemeEntry> bucket(2);
	bucket.Items[0] = Entry("RED", 1);
	bucket.Items[1] = Entry("BLUE", 2);
	SchemeEntry const copy = bucket.GetItem(1);
	Check("bucket: GetItem", std::strcmp(copy.Key.Text, "BLUE") == 0 && copy.Value == reinterpret_cast<SchemeNode *>(2));

	// Grown: the two kept, the third made empty (its key's first byte).
	Check("bucket: SetCapacity grows", bucket.SetCapacity(3, nullptr) && bucket.Capacity == 3 && bucket.IsAllocated);
	Check("bucket: kept entries", std::strcmp(bucket.Items[0].Key.Text, "RED") == 0
		&& std::strcmp(bucket.Items[1].Key.Text, "BLUE") == 0 && bucket.Items[1].Value == reinterpret_cast<SchemeNode *>(2));
	Check("bucket: the new entry's key empty", bucket.Items[2].Key.Text[0] == '\0');

	// Into a caller's block: the new capacity's elements (one) made empty,
	// then the one that fits copied; the block past the capacity untouched
	// (the clearing loop runs `capacity` times, 0x104 apart); the block is
	// not the vector's own.
	SchemeEntry outside[2];
	std::strcpy(outside[0].Key.Text, "OLD0");
	std::strcpy(outside[1].Key.Text, "OLD1");
	outside[1].Value = reinterpret_cast<SchemeNode *>(77);
	Check("bucket: SetCapacity into a block", bucket.SetCapacity(1, outside) && bucket.Items == outside
		&& bucket.Capacity == 1 && !bucket.IsAllocated);
	Check("bucket: block's first copied, the second untouched", std::strcmp(outside[0].Key.Text, "RED") == 0
		&& std::strcmp(outside[1].Key.Text, "OLD1") == 0 && outside[1].Value == reinterpret_cast<SchemeNode *>(77));
	Check("bucket: SetCapacity 0 clears", bucket.SetCapacity(0, nullptr) && bucket.Capacity == 0);

	DynamicVectorClass<SchemeEntry> dynamic(4, nullptr);
	dynamic.AddItem(Entry("A", 1));
	dynamic.AddItem(Entry("B", 2));
	dynamic.AddItem(Entry("C", 3));
	Check("bucket: dynamic SetCapacity cuts the count", dynamic.SetCapacity(2, nullptr) && dynamic.Count == 2
		&& dynamic.Capacity == 2 && std::strcmp(dynamic.Items[1].Key.Text, "B") == 0);
	Check("bucket: dynamic SetCapacity grows, count kept", dynamic.SetCapacity(5, nullptr) && dynamic.Count == 2
		&& dynamic.Items[4].Key.Text[0] == '\0');
	Check("bucket: dynamic SetCapacity 0 empties", dynamic.SetCapacity(0, nullptr) && dynamic.Count == 0
		&& dynamic.Capacity == 0);

	// The deleting destructor: an owned block freed, a caller's kept.
	SchemeEntry kept[1];
	std::strcpy(kept[0].Key.Text, "KEEP");
	delete new DynamicVectorClass<SchemeEntry>(3, nullptr);
	delete new DynamicVectorClass<SchemeEntry>(1, kept);
	Check("bucket: a caller's block made empty and left", kept[0].Key.Text[0] == '\0');
}

void TestOthers()
{
	// IndexClass<ObjectClass *>::Increase_Table_Size.
	IndexClass<ObjectClass *> index;
	ObjectClass * const object = reinterpret_cast<ObjectClass *>(0x1234);
	Check("index: grows by the amount", index.Increase_Table_Size(4) && index.IndexSize == 4 && index.IndexCount == 0);
	index.Add_Index(7, object);
	index.Add_Index(3, object);
	Check("index: grows again, pairs kept", index.Increase_Table_Size(2) && index.IndexSize == 6
		&& index.IndexTable[0].ID == 7 && index.IndexTable[1].ID == 3 && index.Archive == nullptr);
	Check("index: a negative amount fails", !index.Increase_Table_Size(-1) && index.IndexSize == 6);

	// VectorClass<CellStruct>::operator=.
	CellStruct cells[2] = {{1, 2}, {3, 4}};
	VectorClass<CellStruct> from(2, cells);
	VectorClass<CellStruct> to(5);
	to = from;
	Check("cells: = copies the capacity and items into a block of its own", to.Capacity == 2 && to.IsAllocated
		&& to.Items != cells && to.Items[1].X == 3 && to.Items[1].Y == 4);
	VectorClass<CellStruct> empty;
	to = empty;
	Check("cells: = an empty vector", to.Capacity == 0 && to.Items == nullptr && !to.IsAllocated);

	// VectorClass<HouseClass *>'s constructor.
	VectorClass<HouseClass *> owned(3, nullptr);
	Check("houses: own block", owned.Capacity == 3 && owned.Items != nullptr && owned.IsAllocated && owned.IsInitialized);
	HouseClass * block[2] = {};
	VectorClass<HouseClass *> borrowed(2, block);
	Check("houses: caller's block", borrowed.Items == block && !borrowed.IsAllocated);
	VectorClass<HouseClass *> none(0, block);
	Check("houses: no capacity, no items", none.Items == nullptr && none.Capacity == 0);

	// DynamicVectorClass<unsigned long>::AddItem.
	DynamicVectorClass<unsigned long> words(1, nullptr);
	words.CapacityIncrement = 2;
	Check("words: AddItem", words.AddItem(5ul) && words.Count == 1 && words.Items[0] == 5ul);
	Check("words: AddItem grows by the increment", words.AddItem(6ul) && words.Capacity == 3 && words.Items[1] == 6ul);
	unsigned long outside[1] = {};
	DynamicVectorClass<unsigned long> fixed(1, outside);
	fixed.AddItem(1ul);
	Check("words: a full caller's block does not grow", !fixed.AddItem(2ul) && fixed.Count == 1 && fixed.Capacity == 1);

	// VectorClass<SwizzlePointerClass>'s constructor.
	SwizzlePointerClass pointers[2] = {{11, &pointers}, {12, &pointers}};
	VectorClass<SwizzlePointerClass> swizzles(2, pointers);
	Check("swizzle: the caller's block zeroed", swizzles.Items == pointers && !swizzles.IsAllocated
		&& pointers[0].ID == 0 && pointers[0].Pointer == nullptr && pointers[1].ID == 0 && pointers[1].Pointer == nullptr);
	VectorClass<SwizzlePointerClass> own(3, nullptr);
	Check("swizzle: own block zeroed", own.IsAllocated && own.Capacity == 3 && own.Items != nullptr
		&& own.Items[2].ID == 0 && own.Items[2].Pointer == nullptr);
}

} // namespace

int main()
{
	TestWstrings();
	TestColours();
	TestBuckets();
	TestOthers();
	if (failures == 0) {
		std::printf("w22u_b2_vectors: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
