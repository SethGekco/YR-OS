// The World Domination Tour's game options (wave 23u; WDTGameOptions.cpp
// and wdtgameoptions.h in the executable): the switches and values a tour
// territory's game is played with, and their texts.

#include "wol/wdt.h"

#include <cstdarg>
#include <new>

#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "text/stringtable.h"

using WorldDominationTour::Conflict;
using WorldDominationTour::FlagGameOption;
using WorldDominationTour::GameOption;
using WorldDominationTour::MapSizeGameOption;
using WorldDominationTour::ValueGameOption;

namespace {

char const OptionsSource[] = "D:\\ra2mdpost\\WDTGameOptions.cpp"; // 0x8486AC
char const OptionsHeader[] = "D:\\ra2mdpost\\wdtgameoptions.h";   // 0x848608
WideChar const Separator[] = u", ";                               // 0x8423D8

// The territory a reference pointer holds (its +0x04).
WDTTerritory const * Territory_Of(rc_ptr<WDTTerritory> const & territory)
{
	return static_cast<WDTTerritory const *>(territory.Pointer);
}

// swprintf (0x7CA564) into `out`, at most `capacity` characters.
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// The size labels (0x7F7088: four labels, then the table's fifth word, a
// pointer to "").
char const * const SizeLabels[] = {
	"WDT:SmallMap",     // 0x84869C
	"WDT:MediumMap",    // 0x84868C
	"WDT:LargeMap",     // 0x84867C
	"WDT:VeryLargeMap", // 0x848668
	"",                 // 0x80DC18
};

char const * Size_Label(unsigned index)
{
	// Past the table the executable reads the FlagGameOption vtable that
	// follows (see FIX WDTMapSizeLabelBound).
	if constexpr (Fixes::Enabled) {
		if (index >= sizeof(SizeLabels) / sizeof(SizeLabels[0])) { // (see FIX WDTMapSizeLabelBound)
			return "";
		}
	}
	return SizeLabels[index];
}

// The map size values (0x848628, sixteen words: four rows of four).
int const SizeValues[16] = {
	0, 0, 0, 0,
	0, 1, 2, 0,
	0, 2, 1, 0,
	0, 0, 0, 0,
};

// The getters Init_Game_Options hands the value options (thiscall methods
// of WDTTerritory in the executable, known only by address: `xor eax, eax;
// mov al, [ecx+N]; ret`).
// (?) The territory's UnitCount (+0x0E).
// gamemd 0x7667E0 WDTTerritory Unit_Count_Of(WDTTerritory const *) (?)
int Unit_Count_Of(WDTTerritory const * territory)
{
	return territory->UnitCount;
}

// (?) The territory's TechLevel (+0x0F).
// gamemd 0x7667F0 WDTTerritory Tech_Level_Of(WDTTerritory const *) (?)
int Tech_Level_Of(WDTTerritory const * territory)
{
	return territory->TechLevel;
}

// The in-line AddItem of Init_Game_Options: room left, or (the block
// owned or none at all) grown by CapacityIncrement through slot 2.
void Add_In_Line(DynamicVectorClass<rc_ptr<GameOption>> & options, RefCounted * option)
{
	if (options.Count < options.Capacity
		|| ((options.IsAllocated || options.Capacity == 0) && options.CapacityIncrement > 0
			&& options.SetCapacity(options.Capacity + options.CapacityIncrement, nullptr))) {
		options.Items[options.Count].Assign(option); // 0x65D480
		++options.Count;
	}
}

} // namespace

// ---------------------------------------------------------------------------
// ValueGameOption<unsigned char>.

// gamemd 0x766A10 WorldDominationTour::ValueGameOption<unsigned char>::ValueGameOption(int, int (*)(WDTTerritory const *), Wstring, int) (?)
ValueGameOption<unsigned char>::ValueGameOption(int mask, Getter getter, Wstring label, int fixed)
	: Fixed(fixed), Read(getter), Label(label) // +0x0C, +0x10; 0x7B4690 into +0x14
{
	Mask = mask; // +0x08, before the GameOption vtable store
} // `label` freed by the callee (0x7B46F0)

// gamemd 0x766B90 WorldDominationTour::ValueGameOption<unsigned char>::~ValueGameOption() (deleting) (?)
ValueGameOption<unsigned char>::~ValueGameOption()
{
	// Label freed (0x7B46F0), then GameOption's destructor (0x767300).
}

// gamemd 0x766880 WorldDominationTour::ValueGameOption<unsigned char>::Make(rc_ptr<WorldDominationTour::ValueGameOption<unsigned char>> *, int, int (*)(WDTTerritory const *), Wstring, int) (?)
rc_ptr<ValueGameOption<unsigned char>> * ValueGameOption<unsigned char>::Make(rc_ptr<ValueGameOption> * result, int mask,
	Getter getter, Wstring label, int fixed)
{
	// The label copied for the constructor (0x7B4690); operator new 0x18.
	auto * const option = new (std::nothrow) ValueGameOption(mask, getter, label, fixed); // 0x766A10
	result->Assign(option); // 0x65D430, 0x7F701C, 0x65D480
	return result;
} // `label` freed (0x7B46F0)

// gamemd 0x767310 WorldDominationTour::ValueGameOption<unsigned char>::Is_Held(rc_ptr<WDTTerritory> const &) const (?)
bool ValueGameOption<unsigned char>::Is_Held(rc_ptr<WDTTerritory> const & territory) const
{
	(void)territory; // `xor al, al; ret 4`
	return false;
}

// gamemd 0x766A80 WorldDominationTour::ValueGameOption<unsigned char>::Value(rc_ptr<WDTTerritory> const &) const (?)
int ValueGameOption<unsigned char>::Value(rc_ptr<WDTTerritory> const & territory) const
{
	if (Is_Held(territory)) { // 0x767310
		return 2;
	}
	return Fixed; // +0x0C
}

// gamemd 0x766AA0 WorldDominationTour::ValueGameOption<unsigned char>::Text(rc_ptr<WDTTerritory> const &, WideWstring const &) const (?)
WideWstring ValueGameOption<unsigned char>::Text(rc_ptr<WDTTerritory> const & territory,
	WideWstring const & prefix) const
{
	Wstring number;
	number.FromInteger(Read(Territory_Of(territory))); // call [this+0x10], the territory in ECX; 0x7B6290
	WideWstring const format(StringTable::LoadString(Label.PeekBuffer(), nullptr, OptionsHeader, 0xA1)); // 0x7B5440, 0x734E60, 0x7B66D0
	WideChar buffer[64] = {}; // 0x80 bytes on the executable's stack
	if constexpr (Fixes::Enabled) {
		// FIX WDTValueOptionTextBound: the executable's swprintf writes a
		// long format's text past the 64-character stack buffer; this
		// cuts it there.
		Format(buffer, 64, format.PeekBuffer(), number.PeekBuffer()); // 0x7B7100; 0x7CA564
	} else {
		Format(buffer, static_cast<std::size_t>(-1), format.PeekBuffer(), number.PeekBuffer()); // unbounded; 0x7CA564
	}
	if (prefix.Length() != 0) { // 0x7B71B0
		// Quirk kept: joined (0x7B66D0, 0x7B8170, 0x7B6BE0) and destroyed
		// (0x7B6760) without being used.
		WideWstring const separator(Separator);
		WideWstring const joined = (prefix + separator) + buffer;
		(void)joined;
	}
	return WideWstring(buffer); // 0x7B66D0 into the result
} // the format (0x7B6760) and the number (0x7B46F0) freed

// ---------------------------------------------------------------------------
// FlagGameOption.

// gamemd 0x767820 WorldDominationTour::FlagGameOption::FlagGameOption(int, Wstring, int, Wstring, int) (?)
FlagGameOption::FlagGameOption(int mask, Wstring offLabel, int offValue, Wstring onLabel, int onValue)
	: OffValue(offValue), OnValue(onValue), OnLabel(onLabel), OffLabel(offLabel) // +0x0C, +0x10; 0x7B4690 twice
{
	Mask = mask; // +0x08
} // the two labels freed by the callee (0x7B46F0)

// gamemd 0x767880 WorldDominationTour::FlagGameOption::~FlagGameOption() (deleting) (?)
FlagGameOption::~FlagGameOption()
{
	// OffLabel (+0x18), then OnLabel (+0x14) freed as the members go; the
	// vtable 0x7F7060 and RefCounted's destructor (0x65D660).
}

// gamemd 0x767460 WorldDominationTour::FlagGameOption::Make(rc_ptr<WorldDominationTour::FlagGameOption> *, int, Wstring, int, Wstring, int) (?)
rc_ptr<FlagGameOption> * FlagGameOption::Make(rc_ptr<FlagGameOption> * result, int mask, Wstring offLabel, int offValue,
	Wstring onLabel, int onValue)
{
	// The labels copied for the constructor (0x7B4690, the on label first);
	// operator new 0x1C.
	auto * const option = new (std::nothrow) FlagGameOption(mask, offLabel, offValue, onLabel, onValue); // 0x767820
	result->Assign(option); // 0x65D430, 0x7F7014, 0x65D480
	return result;
} // the two labels freed (0x7B46F0)

// gamemd 0x7674E0 WorldDominationTour::FlagGameOption::Value(rc_ptr<WDTTerritory> const &) const (?)
int FlagGameOption::Value(rc_ptr<WDTTerritory> const & territory) const
{
	if ((static_cast<unsigned>(Mask) & static_cast<unsigned>(Territory_Of(territory)->unknown_38)) != 0) { // +0x08, +0x38
		return OnValue; // +0x10
	}
	return OffValue; // +0x0C
}

// gamemd 0x767500 WorldDominationTour::FlagGameOption::Text(rc_ptr<WDTTerritory> const &, WideWstring const &) const (?)
WideWstring FlagGameOption::Text(rc_ptr<WDTTerritory> const & territory, WideWstring const & prefix) const
{
	bool const on = (static_cast<unsigned>(Mask) & static_cast<unsigned>(Territory_Of(territory)->unknown_38)) != 0;
	Wstring const label(on ? OnLabel : OffLabel); // +0x14 or +0x18; 0x7B4690
	if (label.Length() == 0) { // 0x7B54B0
		return WideWstring(prefix); // 0x7B6720
	}
	if (prefix.Length() != 0) { // 0x7B71B0
		WideWstring const separator(Separator); // 0x7B66D0
		WideChar const * const text = StringTable::LoadString(label.PeekBuffer(), nullptr, OptionsSource, 0x4E); // 0x7B5400, 0x734E60
		return (prefix + separator) + text; // 0x7B8170, 0x7B6BE0
	}
	return WideWstring(StringTable::LoadString(label.PeekBuffer(), nullptr, OptionsSource, 0x51)); // 0x7B66D0
}

// ---------------------------------------------------------------------------
// MapSizeGameOption.

MapSizeGameOption::MapSizeGameOption(int mask)
{
	Mask = mask; // +0x08; in line in Make (0x7676F0)
}

// gamemd 0x7678C0 WorldDominationTour::MapSizeGameOption::~MapSizeGameOption() (deleting) (?)
MapSizeGameOption::~MapSizeGameOption()
{
	// The vtable 0x7F7060 stored, then RefCounted's destructor (0x65D660).
}

// gamemd 0x7676F0 WorldDominationTour::MapSizeGameOption::Make(rc_ptr<WorldDominationTour::MapSizeGameOption> *, int) (?)
rc_ptr<MapSizeGameOption> * MapSizeGameOption::Make(rc_ptr<MapSizeGameOption> * result, int mask)
{
	auto * const option = new (std::nothrow) MapSizeGameOption(mask); // 0x7C8E17, 0x0C bytes
	result->Assign(option); // 0x65D430, 0x7F7040, 0x65D480
	return result;
}

// gamemd 0x767800 WorldDominationTour::MapSizeGameOption::Value(rc_ptr<WDTTerritory> const &) const (?)
int MapSizeGameOption::Value(rc_ptr<WDTTerritory> const & territory) const
{
	WDTTerritory const * const tour = Territory_Of(territory);
	unsigned const index = static_cast<unsigned>(tour->unknown_13) + static_cast<unsigned>(tour->unknown_12) * 4; // +0x13, +0x12
	if constexpr (Fixes::Enabled) {
		// FIX WDTMapSizeValueBound: the executable reads the words past the
		// table's 16 for sizes from 4 on (garbage C++ cannot reproduce);
		// this answers 0 then.
		if (index >= 16) {
			return 0;
		}
	}
	return SizeValues[index]; // 0x848628
}

// gamemd 0x767740 WorldDominationTour::MapSizeGameOption::Text(rc_ptr<WDTTerritory> const &, WideWstring const &) const (?)
WideWstring MapSizeGameOption::Text(rc_ptr<WDTTerritory> const & territory, WideWstring const & prefix) const
{
	WDTTerritory const * const tour = Territory_Of(territory);
	// FIX WDTMapSizeLabelBound: for a size from 5 on the executable reads
	// the label past the table (0x7F7088), in the vtable that follows
	// (garbage C++ cannot reproduce); this reads "" then (in Size_Label).
	if (prefix.Length() != 0) { // 0x7B71B0; unsigned above 0
		WideWstring const separator(Separator); // 0x7B66D0
		WideChar const * const text = StringTable::LoadString(Size_Label(tour->unknown_12), nullptr, OptionsSource, 0x81); // +0x12
		return (prefix + separator) + text; // 0x7B8170, 0x7B6BE0
	}
	return WideWstring(StringTable::LoadString(Size_Label(tour->unknown_13), nullptr, OptionsSource, 0x83)); // +0x13
}

// ---------------------------------------------------------------------------
// The options list.

// gamemd 0x766070 WorldDominationTour::GameOptions (the static initializer) (?)
// gamemd 0x7660B0 WorldDominationTour::GameOptions exit routine (?)
// (The exit routine: VectorClass's destructor in line, its vtable 0x7F6FF4
// stored, the items' block freed with delete[] when owned, Items null,
// IsAllocated and Capacity 0.)
// Count 0, IsInitialized set, CapacityIncrement 10, no items; its atexit
// destructor 0x7660B0 is the vector's.
DynamicVectorClass<rc_ptr<GameOption>> WorldDominationTour::GameOptions; // 0xB72760

// gamemd 0x766EE0 DynamicVectorClass<rc_ptr<WorldDominationTour::GameOption>>::AddItem(rc_ptr<WorldDominationTour::GameOption> const &)
template<>
bool DynamicVectorClass<OptionPointer>::AddItem(OptionPointer const & item)
{
	if (Count >= Capacity) {
		if ((!IsAllocated && Capacity != 0) || CapacityIncrement <= 0) {
			return false;
		}
		if (!SetCapacity(Capacity + CapacityIncrement, nullptr)) { // slot 2
			return false;
		}
	}
	Items[Count].Assign(item.Pointer); // 0x65D480
	++Count;
	return true;
}

// gamemd 0x7660F0 WorldDominationTour::Init_Game_Options() (?)
void WorldDominationTour::Init_Game_Options()
{
	DynamicVectorClass<rc_ptr<GameOption>> & options = GameOptions; // 0xB72760
	options.Count = 0;
	options.VectorClass<rc_ptr<GameOption>>::Clear(); // 0x766D30
	{
		rc_ptr<ValueGameOption<unsigned char>> made;
		ValueGameOption<unsigned char>::Make(&made, 0x10000, Tech_Level_Of, Wstring("WDT:TechLevel"), 0); // 0x766880; 0x8484BC
		rc_ptr<GameOption> const option(made.Pointer); // 0x65D430, 0x7F7024, 0x65D480
		Add_In_Line(options, option.Pointer);
	}
	{
		rc_ptr<FlagGameOption> made;
		FlagGameOption::Make(&made, 0x10, Wstring("WDT:NoBases"), 0, Wstring("WDT:Bases"), 1); // 0x767460; 0x8484A4, 0x8484B0
		rc_ptr<GameOption> const option(made.Pointer);
		Add_In_Line(options, option.Pointer);
	}
	{
		rc_ptr<FlagGameOption> made;
		FlagGameOption::Make(&made, 0x400, Wstring("WDT:NotShortGame"), 1, Wstring("WDT:ShortGame"), 0); // 0x848480, 0x848494
		rc_ptr<GameOption> const option(made.Pointer);
		Add_In_Line(options, option.Pointer);
	}
	{
		rc_ptr<ValueGameOption<unsigned char>> made;
		ValueGameOption<unsigned char>::Make(&made, 0x8000, Unit_Count_Of, Wstring("WDT:UnitCount"), 0); // 0x848470
		rc_ptr<GameOption> const option(made.Pointer);
		Add_In_Line(options, option.Pointer);
	}
	{
		rc_ptr<FlagGameOption> made;
		FlagGameOption::Make(&made, 0x20, Wstring("WDT:NoRedeployMCV"), 1, Wstring("WDT:RedeployableMCV"), 0); // 0x848448, 0x84845C
		rc_ptr<GameOption> const option(made.Pointer);
		Add_In_Line(options, option.Pointer);
	}
	{
		rc_ptr<FlagGameOption> made;
		FlagGameOption::Make(&made, 0x100, Wstring("WDT:NoCrates"), 1, Wstring("WDT:Crates"), 1); // 0x84842C, 0x84843C
		rc_ptr<GameOption> const option(made.Pointer);
		options.AddItem(option); // 0x766EE0
	} // 0x766900 for the made one
	{
		rc_ptr<MapSizeGameOption> made;
		MapSizeGameOption::Make(&made, 0xC000000); // 0x7676F0
		rc_ptr<GameOption> const option(made.Pointer); // 0x766F70 (the copy, from the made pointer)
		options.AddItem(option); // 0x766EE0
	} // 0x7668F0, 0x766910
}

// gamemd 0x7665D0 WorldDominationTour::Conflict::Options_Text() const (?)
WideWstring Conflict::Options_Text() const
{
	unsigned taken = 0;
	if (GameOptions.Count == 0) { // 0xB72770
		Init_Game_Options(); // 0x7660F0
	}
	int left = 6;
	WideWstring text; // 0x7B66C0
	OptionCursor cursor(&GameOptions, 0); // vtable 0x7F702C, in line
	// One option's turn: its pointer copied (0x65D430, the vtable 0x7F7024,
	// Assign), then when its Mask is free and `wanted` says so its text
	// taken (slot 4, then WideWstring::operator= 0x7B68E0) and its Mask.
	auto const visit = [&](bool second) {
		rc_ptr<GameOption> option;
		option.Assign(cursor.Vector->Items[cursor.Index].Pointer); // 0x65D480
		GameOption const * const item = option.operator->();
		if constexpr (Fixes::Enabled) {
			// FIX WDTEmptyOption: the executable reads an empty option's
			// Mask through null; this skips the option.
			if (item == nullptr) {
				return;
			}
		}
		if ((static_cast<unsigned>(item->Mask) & taken) != 0) { // +0x08
			return;
		}
		int const value = item->Value(unknown_08); // slot 3; +0x08
		if (second ? value != 2 : value == 0) {
			text = item->Text(unknown_08, text); // slot 4
			--left;
			taken |= static_cast<unsigned>(item->Mask);
		}
	}; // the copy released (0x65D460)
	do {
		if (!cursor.IsValid()) { // slot 1
			break;
		}
		visit(false);
		cursor.Next(); // slot 2
	} while (left != 0);
	cursor.Index = 0;
	while (left != 0 && cursor.IsValid()) {
		visit(true);
		cursor.Next();
	}
	return text; // 0x7B6720 into the result; then 0x7B6760
}

// gamemd 0x766590 WorldDominationTour::Clear_Game_Options() (?)
void WorldDominationTour::Clear_Game_Options()
{
	GameOptions.Count = 0; // 0xB72770
	GameOptions.VectorClass<rc_ptr<GameOption>>::Clear(); // 0x766D30's body in line
}

// ---------------------------------------------------------------------------
// The two option shapes no vtable of the executable holds.

using WorldDominationTour::BandGameOption;
using WorldDominationTour::PlayersGameOption;

// gamemd 0x767320 WorldDominationTour::BandGameOption::Text(rc_ptr<WDTTerritory> const &, WideWstring const &) const (?)
WideWstring BandGameOption::Text(rc_ptr<WDTTerritory> const & territory, WideWstring const & prefix) const
{
	Wstring label;
	{
		Wstring number;
		number.FromInteger(Level(territory)); // slot 5; 0x7B6290
		label = Label + number; // +0x10; 0x7B64E0 into the territory's argument slot
	} // the number freed (0x7B46F0)
	if (prefix.Length() != 0) { // 0x7B71B0
		WideWstring const separator(Separator); // 0x7B66D0, into the prefix's argument slot
		WideChar const * const text = StringTable::LoadString(label.PeekBuffer(), nullptr, OptionsSource, 0x16); // 0x7B5400, 0x734E60
		return (prefix + separator) + text; // 0x7B8170, 0x7B6BE0
	}
	return WideWstring(StringTable::LoadString(label.PeekBuffer(), nullptr, OptionsSource, 0x19)); // 0x7B66D0
}

// gamemd 0x767400 WorldDominationTour::BandGameOption::Band(unsigned) const (?)
int BandGameOption::Band(unsigned value) const
{
	if (value <= Bounds[0]) { // +0x14
		return 0;
	}
	if (value <= Bounds[1]) { // +0x18
		return 1;
	}
	if (value >= Bounds[3]) { // +0x20
		return 3;
	}
	return value < Bounds[2] ? 4 : 2; // +0x1C; neg / sbb / and 2 / add 2
}

// gamemd 0x767440 WorldDominationTour::BandGameOption::Value(rc_ptr<WDTTerritory> const &) const (?)
int BandGameOption::Value(rc_ptr<WDTTerritory> const & territory) const
{
	return Level(territory) == 4 ? 2 : 0; // slot 5; sub 4 / neg / sbb / and 0xFE / add 2
}

// gamemd 0x767600 WorldDominationTour::PlayersGameOption::Value(rc_ptr<WDTTerritory> const &) const (?)
int PlayersGameOption::Value(rc_ptr<WDTTerritory> const & territory) const
{
	(void)territory;
	return 0;
}

// gamemd 0x767610 WorldDominationTour::PlayersGameOption::Text(rc_ptr<WDTTerritory> const &, WideWstring const &) const (?)
WideWstring PlayersGameOption::Text(rc_ptr<WDTTerritory> const & territory, WideWstring const & prefix) const
{
	// The territory read unchecked (+0x04, then its unknown_14 +0x14).
	Wstring const label(Territory_Of(territory)->unknown_14 == 4 ? "WDT:FourPlayerOnly" : "WDT:TwoPlayerOnly"); // 0x848718, 0x848704; 0x7B4630
	if (prefix.Length() != 0) { // 0x7B71B0
		WideWstring const separator(Separator); // 0x7B66D0
		WideChar const * const text = StringTable::LoadString(label.PeekBuffer(), nullptr, OptionsSource, 0x68); // 0x7B5400, 0x734E60
		return (prefix + separator) + text; // 0x7B8170, 0x7B6BE0
	}
	return WideWstring(StringTable::LoadString(label.PeekBuffer(), nullptr, OptionsSource, 0x6B)); // 0x7B66D0
}
