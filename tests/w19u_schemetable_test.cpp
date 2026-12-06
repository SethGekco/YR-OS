// The palette scheme table's constructor, destructor and Destroy, and the
// bucket vector's constructor (wave 19b, upper range). Expected values by
// hand from the disassembly: theater -1, two empty lists growing by 10, 31
// buckets growing by 10 hashed by SchemeNameHash; the destructor frees the
// colours' names, every node a walk of the table meets (an entry with an
// empty key is passed over) with its scheme list, the buckets and the hash
// table - watched through the replaced operator delete below, which
// records the blocks of interest it is handed. "ANIM" hashes to bucket 16
// (see tests/w11u_schemetable_test.cpp).
// VERIFIES 0x627170
// VERIFIES 0x6272A0
// VERIFIES 0x626FF0
// VERIFIES 0x628ED0
#include "convert/colorscheme.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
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

// The blocks watched and those of them freed.
std::set<void const *> * watched = nullptr;
std::set<void const *> * freed = nullptr;

void Note(void * block)
{
	if (watched != nullptr && block != nullptr && watched->count(block) != 0) {
		freed->insert(block);
	}
}

// A block watched anew forgets an earlier free at its address (the heap
// hands freed blocks out again: on Windows' heap the next test's lists
// get the addresses of the last test's).
void Watch(void const * block)
{
	watched->insert(block);
	freed->erase(block);
}

bool Freed(void const * block)
{
	return freed->count(block) != 0;
}

// A new[] block of objects with destructors starts a cookie before the
// first element (its size depends on the C++ ABI): either address counts.
void WatchArray(void const * first)
{
	Watch(first);
	Watch(static_cast<char const *>(first) - sizeof(std::size_t));
}

bool ArrayFreed(void const * first)
{
	return Freed(first) || Freed(static_cast<char const *>(first) - sizeof(std::size_t));
}

using Entry = HashObject<HashString, SchemeNode *>;

void TestConstructor()
{
	Check("start: no table", PaletteSchemeTable::Instance == nullptr);
	PaletteSchemeTable * const table = new PaletteSchemeTable();
	Check("ctor: theater -1", table->Theater == -1);
	Check("ctor: the names, empty, growing by 10", table->Names != nullptr && table->Names->Count == 0
		&& table->Names->Capacity == 0 && table->Names->CapacityIncrement == 10 && table->Names->IsInitialized);
	Check("ctor: the colours, empty, growing by 10", table->Colors != nullptr && table->Colors->Count == 0
		&& table->Colors->Capacity == 0 && table->Colors->CapacityIncrement == 10);
	HashTable<HashString, SchemeNode *> * const palettes = table->Palettes;
	Check("ctor: 31 buckets, the step 10, SchemeNameHash", palettes != nullptr && palettes->BucketCount == 31
		&& palettes->BucketGrowthStep == 10 && palettes->BucketHashFunction == SchemeNameHash);
	bool buckets = palettes != nullptr && palettes->Buckets != nullptr;
	for (int i = 0; buckets && i < 31; ++i) {
		buckets = palettes->Buckets[i].Count == 0 && palettes->Buckets[i].Capacity == 0
			&& palettes->Buckets[i].CapacityIncrement == 10;
	}
	Check("ctor: every bucket empty, growing by 10", buckets);
	Check("ctor: Instance not touched", PaletteSchemeTable::Instance == nullptr);

	// The destructor of a table that is not Instance: Instance is made to
	// clear the names (quirk kept); this table's own parts are freed.
	void const * const names = table->Names;
	void const * const colors = table->Colors;
	void const * const first = palettes->Buckets;
	Watch(names);
	Watch(colors);
	Watch(palettes);
	WatchArray(first);
	delete table;
	Check("dtor (not Instance): its lists freed", Freed(names) && Freed(colors));
	Check("dtor (not Instance): the buckets and the hash table freed", ArrayFreed(first) && Freed(palettes));
	Check("dtor (not Instance): Instance made by the inlined ClearPaletteColors",
		PaletteSchemeTable::Instance != nullptr && PaletteSchemeTable::Instance->Theater == -1);
	PaletteSchemeTable::Destroy();
	Check("destroy: Instance cleared", PaletteSchemeTable::Instance == nullptr);
}

void TestNoHashTable()
{
	PaletteSchemeTable * const table = new PaletteSchemeTable();
	delete[] table->Palettes->Buckets;
	delete table->Palettes;
	table->Palettes = nullptr;
	DynamicVectorClass<char *> * const names = table->Names;
	DynamicVectorClass<HSVColor> * const colors = table->Colors;
	Watch(names);
	delete table;
	Check("dtor (no hash table): nothing done", !Freed(names) && PaletteSchemeTable::Instance == nullptr);
	delete names;
	delete colors;
}

void TestDestroy()
{
	PaletteSchemeTable::Destroy();
	Check("destroy: no table, nothing", PaletteSchemeTable::Instance == nullptr);

	PaletteSchemeTable * const table = PaletteSchemeTable::Get();
	HSVColor const gold{30, 200, 255};
	ColorScheme::AddPaletteColor("Gold", &gold);
	char const * const name = table->Names->Count == 1 ? table->Names->Items[0] : nullptr;
	Check("destroy: a colour added", name != nullptr && table->Colors->Count == 1);

	// A node under "ANIM" (bucket 16), with an empty scheme list.
	SchemeNode * const node = new SchemeNode();
	std::strcpy(node->Name, "ANIM");
	node->Schemes = new DynamicVectorClass<ColorScheme *>();
	HashString const key("ANIM");
	Check("destroy: ANIM hashes to bucket 16", SchemeNameHash(key) % 31 == 16);
	table->Palettes->Buckets[16].AddItem(Entry{key, node});
	// An entry with an empty key: the walk passes it over.
	SchemeNode * const skipped = new SchemeNode();
	table->Palettes->Buckets[3].AddItem(Entry{HashString(), skipped});

	Watch(name);
	Watch(node);
	Watch(node->Schemes);
	Watch(skipped);
	Watch(table);
	Watch(table->Names);
	Watch(table->Colors);
	Watch(table->Palettes);
	WatchArray(table->Palettes->Buckets);
	void const * const schemes = node->Schemes;
	void const * const first = table->Palettes->Buckets;
	void const * const palettes = table->Palettes;
	void const * const lists[] = {table->Names, table->Colors};
	PaletteSchemeTable::Destroy();
	Check("destroy: Instance cleared", PaletteSchemeTable::Instance == nullptr);
	Check("destroy: the table freed", Freed(table));
	Check("destroy: the colour's name freed", Freed(name));
	Check("destroy: the node and its scheme list freed", Freed(node) && Freed(schemes));
	Check("destroy: the entry with no key passed over", !Freed(skipped));
	Check("destroy: both lists, the buckets and the hash table freed", Freed(lists[0]) && Freed(lists[1])
		&& ArrayFreed(first) && Freed(palettes));
	delete skipped;
}

void TestBucketConstructor()
{
	VectorClass<Entry> none(0, nullptr);
	Check("bucket ctor (0): no block", none.Items == nullptr && none.Capacity == 0 && !none.IsAllocated
		&& none.IsInitialized);

	VectorClass<Entry> own(3, nullptr);
	bool empty = own.Items != nullptr;
	for (int i = 0; empty && i < 3; ++i) {
		empty = own.Items[i].Key.Text[0] == '\0';
	}
	Check("bucket ctor (own block): owned, three empty keys", own.IsAllocated && own.Capacity == 3 && empty);

	alignas(Entry) static unsigned char raw[3 * sizeof(Entry)];
	std::memset(raw, 0xAB, sizeof raw);
	Entry * const block = reinterpret_cast<Entry *>(raw);
	{
		VectorClass<Entry> lent(3, block);
		bool cleared = lent.Items == block && !lent.IsAllocated && lent.Capacity == 3;
		for (int i = 0; cleared && i < 3; ++i) {
			cleared = raw[i * sizeof(Entry)] == 0 && raw[i * sizeof(Entry) + 1] == 0xAB;
		}
		Check("bucket ctor (caller's block): kept, each key's first byte cleared only", cleared);
	}
}

} // namespace

// Records the blocks of interest handed back; the default allocation is
// malloc's, so free() gives the block back.
void operator delete(void * block) noexcept
{
	Note(block);
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	Note(block);
	std::free(block);
}

void operator delete[](void * block) noexcept
{
	Note(block);
	std::free(block);
}

void operator delete[](void * block, std::size_t) noexcept
{
	Note(block);
	std::free(block);
}

int main()
{
	static std::set<void const *> watchedSet;
	static std::set<void const *> freedSet;
	watched = &watchedSet;
	freed = &freedSet;
	TestConstructor();
	TestNoHashTable();
	TestDestroy();
	TestBucketConstructor();
	watched = nullptr;
	freed = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
