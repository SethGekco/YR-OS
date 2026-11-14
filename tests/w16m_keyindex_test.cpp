// IndexClass's Remove_Index and Is_Present as the keyboard's index of
// commands by key (0x87F680) has them, wave 16b, middle range: the
// template's code, instantiated over a pointer as that index is. Expected
// values by hand from the disassembly.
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

struct Command
{
	int Mark;
};

Command Space{1}, Escape{2}, Delete{3}, KeyA{4}, KeyB{5};

// VERIFIES 0x538980
void TestIsPresent()
{
	IndexClass<Command *> index;
	Check("present: nothing in an empty index", !index.Is_Present(0x20));
	index.Add_Index(0x41, &KeyA);
	index.Add_Index(0x2E, &Delete);
	index.Add_Index(0x1B, &Escape);
	index.Add_Index(0x20, &Space);
	Check("present: unsorted until asked", !index.IsSorted);
	Check("present: a key there", index.Is_Present(0x2E));
	Check("present: sorted, the pair remembered", index.IsSorted && index.Archive != nullptr && index.Archive->ID == 0x2E
		&& index.Archive->Data == &Delete);
	Check("present: sorted by key", index.IndexTable[0].ID == 0x1B && index.IndexTable[1].ID == 0x20
		&& index.IndexTable[2].ID == 0x2E && index.IndexTable[3].ID == 0x41);
	Check("present: a key not there, the archive kept", !index.Is_Present(0x99) && index.Archive->ID == 0x2E);
	// The archive answers before any sorting: a pair added after it leaves
	// the table unsorted.
	Check("present: another key", index.Is_Present(0x41) && index.Archive->ID == 0x41);
	index.Add_Index(0x42, &KeyB);
	Check("present: the remembered key, no sort", index.Is_Present(0x41) && !index.IsSorted);
	Check("present: a new key sorts first", index.Is_Present(0x42) && index.IsSorted && index.IndexTable[4].ID == 0x42);
}

// VERIFIES 0x5388A0
void TestRemove()
{
	IndexClass<Command *> index;
	Check("remove: nothing from an empty index", !index.Remove_Index(0x2E));
	index.Add_Index(0x41, &KeyA);
	index.Add_Index(0x2E, &Delete);
	index.Add_Index(0x1B, &Escape);
	index.Add_Index(0x20, &Space);
	index.Is_Present(0x41);
	Check("remove: a key", index.Remove_Index(0x2E));
	Check("remove: one fewer, the gap closed", index.Count() == 3 && index.IndexTable[0].ID == 0x1B
		&& index.IndexTable[1].ID == 0x20 && index.IndexTable[2].ID == 0x41 && index.IndexTable[2].Data == &KeyA);
	Check("remove: the freed pair zeroed, the archive forgotten", index.IndexTable[3].ID == 0
		&& index.IndexTable[3].Data == nullptr && index.Archive == nullptr);
	Check("remove: the key gone", !index.Remove_Index(0x2E) && index.Count() == 3);
	// An unsorted table is sorted first.
	index.Add_Index(0x10, &KeyB);
	Check("remove: from an unsorted table", index.Remove_Index(0x20) && index.IsSorted && index.Count() == 3
		&& index.IndexTable[0].ID == 0x10 && index.IndexTable[1].ID == 0x1B && index.IndexTable[2].ID == 0x41);
	Check("remove: the last", index.Remove_Index(0x41) && index.Count() == 2 && index.IndexTable[2].ID == 0);
}

} // namespace

int main()
{
	TestIsPresent();
	TestRemove();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
