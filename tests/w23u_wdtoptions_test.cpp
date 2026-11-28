// Wave 23u: the World Domination Tour's game options (wol/wdtoptions.cpp):
// the value option (the fixed value; the string table's text of its label
// as a format for the getter's number, the prefix joined and thrown away),
// the switch option (on when the territory's +0x38 has the mask; the label
// of the state, after "prefix, "), the map size option (the 4 x 4 table of
// the territory's +0x12 and +0x13; with a prefix the label of +0x12, without
// the label of +0x13), their makers and deleting destructors, the options
// vector's AddItem, the vector's static initializer and Init_Game_Options.
// A small string table stands in (its labels sorted as LoadString's
// bsearch needs). The program's operator new and delete are replaced to
// count the blocks alive (as w22u_wdtstate_test does), so the destructors
// are seen freeing the option and its labels. Expected values by hand from
// wol/wdtoptions.cpp, the pseudocode and the disassembly (the size table
// read at 0x848628: rows 1 and 2 are 0 1 2 0 and 0 2 1 0).

#include "text/stringtable.h"
#include "runtime/fixes.h"
#include "wol/wdt.h"

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

namespace
{

int failures = 0;
int blocksAlive = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		std::abort();
	}
	++blocksAlive;
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block != nullptr) {
		++blocksAlive;
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (block != nullptr) {
		--blocksAlive;
		std::free(block);
	}
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace
{

using WorldDominationTour::FlagGameOption;
using WorldDominationTour::GameOption;
using WorldDominationTour::GameOptions;
using WorldDominationTour::MapSizeGameOption;
using WorldDominationTour::ValueGameOption;
using ValueOption = ValueGameOption<unsigned char>;

std::u16string Text(WideWstring const & text)
{
	return text.PeekBuffer() != nullptr ? std::u16string(text.PeekBuffer()) : std::u16string();
}

std::string Narrow(Wstring const & text)
{
	return text.PeekBuffer() != nullptr ? std::string(text.PeekBuffer()) : std::string();
}

// The labels the options use, sorted by _stricmp (all "wdt:" then b c l m
// n s t u v). WDT:TechLevel and WDT:UnitCount carry the number as %hs (a
// narrow string, as the executable passes the Wstring's buffer).
void Load_Table()
{
	static char const * const names[] = {"WDT:Bases", "WDT:Crates", "WDT:LargeMap", "WDT:MediumMap", "WDT:NoBases",
		"WDT:SmallMap", "WDT:TechLevel", "WDT:UnitCount", "WDT:VeryLargeMap"};
	static WideChar bases[] = u"Bases";
	static WideChar crates[] = u"Crates";
	static WideChar large[] = u"Large";
	static WideChar medium[] = u"Medium";
	static WideChar noBases[] = u"No bases";
	static WideChar small[] = u"Small";
	static WideChar tech[] = u"Tech %hs";
	static WideChar units[] = u"%hs units";
	static WideChar veryLarge[] = u"Very large";
	static WideChar * values[9] = {bases, crates, large, medium, noBases, small, tech, units, veryLarge};
	static char * extras[9] = {};
	static CSFLabel labels[9] = {};
	for (int i = 0; i < 9; ++i) {
		std::strcpy(labels[i].Name, names[i]);
		labels[i].NumValues = 1;
		labels[i].FirstValueIndex = i;
	}
	StringTable::Labels = labels;
	StringTable::LabelCount = 9;
	StringTable::Values = values;
	StringTable::ValueCount = 9;
	StringTable::ExtraValues = extras;
}

// A tour territory held by a pointer (the options read it through one).
struct Held
{
	Held() : Territory(new WDTTerritory) { Pointer.Assign(Territory); }
	~Held() { Pointer.Assign(nullptr); }
	WDTTerritory * Territory;
	rc_ptr<WDTTerritory> Pointer;
};

int Unit_Getter(WDTTerritory const * territory)
{
	return territory->UnitCount;
}

int Negative_Getter(WDTTerritory const *)
{
	return -42;
}

WDTTerritory const * seen = nullptr;

int Seeing_Getter(WDTTerritory const * territory)
{
	seen = territory;
	return 5;
}

void TestStaticInitializer()
{
	// Before anything touches it: Count 0, initialized, no items,
	// CapacityIncrement 10.
	// VERIFIES 0x766070
	Check("GameOptions: empty at start", GameOptions.Count == 0 && GameOptions.Items == nullptr
		&& GameOptions.Capacity == 0 && GameOptions.IsInitialized && !GameOptions.IsAllocated
		&& GameOptions.CapacityIncrement == 10);
}

void TestValueOption()
{
	Held held;
	held.Territory->UnitCount = 12;
	WideWstring const prefix(u"Opts");
	WideWstring const none;

	// VERIFIES 0x766A10
	{
		ValueOption const option(0x8000, Unit_Getter, Wstring("WDT:UnitCount"), 7);
		Check("value: built", option.Mask == 0x8000 && option.Fixed == 7 && option.Read == Unit_Getter
			&& Narrow(option.Label) == "WDT:UnitCount" && option.RefCount == 0);

		// VERIFIES 0x767310
		Check("value: never held", !option.Is_Held(held.Pointer));
		// VERIFIES 0x766A80
		Check("value: the fixed value", option.Value(held.Pointer) == 7);
		held.Territory->UnitCount = 200;
		Check("value: the territory not read", option.Value(held.Pointer) == 7);
		held.Territory->UnitCount = 12;

		// The label's text a format for the getter's number; the prefix is
		// joined and dropped.
		// VERIFIES 0x766AA0
		Check("value text: 12 units", Text(option.Text(held.Pointer, none)) == u"12 units");
		Check("value text: the prefix dropped", Text(option.Text(held.Pointer, prefix)) == u"12 units");
		held.Territory->UnitCount = 255;
		Check("value text: 255 (unsigned char)", Text(option.Text(held.Pointer, none)) == u"255 units");
	}
	{
		ValueOption const negative(1, Negative_Getter, Wstring("WDT:TechLevel"), 0);
		Check("value text: a negative number", Text(negative.Text(held.Pointer, none)) == u"Tech -42");
		ValueOption const seeing(1, Seeing_Getter, Wstring("WDT:TechLevel"), 0);
		Check("value text: the getter gets the territory", Text(seeing.Text(held.Pointer, prefix)) == u"Tech 5"
			&& seen == held.Territory);
		// A text with no conversion: the text alone.
		ValueOption const plain(1, Unit_Getter, Wstring("WDT:Bases"), 0);
		Check("value text: no conversion", Text(plain.Text(held.Pointer, none)) == u"Bases");
	}

	// The maker and the deleting destructor: the option and its label
	// freed.
	// VERIFIES 0x766880
	// VERIFIES 0x766B90
	{
		int const before = blocksAlive;
		rc_ptr<ValueOption> made;
		Check("value make: answers the result",
			ValueOption::Make(&made, 0x10000, Unit_Getter, Wstring("WDT:TechLevel"), 3) == &made);
		auto * const option = static_cast<ValueOption *>(made.Pointer);
		Check("value make: built and held", option != nullptr && option->RefCount == 1 && option->Mask == 0x10000
			&& option->Fixed == 3 && option->Read == Unit_Getter && Narrow(option->Label) == "WDT:TechLevel");
		Check("value make: the option and its label alive", blocksAlive == before + 2);
		made.Assign(nullptr);
		Check("value released: the option and its label freed", blocksAlive == before);
	}
}

void TestFlagOption()
{
	Held held;
	WideWstring const prefix(u"Opts");
	WideWstring const none;

	// VERIFIES 0x767820
	{
		FlagGameOption const option(0x10, Wstring("WDT:NoBases"), 4, Wstring("WDT:Bases"), 9);
		Check("flag: built", option.Mask == 0x10 && option.OffValue == 4 && option.OnValue == 9
			&& Narrow(option.OnLabel) == "WDT:Bases" && Narrow(option.OffLabel) == "WDT:NoBases"
			&& option.RefCount == 0);

		// VERIFIES 0x7674E0
		Check("flag value: all set, on", option.Value(held.Pointer) == 9);
		held.Territory->unknown_38 = 0;
		Check("flag value: none set, off", option.Value(held.Pointer) == 4);
		held.Territory->unknown_38 = 0x20;
		Check("flag value: another bit, off", option.Value(held.Pointer) == 4);
		held.Territory->unknown_38 = 0x30;
		Check("flag value: its bit among others, on", option.Value(held.Pointer) == 9);

		// VERIFIES 0x767500
		Check("flag text: on, no prefix", Text(option.Text(held.Pointer, none)) == u"Bases");
		Check("flag text: on, prefix", Text(option.Text(held.Pointer, prefix)) == u"Opts, Bases");
		held.Territory->unknown_38 = 0;
		Check("flag text: off, no prefix", Text(option.Text(held.Pointer, none)) == u"No bases");
		Check("flag text: off, prefix", Text(option.Text(held.Pointer, prefix)) == u"Opts, No bases");
		WideWstring const empty(u"");
		Check("flag text: an empty prefix is none", Text(option.Text(held.Pointer, empty)) == u"No bases");
	}
	{
		// The top bit: tested as a bit (unsigned).
		FlagGameOption const top(INT_MIN, Wstring("WDT:NoBases"), 0, Wstring("WDT:Bases"), 1);
		held.Territory->unknown_38 = INT_MIN;
		Check("flag value: the top bit", top.Value(held.Pointer) == 1);
		// An empty label: a copy of the prefix.
		FlagGameOption const blank(0x10, Wstring("WDT:NoBases"), 0, Wstring(""), 1);
		held.Territory->unknown_38 = 0x10;
		Check("flag text: empty label, the prefix", Text(blank.Text(held.Pointer, prefix)) == u"Opts");
		WideWstring const copy = blank.Text(held.Pointer, none);
		Check("flag text: empty label, no prefix, empty", copy.Length() == 0 && Text(copy).empty());
		held.Territory->unknown_38 = 0;
		Check("flag text: the off label still read", Text(blank.Text(held.Pointer, none)) == u"No bases");
	}

	// VERIFIES 0x767460
	// VERIFIES 0x767880
	{
		int const before = blocksAlive;
		rc_ptr<FlagGameOption> made;
		Check("flag make: answers the result",
			FlagGameOption::Make(&made, 0x400, Wstring("WDT:NoBases"), 1, Wstring("WDT:Bases"), 0) == &made);
		auto * const option = static_cast<FlagGameOption *>(made.Pointer);
		Check("flag make: built and held", option != nullptr && option->RefCount == 1 && option->Mask == 0x400
			&& option->OffValue == 1 && option->OnValue == 0 && Narrow(option->OffLabel) == "WDT:NoBases"
			&& Narrow(option->OnLabel) == "WDT:Bases");
		Check("flag make: the option and its two labels alive", blocksAlive == before + 3);
		made.Assign(nullptr);
		Check("flag released: the option and its labels freed", blocksAlive == before);
	}
}

void TestMapSizeOption()
{
	Held held;
	WideWstring const prefix(u"Opts");
	WideWstring const none;

	// VERIFIES 0x7676F0
	// VERIFIES 0x7678C0
	int const before = blocksAlive;
	rc_ptr<MapSizeGameOption> made;
	Check("size make: answers the result", MapSizeGameOption::Make(&made, 0xC000000) == &made);
	auto * const option = static_cast<MapSizeGameOption *>(made.Pointer);
	Check("size make: built and held", option != nullptr && option->RefCount == 1 && option->Mask == 0xC000000
		&& blocksAlive == before + 1);

	// VERIFIES 0x767800
	struct Cell
	{
		unsigned char Row;
		unsigned char Column;
		int Value;
	};
	Cell const cells[] = {{0, 0, 0}, {0, 1, 0}, {1, 0, 0}, {1, 1, 1}, {1, 2, 2}, {1, 3, 0}, {2, 1, 2}, {2, 2, 1},
		{2, 3, 0}, {3, 3, 0}, {3, 0, 0}};
	bool table = true;
	for (Cell const & cell : cells) {
		held.Territory->unknown_12 = cell.Row;
		held.Territory->unknown_13 = cell.Column;
		table = table && option->Value(held.Pointer) == cell.Value;
	}
	Check("size value: the table", table);
	if constexpr (Fixes::Enabled) { // (the executable reads past the table: FIX WDTMapSizeValueBound)
		held.Territory->unknown_12 = 4;
		held.Territory->unknown_13 = 0;
		Check("size value: past the table 0", option->Value(held.Pointer) == 0);
		held.Territory->unknown_12 = 255;
		held.Territory->unknown_13 = 255;
		Check("size value: far past the table 0", option->Value(held.Pointer) == 0);
	}

	// With a prefix the label of +0x12, without the label of +0x13.
	// VERIFIES 0x767740
	held.Territory->unknown_12 = 0;
	held.Territory->unknown_13 = 3;
	Check("size text: prefix, row 0 Small", Text(option->Text(held.Pointer, prefix)) == u"Opts, Small");
	Check("size text: no prefix, column 3 Very large", Text(option->Text(held.Pointer, none)) == u"Very large");
	held.Territory->unknown_12 = 2;
	held.Territory->unknown_13 = 1;
	Check("size text: prefix, row 2 Large", Text(option->Text(held.Pointer, prefix)) == u"Opts, Large");
	Check("size text: no prefix, column 1 Medium", Text(option->Text(held.Pointer, none)) == u"Medium");
	// The table's fifth label is "": the string table's missing text.
	held.Territory->unknown_12 = 4;
	held.Territory->unknown_13 = 4;
	Check("size text: label 4 is \"\"", Text(option->Text(held.Pointer, prefix)) == u"Opts, MISSING:''"
		&& Text(option->Text(held.Pointer, none)) == u"MISSING:''");
	if constexpr (Fixes::Enabled) { // (the executable reads past the labels: FIX WDTMapSizeLabelBound)
		held.Territory->unknown_13 = 9;
		Check("size text: past the labels \"\"", Text(option->Text(held.Pointer, none)) == u"MISSING:''");
	}

	int const kept = blocksAlive;
	made.Assign(nullptr);
	Check("size released: the option freed", blocksAlive == kept - 1);
}

// A switch that counts its destruction, for the vector tests.
int optionsGone = 0;
struct OptionProbe : FlagGameOption
{
	OptionProbe() : FlagGameOption(1, Wstring("a"), 0, Wstring("b"), 1) {}
	~OptionProbe() override { ++optionsGone; }
};

void TestAddItem()
{
	auto * const first = new OptionProbe;
	auto * const second = new OptionProbe;
	rc_ptr<GameOption> one;
	one.Assign(first);
	rc_ptr<GameOption> two;
	two.Assign(second);

	// VERIFIES 0x766EE0
	{
		DynamicVectorClass<rc_ptr<GameOption>> options;
		Check("add: to an empty vector, grown", options.AddItem(one) && options.Count == 1 && options.Capacity == 10
			&& options.IsAllocated && options.Items[0].Pointer == first && first->RefCount == 2);
		Check("add: room left", options.AddItem(two) && options.Count == 2 && options.Capacity == 10
			&& options.Items[1].Pointer == second && second->RefCount == 2);
		Check("add: the same again", options.AddItem(one) && options.Count == 3 && first->RefCount == 3);
		options.Count = 10;
		Check("add: full, grown by the increment", options.AddItem(two) && options.Count == 11
			&& options.Capacity == 20 && options.Items[10].Pointer == second && options.Items[0].Pointer == first
			&& second->RefCount == 3);
		options.Count = 20;
		options.CapacityIncrement = 0;
		Check("add: full, no increment", !options.AddItem(one) && options.Count == 20 && first->RefCount == 3);
		options.CapacityIncrement = -1;
		Check("add: full, a negative increment", !options.AddItem(one) && options.Count == 20);
	}
	Check("add: the vector gone, released", first->RefCount == 1 && second->RefCount == 1 && optionsGone == 0);
	{
		// Storage the vector does not own: full means no.
		rc_ptr<GameOption> storage[1];
		DynamicVectorClass<rc_ptr<GameOption>> options;
		options.Items = storage;
		options.Capacity = 1;
		options.IsAllocated = false;
		Check("add: borrowed storage with room", options.AddItem(one) && options.Count == 1
			&& storage[0].Pointer == first);
		Check("add: borrowed storage full", !options.AddItem(two) && options.Count == 1 && options.Capacity == 1);
		options.Items = nullptr;
		options.Capacity = 0;
		options.Count = 0;
	}
	Check("add: borrowed storage released by its own", first->RefCount == 1);
	one.Assign(nullptr);
	two.Assign(nullptr);
	Check("add: both gone", optionsGone == 2);
}

template<class T>
T * As(int index)
{
	return dynamic_cast<T *>(static_cast<GameOption *>(GameOptions.Items[index].Pointer));
}

bool Is_Flag(int index, int mask, char const * off, int offValue, char const * on, int onValue)
{
	FlagGameOption const * const option = As<FlagGameOption>(index);
	return option != nullptr && option->RefCount == 1 && option->Mask == mask && Narrow(option->OffLabel) == off
		&& option->OffValue == offValue && Narrow(option->OnLabel) == on && option->OnValue == onValue;
}

bool Is_Value(int index, int mask, char const * label)
{
	ValueOption const * const option = As<ValueOption>(index);
	return option != nullptr && option->RefCount == 1 && option->Mask == mask && Narrow(option->Label) == label
		&& option->Fixed == 0 && option->Read != nullptr;
}

void TestInit()
{
	// Something there before: cleared and released.
	auto * const old = new OptionProbe;
	int const gone = optionsGone;
	{
		rc_ptr<GameOption> held;
		held.Assign(old);
		GameOptions.AddItem(held);
	}
	Check("init: one there before", GameOptions.Count == 1 && old->RefCount == 1);

	// VERIFIES 0x7660F0
	WorldDominationTour::Init_Game_Options();
	Check("init: the old option released", optionsGone == gone + 1);
	Check("init: seven options, one growth", GameOptions.Count == 7 && GameOptions.Capacity == 10
		&& GameOptions.IsAllocated);
	Check("init: 0 the tech level", Is_Value(0, 0x10000, "WDT:TechLevel"));
	Check("init: 1 bases", Is_Flag(1, 0x10, "WDT:NoBases", 0, "WDT:Bases", 1));
	Check("init: 2 short game", Is_Flag(2, 0x400, "WDT:NotShortGame", 1, "WDT:ShortGame", 0));
	Check("init: 3 the unit count", Is_Value(3, 0x8000, "WDT:UnitCount"));
	Check("init: 4 redeployable MCV", Is_Flag(4, 0x20, "WDT:NoRedeployMCV", 1, "WDT:RedeployableMCV", 0));
	Check("init: 5 crates", Is_Flag(5, 0x100, "WDT:NoCrates", 1, "WDT:Crates", 1));
	MapSizeGameOption const * const size = As<MapSizeGameOption>(6);
	Check("init: 6 the map size", size != nullptr && size->RefCount == 1 && size->Mask == 0xC000000);

	// The getters: the tech level and the unit count of the territory.
	Held held;
	held.Territory->TechLevel = 7;
	held.Territory->UnitCount = 33;
	ValueOption const * const tech = As<ValueOption>(0);
	ValueOption const * const units = As<ValueOption>(3);
	Check("init: the tech level getter", tech != nullptr && tech->Read(held.Territory) == 7);
	Check("init: the unit count getter", units != nullptr && units->Read(held.Territory) == 33);
	WideWstring const none;
	Check("init: the tech level text", tech != nullptr && Text(tech->Text(held.Pointer, none)) == u"Tech 7");
	Check("init: the unit count text", units != nullptr && Text(units->Text(held.Pointer, none)) == u"33 units");

	// Again: the same seven, the first ones released.
	rc_ptr<GameOption> first;
	first.Assign(GameOptions.Items[0].Pointer);
	WorldDominationTour::Init_Game_Options();
	Check("init again: seven, the first set released", GameOptions.Count == 7 && first.Pointer->RefCount == 1
		&& GameOptions.Items[0].Pointer != first.Pointer && Is_Value(0, 0x10000, "WDT:TechLevel"));
	first.Assign(nullptr);
}

} // namespace

int main()
{
	TestStaticInitializer();
	Load_Table();
	TestValueOption();
	TestFlagOption();
	TestMapSizeOption();
	TestAddItem();
	TestInit();
	StringTable::Labels = nullptr;
	StringTable::LabelCount = 0;
	StringTable::Values = nullptr;
	StringTable::ValueCount = 0;
	StringTable::ExtraValues = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23u_wdtoptions: ok\n");
	return 0;
}
