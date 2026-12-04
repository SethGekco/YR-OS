// Five small functions of the second batch (wave 25a, fork 1): the quarry
// named by text (QuarryFromName), a vector deleting destructor of a class
// with an empty destructor (Delete_Plain_Items), the name list's AddItem
// (DynamicVectorClass<char const *>), RefCountPtr's deleting destructor
// (through delete) and the text printer's deleting destructor
// (BitText::Destroy). Expected values by hand from the disassembly.
// VERIFIES 0x645B60
// VERIFIES 0x6AC890
// VERIFIES 0x734390
// VERIFIES 0x65D4D0
// VERIFIES 0x435560
// VERIFIES 0x434B10
#include "bitfont/bitfont.h"
#include "runtime/lowervectors.h"
#include "runtime/refcountptr.h"
#include "runtime/vectorclass.h"
#include "team/quarry.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestQuarry()
{
	char const * const names[12] = {"N/A", "Anything", "Buildings - any", "Harvesters", "Infantry",
		"Vehicles - any", "Factories", "Base Defenses", "Base Threats", "Power Facilities",
		"Occupiable Buildings Only", "Tech Buildings Only"};
	bool all = true;
	for (int i = 0; i < 12; ++i) {
		all = all && QuarryFromName(names[i]) == i && std::strcmp(QuarryNames[i], names[i]) == 0;
	}
	Check("quarry: each name, its index", all);
	Check("quarry: case ignored", QuarryFromName("base threats") == 8 && QuarryFromName("HARVESTERS") == 3
		&& QuarryFromName("n/a") == 0);
	Check("quarry: no match, 0", QuarryFromName("Buildings") == 0 && QuarryFromName("") == 0
		&& QuarryFromName("Tech Buildings Only ") == 0);
}

void TestPlainItems()
{
	// One object (no bit 2): freed with bit 1, the answer the object.
	void * const one = ::operator new(8);
	Check("plain: one, kept", Delete_Plain_Items(one, 0) == one);
	Check("plain: one, freed", Delete_Plain_Items(one, 1) == one);
	// An array (bit 2): the count word before it is the block and the answer.
	int * const block = static_cast<int *>(::operator new(4 + 3 * 8));
	block[0] = 3;
	void * const items = block + 1;
	Check("plain: array, kept", Delete_Plain_Items(items, 2) == block && block[0] == 3);
	Check("plain: array, freed", Delete_Plain_Items(items, 3) == block);
}

void TestNameList()
{
	char const * const a = "A";
	char const * const b = "B";
	DynamicVectorClass<char const *> names;
	Check("names: grows from nothing", names.AddItem(a) && names.Count == 1 && names.Capacity == 10
		&& names.IsAllocated && names.Items[0] == a);
	bool added = true;
	for (int i = 1; i < 10; ++i) {
		added = added && names.AddItem(b);
	}
	Check("names: ten fit", added && names.Count == 10 && names.Capacity == 10);
	Check("names: the eleventh grows by ten", names.AddItem(a) && names.Count == 11 && names.Capacity == 20
		&& names.Items[0] == a && names.Items[9] == b && names.Items[10] == a);
	// Full and no growth: false.
	DynamicVectorClass<char const *> fixed;
	fixed.CapacityIncrement = 0;
	Check("names: no growth from nothing", !fixed.AddItem(a) && fixed.Count == 0);
	// A borrowed block, full: not grown (not the vector's own).
	char const * borrowed[2] = {};
	DynamicVectorClass<char const *> lent(2, borrowed);
	Check("names: a borrowed block fills", lent.AddItem(a) && lent.AddItem(b) && borrowed[0] == a && borrowed[1] == b);
	Check("names: a borrowed block, full", !lent.AddItem(a) && lent.Count == 2 && lent.Items == borrowed);
}

class Counted : public RefCounted
{
public:
	void Release() override
	{
		--RefCount;
		++Releases;
	}
	int Releases = 0;
};

void TestPointerDelete()
{
	Counted object;
	RefCountPtr * const pointer = new RefCountPtr;
	pointer->Assign(&object);
	delete pointer; // slot 0 with 1
	Check("pointer: the reference given back", object.Releases == 1 && object.RefCount == 0);
	RefCountPtr * const empty = new RefCountPtr;
	delete empty;
	Check("pointer: empty, nothing released", object.Releases == 1);
}

int fontDeaths = 0;

class CountedFont : public BitFont
{
public:
	~CountedFont() override { ++fontDeaths; }
};

void TestTextDestroy()
{
	BitFont * const saved = BitFont::Instance;
	// The font deleted and forgotten; the printer kept without bit 0.
	BitFont::Instance = new CountedFont;
	BitText kept;
	Check("text: the answer", kept.Destroy(0) == &kept);
	Check("text: the font deleted", fontDeaths == 1 && BitFont::Instance == nullptr);
	// No font: nothing deleted.
	Check("text: no font", kept.Destroy(0) == &kept && fontDeaths == 1 && BitFont::Instance == nullptr);
	// Bit 0: the printer freed as well.
	BitFont::Instance = new CountedFont;
	BitText * const made = new BitText;
	auto const address = reinterpret_cast<std::uintptr_t>(made);
	Check("text: freed, the answer", reinterpret_cast<std::uintptr_t>(made->Destroy(1)) == address);
	Check("text: freed, the font deleted", fontDeaths == 2 && BitFont::Instance == nullptr);
	BitFont::Instance = saved;
}

} // namespace

int main()
{
	TestQuarry();
	TestPlainItems();
	TestNameList();
	TestPointerDelete();
	TestTextDestroy();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
