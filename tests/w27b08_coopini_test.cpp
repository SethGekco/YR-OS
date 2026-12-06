// The cooperative campaigns' INI (CoopCampaignINIClass, wave 27b, batch 08):
// its constructor, its destructor, the campaign record's array destructor
// and the global's exit routine. Expected values by hand from the
// disassembly. The frees are seen through the program's operator delete,
// replaced here by a recorder (operator new too, for the array's block).
// - Constructor (0x49DA60): CCINIClass's in line (CurrentSectionName +0x04
//   and CurrentSection +0x08 cleared, the section list's two sentinels
//   linked to each other, the index +0x28 .. +0x38 cleared, LineComments
//   +0x3C cleared, Digested +0x40 cleared; the digest +0x41 not written),
//   then Loaded (+0x60) cleared. +0x58 (Entries) and +0x5C (Count) are
//   not written (FIX CoopIniCtorZeroed clears them).
// - Destructor (0x49E510): without a list (+0x58 null) straight to
//   INIClass's destructor. Else for each of the Count campaigns: with a
//   map block (+0x0C) its Name (+0x04), AI (+0x40) and the block freed in
//   that order (none of them without one); then the enemy lists (+0x28)
//   and the player lists (+0x10): each name of each list freed, the list
//   emptied (slot 3, its storage freed) and deleted (slot 0 with 1), then
//   the outer list emptied (slot 3). Then the array's vector destructor in
//   line (the count before the block, the records from the last), the
//   block freed, the pointer and Loaded cleared (stores no one reads
//   after the object is gone), INIClass's destructor.
// - Entry's vector deleting destructor (0x49E7C0): for each record from
//   the last, LoadScreenPalette (+0x48) and LoadScreen (+0x44) destroyed
//   (Wstring 0x7B46F0, their buffers freed), then Enemies (+0x28) and
//   Players (+0x10) as VectorClass (their storage freed when it is their
//   own; the count not looked at); bit 0 frees the block (bit 1 clear: the
//   one record, the same steps).
// - Exit routine (0x49B420): `mov ecx, 0x89F518; jmp 0x49E510`, the
//   destructor run on the global.
#include "coopcamp/coopcampaignini.h"
#include "runtime/fixes.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <type_traits>
#include <vector>

namespace {

bool Recording = false;
std::vector<void *> & Freed()
{
	static std::vector<void *> * const freed = new std::vector<void *>;
	return *freed;
}

void Note(void * block)
{
	if (Recording && block != nullptr) {
		Recording = false; // the vector's own growth is not noted
		Freed().push_back(block);
		Recording = true;
	}
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size == 0 ? 1 : size);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}
void * operator new[](std::size_t size)
{
	return ::operator new(size);
}
void operator delete(void * block) noexcept
{
	Note(block);
	std::free(block);
}
void operator delete[](void * block) noexcept
{
	::operator delete(block);
}
void operator delete(void * block, std::size_t) noexcept
{
	::operator delete(block);
}
void operator delete[](void * block, std::size_t) noexcept
{
	::operator delete(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Entry = CoopCampaignINIClass::Entry;
using Names = DynamicVectorClass<char *>;

char * Text(char const * text)
{
	std::size_t const length = std::strlen(text) + 1;
	char * const copy = static_cast<char *>(::operator new(length));
	std::memcpy(copy, text, length);
	return copy;
}

// A list of `count` new names, appended to `outer`; its storage and names
// noted in `made` in the order they will be freed.
Names * List(DynamicVectorClass<Names *> & outer, int count, char const * stem)
{
	Names * const list = new Names;
	for (int i = 0; i < count; ++i) {
		char name[32];
		std::snprintf(name, sizeof name, "%s%d", stem, i);
		list->AddItem(Text(name));
	}
	outer.AddItem(list);
	return list;
}

// What freeing a list's contents gives: its names, its storage, itself.
void Expect_List(std::vector<void *> & expected, Names * list)
{
	for (int i = 0; i < list->Count; ++i) {
		expected.push_back(list->Items[i]);
	}
	if (list->Items != nullptr) {
		expected.push_back(list->Items);
	}
	expected.push_back(list);
}

alignas(CoopCampaignINIClass) unsigned char Storage[sizeof(CoopCampaignINIClass)];

void TestConstructor()
{
	std::memset(Storage, 0xCD, sizeof(Storage));
	auto * const ini = new (Storage) CoopCampaignINIClass;
	Check("constructor: not loaded", !ini->Loaded);
	Check("constructor: INIClass's fields", ini->CurrentSectionName == nullptr && ini->CurrentSection == nullptr
		&& ini->LineComments == nullptr);
	GenericNode const * const first = ini->Sections.FirstLink();
	Check("constructor: no sections, the sentinels linked", first != nullptr && first->Next() == nullptr
		&& first->Prev() != nullptr && first->Prev()->Next() == first && first->Prev()->Prev() == nullptr);
	Check("constructor: an empty index", ini->SectionIndex.IndexTable == nullptr && ini->SectionIndex.IndexCount == 0
		&& ini->SectionIndex.IndexSize == 0 && !ini->SectionIndex.IsSorted && ini->SectionIndex.Archive == nullptr);
	Check("constructor: no digest", !ini->Digested);
	unsigned char digest[sizeof(ini->Digest)];
	std::memset(digest, 0xCD, sizeof(digest));
	Check("constructor: the digest's bytes not written", std::memcmp(ini->Digest, digest, sizeof(digest)) == 0);
	std::uintptr_t pattern = 0;
	std::memset(&pattern, 0xCD, sizeof(pattern));
	int count = 0;
	std::memset(&count, 0xCD, sizeof(count));
	if constexpr (Fixes::Enabled) {
		Check("constructor (Fixes): the list and its count cleared", ini->Entries == nullptr && ini->Count == 0);
	} else {
		Check("constructor: the list and its count not written",
			reinterpret_cast<std::uintptr_t>(ini->Entries) == pattern && ini->Count == count);
	}
	ini->Entries = nullptr;
	ini->~CoopCampaignINIClass();
}

void TestDestructorWithoutList()
{
	auto * const ini = new (Storage) CoopCampaignINIClass;
	ini->Entries = nullptr;
	ini->Count = 5; // not looked at
	ini->Loaded = true;
	Freed().clear();
	Recording = true;
	ini->~CoopCampaignINIClass();
	Recording = false;
	Check("destructor: no list, nothing freed", Freed().empty());
}

void TestDestructor()
{
	auto * const ini = new (Storage) CoopCampaignINIClass;
	Entry * const entries = new Entry[3];
	ini->Entries = entries;
	ini->Count = 2; // the third record is not walked, only destroyed
	ini->Loaded = true;

	// Record 0: a map block, two enemy lists (one empty), one player list.
	Entry & zero = entries[0];
	zero.Name = static_cast<WideChar *>(::operator new(0x102));
	zero.AI = Text("Hard");
	zero.Maps = static_cast<CoopCampaignINIClass::MapNames *>(::operator new(2 * sizeof(CoopCampaignINIClass::MapNames)));
	zero.MapCount = 2;
	Names * const e0a = List(zero.Enemies, 2, "e0a");
	Names * const e0b = List(zero.Enemies, 0, "e0b");
	Names * const p0a = List(zero.Players, 1, "p0a");
	zero.LoadScreen = "LS0.SHP";
	zero.LoadScreenPalette = "LS0.PAL";
	// Record 1: no map block (its Name and AI are kept: the quirk), no
	// enemies, one player list; no palette.
	Entry & one = entries[1];
	one.Name = static_cast<WideChar *>(::operator new(0x102));
	one.AI = Text("Easy");
	Names * const p1a = List(one.Players, 3, "p1a");
	one.LoadScreen = "LS1.SHP";
	// Record 2 (past Count): a player list and a wide string.
	Entry & two = entries[2];
	Names * const p2a = List(two.Players, 1, "p2a");
	two.LoadScreenPalette = "LS2.PAL";

	std::vector<void *> expected;
	expected.push_back(zero.Name);
	expected.push_back(zero.AI);
	expected.push_back(zero.Maps);
	Expect_List(expected, e0a);
	Expect_List(expected, e0b);
	expected.push_back(zero.Enemies.Items);
	Expect_List(expected, p0a);
	expected.push_back(zero.Players.Items);
	Expect_List(expected, p1a);
	expected.push_back(one.Players.Items);
	// The vector destructor, from the last record: its strings, then the
	// lists' storage (only record 2's is still there).
	expected.push_back(two.LoadScreenPalette.Buffer);
	expected.push_back(two.Players.Items);
	expected.push_back(one.LoadScreen.Buffer);
	expected.push_back(zero.LoadScreenPalette.Buffer);
	expected.push_back(zero.LoadScreen.Buffer);
	WideChar * const keptName = one.Name;
	char * const keptAI = one.AI;
	char * const keptName2 = p2a->Items[0];
	void * const keptStorage2 = p2a->Items;

	Freed().clear();
	Recording = true;
	ini->~CoopCampaignINIClass();
	Recording = false;
	std::vector<void *> const & freed = Freed();
	// The last free is the array's block (from just before the records).
	bool const block = !freed.empty()
		&& static_cast<unsigned char *>(freed.back()) < reinterpret_cast<unsigned char *>(entries)
		&& static_cast<unsigned char *>(freed.back()) + 16 >= reinterpret_cast<unsigned char *>(entries);
	Check("destructor: the array's block freed last", block);
	std::vector<void *> body(freed.begin(), freed.end() - (freed.empty() ? 0 : 1));
	Check("destructor: the frees in the executable's order", body == expected);
	if (body != expected) {
		std::printf("  freed %zu, expected %zu\n", body.size(), expected.size());
	}
	// Left as the executable leaves them: record 1's name and AI (no map
	// block) and record 2's inner list (past Count).
	::operator delete(keptName);
	::operator delete(keptAI);
	::operator delete(keptName2);
	::operator delete(keptStorage2);
	::operator delete(p2a);
}

void TestEntryDestructor()
{
	// The array form: from the last record.
	Entry * const entries = new Entry[2];
	entries[0].LoadScreen = "A0";
	entries[0].LoadScreenPalette = "B0";
	entries[0].Enemies.AddItem(nullptr);
	entries[0].Players.AddItem(nullptr);
	entries[1].LoadScreen = "A1";
	entries[1].Players.AddItem(nullptr);
	// A list on storage of the caller's: not freed.
	Names * outside[2] = {};
	entries[1].Enemies.SetCapacity(2, outside);
	entries[1].Enemies.AddItem(nullptr);
	std::vector<void *> const expected = {
		entries[1].LoadScreen.Buffer,
		entries[1].Players.Items,
		entries[0].LoadScreenPalette.Buffer,
		entries[0].LoadScreen.Buffer,
		entries[0].Enemies.Items,
		entries[0].Players.Items,
	};
	Freed().clear();
	Recording = true;
	delete[] entries;
	Recording = false;
	std::vector<void *> const & freed = Freed();
	Check("entry, array: the records' frees, then the block", freed.size() == expected.size() + 1
		&& std::vector<void *>(freed.begin(), freed.end() - 1) == expected
		&& static_cast<unsigned char *>(freed.back()) < reinterpret_cast<unsigned char *>(entries));

	// One record deleted (bit 0 alone): its strings, the lists' storage,
	// then the record.
	Entry * const single = new Entry;
	single->LoadScreen = "S";
	single->LoadScreenPalette = "P";
	single->Players.AddItem(nullptr);
	single->Players.Count = 0; // storage freed whatever the count
	std::vector<void *> const one = {single->LoadScreenPalette.Buffer, single->LoadScreen.Buffer, single->Players.Items,
		single};
	Freed().clear();
	Recording = true;
	delete single;
	Recording = false;
	Check("entry, one deleted: strings, storage, the record", Freed() == one);

	// Destroyed in place (no bit): the same, the record kept.
	alignas(Entry) unsigned char place[sizeof(Entry)];
	Entry * const kept = new (place) Entry;
	kept->LoadScreenPalette = "Q";
	kept->Enemies.AddItem(nullptr);
	std::vector<void *> const inPlace = {kept->LoadScreenPalette.Buffer, kept->Enemies.Items};
	Freed().clear();
	Recording = true;
	kept->~Entry();
	Recording = false;
	Check("entry, in place: strings and storage only", Freed() == inPlace);
}

// The global's destructor runs at exit (0x49B420 is its atexit entry).
// VERIFIES 0x49B420
static_assert(!std::is_trivially_destructible_v<CoopCampaignINIClass>,
	"the exit routine runs CoopCampaignINIClass's destructor");

} // namespace

int main()
{
	// VERIFIES 0x49DA60
	TestConstructor();
	// VERIFIES 0x49E510
	TestDestructorWithoutList();
	TestDestructor();
	// VERIFIES 0x49E7C0
	TestEntryDestructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
