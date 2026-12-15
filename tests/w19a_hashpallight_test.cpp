// VERIFIES 0x53AC80 (ScenarioClass::UpdateHashPalLighting)
//
// The extra palettes relit on their own (wave 19a, foundation pass): the
// scheme table walked with one iterator; for each palette, the first
// GetNumberOfSchemes (the colour count) of its schemes get slot 1 of their
// LightConvert with the four arguments as given; the walk ends at the
// first palette without schemes. Expected values by hand from the
// disassembly. The palettes are entered in the table's buckets by hand
// (each in the bucket its name hashes to, so the walk's second lookup
// finds it), in bucket order: A (four schemes), B (one scheme: fewer than
// the count, FIX ScenarioPaletteSchemesShort; three in the default build,
// which reads past a shorter list), C (no schemes: the walk ends), D (two
// schemes, three in the default build, never reached at first).
#include "convert/bytepalette.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "library/library.h"
#include "lighting/lightconvertclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class PlainSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

struct Relight
{
	std::string Who;
	int Red, Green, Blue;
	bool Tint;
	bool operator==(Relight const & other) const
	{
		return Who == other.Who && Red == other.Red && Green == other.Green && Blue == other.Blue && Tint == other.Tint;
	}
};

std::vector<Relight> relights;

// A light converter that records what slot 1 is given, under its name.
class RecordingLight : public LightConvertClass
{
public:
	RecordingLight(std::string name, BytePalette const * palette, Surface * surface)
		: LightConvertClass(palette, palette, surface, 1000, 1000, 1000, true, nullptr, 1), Name(std::move(name))
	{
	}
	void UpdateColors(int red, int green, int blue, bool tinted) override
	{
		relights.push_back(Relight{Name, red, green, blue, tinted});
	}
	std::string Name;
};

BytePalette const & Palette()
{
	static BytePalette const palette(ColorStruct{1, 2, 3});
	return palette;
}

PlainSurface screen;

// A list of `count` schemes named `palette` 0, 1, ... (kept for the run).
DynamicVectorClass<ColorScheme *> * Schemes(char const * palette, int count)
{
	auto * const list = new DynamicVectorClass<ColorScheme *>();
	for (int i = 0; i < count; ++i) {
		ColorScheme * const scheme = new ColorScheme();
		scheme->LightConvert = new RecordingLight(std::string(palette) + std::to_string(i), &Palette(), &screen);
		list->AddItem(scheme);
	}
	return list;
}

int BucketOfName(HashTable<HashString, SchemeNode *> const * table, char const * name)
{
	return static_cast<int>(table->BucketHashFunction(HashString(name))) % table->BucketCount;
}

void Enter(HashTable<HashString, SchemeNode *> * table, char const * name, SchemeNode * node)
{
	std::strcpy(node->Name, name);
	HashObject<HashString, SchemeNode *> entry;
	entry.Key = HashString(name);
	entry.Value = node;
	table->Buckets[BucketOfName(table, name)].AddItem(entry);
}

} // namespace

int main()
{
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;

	// No table yet: the walk answers null first, so the colour count (which
	// would make the table) is never asked.
	ScenarioClass::UpdateHashPalLighting(1, 2, 3, false);
	Check("no table: nothing relit", relights.empty());
	Check("no table: none made", PaletteSchemeTable::Instance == nullptr);

	// Two colours; four palette names in increasing buckets.
	HSVColor const color{10, 20, 30};
	ColorScheme::AddPaletteColor("Gold", &color);
	ColorScheme::AddPaletteColor("Blue", &color);
	PaletteSchemeTable * const table = PaletteSchemeTable::Instance;
	Check("table made, two colours", table != nullptr && ColorScheme::GetNumberOfSchemes() == 2);
	if (table == nullptr) {
		return 1;
	}
	HashTable<HashString, SchemeNode *> * const palettes = table->Palettes;
	std::vector<std::string> names;
	int last = -1;
	for (char first = 'A'; first <= 'Z' && names.size() < 4; ++first) {
		for (char second = 'A'; second <= 'Z' && names.size() < 4; ++second) {
			char name[3] = {first, second, '\0'};
			int const bucket = BucketOfName(palettes, name);
			if (bucket > last) {
				names.push_back(name);
				last = bucket;
				break;
			}
		}
	}
	Check("four names in rising buckets", names.size() == 4);
	if (names.size() != 4) {
		return 1;
	}
	static SchemeNode a, b, c, d;
	a.Schemes = Schemes("a", 4);
	// Under Fixes B (and later C) hold fewer schemes than the colours; the
	// default build gives every list at least the three colours it reads.
	int const shortCount = Fixes::Enabled ? 1 : 3;
	b.Schemes = Schemes("b", shortCount);
	c.Schemes = nullptr;
	d.Schemes = Schemes("d", Fixes::Enabled ? 2 : 3);
	// The names relit: of each palette its first min(count, colours).
	auto const expect = [](std::vector<std::pair<char const *, int>> const & lists) {
		std::vector<std::string> names;
		for (auto const & list : lists) {
			for (int i = 0; i < list.second; ++i) {
				names.push_back(std::string(list.first) + std::to_string(i));
			}
		}
		return names;
	};
	auto const relit = [](int red, int green, int blue, bool tint, std::vector<std::string> const & names) {
		std::vector<Relight> out;
		for (std::string const & name : names) {
			out.push_back(Relight{name, red, green, blue, tint});
		}
		return out;
	};
	int const shortTwo = Fixes::Enabled ? 1 : 2;
	Enter(palettes, names[0].c_str(), &a);
	Enter(palettes, names[1].c_str(), &b);
	Enter(palettes, names[2].c_str(), &c);
	Enter(palettes, names[3].c_str(), &d);

	// The first two of A, the one of B; the walk ends at C, D untouched.
	relights.clear();
	ScenarioClass::UpdateHashPalLighting(-1, 250, 1300, true);
	Check("walk: A0, A1, B0 with the arguments as given",
		relights == relit(-1, 250, 1300, true, expect({{"a", 2}, {"b", shortTwo}})));

	// Each call walks from the start.
	relights.clear();
	ScenarioClass::UpdateHashPalLighting(7, 8, 9, false);
	Check("again: the same three, untinted", relights == relit(7, 8, 9, false, expect({{"a", 2}, {"b", shortTwo}})));

	// C given schemes: the walk goes on to D (C's single scheme and D's
	// two, count 2).
	c.Schemes = Schemes("c", shortCount);
	relights.clear();
	ScenarioClass::UpdateHashPalLighting(4, 5, 6, false);
	Check("C filled: through to D",
		relights == relit(4, 5, 6, false, expect({{"a", 2}, {"b", shortTwo}, {"c", shortTwo}, {"d", 2}})));

	// A third colour: three of A, still one of B (and of C), two of D.
	ColorScheme::AddPaletteColor("Red", &color);
	relights.clear();
	ScenarioClass::UpdateHashPalLighting(0, 0, 0, true);
	std::vector<std::string> who;
	for (Relight const & relight : relights) {
		who.push_back(relight.Who);
	}
	Check("three colours", who == expect({{"a", 3}, {"b", shortCount}, {"c", shortCount}, {"d", Fixes::Enabled ? 2 : 3}}));

	// LIBRARY Delta4 (Phobos 0.4): every list whole (two schemes to a
	// colour: the second half of the colours too).
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	relights.clear();
	ScenarioClass::UpdateHashPalLighting(0, 0, 0, true);
	who.clear();
	for (Relight const & relight : relights) {
		who.push_back(relight.Who);
	}
	Check("delta4: every list whole",
		who == expect({{"a", 4}, {"b", shortCount}, {"c", shortCount}, {"d", Fixes::Enabled ? 2 : 3}}));
	Library::Clear();

	// No colours: every palette walked, nothing relit.
	ColorScheme::ClearPaletteColors();
	relights.clear();
	ScenarioClass::UpdateHashPalLighting(0, 0, 0, true);
	Check("no colours: nothing relit", relights.empty());

	if (failures == 0) {
		std::printf("w19a_hashpallight: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
