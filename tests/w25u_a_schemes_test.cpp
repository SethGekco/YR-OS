// The palette scheme table's members no caller in the executable reaches
// (wave 25b, the code between the functions): the name hash (converted
// before without its marker), the node's constructor, the second copy of
// DeleteSchemes and SetSchemes, the table's Make, Find_Schemes,
// Add_Palette, Remake_Schemes and Set_Theater. The table's theater stays
// -1, so MakeSchemes answers null (no palette is read). Frees are seen
// through the replaced operator delete below. Expected values by hand from
// the pseudocode; "ANIM" hashes to 16 ((65 % 31 = 3, (78 + 78) % 31 = 1,
// (73 + 26) % 31 = 6, (77 + 156) % 31 = 16).
#include "convert/colorscheme.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::set<void const *> * freed = nullptr;

bool Freed(void const * block)
{
	return freed->count(block) != 0;
}

using Entry = HashObject<HashString, SchemeNode *>;

void TestHash()
{
	// VERIFIES 0x626660
	Check("hash: ANIM", SchemeNameHash(HashString("ANIM")) == 16);
	Check("hash: empty", SchemeNameHash(HashString("")) == 0);
	// A byte above 0x7F counts signed: (-1 + 0) % 31 = -1.
	char high[2] = {static_cast<char>(0xFF), 0};
	Check("hash: signed byte", static_cast<int>(SchemeNameHash(HashString(high))) == -1);
}

void TestNode()
{
	auto * const list = new DynamicVectorClass<ColorScheme *>();
	// VERIFIES 0x626250
	SchemeNode node("ANIM", list);
	Check("node ctor: the name and the list", std::strcmp(node.Name, "ANIM") == 0 && node.Schemes == list);

	// VERIFIES 0x626290
	list->AddItem(nullptr); // a null scheme is passed over
	node.DeleteSchemes();
	Check("delete schemes (second copy): the list freed and cleared", Freed(list) && node.Schemes == nullptr);
	node.DeleteSchemes();
	Check("delete schemes: nothing without a list", node.Schemes == nullptr);

	// VERIFIES 0x6262F0
	auto * const first = new DynamicVectorClass<ColorScheme *>();
	auto * const second = new DynamicVectorClass<ColorScheme *>();
	node.SetSchemes(first);
	Check("set schemes: from none", node.Schemes == first);
	node.SetSchemes(second);
	Check("set schemes: the old list freed", Freed(first) && node.Schemes == second);
	delete second;
	node.Schemes = nullptr;
}

void TestTable()
{
	Check("start: no table", PaletteSchemeTable::Instance == nullptr);
	// VERIFIES 0x627020
	PaletteSchemeTable::Make();
	PaletteSchemeTable * const table = PaletteSchemeTable::Instance;
	Check("make: a table, theater -1, 31 buckets", table != nullptr && table->Theater == -1
		&& table->Palettes != nullptr && table->Palettes->BucketCount == 31);
	PaletteSchemeTable::Make();
	Check("make: kept when there is one", PaletteSchemeTable::Instance == table);

	// VERIFIES 0x6274F0
	Check("find: none", table->Find_Schemes("ANIM") == nullptr);
	auto * const list = new DynamicVectorClass<ColorScheme *>();
	SchemeNode * const node = new SchemeNode("ANIM", list);
	table->Palettes->Buckets[16].AddItem(Entry{HashString("ANIM"), node});
	Check("find: the node's schemes", table->Find_Schemes("ANIM") == list);
	Check("find: another name", table->Find_Schemes("UNIT") == nullptr);

	// VERIFIES 0x627A10
	table->Remake_Schemes("ANIM");
	Check("remake: the old list freed, MakeSchemes' null in its place", Freed(list) && node->Schemes == nullptr);

	// VERIFIES 0x6278C0
	// "UNIT": U 85 % 31 = 23, N (78 + 598) % 31 = 25, I (73 + 650) % 31 = 10,
	// T (84 + 260) % 31 = 3.
	Check("add: UNIT hashes to 3", SchemeNameHash(HashString("UNIT")) == 3);
	table->Add_Palette("UNIT");
	DynamicVectorClass<Entry> const & bucket = table->Palettes->Buckets[3];
	SchemeNode * const added = bucket.Count == 1 ? bucket.Items[0].Value : nullptr;
	Check("add: one entry under UNIT", added != nullptr && std::strcmp(bucket.Items[0].Key.Text, "UNIT") == 0
		&& std::strcmp(added->Name, "UNIT") == 0 && added->Schemes == nullptr);
	table->Add_Palette("ANIM");
	Check("add: a name in the table already is not added",
		table->Palettes->Buckets[16].Count == 1 && table->Palettes->Buckets[16].Items[0].Value == node);

	// VERIFIES 0x627B20
	auto * const again = new DynamicVectorClass<ColorScheme *>();
	node->Schemes = again;
	table->Theater = 4;
	table->Set_Theater(-1);
	Check("set theater: the theater, every node remade", table->Theater == -1 && Freed(again)
		&& node->Schemes == nullptr && added->Schemes == nullptr);

	PaletteSchemeTable::Destroy();
	Check("end: the table destroyed", PaletteSchemeTable::Instance == nullptr);
}

} // namespace

// Records the blocks handed back; the default allocation is malloc's.
void operator delete(void * block) noexcept
{
	if (freed != nullptr && block != nullptr) {
		freed->insert(block);
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	if (freed != nullptr && block != nullptr) {
		freed->insert(block);
	}
	std::free(block);
}

int main()
{
	static std::set<void const *> freedSet;
	TestHash();
	freed = &freedSet;
	TestNode();
	TestTable();
	freed = nullptr;
	if (failures == 0) {
		std::printf("w25u_a_schemes: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
