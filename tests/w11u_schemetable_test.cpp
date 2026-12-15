// The table of the extra palettes' schemes (PaletteSchemeTable,
// convert/schemetable.cpp) and ScenarioClass::RecalcLighting.
// VERIFIES 0x626C60 (ColorScheme::GetNumberOfSchemes)
// VERIFIES 0x626AB0 (ColorScheme::AddPaletteColor)
// VERIFIES 0x6269A0 (ColorScheme::ClearPaletteColors)
// VERIFIES 0x6263D0 (ColorScheme::GeneratePalette)
// VERIFIES 0x626690 (ColorScheme::GetPaletteSchemesFromIterator)
// VERIFIES 0x6267A0 (ColorScheme::SetPaletteTheater)
// VERIFIES 0x626DA0 (ColorScheme::CountPaletteSchemes)
// VERIFIES 0x627590 (PaletteSchemeTable::MakeSchemes)
// VERIFIES 0x628070 (HashTable<HashString, SchemeNode *>::HashTable)
// VERIFIES 0x628110 (HashTable<HashString, SchemeNode *>::Find)
// VERIFIES 0x628170 (HashTable<HashString, SchemeNode *>::NextEntry)
// VERIFIES 0x628DD0 (HashObject<HashString, SchemeNode *>::HashObject)
// VERIFIES 0x628D10 (DynamicVectorClass<HashObject<HashString, SchemeNode *>>::AddItem)
// VERIFIES 0x628DF0 (VectorClass<HSVColor>::VectorClass(int, HSVColor *))
// VERIFIES 0x628240 (DynamicVectorClass<HSVColor>::DynamicVectorClass(int, HSVColor *))
// VERIFIES 0x628E80 (VectorClass<HashObject<HashString, SchemeNode *>>::~VectorClass, deleting)
// VERIFIES 0x628800 (DynamicVectorClass<HashObject<HashString, SchemeNode *>>::Clear)
// VERIFIES 0x628A40 (VectorClass<HashObject<HashString, SchemeNode *>>::Clear)
// VERIFIES 0x628AD0 (VectorClass<HashObject<HashString, SchemeNode *>>::GetItemIndex)
// VERIFIES 0x628830 (VectorClass<HashObject<HashString, SchemeNode *>>::GetItemIndex, the DynamicVectorClass vtable copy)
// VERIFIES 0x628760 (VectorClass<HSVColor>::~VectorClass, deleting)
// VERIFIES 0x6287B0 (DynamicVectorClass<HSVColor>::~DynamicVectorClass, deleting)
// VERIFIES 0x627D80 (DynamicVectorClass<HSVColor>::Clear)
// VERIFIES 0x6283E0 (VectorClass<HSVColor>::Clear)
// VERIFIES 0x628470 (VectorClass<HSVColor>::GetItemIndex)
// VERIFIES 0x627DB0 (VectorClass<HSVColor>::GetItemIndex, the DynamicVectorClass vtable copy)
// VERIFIES 0x53AD00 (ScenarioClass::RecalcLighting)
//
// Expected values by hand from the disassembly: the hash of "ANIM" is 16
// and of "UNIT" 3 (h = (c + 26 h) % 31 a character at a time: A 3, N 1, I
// 6, M 16; U 23, N 25, I 10, T 3), so a walk meets UNIT before ANIM; a
// character above 0x7F hashes below zero ((-56) % 31 = -25). The palette
// file is made here (byte k = k % 64, byte 5 = 0x41, which shifted up two
// loses its top bit: 0x04). The schemes' shade colours are the constructor's
// (tests/w10x_colorscheme_test.cpp); here only the plain entries, the
// fields and the lights are checked. The file name's middle part is the
// theater's extension as the tree's Theater table holds it.
#include "convert/colorscheme.h"

#include "w10a_world.h"
#include "w12u_relit.h"

#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "lighting/lightconvertclass.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/crc.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "theater/theater.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class FakeSurface : public Surface
{
public:
	FakeSurface() = default;
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

FakeSurface Screen;

void Set565()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	Drawing::HalfbrightMask = 0x7BEF;
	Drawing::QuarterbrightMask = 0x39E7;
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
}

unsigned char UnitFile[768];
unsigned char AnimFile[768];
MixFileClass::CacheNode UnitNode;
MixFileClass::CacheNode AnimNode;

int NameId(std::string const & upper)
{
	CRCEngine crc;
	return static_cast<int>(crc(upper.c_str(), static_cast<int>(upper.size())));
}

// The file the table asks for: name + extension + ".PAL", upper-cased.
std::string FileName(char const * name, int theater)
{
	std::string out = std::string(name) + Theater::Array[theater].Extension + ".PAL";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

void Hang(MixFileClass::CacheNode & node)
{
	node.Left = nullptr;
	node.Right = nullptr;
	if (MixFileClass::CacheRoot == nullptr) {
		MixFileClass::CacheRoot = &node;
		return;
	}
	MixFileClass::CacheNode * at = MixFileClass::CacheRoot;
	for (;;) {
		MixFileClass::CacheNode *& next = at->ID < node.ID ? at->Right : at->Left;
		if (next == nullptr) {
			next = &node;
			return;
		}
		at = next;
	}
}

bool LitWith(LightConvertClass const * light, int red, int green, int blue)
{
	return light != nullptr && light->Color1[0] == red && light->Color1[1] == green && light->Color1[2] == blue;
}

void TestHash()
{
	Check("hash: ANIM 16", SchemeNameHash(HashString("anim")) == 16u);
	Check("hash: UNIT 3", SchemeNameHash(HashString("UNIT")) == 3u);
	Check("hash: empty 0", SchemeNameHash(HashString("")) == 0u);
	Check("hash: a high character goes below zero", static_cast<int>(SchemeNameHash(HashString("\xC8"))) == -25);
}

void TestColorList()
{
	DynamicVectorClass<HSVColor> * const empty = NewPaletteColorList(0, nullptr);
	Check("colour list: empty", empty->Items == nullptr && empty->Capacity == 0 && empty->IsInitialized
		&& !empty->IsAllocated && empty->Count == 0 && empty->CapacityIncrement == 10);
	delete empty;
	DynamicVectorClass<HSVColor> * const own = NewPaletteColorList(3, nullptr);
	Check("colour list: a block of its own, zeroed", own->Items != nullptr && own->Capacity == 3 && own->IsAllocated
		&& own->Items[0] == HSVColor{0, 0, 0} && own->Items[2] == HSVColor{0, 0, 0} && own->Count == 0);
	HSVColor const blue{1, 2, 3};
	Check("colour list: GetItemIndex", own->GetItemIndex(&own->Items[2]) == 2);
	own->Clear();
	Check("colour list: Clear", own->Items == nullptr && own->Capacity == 0 && own->Count == 0);
	delete own;
	HSVColor block[2] = {{9, 9, 9}, {8, 8, 8}};
	DynamicVectorClass<HSVColor> * const given = NewPaletteColorList(2, block);
	Check("colour list: the caller's block, zeroed too", given->Items == block && !given->IsAllocated
		&& block[0] == HSVColor{0, 0, 0} && block[1] == HSVColor{0, 0, 0});
	given->AddItem(blue);
	Check("colour list: added into the block", given->Count == 1 && block[0] == blue);
	given->VectorClass<HSVColor>::Clear();
	Check("colour list: VectorClass Clear keeps the block, forgets the capacity", given->Items == block
		&& given->Capacity == 0 && given->Count == 1);
	delete given;
}

void TestTable()
{
	Set565();
	ScreenSurface::Primary = &Screen;
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;
	for (int k = 0; k < 768; ++k) {
		UnitFile[k] = static_cast<unsigned char>(k % 64);
		AnimFile[k] = static_cast<unsigned char>(63 - k % 64);
	}
	UnitFile[5] = 0x41;

	// No table yet: the walk finds nothing.
	HashIterator none;
	Check("walk: no table, nothing", PaletteSchemeTable::Instance == nullptr
		&& ColorScheme::GetPaletteSchemesFromIterator(&none) == nullptr);

	// The table, made on first use.
	Check("number: none", ColorScheme::GetNumberOfSchemes() == 0);
	PaletteSchemeTable * const table = PaletteSchemeTable::Instance;
	Check("table: made", table != nullptr && table->Theater == -1 && table->Names != nullptr
		&& table->Names->Count == 0 && table->Names->CapacityIncrement == 10 && table->Colors != nullptr
		&& table->Colors->Count == 0 && table->Colors->Capacity == 0 && table->Colors->CapacityIncrement == 10);
	if (table == nullptr) {
		return;
	}
	HashTable<HashString, SchemeNode *> * const palettes = table->Palettes;
	bool buckets = palettes != nullptr && palettes->BucketCount == 31 && palettes->BucketGrowthStep == 10
		&& palettes->BucketHashFunction == SchemeNameHash && palettes->Buckets != nullptr;
	for (int i = 0; buckets && i < 31; ++i) {
		buckets = palettes->Buckets[i].Count == 0 && palettes->Buckets[i].Capacity == 0
			&& palettes->Buckets[i].CapacityIncrement == 10;
	}
	Check("table: 31 empty buckets growing by 10", buckets);
	Check("table: the same one again", PaletteSchemeTable::Get() == table);

	// The colour list.
	char gold[8] = "Gold";
	HSVColor const goldColor{10, 20, 30};
	HSVColor const blueColor{40, 50, 60};
	ColorScheme::AddPaletteColor(gold, &goldColor);
	ColorScheme::AddPaletteColor("Blue", &blueColor);
	Check("colours: two", ColorScheme::GetNumberOfSchemes() == 2 && table->Colors->Count == 2);
	Check("colours: names copied", table->Names->Items[0] != gold && std::strcmp(table->Names->Items[0], "Gold") == 0
		&& std::strcmp(table->Names->Items[1], "Blue") == 0);
	Check("colours: values", table->Colors->Items[0] == goldColor && table->Colors->Items[1] == blueColor);

	// Before a theater: the palette is entered with no schemes.
	int const converts = ConvertClass::Array.Count;
	int const listed = ColorScheme::Array.Count;
	Check("generate: no theater, null", ColorScheme::GeneratePalette("unit") == nullptr);
	SchemeNode ** const unitValue = FindSchemeNode(palettes, HashString("Unit"));
	Check("generate: entered, upper-cased key, in bucket 3", unitValue != nullptr && palettes->Buckets[3].Count == 1
		&& std::strcmp(palettes->Buckets[3].Items[0].Key.Text, "UNIT") == 0);
	SchemeNode * const unit = unitValue != nullptr ? *unitValue : nullptr;
	Check("generate: the node has the name as given and no schemes", unit != nullptr
		&& std::strcmp(unit->Name, "unit") == 0 && unit->Schemes == nullptr);
	Check("count: a palette without schemes ends the walk", ColorScheme::CountPaletteSchemes() == 0);
	Check("find: another name", FindSchemeNode(palettes, HashString("NONE")) == nullptr);

	// The theater set: every palette remade; UNIT's file is there.
	UnitNode.ID = NameId(FileName("UNIT", 0));
	UnitNode.Data = UnitFile;
	Hang(UnitNode);
	ColorScheme::SetPaletteTheater(0);
	Check("theater: set", table->Theater == 0);
	DynamicVectorClass<ColorScheme *> * const schemes = unit != nullptr ? unit->Schemes : nullptr;
	Check("theater: four schemes for two colours", schemes != nullptr && schemes->Count == 4
		&& schemes->Capacity == 20 && schemes->CapacityIncrement == 10);
	if (schemes != nullptr && schemes->Count == 4) {
		ColorScheme * const * const s = schemes->Items;
		Check("schemes: shade counts 1, 53, 1, 53", s[0]->ShadeCount == 1 && s[1]->ShadeCount == 53
			&& s[2]->ShadeCount == 1 && s[3]->ShadeCount == 53);
		Check("schemes: ArrayIndex 0 to 3", s[0]->ArrayIndex == 0 && s[1]->ArrayIndex == 1 && s[2]->ArrayIndex == 2
			&& s[3]->ArrayIndex == 3);
		Check("schemes: names", std::strcmp(s[0]->ID, "Gold") == 0 && std::strcmp(s[1]->ID, "Gold") == 0
			&& std::strcmp(s[2]->ID, "Blue") == 0 && std::strcmp(s[3]->ID, "Blue") == 0);
		Check("schemes: base colours", s[0]->BaseColor.R == 10 && s[0]->BaseColor.G == 20 && s[0]->BaseColor.B == 30
			&& s[3]->BaseColor.R == 40 && s[3]->BaseColor.G == 50 && s[3]->BaseColor.B == 60);
		ColorStruct const & first = s[0]->Colors.Entries[0];
		ColorStruct const & second = s[2]->Colors.Entries[1];
		ColorStruct const & last = s[1]->Colors.Entries[255];
		// Entry 0 is bytes 0..2 (0, 1, 2), entry 1 bytes 3..5 (3, 4, 0x41),
		// entry 255 bytes 765..767 (765 % 64 = 61, 62, 63).
		Check("schemes: the file's colours shifted up", first.R == 0 && first.G == 4 && first.B == 8 && second.R == 12
			&& second.G == 16 && second.B == 4 && last.R == 244 && last.G == 248 && last.B == 252);
		Check("schemes: over TEMPERAT_PAL", s[0]->LightConvert != nullptr
			&& s[0]->LightConvert->UsedPalette1 == &s[0]->Colors
			&& s[0]->LightConvert->UsedPalette2 == &FileSystem::TEMPERAT_PAL);
	}
	Check("schemes: not in ColorScheme::Array", ColorScheme::Array.Count == listed);
	Check("schemes: four LightConverts listed", ConvertClass::Array.Count == converts + 4);
	ColorScheme::SetPaletteTheater(0);
	Check("theater: the same theater again changes nothing", unit != nullptr && unit->Schemes == schemes);
	Check("generate: found with schemes", ColorScheme::GeneratePalette("UNIT") == schemes);
	// Library Delta 4 (Phobos 0.4): a wall overlay's art Palette=unit: the
	// scheme for its colour; out of range, without the key or out of the
	// series, the colour scheme's own.
	{
		OverlayTypeClass & wall = *new OverlayTypeClass("W11UWALL"); // kept
		OverlayTypeClass & plain = *new OverlayTypeClass("W11UPLAIN"); // kept
		CCINIClass::INI_Art.WriteString("W11UWALL", "Palette", "unit");
		ConvertClass * const stock = reinterpret_cast<ConvertClass *>(&wall); // only compared
		Check("wall palette: out of the series, its own", Library::Delta4::Wall_Palette(&wall, 1, stock) == stock);
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Check("delta4 wall Palette=: the scheme for its colour", schemes != nullptr
			&& Library::Delta4::Wall_Palette(&wall, 1, stock) == schemes->Items[1]->LightConvert);
		Check("delta4 wall: a colour past the schemes, its own", Library::Delta4::Wall_Palette(&wall, 9, stock) == stock);
		Check("delta4 wall without the key: its own", Library::Delta4::Wall_Palette(&plain, 1, stock) == stock);
		Library::Clear();
		CCINIClass::INI_Art.WriteString("W11UWALL", "Palette", "");
	}
	Check("count: one palette", ColorScheme::CountPaletteSchemes() == 1);

	// A palette whose file is missing; then present, but the name is
	// there already: the new schemes are not kept and the answer is null.
	Check("generate: no file, null", ColorScheme::GeneratePalette("Anim") == nullptr);
	SchemeNode ** const animValue = FindSchemeNode(palettes, HashString("ANIM"));
	Check("generate: entered in bucket 16", animValue != nullptr && palettes->Buckets[16].Count == 1
		&& *animValue != nullptr && (*animValue)->Schemes == nullptr);
	AnimNode.ID = NameId(FileName("ANIM", 0));
	AnimNode.Data = AnimFile;
	Hang(AnimNode);
	int const before = ConvertClass::Array.Count;
	Check("generate: present now, still null (quirk)", ColorScheme::GeneratePalette("anim") == nullptr);
	Check("generate: the old entry kept, the new schemes lost but listed", palettes->Buckets[16].Count == 1
		&& animValue != nullptr && (*animValue)->Schemes == nullptr && ConvertClass::Array.Count == before + 4);

	// The walk: UNIT (bucket 3), then ANIM, whose null ends it.
	HashIterator it;
	Check("walk: UNIT first", ColorScheme::GetPaletteSchemesFromIterator(&it) == schemes && it.BucketIndex == 3
		&& it.InBucketIndex == 1 && !it.OutOfBuckets);
	Check("walk: ANIM has none", ColorScheme::GetPaletteSchemesFromIterator(&it) == nullptr && it.BucketIndex == 16
		&& it.InBucketIndex == 1 && !it.OutOfBuckets);

	// Another theater remakes both (the files under that theater's
	// names); the walk then goes to the end.
	UnitNode.ID = NameId(FileName("UNIT", 1));
	AnimNode.ID = NameId(FileName("ANIM", 1));
	MixFileClass::CacheRoot = nullptr;
	Hang(UnitNode);
	Hang(AnimNode);
	ColorScheme::SetPaletteTheater(1);
	Check("theater 1: set", table->Theater == 1);
	DynamicVectorClass<ColorScheme *> * const animSchemes = animValue != nullptr ? (*animValue)->Schemes : nullptr;
	Check("theater 1: both remade", unit != nullptr && unit->Schemes != nullptr && unit->Schemes != schemes
		&& unit->Schemes->Count == 4 && animSchemes != nullptr && animSchemes->Count == 4);
	if (animSchemes != nullptr && animSchemes->Count == 4) {
		ColorStruct const & first = animSchemes->Items[0]->Colors.Entries[0];
		Check("theater 1: ANIM's own colours", first.R == 252 && first.G == 248 && first.B == 244);
	}
	HashIterator walk;
	DynamicVectorClass<ColorScheme *> * const firstWalk = ColorScheme::GetPaletteSchemesFromIterator(&walk);
	DynamicVectorClass<ColorScheme *> * const secondWalk = ColorScheme::GetPaletteSchemesFromIterator(&walk);
	DynamicVectorClass<ColorScheme *> * const thirdWalk = ColorScheme::GetPaletteSchemesFromIterator(&walk);
	Check("walk: UNIT, ANIM, end", unit != nullptr && firstWalk == unit->Schemes && secondWalk == animSchemes
		&& thirdWalk == nullptr && walk.OutOfBuckets && walk.BucketIndex == 31 && walk.InBucketIndex == 0);
	Check("walk: out stays out", ColorScheme::GetPaletteSchemesFromIterator(&walk) == nullptr && walk.BucketIndex == 31);
	Check("count: two palettes", ColorScheme::CountPaletteSchemes() == 2);

	// An entry with an empty key is passed over by the walk.
	HashObject<HashString, SchemeNode *> blank;
	blank.Key = HashString("");
	blank.Value = nullptr;
	palettes->Buckets[0].AddItem(blank);
	Check("bucket add: grows by 10", palettes->Buckets[0].Count == 1 && palettes->Buckets[0].Capacity == 10);
	HashIterator skip;
	HashObject<HashString, SchemeNode *> * const firstEntry = NextSchemeEntry(palettes, &skip);
	Check("next: the empty key passed over", firstEntry == &palettes->Buckets[3].Items[0] && skip.BucketIndex == 3);
	Check("bucket: GetItemIndex", palettes->Buckets[3].GetItemIndex(firstEntry) == 0);

	// RecalcLighting: the LightConvert list, the listed schemes of more
	// than one row, the first GetNumberOfSchemes (2) schemes of each
	// palette; then the cells (0x4AE4C0, a walk over the map's cells: the
	// wave 10a world's map, watched through one of its cells) and the
	// sidebar.
	static W10a::World world;
	CellsRelit relit(world.At(5, 5));
	ColorScheme * const listedMany = new ColorScheme("Many", ColorStruct{1, 2, 3}, FileSystem::TEMPERAT_PAL,
		FileSystem::TEMPERAT_PAL, 3, true);
	ColorScheme * const listedOne = new ColorScheme("One", ColorStruct{1, 2, 3}, FileSystem::TEMPERAT_PAL,
		FileSystem::TEMPERAT_PAL, 1, true);
	ColorScheme * const loose = new ColorScheme("Loose", ColorStruct{1, 2, 3}, FileSystem::TEMPERAT_PAL,
		FileSystem::TEMPERAT_PAL, 1, false);
	LightConvertClass::Array.AddItem(loose->LightConvert);
	MapClass::Instance.RedrawBitfield = 2;
	MapClass::Instance.Redraws = 0;
	ScenarioClass::RecalcLighting(300, 400, 500, false);
	Check("relight: the LightConvert list", LitWith(loose->LightConvert, 300, 400, 500));
	Check("relight: a listed scheme of three rows", LitWith(listedMany->LightConvert, 300, 400, 500));
	Check("relight: not a listed scheme of one row", LitWith(listedOne->LightConvert, 1000, 1000, 1000));
	bool firstTwo = unit != nullptr && unit->Schemes != nullptr && animSchemes != nullptr;
	for (int i = 0; firstTwo && i < 4; ++i) {
		int const want = i < 2 ? 300 : 1000;
		firstTwo = unit->Schemes->Items[i]->LightConvert->Color1[0] == want
			&& animSchemes->Items[i]->LightConvert->Color1[0] == want;
	}
	Check("relight: the first two schemes of each palette (both of Gold, none of Blue)", firstTwo);
	Check("relight: the cells once, the sidebar redrawn", relit.Count() == 1 && MapClass::Instance.Redraws == 1
		&& MapClass::Instance.RedrawBitfield == 2);
	MapClass::Instance.RedrawBitfield = 0;
	ScenarioClass::RecalcLighting(600, 700, 800, true);
	Check("relight tinted: Color2 and the flag", loose->LightConvert->Color2[0] == 600
		&& loose->LightConvert->Color2[2] == 800 && loose->LightConvert->Tinted
		&& LitWith(loose->LightConvert, 300, 400, 500));
	Check("relight: mode 1 recorded", MapClass::Instance.RedrawBitfield == 1 && relit.Count() == 2);
	LightConvertClass::Array.RemoveItem(LightConvertClass::Array.Count - 1);
	delete loose;
	delete listedOne;
	delete listedMany;

	// The colour list cleared; the palettes keep their schemes.
	ColorScheme::ClearPaletteColors();
	Check("clear: no colours", ColorScheme::GetNumberOfSchemes() == 0 && table->Colors->Count == 0
		&& table->Names->Capacity == 0 && table->Colors->Capacity == 0);
	Check("clear: schemes kept", ColorScheme::CountPaletteSchemes() == 2);

	// The bucket's own vector functions.
	VectorClass<HashObject<HashString, SchemeNode *>> * const spare = new DynamicVectorClass<HashObject<HashString, SchemeNode *>>();
	static_cast<DynamicVectorClass<HashObject<HashString, SchemeNode *>> *>(spare)->AddItem(blank);
	Check("spare bucket: GetItemIndex", spare->GetItemIndex(&spare->Items[0]) == 0);
	spare->Clear();
	Check("spare bucket: Clear", spare->Items == nullptr && spare->Capacity == 0
		&& static_cast<DynamicVectorClass<HashObject<HashString, SchemeNode *>> *>(spare)->Count == 0);
	delete spare;
	VectorClass<HashObject<HashString, SchemeNode *>> * const plain = new VectorClass<HashObject<HashString, SchemeNode *>>(2);
	Check("plain bucket: owned block", plain->Items != nullptr && plain->IsAllocated);
	plain->VectorClass<HashObject<HashString, SchemeNode *>>::Clear();
	Check("plain bucket: Clear", plain->Items == nullptr && plain->Capacity == 0);
	delete plain;

	MixFileClass::CacheRoot = savedRoot;
	ScreenSurface::Primary = nullptr;
}

} // namespace

int main()
{
	TestHash();
	TestColorList();
	TestTable();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
