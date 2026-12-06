// Three copies of IndexClass's lookups (wave 27, batch b03), called
// directly (the members are private; an explicit instantiation of a
// template names them, which the language allows). Expected values by hand
// from the disassembly:
// - 0x41C590, TargetIndex's Search_For_Node (IndexClass<AbstractClass *>):
//   no pairs (+0x04 is 0): null, nothing else read or written. Unsorted
//   (+0x0C clear): the CRT qsort of the table (8-byte pairs, comparator
//   0x41C610), the archive (+0x10) cleared, the sorted flag set. Then the
//   binary search below.
// - 0x523440, TargetIndex's sorted search (__fastcall: table in ecx,
//   count in edx, the id by pointer): while the count is above 0 (signed),
//   half = count / 2 (cdq, sub, sar: toward zero); the pair at half
//   compared signed with the id: above, count = half; equal, that pair;
//   below, the table moves past it and count = count - 1 - half. Null at
//   the end. It stops at the first equal id it lands on.
// - 0x746EA0, the voxel caches' Is_Archive_Same (IndexClass<
//   VoxelCacheStruct *>): an archive (+0x10) whose id (its first dword)
//   equals the id; false without an archive. The pair count is not read.
#include "abstract/abstractclass.h"
#include "graphics/voxelcachestruct.h"
#include "runtime/indexclass.h"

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

using Targets = IndexClass<AbstractClass *>;
using Node = Targets::NodeElement;
using Voxels = IndexClass<VoxelCacheStruct *>;

// The private members, through an explicit instantiation.
template<class Tag, typename Tag::Type Member>
struct Reach
{
	friend typename Tag::Type Get(Tag) { return Member; }
};

struct SearchTag
{
	using Type = Node * (Targets::*)(int);
	friend Type Get(SearchTag);
};
struct SortedTag
{
	using Type = Node * (*)(Node *, int, int);
	friend Type Get(SortedTag);
};
struct ArchiveTag
{
	using Type = bool (Voxels::*)(int) const;
	friend Type Get(ArchiveTag);
};

template struct Reach<SearchTag, &Targets::Search_For_Node>;
template struct Reach<SortedTag, &Targets::Search_Sorted>;
template struct Reach<ArchiveTag, &Voxels::Is_Archive_Same>;

Node * Search(Targets & index, int id)
{
	return (index.*Get(SearchTag{}))(id);
}

Node * Sorted(Node * table, int count, int id)
{
	return Get(SortedTag{})(table, count, id);
}

bool ArchiveSame(Voxels const & index, int id)
{
	return (index.*Get(ArchiveTag{}))(id);
}

// Pointers never dereferenced, as the pairs' data.
alignas(8) unsigned char objects[8][8];

AbstractClass * Object(int i)
{
	return reinterpret_cast<AbstractClass *>(objects[i]);
}

void TestSearchForNode()
{
	// VERIFIES 0x41C590
	{
		// No pairs: null at once; the flag and the archive are left.
		Targets index;
		Node stray{4, nullptr};
		index.Archive = &stray;
		Check("empty: null", Search(index, 4) == nullptr);
		Check("empty: not sorted, archive kept", !index.IsSorted && index.Archive == &stray);
	}
	Targets index;
	int const ids[5] = {50, 10, 30, 20, 40};
	for (int i = 0; i < 5; ++i) {
		index.Add_Index(ids[i], Object(i));
	}
	index.Archive = &index.IndexTable[3];
	Node * const found = Search(index, 30);
	Check("unsorted: sorted first", index.IsSorted && index.IndexTable[0].ID == 10 && index.IndexTable[1].ID == 20
		&& index.IndexTable[2].ID == 30 && index.IndexTable[3].ID == 40 && index.IndexTable[4].ID == 50);
	Check("unsorted: the archive cleared", index.Archive == nullptr);
	Check("unsorted: the pair found", found == &index.IndexTable[2] && found->Data == Object(2));
	Check("pairs kept with their data", index.IndexTable[0].Data == Object(1) && index.IndexTable[4].Data == Object(0));

	// Sorted already: no sort, the archive left as it is.
	index.Archive = &index.IndexTable[1];
	Check("sorted: last id", Search(index, 50) == &index.IndexTable[4]);
	Check("sorted: first id", Search(index, 10) == &index.IndexTable[0]);
	Check("sorted: archive kept", index.Archive == &index.IndexTable[1]);
	Check("absent between", Search(index, 35) == nullptr);
	Check("absent below", Search(index, 5) == nullptr);
	Check("absent above", Search(index, 55) == nullptr);

	// The flag is trusted: an unsorted table marked sorted is not sorted
	// again, and the search misses 50 (half 1 is 10, then the last pair, 30).
	index.IndexTable[0].ID = 50;
	index.IndexTable[1].ID = 10;
	index.IndexTable[2].ID = 30;
	index.IndexCount = 3;
	Check("marked sorted: 10 found where it lies", Search(index, 10) == &index.IndexTable[1]);
	Check("marked sorted: 50 missed", Search(index, 50) == nullptr);
	Check("marked sorted: left unsorted", index.IndexTable[0].ID == 50 && index.IndexTable[1].ID == 10);

	// Unsorted again: negative ids sort first (signed).
	index.IsSorted = false;
	index.IndexTable[1].ID = -100;
	Node * const negative = Search(index, -100);
	Check("negative: sorted signed", index.IndexTable[0].ID == -100 && index.IndexTable[1].ID == 30
		&& index.IndexTable[2].ID == 50);
	Check("negative: found", negative == &index.IndexTable[0]);
}

void TestSortedSearch()
{
	// VERIFIES 0x523440
	Node table[7];
	for (int i = 0; i < 7; ++i) {
		table[i].ID = 1 + 2 * i; // 1, 3, ... 13
		table[i].Data = Object(i);
	}
	bool all = true;
	for (int i = 0; i < 7; ++i) {
		all = all && Sorted(table, 7, 1 + 2 * i) == &table[i];
	}
	Check("every id found", all);
	bool none = true;
	for (int id = 0; id <= 14; id += 2) {
		none = none && Sorted(table, 7, id) == nullptr;
	}
	Check("even ids absent", none);
	Check("count 0: null", Sorted(table, 0, 1) == nullptr);
	Check("count -1: null", Sorted(table, -1, 1) == nullptr);
	// Only `count` pairs are searched: 5 lies past two.
	Check("count 2: 3 found", Sorted(table, 2, 3) == &table[1]);
	Check("count 2: 5 not", Sorted(table, 2, 5) == nullptr);

	// Equal ids: the first one landed on, not the lowest.
	Node same[6] = {{2, nullptr}, {4, nullptr}, {4, nullptr}, {4, nullptr}, {4, nullptr}, {6, nullptr}};
	Check("equal ids: half 3", Sorted(same, 6, 4) == &same[3]);
	Node four[4] = {{5, nullptr}, {5, nullptr}, {5, nullptr}, {5, nullptr}};
	Check("all equal: half 2", Sorted(four, 4, 5) == &four[2]);
	// After a step right: count 6, half 3 (4 < 7): base 4, count 2, half
	// 1: pair 5.
	Node right[6] = {{1, nullptr}, {2, nullptr}, {3, nullptr}, {4, nullptr}, {7, nullptr}, {7, nullptr}};
	Check("equal ids after a step right: pair 5", Sorted(right, 6, 7) == &right[5]);

	// Signed: -100 below 0 (unsigned it would be above everything).
	Node signs[4] = {{-100, nullptr}, {-1, nullptr}, {0, nullptr}, {7, nullptr}};
	Check("signed: -100", Sorted(signs, 4, -100) == &signs[0]);
	Check("signed: -1", Sorted(signs, 4, -1) == &signs[1]);
	Check("signed: 7", Sorted(signs, 4, 7) == &signs[3]);
	Check("signed: -50 absent", Sorted(signs, 4, -50) == nullptr);
}

void TestArchiveSame()
{
	// VERIFIES 0x746EA0
	Voxels index;
	Check("no archive: false", !ArchiveSame(index, 0) && !ArchiveSame(index, 42));
	Voxels::NodeElement node{42, nullptr};
	index.Archive = &node;
	Check("archive 42: 42", ArchiveSame(index, 42));
	Check("archive 42: not 43", !ArchiveSame(index, 43));
	Check("archive 42: not -42", !ArchiveSame(index, -42));
	Check("the pair count is not read", index.IndexCount == 0 && ArchiveSame(index, 42));
	node.ID = -1;
	Check("archive -1: -1", ArchiveSame(index, -1) && !ArchiveSame(index, 0));
	index.Archive = nullptr;
}

} // namespace

int main()
{
	TestSearchForNode();
	TestSortedSearch();
	TestArchiveSame();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
