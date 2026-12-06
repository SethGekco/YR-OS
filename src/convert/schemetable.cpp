// The table of the extra palettes' schemes (PaletteSchemeTable in
// convert/colorscheme.h): ColorScheme's statics that read it, the table's
// hash table and the vector functions over its element types.
#include "convert/colorscheme.h"

#include "mix/mixfileclass.h"
#include "runtime/fixes.h"
#include "runtime/vectorbuilt.h"
#include "theater/theater.h"

#include <cstring>
#include <new>

PaletteSchemeTable * PaletteSchemeTable::Instance = nullptr;

namespace {

using SchemeEntry = HashObject<HashString, SchemeNode *>;
using SchemeBucket = DynamicVectorClass<SchemeEntry>;

// strcpy into a block of `size` bytes. The original copies without a
// bound (a longer text overran the block); here it is cut to fit.
void CopyText(char * to, char const * from, std::size_t size)
{
	std::strncpy(to, from, size - 1);
	to[size - 1] = '\0';
}

// strcat the same way.
void AppendText(char * to, char const * from, std::size_t size)
{
	std::size_t const used = std::strlen(to);
	if (used + 1 < size) {
		CopyText(to + used, from, size - used);
	}
}

// The bucket of `key`: the hash, as a signed number, modulo the bucket
// count (idiv). A key with a character above 0x7F can hash below zero; the
// original then reads before the buckets. Here there is no bucket for it:
// it is never found and never added.
SchemeBucket * BucketOf(HashTable<HashString, SchemeNode *> const * table, HashString const & key)
{
	int const index = static_cast<int>(table->BucketHashFunction(key)) % table->BucketCount;
	if (index < 0) {
		return nullptr;
	}
	return &table->Buckets[index];
}

// The work of VectorClass<HSVColor>'s constructor on a list made empty
// (the template of runtime/vectorclass.h does not construct its
// elements; HSVClass's constructor zeroes all three bytes, so this one
// does): `capacity` colours, all zero, in `items` when given (not the
// list's own), else in a new block (owned, also when it could not be had).
void ConstructColors(VectorClass<HSVColor> & list, int capacity, HSVColor * items)
{
	list.Items = nullptr;
	list.Capacity = capacity;
	list.IsInitialized = true;
	list.IsAllocated = false;
	if (capacity == 0) {
		return;
	}
	HSVColor * block = items;
	if (block == nullptr) {
		block = static_cast<HSVColor *>(::operator new(static_cast<std::size_t>(capacity) * sizeof(HSVColor), std::nothrow));
		list.IsAllocated = true;
	}
	if (block != nullptr) {
		for (int i = 0; i < capacity; ++i) {
			block[i] = HSVColor{0, 0, 0};
		}
	}
	list.Items = block;
}

} // namespace

// gamemd 0x628DF0 VectorClass<HSVColor>::VectorClass(int, HSVColor *)
// gamemd 0x628240 DynamicVectorClass<HSVColor>::DynamicVectorClass(int, HSVColor *)
// The table's colour list: VectorClass's constructor (above), then Count
// 0 and growing by 10. Written as a function that makes the list; the
// original's callers allocate the 0x18 bytes and call 0x628240 (or 0x628DF0
// and set the rest inline).
DynamicVectorClass<HSVColor> * NewPaletteColorList(int capacity, HSVColor * items)
{
	DynamicVectorClass<HSVColor> * const list = new DynamicVectorClass<HSVColor>();
	ConstructColors(*list, capacity, items);
	list->CapacityIncrement = 10;
	list->Count = 0;
	return list;
}

// gamemd 0x626660 SchemeNameHash(HashString const &) (?)
unsigned SchemeNameHash(HashString const & key)
{
	int hash = 0;
	for (char const * p = key.Text; *p != '\0'; ++p) {
		// movsbl, then lea: c + 26 h, idiv by 31 (the remainder keeps the
		// dividend's sign, as C++'s % does).
		hash = (static_cast<signed char>(*p) + hash * 26) % 31;
	}
	return static_cast<unsigned>(hash);
}

// gamemd 0x628070 HashTable<HashString, SchemeNode *>::HashTable(int, int, HashFunction) (?)
void InitSchemeHashTable(HashTable<HashString, SchemeNode *> * table, int growthStep, int bucketCount,
	unsigned (*hash)(HashString const &))
{
	table->BucketHashFunction = hash;
	table->BucketCount = bucketCount;
	table->BucketGrowthStep = growthStep;
	// new[] of the buckets (a count word before them), each an empty
	// DynamicVectorClass growing by 10, then each given the step. The
	// bucket's constructor runs here (the defaulted one of vectorclass.h;
	// the executable's out-of-line copy, below, is what the vector
	// constructor iterator runs on each of the 31 buckets where
	// SetPaletteTheater and GetNumberOfSchemes build the table inline,
	// 0x626869 and 0x626D2A: VectorClass's part in line, no items, no
	// capacity, IsInitialized set, IsAllocated clear, then the vtable
	// 0x7EF770, a growth of 10 and no items counted; it answers nothing).
	// gamemd 0x628740 DynamicVectorClass<HashObject<HashString, SchemeNode *>>::DynamicVectorClass()
	table->Buckets = new SchemeBucket[static_cast<std::size_t>(bucketCount)];
	for (int i = 0; i < table->BucketCount; ++i) {
		table->Buckets[i].CapacityIncrement = growthStep; // +0x14
	}
}

// gamemd 0x628110 HashTable<HashString, SchemeNode *>::Find(HashString const &) (?)
SchemeNode ** FindSchemeNode(HashTable<HashString, SchemeNode *> const * table, HashString const & key)
{
	SchemeBucket * const bucket = BucketOf(table, key);
	if (bucket == nullptr) {
		return nullptr;
	}
	for (int i = bucket->Count - 1; i >= 0; --i) {
		if (bucket->Items[i].Key == key) { // 0x4F4CE0
			return &bucket->Items[i].Value;
		}
	}
	return nullptr;
}

// gamemd 0x628170 HashTable<HashString, SchemeNode *>::NextEntry(HashIterator *) (?)
HashObject<HashString, SchemeNode *> * NextSchemeEntry(HashTable<HashString, SchemeNode *> const * table,
	HashIterator * it)
{
	if (it->OutOfBuckets) {
		return nullptr;
	}
	while (it->BucketIndex < table->BucketCount) {
		SchemeBucket & bucket = table->Buckets[it->BucketIndex];
		while (it->InBucketIndex < bucket.Count) {
			SchemeEntry * const entry = &bucket.Items[it->InBucketIndex];
			++it->InBucketIndex;
			if (!entry->Key.IsEmpty()) { // 0x4F4CA0
				return entry;
			}
		}
		it->InBucketIndex = 0;
		++it->BucketIndex;
	}
	it->OutOfBuckets = true;
	return nullptr;
}

// gamemd 0x628DD0 HashObject<HashString, SchemeNode *>::HashObject(HashString const &, SchemeNode * const &) (?)
// The entry GeneratePalette adds: a copy of the key (0x4F4C70) and the
// value. Written over an existing entry here.
static void ConstructSchemeEntry(SchemeEntry & entry, HashString const & key, SchemeNode * const & value)
{
	entry.Key = HashString(key);
	entry.Value = value;
}

// gamemd 0x628ED0 VectorClass<HashObject<HashString, SchemeNode *>>::VectorClass(int, HashObject<HashString, SchemeNode *> *)
template<>
VectorClass<SchemeEntry>::VectorClass(int capacity, SchemeEntry * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity == 0) {
		return;
	}
	SchemeEntry * block = items;
	if (block == nullptr) {
		// operator new(capacity * 0x104); the block counts as the vector's
		// own also when it could not be had.
		block = static_cast<SchemeEntry *>(::operator new(static_cast<std::size_t>(capacity) * sizeof(SchemeEntry), std::nothrow));
		IsAllocated = true;
	}
	if (block != nullptr) {
		for (int i = 0; i < capacity; ++i) {
			new (&block[i].Key) HashString(); // 0x4F4C20: the first byte cleared
		}
	}
	Items = block;
}

// gamemd 0x627170 PaletteSchemeTable::PaletteSchemeTable() (?)
PaletteSchemeTable::PaletteSchemeTable()
{
	Theater = -1; // +0x00
	// VectorClass<char *>(0, nullptr) inline, the DynamicVectorClass vtable
	// (0x7E5BC4), growing by 10, Count 0. The original keeps null when a
	// block cannot be had.
	Names = new (std::nothrow) DynamicVectorClass<char *>(); // +0x04
	if (Names != nullptr) {
		Names->CapacityIncrement = 10;
		Names->Count = 0;
	}
	// The same for the colours (vtable 0x7EF750).
	Colors = NewPaletteColorList(0, nullptr); // +0x08
	// The hash table inline: 31 buckets (new[] with its count word, each
	// 0x628ED0 with nothing, the DynamicVectorClass vtable 0x7EF770,
	// growing by 10, Count 0), the hash 0x626660, the step 10, then each
	// bucket given the step again.
	Palettes = new (std::nothrow) HashTable<HashString, SchemeNode *>(); // +0x0C
	if (Palettes != nullptr) {
		InitSchemeHashTable(Palettes, 10, 31, SchemeNameHash); // 0x628070's body
	}
}

// gamemd 0x6272A0 PaletteSchemeTable::~PaletteSchemeTable() (?)
PaletteSchemeTable::~PaletteSchemeTable()
{
	if (Palettes == nullptr) { // +0x0C
		return;
	}
	// ColorScheme::ClearPaletteColors inlined: Instance's names, made
	// first when there is none.
	ColorScheme::ClearPaletteColors(); // 0x6269A0's body
	delete Names;  // +0x04, slot 0 with 1
	delete Colors; // +0x08
	// Every node, the walk of NextSchemeEntry inlined; each entry's value
	// is looked up again by its key (FindSchemeNode inlined).
	// FIX SchemeTableMissingEntry: the executable reads through the null
	// an entry not found again gives (0x627414, a crash); this passes such
	// an entry over.
	HashIterator it;
	for (SchemeEntry * entry = NextSchemeEntry(Palettes, &it); entry != nullptr;
		entry = NextSchemeEntry(Palettes, &it)) {
		SchemeNode ** const value = FindSchemeNode(Palettes, entry->Key);
		SchemeNode * const node = (!Fixes::Enabled || value != nullptr) ? *value : nullptr;
		if (node != nullptr) {
			node->DeleteSchemes(); // 0x626370
			delete node; // 0x7C8B3D
		}
	}
	for (int i = 0; i < Palettes->BucketCount; ++i) {
		Palettes->Buckets[i].Clear(); // slot 3
	}
	delete[] Palettes->Buckets; // the vector deleting destructor with 3
	::operator delete(Palettes); // 0x7C8B3D
}

PaletteSchemeTable * PaletteSchemeTable::Get()
{
	if (Instance == nullptr) {
		// operator new(0x10) and the constructor (0x627170) inlined.
		Instance = new PaletteSchemeTable();
	}
	return Instance;
}

// gamemd 0x626FF0 PaletteSchemeTable::Destroy() (?)
void PaletteSchemeTable::Destroy()
{
	PaletteSchemeTable * const table = Instance; // 0xAC48F0
	if (table != nullptr) {
		table->~PaletteSchemeTable(); // 0x6272A0
		::operator delete(table);     // 0x7C8B3D
		Instance = nullptr;
	}
}

// gamemd 0x627020 PaletteSchemeTable::Make() (?)
// (?) no caller in the executable.
void PaletteSchemeTable::Make()
{
	if (Instance == nullptr) {
		// operator new(0x10) and the constructor (0x627170) inlined; null
		// when the block cannot be had.
		Instance = new (std::nothrow) PaletteSchemeTable();
	}
}

// gamemd 0x6274F0 PaletteSchemeTable::Find_Schemes(char const *) const (?)
// (?) no caller in the executable.
DynamicVectorClass<ColorScheme *> * PaletteSchemeTable::Find_Schemes(char const * name) const
{
	HashString const key(name); // 0x4F4C30
	SchemeNode ** const value = FindSchemeNode(Palettes, key); // +0x0C, 0x628110 in line
	if (value == nullptr) {
		return nullptr;
	}
	return (*value)->Schemes; // +0x100
}

// gamemd 0x6278C0 PaletteSchemeTable::Add_Palette(char const *) (?)
// (?) no caller in the executable.
void PaletteSchemeTable::Add_Palette(char const * name)
{
	DynamicVectorClass<ColorScheme *> * const schemes = MakeSchemes(name); // 0x627590
	// operator new(0x104), null when the block cannot be had; the name
	// with strcpy (unbounded, as SchemeNode's constructor 0x626250 copies
	// it) and the schemes.
	SchemeNode * const node = new (std::nothrow) SchemeNode(name, schemes);
	HashString const key(name); // 0x4F4C30
	if (FindSchemeNode(Palettes, key) != nullptr) { // in line
		return; // the node and its schemes are kept nowhere
	}
	SchemeBucket * const bucket = BucketOf(Palettes, key);
	if (bucket != nullptr) {
		SchemeEntry entry;
		ConstructSchemeEntry(entry, key, node); // the key copied (0x4F4C70)
		bucket->AddItem(entry);                 // in line, the key by 0x4F4CB0
	}
}

// gamemd 0x627A10 PaletteSchemeTable::Remake_Schemes(char const *) (?)
// (?) no caller in the executable.
void PaletteSchemeTable::Remake_Schemes(char const * name)
{
	HashString const key(name); // 0x4F4C30
	SchemeNode ** const value = FindSchemeNode(Palettes, key); // +0x0C, in line
	// FIX SchemeRemakeMissing: the executable reads the node through the
	// null a name not in the table gives (a crash); this makes nothing.
	if (Fixes::Enabled && value == nullptr) {
		return;
	}
	SchemeNode * const node = *value;
	DynamicVectorClass<ColorScheme *> * const schemes = MakeSchemes(name); // 0x627590
	node->SetSchemes(schemes); // DeleteSchemes in line, then the new list
}

// gamemd 0x627B20 PaletteSchemeTable::Set_Theater(int) (?)
// (?) no caller in the executable.
void PaletteSchemeTable::Set_Theater(int theater)
{
	Theater = theater; // +0x00
	HashIterator it;
	for (SchemeEntry * entry = NextSchemeEntry(Palettes, &it); entry != nullptr;
		 entry = NextSchemeEntry(Palettes, &it)) { // the walk in line
		// The entry's own key is looked up again (always found) and its
		// node remade as Remake_Schemes does, in line.
		Remake_Schemes(entry->Key.Text);
	}
}

// gamemd 0x627590 PaletteSchemeTable::MakeSchemes(char const *) const (?)
DynamicVectorClass<ColorScheme *> * PaletteSchemeTable::MakeSchemes(char const * name) const
{
	if (Theater == -1) { // +0x00
		return nullptr;
	}
	// name + extension + "." (0x826598) + "PAL" (the string 0x836464
	// points at), upper-cased (_strupr: the ASCII fold here). The
	// original reads the extension of any theater number; outside the six
	// there is none here.
	char file[256];
	CopyText(file, name, sizeof file);
	if (Theater >= 0 && Theater < 6) {
		AppendText(file, Theater::Array[Theater].Extension, sizeof file); // 0x7E1BC6
	}
	AppendText(file, ".", sizeof file);
	AppendText(file, "PAL", sizeof file);
	for (char * p = file; *p != '\0'; ++p) {
		if (*p >= 'a' && *p <= 'z') {
			*p = static_cast<char>(*p - 'a' + 'A');
		}
	}

	BytePalette palette; // 256 x 0x4B9BD0: all zero
	void const * const data = MixFileClass::Retrieve(file, false); // 0x5B40B0
	if (data == nullptr) {
		return nullptr;
	}
	std::memcpy(static_cast<void *>(&palette), data, sizeof palette); // 0xC0 dwords
	for (int i = 0; i < 256; ++i) {
		// Six bits a component in the file; shifted up (the top bits
		// fall off a byte).
		ColorStruct & entry = palette.Entries[i];
		entry.R = static_cast<unsigned char>(entry.R << 2);
		entry.G = static_cast<unsigned char>(entry.G << 2);
		entry.B = static_cast<unsigned char>(entry.B << 2);
	}

	int const count = Colors->Count; // +0x08, read before the list is made
	// The new list's constructor inlined: VectorClass(20, nullptr), then
	// growing by 10 and Count 0.
	DynamicVectorClass<ColorScheme *> * const schemes = new DynamicVectorClass<ColorScheme *>();
	schemes->Items = static_cast<ColorScheme **>(::operator new(20 * sizeof(ColorScheme *), std::nothrow));
	schemes->Capacity = 20;
	schemes->IsAllocated = true;
	schemes->CapacityIncrement = 10;
	schemes->Count = 0;
	for (int i = 0; i < count; ++i) {
		// The original reads the name list as far as the colour list
		// goes; a name list that is shorter (a name the list could not
		// take) ends the schemes here.
		if (i >= Names->Count) {
			break;
		}
		char const * const id = Names->Items[i]; // +0x04
		HSVColor const hsv = Colors->Items[i];
		ColorStruct const base{hsv.Hue, hsv.Saturation, hsv.Value};
		// Kept also when the list cannot take it (then lost, as in the
		// original).
		ColorScheme * const one = new ColorScheme(id, base, palette, FileSystem::TEMPERAT_PAL, 1, false); // 0x68C710; 0x885780
		one->ArrayIndex = i * 2;
		schemes->AddItem(one);
		ColorScheme * const many = new ColorScheme(id, base, palette, FileSystem::TEMPERAT_PAL, 53, false);
		many->ArrayIndex = i * 2 + 1;
		schemes->AddItem(many);
	}
	return schemes;
}

// gamemd 0x6263D0 ColorScheme::GeneratePalette(char *)
DynamicVectorClass<ColorScheme *> * ColorScheme::GeneratePalette(char const * name)
{
	PaletteSchemeTable * const table = PaletteSchemeTable::Get();
	HashString const key(name); // 0x4F4C30
	SchemeNode ** const found = FindSchemeNode(table->Palettes, key);
	if (found != nullptr && (*found)->Schemes != nullptr) {
		return (*found)->Schemes;
	}

	DynamicVectorClass<ColorScheme *> * const schemes = table->MakeSchemes(name); // 0x627590
	// operator new(0x104): the name as given (not upper-cased) and the
	// schemes. When the name is already in the table the node is not
	// added and never freed (nor its schemes), as in the original.
	SchemeNode * const node = new SchemeNode();
	CopyText(node->Name, name, sizeof node->Name);
	node->Schemes = schemes;

	HashString const again(name);
	if (FindSchemeNode(table->Palettes, again) == nullptr) {
		SchemeBucket * const bucket = BucketOf(table->Palettes, again);
		if (bucket != nullptr) {
			SchemeEntry entry;
			ConstructSchemeEntry(entry, again, node); // 0x628DD0
			bucket->AddItem(entry); // 0x628D10
		}
	}

	HashString const last(name);
	SchemeNode ** const value = FindSchemeNode(table->Palettes, last);
	return value != nullptr ? (*value)->Schemes : nullptr;
}

// gamemd 0x626690 ColorScheme::GetPaletteSchemesFromIterator(HashIterator *)
DynamicVectorClass<ColorScheme *> * ColorScheme::GetPaletteSchemesFromIterator(HashIterator * it)
{
	// The original reads the table without making it (it exists from
	// RulesClass::Init on); without one there is nothing to walk here.
	if (PaletteSchemeTable::Instance == nullptr) {
		return nullptr;
	}
	HashTable<HashString, SchemeNode *> const * const palettes = PaletteSchemeTable::Instance->Palettes; // +0x0C
	SchemeEntry * const entry = NextSchemeEntry(palettes, it); // inlined
	if (entry == nullptr) {
		return nullptr;
	}
	// The entry's key looked up again.
	SchemeNode ** const value = FindSchemeNode(palettes, entry->Key);
	if (value == nullptr) {
		return nullptr;
	}
	return (*value)->Schemes; // +0x100
}

// gamemd 0x626C60 ColorScheme::GetNumberOfSchemes()
int ColorScheme::GetNumberOfSchemes()
{
	return PaletteSchemeTable::Get()->Names->Count; // +0x04, +0x10
}

// gamemd 0x6267A0 ColorScheme::SetPaletteTheater(int) (?)
void ColorScheme::SetPaletteTheater(int theater)
{
	PaletteSchemeTable * const table = PaletteSchemeTable::Get();
	if (table->Theater == theater) {
		return;
	}
	table->Theater = theater;
	HashIterator it;
	for (SchemeEntry * entry = NextSchemeEntry(table->Palettes, &it); entry != nullptr;
		 entry = NextSchemeEntry(table->Palettes, &it)) { // the first inlined, then 0x628170
		HashString const key(entry->Key.Text); // 0x4F4C30
		SchemeNode ** const value = FindSchemeNode(table->Palettes, key); // 0x628110
		// The original reads the value without a check (the key is the
		// entry's own, so it is always found).
		SchemeNode * const node = value != nullptr ? *value : nullptr;
		DynamicVectorClass<ColorScheme *> * const schemes = table->MakeSchemes(entry->Key.Text); // 0x627590
		if (node != nullptr) {
			node->DeleteSchemes(); // 0x626370
			node->Schemes = schemes;
		}
	}
}

// gamemd 0x6269A0 ColorScheme::ClearPaletteColors() (?)
void ColorScheme::ClearPaletteColors()
{
	PaletteSchemeTable * const table = PaletteSchemeTable::Get();
	int const count = table->Names->Count;
	for (int i = 0; i < count; ++i) {
		::operator delete(table->Names->Items[i]); // 0x7C8B3D
	}
	table->Names->Clear();  // slot 3
	table->Colors->Clear(); // slot 3
}

// gamemd 0x626AB0 ColorScheme::AddPaletteColor(char const *, HSVColor const *) (?)
void ColorScheme::AddPaletteColor(char const * name, HSVColor const * color)
{
	PaletteSchemeTable * const table = PaletteSchemeTable::Get();
	// operator new(0x100) and strcpy; kept also when the list cannot take
	// it (then lost, as in the original).
	char * const copy = static_cast<char *>(::operator new(0x100));
	CopyText(copy, name, 0x100);
	table->Names->AddItem(copy);   // inlined
	table->Colors->AddItem(*color); // inlined
}

// gamemd 0x626DA0 ColorScheme::CountPaletteSchemes() (?)
int ColorScheme::CountPaletteSchemes()
{
	PaletteSchemeTable::Get();
	HashIterator it;
	int count = 0;
	// The walk of GetPaletteSchemesFromIterator inlined (its first lookup
	// written out, the later ones through 0x628110).
	while (GetPaletteSchemesFromIterator(&it) != nullptr) {
		++count;
	}
	return count;
}

namespace {

// The entries' == as the executable compiled it (0x4F4D80, `jmp $`): it
// never returns. A volatile read each round keeps the loop a loop.
[[noreturn]] void Spin_Forever()
{
	static int volatile spin = 0;
	for (;;) {
		(void)spin;
	}
}

bool Entries_Equal(SchemeEntry const & left, SchemeEntry const & right)
{
	if constexpr (Fixes::Enabled) {
		// FIX scheme-entry-compare: the executable's entry comparison
		// (0x4F4D80) is `jmp $` and hangs the game; this compares the keys
		// (HashObject's ==, what the comparisons stand for).
		return left == right;
	} else {
		Spin_Forever();
	}
}

// The entries' != (0x4F4D90): the == above (0x4F4D80, which never returns
// in the default build), negated.
// gamemd 0x4F4D90 HashObject<HashString, SchemeNode *>::operator!=(HashObject<HashString, SchemeNode *> const &) const (?)
bool Entries_Differ(SchemeEntry const & left, SchemeEntry const & right)
{
	return !Entries_Equal(left, right); // 0x4F4D80
}

} // namespace

// gamemd 0x6288A0 VectorClass<HashObject<HashString, SchemeNode *>>::operator==(VectorClass<HashObject<HashString, SchemeNode *>> const &) const
template<>
bool VectorClass<SchemeEntry>::operator==(VectorClass<SchemeEntry> const & other) const
{
	if (Capacity != other.Capacity) { // +0x08
		return false;
	}
	for (int i = 0; i < Capacity; ++i) {
		if (Entries_Differ(Items[i], other.Items[i])) { // 0x4F4D90
			return false;
		}
	}
	return true;
}

// gamemd 0x628A70 VectorClass<HashObject<HashString, SchemeNode *>>::FindItemIndex(HashObject<HashString, SchemeNode *> const &) const
template<>
int VectorClass<SchemeEntry>::FindItemIndex(SchemeEntry const & item) const
{
	if (!IsInitialized) { // +0x0C; quirk kept: 0
		return 0;
	}
	for (int i = 0; i < Capacity; ++i) {
		if (Entries_Equal(Items[i], item)) { // 0x4F4D80
			return i;
		}
	}
	return -1;
}

// gamemd 0x628D80 DynamicVectorClass<HashObject<HashString, SchemeNode *>>::FindItemIndex(HashObject<HashString, SchemeNode *> const &) const
template<>
int DynamicVectorClass<SchemeEntry>::FindItemIndex(SchemeEntry const & item) const
{
	for (int i = 0; i < Count; ++i) { // +0x10
		if (Entries_Equal(Items[i], item)) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x628B00 DynamicVectorClass<HashObject<HashString, SchemeNode *>>::DynamicVectorClass(int, HashObject<HashString, SchemeNode *> *)
// (VectorClass's constructor 0x628ED0 in line: each key made empty in the
// block, the caller's or a new one; then no items and a growth of 10)
template DynamicVectorClass<SchemeEntry>::DynamicVectorClass(int, SchemeEntry *);


// The vector functions the executable holds for the table's element types
// (tools/vectors.py matched each with a converted instantiation; ledger/
// vectors.tsv names it).
// gamemd 0x628D10 DynamicVectorClass<HashObject<HashString, SchemeNode *>>::AddItem(HashObject<HashString, SchemeNode *> const &)
template bool DynamicVectorClass<SchemeEntry>::AddItem(SchemeEntry const &);
// gamemd 0x628690 DynamicVectorClass<HashObject<HashString, SchemeNode *>>::~DynamicVectorClass() (deleting, also the array form)
// gamemd 0x628E80 VectorClass<HashObject<HashString, SchemeNode *>>::~VectorClass() (deleting)
template VectorClass<SchemeEntry>::~VectorClass();
// gamemd 0x628860 VectorClass<HashObject<HashString, SchemeNode *>>::GetItem(int) const
// (the key copied by HashString's copy constructor 0x4F4C70, then the value)
template SchemeEntry VectorClass<SchemeEntry>::GetItem(int) const;
// gamemd 0x628800 DynamicVectorClass<HashObject<HashString, SchemeNode *>>::Clear()
template void DynamicVectorClass<SchemeEntry>::Clear();
// gamemd 0x628A40 VectorClass<HashObject<HashString, SchemeNode *>>::Clear()
template void VectorClass<SchemeEntry>::Clear();
// gamemd 0x628AD0 VectorClass<HashObject<HashString, SchemeNode *>>::GetItemIndex(HashObject<HashString, SchemeNode *> const *) const
// gamemd 0x628830 VectorClass<HashObject<HashString, SchemeNode *>>::GetItemIndex(HashObject<HashString, SchemeNode *> const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SchemeEntry>::GetItemIndex(SchemeEntry const *) const;
// gamemd 0x628760 VectorClass<HSVColor>::~VectorClass() (deleting)
// gamemd 0x6287B0 DynamicVectorClass<HSVColor>::~DynamicVectorClass() (deleting)
template VectorClass<HSVColor>::~VectorClass();
// gamemd 0x627D80 DynamicVectorClass<HSVColor>::Clear()
template void DynamicVectorClass<HSVColor>::Clear();
// gamemd 0x6283E0 VectorClass<HSVColor>::Clear()
template void VectorClass<HSVColor>::Clear();
// gamemd 0x6281F0 VectorClass<HSVColor>::operator==(VectorClass<HSVColor> const &) const
// (each element through HSVColor's operator!=, 0x517590)
template bool VectorClass<HSVColor>::operator==(VectorClass<HSVColor> const &) const;
// gamemd 0x628470 VectorClass<HSVColor>::GetItemIndex(HSVColor const *) const
// gamemd 0x627DB0 VectorClass<HSVColor>::GetItemIndex(HSVColor const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<HSVColor>::GetItemIndex(HSVColor const *) const;
// gamemd 0x627DE0 VectorClass<HSVColor>::GetItem(int) const
template HSVColor VectorClass<HSVColor>::GetItem(int) const;
// The colours' resizes: every element of the new block, the caller's
// buffer or a new one, is made zero (three byte stores each, HSVClass's
// constructor in line) before the old colours are copied over
// (runtime/vectorbuilt.h; the template bodies leave the block raw).
// gamemd 0x6282E0 VectorClass<HSVColor>::SetCapacity(int, HSVColor *)
template<>
bool VectorClass<HSVColor>::SetCapacity(int capacity, HSVColor * items)
{
	return Vector_SetCapacityBuilt(*this, capacity, items);
}

// gamemd 0x6284A0 DynamicVectorClass<HSVColor>::SetCapacity(int, HSVColor *)
template<>
bool DynamicVectorClass<HSVColor>::SetCapacity(int capacity, HSVColor * items)
{
	return DynamicVector_SetCapacityBuilt(*this, capacity, items);
}
namespace {

// The colour searches' comparison (0x5175D0, `left` ECX, `right` EDX),
// whose whole body is `jmp $` (EB FE): it never returns (see FIX
// HsvSearchHangs in 0x628410).
bool Colours_Equal(HSVColor const & left, HSVColor const & right)
{
	if constexpr (Fixes::Enabled) {
		return left == right;
	} else {
		Spin_Forever();
	}
}

} // namespace

// gamemd 0x628410 VectorClass<HSVColor>::FindItemIndex(HSVColor const &) const
template<>
int VectorClass<HSVColor>::FindItemIndex(HSVColor const & item) const
{
	// FIX HsvSearchHangs: the executable compares each element through
	// 0x5175D0, whose whole body is `jmp $`, so a search over a non-empty
	// vector never returns (here and in 0x6285A0); this compares the three
	// bytes (the inline == of color/colorstruct.h, what HSV_Is_Equal
	// answers).
	if (!IsInitialized) { // +0x0C; quirk kept: 0
		return 0;
	}
	for (int i = 0; i < Capacity; ++i) {
		if (Colours_Equal(Items[i], item)) { // 0x5175D0
			return i;
		}
	}
	return -1;
}

// gamemd 0x6285A0 DynamicVectorClass<HSVColor>::FindItemIndex(HSVColor const &) const
// (see FIX HsvSearchHangs in 0x628410)
template<>
int DynamicVectorClass<HSVColor>::FindItemIndex(HSVColor const & item) const
{
	for (int i = 0; i < Count; ++i) { // +0x10
		if (Colours_Equal(Items[i], item)) { // 0x5175D0
			return i;
		}
	}
	return -1;
}

namespace {

// The block a palette-table bucket resizes into (wave 22u): the caller's
// or a new one (operator new 0x7C8E17 of capacity * 0x104, null when it
// cannot be had), each entry's key made empty (0x4F4C20, the first byte
// cleared; the value word is not written), as VectorClass<SchemeEntry>'s
// constructor makes its block.
SchemeEntry * NewSchemeEntries(int capacity, SchemeEntry * items)
{
	SchemeEntry * block = items;
	if (block == nullptr) {
		// A negative capacity asks for a block too large to have (null).
		block = capacity >= 0 ? static_cast<SchemeEntry *>(::operator new(static_cast<std::size_t>(capacity) * sizeof(SchemeEntry), std::nothrow)) : nullptr;
	}
	if (block != nullptr) {
		for (int i = 0; i < capacity; ++i) {
			new (&block[i].Key) HashString(); // 0x4F4C20
		}
	}
	return block;
}

} // namespace

// gamemd 0x6288F0 VectorClass<HashObject<HashString, SchemeNode *>>::SetCapacity(int, HashObject<HashString, SchemeNode *> *)
template<>
bool VectorClass<SchemeEntry>::SetCapacity(int capacity, SchemeEntry * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable (slot 3)
		return true;
	}
	IsInitialized = false;
	SchemeEntry * const block = NewSchemeEntries(capacity, items);
	IsInitialized = true;
	if (block == nullptr) {
		return false;
	}
	if (Items != nullptr) {
		// The entries that fit (min of old and new capacity) are assigned
		// over: the key by HashString's operator= (0x4F4CB0), the value
		// word copied.
		int const kept = (capacity < Capacity) ? capacity : Capacity;
		for (int i = 0; i < kept; ++i) {
			block[i] = Items[i];
		}
		if (IsAllocated) {
			::operator delete(Items); // 0x7C8B3D
			Items = nullptr;
		}
	}
	Items = block;
	Capacity = capacity;
	IsAllocated = (items == nullptr);
	return true;
}

// gamemd 0x628BB0 DynamicVectorClass<HashObject<HashString, SchemeNode *>>::SetCapacity(int, HashObject<HashString, SchemeNode *> *)
template<>
bool DynamicVectorClass<SchemeEntry>::SetCapacity(int capacity, SchemeEntry * items)
{
	if (capacity == 0) {
		this->Clear(); // through the vtable: Count 0 too
	} else {
		this->IsInitialized = false;
		SchemeEntry * const block = NewSchemeEntries(capacity, items);
		this->IsInitialized = true;
		if (block == nullptr) {
			return false; // the Count is not cut then
		}
		if (this->Items != nullptr) {
			int const kept = (capacity < this->Capacity) ? capacity : this->Capacity;
			for (int i = 0; i < kept; ++i) {
				block[i] = this->Items[i]; // 0x4F4CB0 and the value word
			}
			if (this->IsAllocated) {
				::operator delete(this->Items); // 0x7C8B3D
				this->Items = nullptr;
			}
		}
		this->Items = block;
		this->Capacity = capacity;
		this->IsAllocated = (items == nullptr);
	}
	if (this->Capacity < this->Count) {
		this->Count = this->Capacity;
	}
	return true;
}
