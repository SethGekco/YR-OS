// VERIFIES 0x52B080 (IndexClass::IndexClass), VERIFIES 0x52B0A0
// (IndexClass::Add_Index), VERIFIES 0x52B170 and VERIFIES 0x52B390
// (IndexClass::Is_Present), VERIFIES 0x52B210 and VERIFIES 0x52B430
// (IndexClass::operator[]), VERIFIES 0x52B2B0 (IndexClass::Remove_Index),
// VERIFIES 0x52B4D0 and VERIFIES 0x52B600 (IndexClass::Is_Archive_Same),
// VERIFIES 0x52B4F0 and VERIFIES 0x52B620 (IndexClass::Search_For_Node),
// VERIFIES 0x52B570 (IndexClass::Increase_Table_Size), VERIFIES 0x52B6D0 and
// VERIFIES 0x52B750 (the sorted binary search). Expected values worked out by
// hand; the order of colliding ids after the CRT qsort from the Python model
// in tests/qsort_test.cpp (scratch w2b_qsort_model.py).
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

} // namespace

int main()
{
	IndexClass<char const *> index;
	Check("starts empty", index.IndexTable == nullptr && index.IndexCount == 0 && index.IndexSize == 0
		&& !index.IsSorted && index.Archive == nullptr);
	Check("empty: not present", !index.Is_Present(5));
	Check("empty: nothing", index[5] == nullptr);
	Check("empty: nothing to remove", !index.Remove_Index(5));

	// The first add makes room for ten; the eleventh doubles it.
	Check("add", index.Add_Index(30, "thirty"));
	Check("first table", index.IndexSize == 10 && index.IndexCount == 1 && !index.IsSorted);
	for (int i = 1; i < 10; ++i) {
		index.Add_Index(i * 3, "x");
	}
	Check("ten fit", index.IndexSize == 10 && index.IndexCount == 10);
	index.Add_Index(100, "hundred");
	Check("eleventh doubles", index.IndexSize == 20 && index.IndexCount == 11);
	Check("growth forgets the archive", index.Archive == nullptr);

	// Adding leaves the table unsorted; a lookup sorts it and sets the
	// archive to the node found.
	Check("present", index.Is_Present(30));
	Check("sorted by the lookup", index.IsSorted);
	Check("archive set", index.Archive != nullptr && index.Archive->ID == 30);
	bool ascending = true;
	for (int i = 1; i < index.IndexCount; ++i) {
		ascending = ascending && index.IndexTable[i - 1].ID < index.IndexTable[i].ID;
	}
	Check("table ascending", ascending);
	Check("fetch", index[100] != nullptr && index[100][0] == 'h');
	Check("fetch moved the archive", index.Archive->ID == 100);
	Check("absent", !index.Is_Present(31) && index[31] == nullptr);
	Check("absent keeps the archive", index.Archive->ID == 100);

	// Remove closes the gap and zeroes the slot after the last pair.
	Check("remove", index.Remove_Index(3));
	Check("removed", index.IndexCount == 10 && !index.Is_Present(3));
	Check("slot after the end zeroed", index.IndexTable[10].ID == 0 && index.IndexTable[10].Data == nullptr);
	Check("remove forgets the archive", index.Archive == nullptr || index.Archive->ID != 3);
	Check("remove absent", !index.Remove_Index(3));

	// Negative ids compare as signed and sort before zero.
	index.Add_Index(-7, "minus");
	Check("negative present", index.Is_Present(-7));
	Check("negative sorts first", index.IndexTable[0].ID == -7);

	// Increase_Table_Size: grows, keeps the pairs, refuses negatives.
	int const before = index.IndexSize;
	Check("grow by five", index.Increase_Table_Size(5) && index.IndexSize == before + 5);
	Check("pairs kept", index.Is_Present(100) && index.Is_Present(-7));
	Check("grow by zero", index.Increase_Table_Size(0) && index.IndexSize == before + 5);
	Check("negative growth refused", !index.Increase_Table_Size(-1));

	// Two pairs with the same id (a hash collision): the qsort order and
	// the binary search decide which is found. For adds of
	// (10,A) (5,B) (7,C) (5,D) (1,E) the model gives the table
	// E D B C A and the search for 5 lands on B.
	IndexClass<char const *> collide;
	collide.Add_Index(10, "A");
	collide.Add_Index(5, "B");
	collide.Add_Index(7, "C");
	collide.Add_Index(5, "D");
	collide.Add_Index(1, "E");
	Check("collision: found", collide.Is_Present(5));
	Check("collision: table order", collide.IndexTable[0].Data[0] == 'E' && collide.IndexTable[1].Data[0] == 'D'
		&& collide.IndexTable[2].Data[0] == 'B' && collide.IndexTable[3].Data[0] == 'C' && collide.IndexTable[4].Data[0] == 'A');
	Check("collision: which one", collide[5][0] == 'B');
	// Removing by the id takes the one the search finds (B); D remains.
	Check("collision: remove", collide.Remove_Index(5));
	Check("collision: the other remains", collide.Is_Present(5) && collide[5][0] == 'D');

	// Clear frees everything.
	collide.Clear();
	Check("clear", collide.IndexTable == nullptr && collide.IndexCount == 0 && collide.IndexSize == 0
		&& !collide.IsSorted && collide.Archive == nullptr);

	// Adding after a lookup makes the table unsorted again, and the next
	// lookup sorts it (new pairs are found).
	index.Add_Index(55, "fifty-five");
	Check("add unsorts", !index.IsSorted);
	Check("new pair found", index.Is_Present(55) && index.IsSorted);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
