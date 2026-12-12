#pragma once

// The World Domination Tour pieces the online code reads (wave 22w): the
// typed reference pointer, the vector cursors of the tour's selection
// screen, the tour state the server sends and the global pointer to it.
// The RTTI names are the executable's (ledger/vtables.tsv); the member
// names are chosen by behavior where marked (?).

#include "core/basicstructures.h"
#include "runtime/refcountptr.h"
#include "runtime/uppervectors.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"
#include "shell/msengine.h"
#include "wol/wdtvoices.h"

class MSBitPrintAnim;

class MSSfxEntry;
class MSAnimEntry;
class MSFont;
class MSAnim;
class MSBinkAnim;
class MSPCXAnim;
class MSOverlayAnim;
class MSShapeAnim;
class ConvertClass;
class Surface;
class INIClass;

// (?) rc_ptr<T>: a RefCountPtr whose getter answers the pointee as a T.
// The executable has one such getter per T, all `mov eax, [ecx+4]; ret`
// (0x76F020, 0x76F070, 0x76F080); which T each belongs to is read off its
// callers (wdt.cpp). The destructor 0x76F060 (vtable 0x7F71C4 stored, then
// RefCountPtr's) is RefCountPtr's here.
template<class T>
class rc_ptr : public RefCountPtr
{
public:
	// RefCountPtr's constructor and the vtable store: an empty pointer. Where
	// the executable has this as a function of its own it is a
	// specialization below (wave 23u, wol/wdtrefs.cpp).
	rc_ptr();
	// (?) A pointer holding `object`: RefCountPtr's constructor, the vtable
	// store and Assign (its reference count raised). Wave 23u.
	explicit rc_ptr(RefCounted * object) : RefCountPtr()
	{
		Assign(object);
	}
	// The copy (0x76F030 for rc_ptr<Territory>, wave 23w; rc_ptr<GameOption>
	// has its own, 0x766F70): RefCountPtr's constructor, the vtable stored
	// and Assign of the other's pointer (its reference count raised). The
	// marker is on the explicit instantiation in wdtvectors.cpp.
	rc_ptr(rc_ptr const & other) : RefCountPtr()
	{
		Assign(other.Pointer);
	}
	// The vtable store, then RefCountPtr's destructor (the reference
	// released). One function per T in the executable, each with its
	// deleting form (slot 0 of the T's vtable); the ones converted are the
	// specializations below (wave 23u, wol/wdtrefs.cpp).
	~rc_ptr() override;
	T * operator->() const;

	// Two pointers are equal when they hold the same object, as the
	// vectors of them compare their items (their own operator== and
	// FindItemIndex are the specializations below; VC6 compiles the
	// generic bodies as well where a vector of them is instantiated, and
	// those use these). In line wherever the executable compares two.
	bool operator==(rc_ptr const & other) const { return Pointer == other.Pointer; }
	bool operator!=(rc_ptr const & other) const { return Pointer != other.Pointer; }
};

template<class T>
rc_ptr<T>::rc_ptr() : RefCountPtr()
{
}

template<class T>
rc_ptr<T>::~rc_ptr()
{
}

class WDTState;
class WDTTerritory;
namespace WorldDominationTour
{
class Campaign;
class CampaignProperties;
class Conflict;
class FlagGameOption;
class GameOption;
class History;
class Map;
class MapSizeGameOption;
class State;
class Territory;
template<class V>
class ValueGameOption;
class Voices;
} // namespace WorldDominationTour

// The reference pointers' own functions (wave 23u, wol/wdtrefs.cpp), each
// with the vtable of its T: rc_ptr<CampaignProperties> 0x7F6F6C,
// rc_ptr<History> 0x7F6F74, rc_ptr<Campaign> 0x7F6F24, rc_ptr<State>
// 0x7F6F2C, rc_ptr<Conflict> 0x7F6F34, rc_ptr<ValueGameOption> 0x7F701C,
// rc_ptr<FlagGameOption> 0x7F7014, rc_ptr<MapSizeGameOption> 0x7F7040,
// rc_ptr<GameOption> 0x7F7024, rc_ptr<WDTState> 0x7F70EC, rc_ptr<Map>
// 0x7F712C, rc_ptr<Territory> 0x7F71C4, rc_ptr<WDTTerritory> 0x7EBFA4 (no
// RTTI name: the conflicts' targets and the tour state's territories).
template<> rc_ptr<WorldDominationTour::Conflict>::rc_ptr();
template<> rc_ptr<WorldDominationTour::GameOption>::rc_ptr();
template<> rc_ptr<WorldDominationTour::GameOption>::rc_ptr(rc_ptr const & other);
template<> rc_ptr<WorldDominationTour::Territory>::rc_ptr();
template<> rc_ptr<WDTTerritory>::rc_ptr();
template<> rc_ptr<WDTTerritory>::rc_ptr(RefCounted * object);
template<> rc_ptr<WorldDominationTour::CampaignProperties>::~rc_ptr();
template<> rc_ptr<WorldDominationTour::History>::~rc_ptr();
template<> rc_ptr<WorldDominationTour::Campaign>::~rc_ptr();
template<> rc_ptr<WorldDominationTour::State>::~rc_ptr();
template<> rc_ptr<WorldDominationTour::Conflict>::~rc_ptr();
template<> rc_ptr<WorldDominationTour::ValueGameOption<unsigned char>>::~rc_ptr();
template<> rc_ptr<WorldDominationTour::FlagGameOption>::~rc_ptr();
template<> rc_ptr<WorldDominationTour::MapSizeGameOption>::~rc_ptr();
template<> rc_ptr<WorldDominationTour::GameOption>::~rc_ptr();
template<> rc_ptr<WDTState>::~rc_ptr();
template<> rc_ptr<WorldDominationTour::Map>::~rc_ptr();
template<> rc_ptr<WorldDominationTour::Territory>::~rc_ptr();

namespace WorldDominationTour
{

// The tour's game options (RTTI WorldDominationTour::GameOption, vtable
// 0x7F7060: slot 0 the deleting destructor 0x766A60, slots 1 and 2
// RefCounted's, slots 3 and 4 the pure-call stub 0x4C9150). Only the
// shape is declared; nothing here creates one.
class GameOption : public RefCounted
{
public:
	// The vtable store and RefCounted's destructor (0x767300; deleting
	// 0x766A60). The option classes' destructors end in it.
	~GameOption() override;
	// Slot 3, pure in the executable: (?) the option's value for the tour
	// territory `territory` (wave 23u, the overrides read its pointee).
	virtual int Value(rc_ptr<WDTTerritory> const & territory) const = 0;
	// Slot 4, pure in the executable: (?) the option's text for
	// `territory`, after `prefix` (the overrides join them with ", "; the
	// executable returns through a hidden result object). Wave 23u.
	virtual WideWstring Text(rc_ptr<WDTTerritory> const & territory, WideWstring const & prefix) const = 0;

	// (?) The option's switch bit in the tour's option word (each maker
	// stores it first; FlagGameOption tests the territory's unknown_38
	// with it). Wave 23u; named by behavior.
	int Mask = 0; // +0x08
};

// (?) The value of a territory's byte that a getter answers
// (ValueGameOption<unsigned char>, the executable's only instantiation;
// RTTI WorldDominationTour::ValueGameOption<unsigned char>, vtable
// 0x7F7048, 0x18 bytes). Wave 23u.
template<class V>
class ValueGameOption;

template<>
class ValueGameOption<unsigned char> : public GameOption
{
public:
	// A getter of the territory (a thiscall method in the executable: the
	// territory in ECX, the byte zero-extended in EAX).
	using Getter = int (*)(WDTTerritory const * territory);

	// (?) The constructor (0x766A10; `label` taken by value and freed by
	// the callee): Mask, Getter, Fixed and a copy of `label`, the vtable
	// 0x7F7048. Named by behavior.
	ValueGameOption(int mask, Getter getter, Wstring label, int fixed);

	// Label freed, then GameOption's destructor (0x766B90, deleting).
	~ValueGameOption() override;

	// (?) A new option (0x18 bytes, operator new; nothing when it fails) in
	// `result` (RefCountPtr's constructor, the vtable 0x7F701C stored,
	// Assign; a __fastcall: `result` ECX, `mask` EDX, the rest on the
	// stack; 0x766880). Answers `result`. Named by behavior.
	static rc_ptr<ValueGameOption> * Make(rc_ptr<ValueGameOption> * result, int mask, Getter getter, Wstring label,
		int fixed);

	// (?) Whether the option is held for `territory` (0x767310: never, `xor
	// al, al`). Named by behavior.
	bool Is_Held(rc_ptr<WDTTerritory> const & territory) const;

	// Slot 3 (0x766A80): 2 when Is_Held, else Fixed.
	int Value(rc_ptr<WDTTerritory> const & territory) const override;

	// Slot 4 (0x766AA0): the string table's text of Label
	// ("wdtgameoptions.h" line 0xA1) as a format, with the getter's number
	// (Wstring::FromInteger, its narrow text the argument) swprintf'd into
	// a 64-character buffer, answered alone. Quirk kept: with a `prefix`
	// the prefix + ", " + the text is made and thrown away (the answer is
	// the text without it). The executable's swprintf is unbounded (see
	// FIX WDTValueOptionTextBound).
	WideWstring Text(rc_ptr<WDTTerritory> const & territory, WideWstring const & prefix) const override;

	// (?) The value slot 3 answers.
	int Fixed = 0;               // +0x0C
	Getter Read = nullptr;       // +0x10
	// (?) The string table label of the format.
	Wstring Label;               // +0x14
};

// (?) An on/off switch of the tour's options (RTTI WorldDominationTour::
// FlagGameOption, vtable 0x7F709C, 0x1C bytes): on when the territory's
// unknown_38 has Mask set. Wave 23u.
class FlagGameOption : public GameOption
{
public:
	// (?) The constructor (0x767820; both labels taken by value and freed
	// by the callee): Mask, OffValue, OnValue, OnLabel and OffLabel copied
	// (in that order), the vtable 0x7F709C. Named by behavior.
	FlagGameOption(int mask, Wstring offLabel, int offValue, Wstring onLabel, int onValue);

	// OffLabel and OnLabel freed (in that order), the vtable 0x7F7060, then
	// RefCounted's destructor (0x767880, deleting).
	~FlagGameOption() override;

	// (?) A new option (0x1C bytes, operator new; nothing when it fails) in
	// `result` (RefCountPtr's constructor, the vtable 0x7F7014 stored,
	// Assign; a __fastcall: `result` ECX, `mask` EDX, the rest on the
	// stack; 0x767460). Answers `result`. Named by behavior.
	static rc_ptr<FlagGameOption> * Make(rc_ptr<FlagGameOption> * result, int mask, Wstring offLabel, int offValue,
		Wstring onLabel, int onValue);

	// Slot 3 (0x7674E0): OnValue when the territory's unknown_38 has Mask
	// set, else OffValue. (A null territory reads through null in the
	// executable; not guarded.)
	int Value(rc_ptr<WDTTerritory> const & territory) const override;

	// Slot 4 (0x767500): the label of the switch's state (OnLabel or
	// OffLabel, copied); an empty label answers a copy of `prefix`; else
	// the string table's text of it ("WDTGameOptions.cpp" line 0x4E), after
	// `prefix` + ", " when there is a prefix (line 0x51 without).
	WideWstring Text(rc_ptr<WDTTerritory> const & territory, WideWstring const & prefix) const override;

	int OffValue = 0;   // +0x0C
	int OnValue = 0;    // +0x10
	Wstring OnLabel;    // +0x14
	Wstring OffLabel;   // +0x18
};

// (?) The tour's map size (RTTI WorldDominationTour::MapSizeGameOption,
// vtable 0x7F70B4, 0x0C bytes). Wave 23u.
class MapSizeGameOption : public GameOption
{
public:
	// (?) The constructor (in line in its maker): Mask, the vtable.
	explicit MapSizeGameOption(int mask);

	// The vtable 0x7F7060 stored, then RefCounted's destructor (0x7678C0,
	// deleting).
	~MapSizeGameOption() override;

	// (?) A new option (0x0C bytes, operator new; nothing when it fails) in
	// `result` (RefCountPtr's constructor, the vtable 0x7F7040 stored,
	// Assign; a __fastcall: `result` ECX, `mask` EDX; 0x7676F0). Answers
	// `result`. Named by behavior.
	static rc_ptr<MapSizeGameOption> * Make(rc_ptr<MapSizeGameOption> * result, int mask);

	// Slot 3 (0x767800): the table at 0x848628 of the territory's
	// unknown_12 (row, four a row) and unknown_13: 1 at (1, 1) and (2, 2),
	// 2 at (1, 2) and (2, 1), 0 elsewhere. Indexes past the table's 16
	// words read on (see FIX WDTMapSizeValueBound).
	int Value(rc_ptr<WDTTerritory> const & territory) const override;

	// Slot 4 (0x767740): with a `prefix`, prefix + ", " + the string
	// table's text of the size label of unknown_12 ("WDTGameOptions.cpp"
	// line 0x81); without, the text of the size label of unknown_13 (line
	// 0x83; quirk kept: the two branches read different bytes). The labels
	// (0x7F7088): WDT:SmallMap, WDT:MediumMap, WDT:LargeMap,
	// WDT:VeryLargeMap, then "" (the table's fifth word); a byte past them
	// reads the vtable after (see FIX WDTMapSizeLabelBound).
	WideWstring Text(rc_ptr<WDTTerritory> const & territory, WideWstring const & prefix) const override;
};


// (?) An option whose text is the string table's text of Label with a
// number after it, the number the territory's level (slot 5; no class of
// the executable gives it a body), and whose value is 2 at level 4, else
// 0. No vtable, maker or caller of the executable reaches its functions
// (0x767320, 0x767400, 0x767440, between ValueGameOption<unsigned char>'s
// and FlagGameOption's): their shape alone. Named by behavior.
class BandGameOption : public GameOption
{
public:
	// Slot 3 (?) (0x767440): 2 when Level(territory) is 4, else 0.
	int Value(rc_ptr<WDTTerritory> const & territory) const override;

	// Slot 4 (?) (0x767320): Label + the number of Level(territory)
	// (Wstring::FromInteger) is the string table's label; with a `prefix`,
	// prefix + ", " + its text ("WDTGameOptions.cpp" line 0x16), without,
	// its text alone (line 0x19).
	WideWstring Text(rc_ptr<WDTTerritory> const & territory, WideWstring const & prefix) const override;

	// Slot 5 (?): the territory's level, pure here (no body is known).
	virtual int Level(rc_ptr<WDTTerritory> const & territory) const = 0;

	// (?) The band of `value` (0x767400, a thiscall): 0 up to Bounds[0], 1
	// up to Bounds[1], 3 from Bounds[3] on, else 4 below Bounds[2] and 2
	// from it (unsigned compares, in that order). Named by behavior.
	int Band(unsigned value) const;

	int unknown_0C = 0;       // +0x0C
	// (?) The string table label the number is put after.
	Wstring Label;            // +0x10
	unsigned Bounds[4] = {};  // +0x14
};

// (?) An option that tells whether the territory's game is for two or four
// players (unknown_14 4: WDT:FourPlayerOnly, else WDT:TwoPlayerOnly), whose
// value is always 0. No vtable, maker or caller of the executable reaches
// its functions (0x767600, 0x767610, between FlagGameOption's and
// MapSizeGameOption's). Named by behavior.
class PlayersGameOption : public GameOption
{
public:
	// Slot 3 (?) (0x767600, `xor eax, eax; ret 4`): 0.
	int Value(rc_ptr<WDTTerritory> const & territory) const override;

	// Slot 4 (?) (0x767610): the label of the territory's player count;
	// with a `prefix`, prefix + ", " + its text ("WDTGameOptions.cpp" line
	// 0x68), without, its text alone (line 0x6B).
	WideWstring Text(rc_ptr<WDTTerritory> const & territory, WideWstring const & prefix) const override;
};

// A territory of the tour map (RTTI WorldDominationTour::Territory, vtable
// 0x7F7334, slot 0 the deleting destructor 0x770020; 0x30 bytes, made by
// Make 0x76F910 from the map's INI, wave 23w).
class Territory : public RefCounted
{
public:
	Territory() = default;

	// (?) The territory `index` of the map's INI section `section` (wave
	// 23w): Index; unknown_20 the overlay shape `overlayPrefix` + the index
	// in two digits + ".shp"; unknown_0C the string table's text of
	// `nameKeyPrefix` + the index in two digits (StringTable::LoadString,
	// WDTTerr.cpp line 0x27); Target and Origin the points of the keys
	// "Target_" and "Origin_" + Drawing::RenderWidth (default the zeros
	// set first); then, above 800 pixels wide, a point still (0, 0) read
	// again from "Target_800" / "Origin_800" (default (0, 0)). The
	// overlays and Label start null. Named by behavior.
	Territory(int index, INIClass & ini, Wstring & section, Wstring & overlayPrefix, Wstring & nameKeyPrefix);

	// The vtable store, the strings freed (+0x20, then +0x0C) and
	// RefCounted's destructor (0x770020, deleting). The overlays belong to
	// the screen's engine and are not freed.
	~Territory() override;

	// (?) A new territory (0x30 bytes, operator new; nothing when it fails)
	// in `result` (RefCountPtr's constructor, the vtable 0x7F71C4 stored
	// and Assign; a __fastcall: `result` ECX,
	// `index` EDX, the rest on the stack). Answers `result`. Named by
	// behavior.
	static rc_ptr<Territory> * Make(rc_ptr<Territory> * result, int index, INIClass & ini, Wstring & section,
		Wstring & overlayPrefix, Wstring & nameKeyPrefix);

	// (?) The territory's overlay on the screen (0x76FB90): when the file
	// unknown_20 is available (CCFileClass::Exists), an MSOverlayAnim of it
	// (0x4C bytes) at Origin + `origin`, palette `palette`, no delay, in
	// `engine`'s animations, kept, frame -1, made hidden (slot 1
	// SetVisible(false)) and added to `engine`. Named by behavior.
	void Load_Overlay(MSEngine * engine, ConvertClass * palette, Point2D const * origin);

	// (?) The same at frame 0 into Highlight (0x76FC50). Named by behavior.
	void Load_Highlight(MSEngine * engine, ConvertClass * palette, Point2D const * origin);

	// (?) The territory's overlay shown for owner `owner` (0x76FD40; the
	// third argument is not read): nothing without an overlay; owner 1, 2
	// and 3 restart it at frame 3, 2 and 1 (MSOverlayAnim::Restart(int)),
	// show it (slot 1) and restart its fade (Restart()); any other owner
	// hides it. Then `engine`'s animations drawn to the background
	// (DrawToBackground_All), all redrawn (Redraw_All) and one frame run
	// (Run(1)). The executable passes DrawToBackground_All the union of the
	// overlay's rectangles before and after (slot 6; quirk of its union: a
	// width or height growing to the old far edge gets one more), which the
	// converted bodies do not read. Named by behavior.
	void Show_Owner(int owner, MSEngine * engine, int unused);

	// (?) The highlight shown or hidden (0x76FEB0): nothing without one;
	// else its slot 1 with `visible`, `engine`'s animations drawn to the
	// background (DrawToBackground_All; the executable passes the
	// highlight's rectangle, slot 6, which is not read), all redrawn
	// (Redraw_All), and the engine run until the highlight is done
	// (Wait_For, 300000). Named by behavior.
	void Show_Highlight(bool visible, MSEngine * engine);

	// (?) Label set (0x76FF20). Named by behavior.
	void Set_Label(MSShapeAnim * label);

	// (?) Label answered and cleared (0x76FF30). Named by behavior.
	MSShapeAnim * Take_Label();

	// (?) The territory of `territories` whose Index is `index` (0x76FF40;
	// a __fastcall: `result` ECX, `territories` EDX, `index` on the stack),
	// walked with a TerritoryCursor (vtable 0x7F72D8: IsValid 0x76F0E0,
	// Next): Assigned to `result` (RefCountPtr's constructor, the vtable
	// 0x7F71C4 stored), nothing when none has it. An empty item is read
	// through null, as the executable does (FIX WDTFindEmptyTerritory
	// skips it). Answers `result`. Named by behavior.
	static rc_ptr<Territory> * Find(rc_ptr<Territory> * result, DynamicVectorClass<rc_ptr<Territory>> & territories,
		int index);

	int Index = 0;                       // +0x08
	// (?) The territory's name (the string table's text). Wave 22w.
	WideWstring unknown_0C;              // +0x0C
	Point2D Target{0, 0};                // +0x10
	Point2D Origin{0, 0};                // +0x18
	// (?) The overlay shape's file name. Wave 22w.
	Wstring unknown_20;                  // +0x20
	MSOverlayAnim * Overlay = nullptr;   // +0x24
	MSOverlayAnim * Highlight = nullptr; // +0x28
	// (?) The territory's label: an animation of the selection screen's
	// engine, an MSShapeAnim (the screen makes it, Set_Label, and removes
	// it, Take_Label). unknown_2C, an int, before wave 24w.
	MSShapeAnim * Label = nullptr;       // +0x2C
};

// A conflict of the tour (RTTI WorldDominationTour::Conflict, vtable
// 0x7F6FC4, slot 0 the deleting destructor 0x7667A0). Only the reference
// its destructor drops is declared; nothing here creates one.
class Conflict : public RefCounted
{
public:
	// Not a game function: an empty conflict for tests.
	Conflict() = default;

	// (?) A conflict over `target` (0x765FD0; the campaign's constructor
	// passes a territory of the tour state): RefCounted's part, unknown_08
	// made and Assigned `target`'s pointee, the vtable 0x7F6FC4 stored.
	// Wave 23u; named by behavior.
	explicit Conflict(RefCountPtr const & target);

	// The vtable store, the reference at +0x08 dropped (its own vtable
	// 0x7EBFA4 stored, then RefCountPtr's destructor) and RefCounted's
	// destructor (0x766030; deleting 0x7667A0).
	~Conflict() override;

	// (?) A new conflict over `target` (0x10 bytes, operator new; nothing
	// when it fails) in `result` (RefCountPtr's constructor, the vtable
	// 0x7F6F34 stored, Assign; a __fastcall: `result` ECX, `target` EDX;
	// 0x765F60). Answers `result` (the executable leaves it in EAX). Wave
	// 23u; named by behavior.
	static rc_ptr<Conflict> * Make(rc_ptr<Conflict> * result, RefCountPtr const & target);

	// (?) The text of the tour's options for the conflict's territory
	// (0x7665D0; the executable returns through a hidden result object):
	// GameOptions made first when empty (Init_Game_Options); then with an
	// OptionCursor (vtable 0x7F702C) over them, at most six options, each
	// whose Mask is not yet taken: first those whose Value(unknown_08) is
	// 0, then from the first again those whose Value is not 2; each one's
	// Text(unknown_08, text) becomes the text (the options join themselves
	// with ", ") and its Mask is taken. An empty option is read through null as
	// the executable does (FIX WDTEmptyOption passes it over). Caller: the
	// selection screen (0x76DAD0). Named by behavior.
	WideWstring Options_Text() const;

	// (?) The key of what the conflict refers to (wave 22u): the word at
	// +0x08 of unknown_08's pointee (ConflictTarget::Key), 0 when it
	// refers to nothing. Named by behavior.
	int Key() const;

	// (?) Whether `other` refers to the same object (0x766010: the two
	// unknown_08 pointers compared). No caller. Named by behavior.
	bool operator==(Conflict const & other) const;

	// (?) Whether the conflict refers to anything (0x766050: unknown_08's
	// pointer not null). No caller. Named by behavior.
	bool Has_Target() const;

	// (?) What the conflict refers to: a territory of the tour state (an
	// rc_ptr whose vtable, 0x7EBFA4, has no RTTI name; the campaign's
	// constructor fills it from WDTState::Territories, so ConflictTarget
	// below is a WDTTerritory: MERGE).
	rc_ptr<WDTTerritory> unknown_08; // +0x08
};

// (?) What a conflict refers to (wave 22u): the RefCounted pointee of its
// unknown_08, whose word at +0x08 is the key Campaign::Find_Conflict
// matches. The lobby reads the same object's option switches at +0x3C
// (WDTTerritory::unknown_3C, lobby/lobbyoptions.cpp). Named by behavior.
class ConflictTarget : public RefCounted
{
public:
	int Key = 0; // +0x08
};

} // namespace WorldDominationTour

// The bodies of the vectors of reference pointers (wave 23w,
// wol/wdtvectors.cpp), one set per item type with the executable's
// vtables (VectorClass, DynamicVectorClass): rc_ptr<Territory> 0x7F7184,
// 0x7F7164; rc_ptr<Conflict> 0x7F6F7C, 0x7F6F4C; rc_ptr<GameOption>
// 0x7F6FF4, 0x7F6FD4; rc_ptr<WDTTerritory> 0x7F7230, 0x7F7260. The items
// are reference pointers (8 bytes: a vtable and the pointer), made with
// operator new[] (a count word first, each item RefCountPtr's constructor
// and the vtable store) and freed with delete[] (the items' destructors
// release their pointees); copies are Assign of the old item's pointer;
// items compare by their pointers. GetItemIndex is the generic one
// (wdt.cpp).
class WDTTerritory;
using TerritoryPointer = rc_ptr<WorldDominationTour::Territory>;
using ConflictPointer = rc_ptr<WorldDominationTour::Conflict>;
using OptionPointer = rc_ptr<WorldDominationTour::GameOption>;
using WDTTerritoryPointer = rc_ptr<WDTTerritory>;
template<> VectorClass<TerritoryPointer>::VectorClass(int capacity, TerritoryPointer * items);
template<> VectorClass<TerritoryPointer>::~VectorClass();
template<> bool VectorClass<TerritoryPointer>::operator==(VectorClass const & other) const;
template<> bool VectorClass<TerritoryPointer>::SetCapacity(int capacity, TerritoryPointer * items);
template<> void VectorClass<TerritoryPointer>::Clear();
template<> int VectorClass<TerritoryPointer>::FindItemIndex(TerritoryPointer const & item) const;
template<> TerritoryPointer VectorClass<TerritoryPointer>::GetItem(int index) const;
template<> bool DynamicVectorClass<TerritoryPointer>::SetCapacity(int capacity, TerritoryPointer * items);
template<> void DynamicVectorClass<TerritoryPointer>::Clear();
template<> int DynamicVectorClass<TerritoryPointer>::FindItemIndex(TerritoryPointer const & item) const;
template<> VectorClass<ConflictPointer>::VectorClass(int capacity, ConflictPointer * items);
template<> VectorClass<ConflictPointer>::~VectorClass();
template<> bool VectorClass<ConflictPointer>::operator==(VectorClass const & other) const;
template<> bool VectorClass<ConflictPointer>::SetCapacity(int capacity, ConflictPointer * items);
template<> void VectorClass<ConflictPointer>::Clear();
template<> int VectorClass<ConflictPointer>::FindItemIndex(ConflictPointer const & item) const;
template<> ConflictPointer VectorClass<ConflictPointer>::GetItem(int index) const;
template<> bool DynamicVectorClass<ConflictPointer>::SetCapacity(int capacity, ConflictPointer * items);
template<> void DynamicVectorClass<ConflictPointer>::Clear();
template<> int DynamicVectorClass<ConflictPointer>::FindItemIndex(ConflictPointer const & item) const;
template<> VectorClass<OptionPointer>::VectorClass(int capacity, OptionPointer * items);
template<> VectorClass<OptionPointer>::~VectorClass();
template<> bool VectorClass<OptionPointer>::operator==(VectorClass const & other) const;
template<> bool VectorClass<OptionPointer>::SetCapacity(int capacity, OptionPointer * items);
template<> void VectorClass<OptionPointer>::Clear();
template<> int VectorClass<OptionPointer>::FindItemIndex(OptionPointer const & item) const;
template<> OptionPointer VectorClass<OptionPointer>::GetItem(int index) const;
template<> bool DynamicVectorClass<OptionPointer>::SetCapacity(int capacity, OptionPointer * items);
template<> void DynamicVectorClass<OptionPointer>::Clear();
template<> int DynamicVectorClass<OptionPointer>::FindItemIndex(OptionPointer const & item) const;
template<> bool DynamicVectorClass<OptionPointer>::AddItem(OptionPointer const & item);
template<> VectorClass<WDTTerritoryPointer>::VectorClass(int capacity, WDTTerritoryPointer * items);
template<> VectorClass<WDTTerritoryPointer>::~VectorClass();
template<> bool VectorClass<WDTTerritoryPointer>::operator==(VectorClass const & other) const;
template<> bool VectorClass<WDTTerritoryPointer>::SetCapacity(int capacity, WDTTerritoryPointer * items);
template<> void VectorClass<WDTTerritoryPointer>::Clear();
template<> int VectorClass<WDTTerritoryPointer>::FindItemIndex(WDTTerritoryPointer const & item) const;
template<> WDTTerritoryPointer VectorClass<WDTTerritoryPointer>::GetItem(int index) const;
template<> bool DynamicVectorClass<WDTTerritoryPointer>::SetCapacity(int capacity, WDTTerritoryPointer * items);
template<> void DynamicVectorClass<WDTTerritoryPointer>::Clear();
template<> int DynamicVectorClass<WDTTerritoryPointer>::FindItemIndex(WDTTerritoryPointer const & item) const;
// The copy (0x76B7B0, wave 24w; nothing converted calls it): Clear (slot
// 3), the other's Capacity, a new block of items (none for 0: Items null,
// not owned) each Assigned the other's item's pointer. Quirk kept, as
// VectorClass's: with no memory Capacity keeps the other's value over a
// null, unowned Items.
template<> VectorClass<WDTTerritoryPointer> & VectorClass<WDTTerritoryPointer>::operator=(VectorClass const & other);

namespace WorldDominationTour
{

// (?) The tour's game options (0xB72760, DynamicVectorClass<rc_ptr<
// GameOption>> with vtable 0x7F6FD4; the static initializer 0x766070 and
// its atexit destructor 0x7660B0). Wave 23u; named by behavior.
extern DynamicVectorClass<rc_ptr<GameOption>> GameOptions;

// (?) The tour's game options made (0x7660F0): GameOptions' Count 0 and
// its VectorClass Clear (0x766D30), then six options added: the tech level
// (ValueGameOption, mask 0x10000, the territory's TechLevel,
// "WDT:TechLevel", 0), bases (Flag, 0x10, "WDT:NoBases" 0 /
// "WDT:Bases" 1), the short game (Flag, 0x400, "WDT:NotShortGame" 1 /
// "WDT:ShortGame" 0), the unit count (Value, 0x8000, UnitCount,
// "WDT:UnitCount", 0), the redeployable MCV (Flag, 0x20,
// "WDT:NoRedeployMCV" 1 / "WDT:RedeployableMCV" 0) and crates (Flag,
// 0x100, "WDT:NoCrates" 1 / "WDT:Crates" 1), each added in line as
// AddItem does but the last (AddItem 0x766EE0); then the map size
// (MapSizeGameOption, 0xC000000) added with AddItem. Named by behavior.
void Init_Game_Options();

// (?) GameOptions emptied (0x766590): Count 0, then its VectorClass Clear
// in line (the items' block freed with delete[] when owned; Items null,
// IsAllocated and Capacity 0). No caller. Named by behavior.
void Clear_Game_Options();

// (?) `index` when it is at most 0x1D (unsigned), else 0xFF (0x769540, a
// __fastcall with `index` in ECX; the tour map has 30 territories). No
// caller. Named by behavior.
unsigned Territory_Or_None(unsigned index);

// (?) The territories' targets measured from a click map (0x769550, a
// __fastcall: `prefix` in ECX, `picture` in EDX; a tool of the map's
// makers, no caller). "WDTMapMD.ini" is read into an INIClass (CDFileClass,
// closed after), the PCX `picture` read (Read_PCX_File of a CDFileClass:
// from disk, not the archives) and its pixels walked row by row: a pixel
// of 0 to 0x1D (Territory_Or_None) is a territory's. Two vectors of 30
// (grown to the territory's index plus one when it is past them, the
// rectangles' new ones zeroed) gather each territory's Centroid (the
// pixels' sums and count) and its bounding rectangle (zeroed at first;
// a pixel outside it starts {x, y, 1, 1} when it is empty, else widens
// it, quirk kept: past the right or bottom edge to x - X + 2 or
// y - Y + 2, one more than the pixel needs). Then for each rectangle's
// index i, prefix + i as two digits gets "Target_" + Drawing::RenderWidth
// = the centroid's mean point (Write2Integers, "x,y"; (0, 0) for none),
// and the INI is saved to "WDTMapMD.ini" and "..\code\wdtmapMD.ini" (the
// same CDFileClass reopened for writing). The picture's surface is never
// deleted (quirk kept, see FIX WDTMapTargetsPictureLeak); an unreadable
// picture is used through null (see FIX WDTMapTargetsNoPicture). The
// territories read these targets back (Territory's constructor). Named by
// behavior.
void Write_Map_Targets(Wstring const & prefix, Wstring const & picture);

} // namespace WorldDominationTour

namespace WorldDominationTour
{

// (?) A palette of the map's animations by file name (the executable's
// WorldDominationTour::Map::AnimationPalette, 8 bytes, operator new; made
// by Find_Palette, freed with its palette by the map's destructor). MERGE:
// runtime/uppervectors.h declares the class nested in Map, whose body is
// not there (NEEDS: this body there); until then this stand-in, with its
// own vector type in the map. Named by behavior.
struct MapAnimationPalette
{
	MapAnimationPalette() = default;
	// (?) The palette `palette` of the file `name` (0x7692B0: Name a copy
	// of `name`, 0x7B4690; Palette). No caller. Named by behavior.
	MapAnimationPalette(Wstring const & name, ConvertClass * palette);
	// (?) The palette deleted (slot 0 with 1, when not null), then Name
	// freed (0x7692D0; the map's destructor has it in line). Wave 23u.
	~MapAnimationPalette();
	MapAnimationPalette(MapAnimationPalette const &) = delete;
	MapAnimationPalette & operator=(MapAnimationPalette const &) = delete;

	Wstring Name;                     // +0x00
	ConvertClass * Palette = nullptr; // +0x04
};

// The tour map screen's layout and art (RTTI WorldDominationTour::Map,
// vtable 0x7F7134, 0xD4 bytes: slot 0 the deleting destructor 0x769C00
// around 0x7680C0, slots 1 and 2 RefCounted's; made by 0x767FB0 into an
// rc_ptr, vtable 0x7F712C). The selection screen's +0x45C points to it
// (wave 22u named it by the two boxes Set_Name and Set_Hint use). MERGE:
// runtime/uppervectors.h declares WorldDominationTour::Map without a body
// (NEEDS: these fields and functions there, or Map's declaration moved
// here); until then this stand-in carries them and their markers name Map.
// Wave 23w.
struct SelectionLayout : public RefCounted
{
	// Not a game function: an empty map for tests, everything zeroed.
	SelectionLayout()
		: HelpBarPosition{0, 0}, BackButtonRect{0, 0, 0, 0}, NameBox{0, 0, 0, 0}, HintBox{0, 0, 0, 0},
		  TitleBox{0, 0, 0, 0}, BackTextBox{0, 0, 0, 0}
	{
	}

	// The constructor (0x768000): unknown_08, unknown_0C and Side from the
	// arguments, the pointers and words zeroed, OverlayPrefix "", the
	// territories (no capacity, CapacityIncrement 10) and the palettes
	// (IsInitialized set, CapacityIncrement 10). The help bar's position,
	// the back button's rectangle and the four boxes are left as the heap
	// left them (Load reads the boxes with themselves as the defaults; see
	// FIX WDTMapLayoutUnset).
	SelectionLayout(int key, int unknown, int side);

	// (?) A new map (0xD4 bytes, operator new; nothing when it fails) of
	// `key`, `unknown` and `side` in `result` (RefCountPtr's constructor,
	// the vtable 0x7F712C stored, Assign; a __fastcall: `result` ECX, `key`
	// EDX; 0x767FB0). Answers `result`. Wave 23u; named by behavior.
	static rc_ptr<Map> * Make(rc_ptr<Map> * result, int key, int unknown, int side);

	// (?) The territory at screen point `point` (0x769330): -1 unless the
	// point less Origin lies inside ClickMap (0 to its width and height,
	// slots 31 and 32, less one), else ClickMap's pixel there (slot 10).
	// No click map: the executable reads through null (see FIX
	// WDTClickMapNull). Wave 23u; named by behavior.
	int Territory_At(Point2D const * point) const;

	// (?) The destructor (0x7680C0): ClickMap, OverlayPalette, every
	// palette entry (its palette, its name, the entry) and
	// BackButtonPalette deleted (each when not null; the entries between
	// the overlay palette and the back button's palette), DSurface::
	// Alternate and DSurface::Hidden filled with 0 (slot 6) and Hidden
	// copied whole onto DSurface::Primary (slot 1, (Hidden, false, true)),
	// then the vectors, OverlayPrefix and RefCounted. The animations belong
	// to the screen's engine. The surfaces are used without a test (always
	// there on the tour screens; see FIX WDTMapSurfacesNull).
	~SelectionLayout() override;

	// (?) The map's art and layout read from `ini` (0x7681E0; the
	// selection screen's constructor 0x76C290 calls it; `unused`, the
	// campaign's word there, is not read). The map's section is the [MAPS]
	// value of unknown_08 (as a number), the side's section its value of
	// WDT_Side_Code(Side), the art section its value of "Art_" +
	// Drawing::RenderWidth (above 800 pixels wide, when that is missing,
	// "Art_800"). From the art section: Size (640x400), SideBarSize and
	// HelpBarSize (0x0) centre the map on DSurface::Hidden (Origin, halves
	// rounded toward zero); HelpBarPosition under the map; TextRect,
	// TooltipRect, TitleRect and BackTextRect (the boxes, defaults
	// themselves) moved by Origin; an Opening movie (MSBinkAnim on
	// DSurface::Alternate over the map) when named; the Background picture
	// (hidden when there is a movie); ClickMap read as a PCX surface;
	// a SideBar picture right of the map, centred down the screen, when
	// named (not kept); the HelpBar picture when named; the back button's
	// rectangle and origin (moved by Origin), palette ("sdbtnanm.pal", the
	// old one deleted), frames and BackButton animation when named;
	// BackButtonHighlighted read and not used; OverlayPrefix;
	// OverlayPalette. The name key prefix is the side section's
	// NameKeyPrefix (default "WDT:" + the map's section name); the
	// DefaultPalette when named, the Logo and Animation0 to Animation9
	// animations (Load_Animation), added to `engine` when made; then
	// Territory00 to Territory99 of the side section, each found one made
	// (Territory::Make) and added to Territories (in line: grown by
	// CapacityIncrement through SetCapacity when full, as AddItem does);
	// last every territory's overlay, then every territory's highlight
	// (Territory::Load_Overlay, Load_Highlight) with OverlayPalette at
	// Origin. Every animation is added to `engine` (MSEngine::Add; the
	// opening and side bar ones even when not made). Named by behavior.
	void Load(INIClass & ini, MSEngine * engine, int unused);

	// (?) One animation of the art section `section` (0x768F50): the value
	// of `key` (none: nothing) split at commas into a shape file, x, y,
	// delay and palette name; with a y (not empty) an MSShapeAnim (0x40
	// bytes) of the shape at (x, y) + Origin, the delay (5 when empty),
	// the named palette (Find_Palette) or else `palette`, looping, flags 0,
	// made when the shape file is available (CCFileClass::Exists) and a
	// palette was found. Nothing otherwise. Named by behavior.
	MSShapeAnim * Load_Animation(INIClass & ini, Wstring & section, Wstring & key, ConvertClass * palette);

	// (?) The palette of file `name` (0x7691E0): the one in Palettes of
	// that name (Wstring ==), else MSFont::Load_Palette of the name (none:
	// nothing, no entry) put in a new entry added to Palettes (in line, as
	// AddItem: an entry the vector cannot take is not freed). Named by
	// behavior.
	ConvertClass * Find_Palette(Wstring const & name);

	// (?) The back button pressed or released (0x7693A0): when Pressed
	// changes, the button's animation restarted at DepressedFrame when
	// pressed while Hover, else NormalFrame, `engine`'s animations drawn to
	// the background (MSEngine::DrawToBackground_All) and all redrawn
	// (Redraw_All). Named by behavior.
	void Set_Pressed(MSEngine * engine, bool pressed);

	// (?) The same for the mouse over the button (0x7693F0, Hover; the
	// depressed frame when Pressed and over it). Named by behavior.
	void Set_Hover(MSEngine * engine, bool hover);

	// (?) Whether `point` is inside BackButtonRect (left and top inside,
	// right and bottom outside; 0x769440). Named by behavior.
	bool Is_Over_Back_Button(Point2D const * point) const;

	// (?) The opening shown (0x7692F0): with an Opening movie, the
	// announcer's Startup voices (`voices`->Say(0, true, 0)) and `engine`
	// run until the movie is done (Wait_For, 300000); then the Background
	// shown (slot 1) when there is one. Named by behavior.
	void Play_Opening(MSEngine * engine, Voices * voices);

	// (?) The territory of Index `index` (0x76F000): Territory::Find over
	// Territories into `result`; answers `result`. Named by behavior.
	rc_ptr<Territory> * Find_Territory(rc_ptr<Territory> * result, int index);

	// (?) The map's key in [MAPS]. Named by behavior.
	int unknown_08 = 0;                         // +0x08
	int unknown_0C = 0;                         // +0x0C  the constructor's second argument
	// (?) The side the map is shown for (WOL::WDT_Side_Code).
	int Side = 0;                               // +0x10
	ConvertClass * OverlayPalette = nullptr;    // +0x14
	MSBinkAnim * Opening = nullptr;             // +0x18
	MSPCXAnim * Background = nullptr;           // +0x1C
	MSPCXAnim * HelpBar = nullptr;              // +0x20
	// (?) The map's click map (a PCX surface: which territory each pixel
	// belongs to).
	Surface * ClickMap = nullptr;               // +0x24
	Wstring OverlayPrefix{""};                  // +0x28
	DynamicVectorClass<TerritoryPointer> Territories; // +0x2C  vtable 0x7F7164; Count +0x3C
	Point2D Origin{0, 0};                       // +0x44
	Point2D HelpBarPosition;                    // +0x4C  left as the heap left it (see FIX WDTMapLayoutUnset)
	RectangleStruct BackButtonRect;             // +0x54  the same
	MSOverlayAnim * BackButton = nullptr;       // +0x64
	bool Hover = false;                         // +0x68
	int NormalFrame = 0;                        // +0x6C
	int DepressedFrame = 0;                     // +0x70
	bool Pressed = false;                       // +0x74
	ConvertClass * BackButtonPalette = nullptr; // +0x78
	RectangleStruct NameBox;                    // +0x7C  TextRect (the four boxes: see FIX WDTMapLayoutUnset)
	RectangleStruct HintBox;                    // +0x8C  TooltipRect
	RectangleStruct TitleBox;                   // +0x9C  TitleRect
	RectangleStruct BackTextBox;                // +0xAC  BackTextRect
	DynamicVectorClass<MapAnimationPalette *> Palettes; // +0xBC  vtable 0x7F7144; Count +0xCC
};

// The tour's selection screen (RTTI WorldDominationTour::Selection,
// vtable 0x7F72B4: slot 0 the deleting destructor 0x76EFE0, slots 1 and 2
// MSEngine's stubs; 0x4B0 bytes, on its callers' stacks), an MSEngine: the
// tour map of a campaign, its territories' owners, the announcer and the
// player's pick of a territory. Wave 22u declared the two text setters;
// the rest wave 24w (wol/wdtselection.cpp). Member names by behavior where
// marked (?).
class Selection : public MSEngine
{
public:
	// Not a game function: an empty screen for tests (no campaign, an empty
	// map pointer, the announcer of side 0, no font, no state). The
	// destructor reads the map, the mouse, DSurface::Alternate and Hidden
	// and BitFont::Instance, so a test sets them first.
	Selection();

	// (?) The screen of entry `entry` of `campaign` (0x76C290, `ret 8`):
	// MSEngine's part; CampaignRef Assigned the campaign; Chosen empty; the
	// announcer of the campaign's side (unknown_44); Skip clear, LastMouse
	// (-1, -1); Turn the properties' Current_Turn; HoverState -1; the map
	// (SelectionLayout::Make of the properties' Is_Europe, `entry` and the
	// side); Hovered -1; Shown empty; no target art, TargetDividingFrame
	// 0x20; no texts; Font a new MSFont(false) (0x20 bytes); ShownState a
	// State() (State::Make); Theme null; Sounds empty (VectorClass<
	// MSSfxEntry *>(0, 0), then CapacityIncrement 10, Count 0). Then
	// BitFont::Instance's colour set to OwnerDraw::PrimaryTextColor packed
	// with the display's shifts (its red, green and blue bytes each shifted
	// right, then left, by Drawing's shifts; the old colour, its low 16
	// bits, kept in OldColor); the announcer's animation added
	// (Voices::Make_Anim); WDTMAPMD.INI read (CCFileClass, INIClass::Load
	// without comments); Load_Voices of [VoiceOvers], Load_Sounds of
	// [SOUNDS]; the [LAYOUTS] value (default "") of the key
	// Wstring::FromInteger of the properties' Is_Available answer (always
	// 1, so the key "1") read into Load_Layout. Then the map loaded
	// (SelectionLayout::Load with this engine and the campaign's
	// Is_Out_Of_Date(entry)); the title (GUI:PlayWDT, line 0x9D) and back
	// texts (TXT_BACK, line 0xA4) shown, each an MSBitPrintAnim (0x34
	// bytes) in TitleBox or BackTextBox, centred, kept and added; last Show.
	// The four thresholds the executable leaves as the stack held them.
	// Modelling: they start 0 (the stack's words cannot be reproduced).
	Selection(rc_ptr<Campaign> const & campaign, int entry);

	// (?) The destructor (0x76C6E0; deleting 0x76EFE0): the mouse hidden
	// (slot 3), ThemeClass::Instance.Queue(-3), DSurface::Alternate and
	// Hidden filled with 0 (slot 6), the mouse shown (slot 4) while its
	// count (slot 10) is below 0; Shown emptied; then twice over the map's
	// territories each label taken (Territory::Take_Label) and, when there
	// is one, taken out of the engine (MSEngine::Remove deletes it; quirk
	// kept: the second walk finds none); every sound destroyed and freed;
	// TargetPalette (slot 0), ZoomingTarget, Target and Font deleted (each
	// when not null); BitFont::Instance's colour put back (OldColor); then
	// the members (Sounds, Theme, ShownState, Shown, the map, the
	// announcer, Chosen, CampaignRef) and MSEngine's part.
	~Selection() override;

	Selection(Selection const &) = delete;
	Selection & operator=(Selection const &) = delete;

	// (?) The announcer's voices (Voices::Load) and the thresholds read from
	// `section` of `ini` (0x76C970): WinningThreshold, MegaWinningThreshold,
	// LosingThreshold and MegaLosingThreshold (INIClass::ReadInteger, each
	// field its own default). Named by behavior.
	void Load_Voices(INIClass & ini, Wstring & section);

	// (?) The screen's sounds (0x76CA60): each key of `section` (by index,
	// INIClass::GetKeyName; a null key skipped) whose value (default null)
	// is not empty: the key "Theme" sets Theme to the value and ends the
	// walk (quirk kept: later keys are not read); any other a new
	// MSSfxEntry of the key and value (0x10 bytes), freed when its name is
	// null, else added to Sounds (in line, as AddItem: grown by
	// CapacityIncrement through SetCapacity, slot 2, when full; not added
	// when the vector cannot take it). Named by behavior.
	void Load_Sounds(INIClass & ini, Wstring & section);

	// (?) The target art of the layout section `section` (0x76CBF0), each
	// key WOL::WDT_Side_Code of the campaign's side + the name (default
	// null): ZoomingTarget a new MSAnimEntry of "ZoomingTarget" when it has
	// a value; TargetPalette MSFont::Load_Palette of "TargetPalette"'s
	// value; Target a new MSAnimEntry of "Target"'s value; then
	// TargetDividingFrame (default 0x20). The old ones are not freed. Named
	// by behavior.
	void Load_Layout(INIClass & ini, Wstring & section);

	// (?) The player's pick (0x76CDA0, the result through a hidden object,
	// `ret 4`): the campaign's long description as the name and
	// WDT:TerritorySelectToolTip (line 0x4CE) as the hint;
	// InputManagerClass::Instance->DoSomething; then each round
	// WOL::Pump, Pause_While_Unfocused and the mouse's point (slot 12 Y,
	// then slot 11 X). A key (Check, then Get, its low 16 bits): 1 is a
	// click (Click); 0x801 releases the back button (Set_Pressed false)
	// and, over it, plays "Canceled" (Play_Sound's body in line) and ends
	// the pick. Without a key and with the mouse moved (LastMouse
	// updated): the place is 2 over the back button, else 1; leaving the
	// map (from 1) plays "MapLeave", Hovered -1 and no territory shown
	// (Show_Territory of an empty pointer, 0x76A7C0); leaving the button
	// (from 2) while it is hovered unhovers it (Set_Hover false) and puts
	// the hint back (line 0x394); on the map, entering it plays
	// "MapEnter" and a territory under the mouse other than Hovered is
	// shown (Hovered set, Show_Territory of Find_Territory); entering the
	// button runs Hover_Back; HoverState is the place. Then one frame
	// (Run(1)). It ends when the pick is ended or a territory was chosen:
	// a copy of Shown when chosen, else an empty pointer. Named by
	// behavior.
	rc_ptr<Territory> Select();

	// (?) A click at `point` (0x76D180, `ret 8`): over the back button it
	// is pressed (Set_Pressed true) and, unless hovered, hovered
	// (Set_Hover true), "MouseCancel" played (Play_Sound) and the hint
	// WOL:WDTTerritoryBack (line 0x37E) shown. On the map the button is
	// released (Set_Pressed false), the territory under `point`, when not
	// Hovered, shown (Hovered set, Show_Territory of Find_Territory), then
	// Show_Territory of a copy of Find_Territory(Hovered) answers
	// `*chosen`; chosen, "ConflictSelected" is played (in line, Play_Sound's
	// body). Named by behavior.
	void Click(Point2D const * point, bool * chosen);

	// (?) The map shown at state `state` (0x76D4D0, `ret 0xC`): every
	// territory's label taken and, when there is one, out of the engine;
	// then for each territory whose owner (State::Owner of its Index)
	// differs between ShownState and `state`: Poll_Skip in line and the
	// territory shown for its new owner (Territory::Show_Owner, its unread
	// third argument !Skip || `unused`). With `targets`, a territory held
	// by owner 1 in `state` gets, at the map's Origin + its Target: when
	// ZoomingTarget names a file that is there (CCFileClass::Exists), an
	// MSFadeAnim of it (0x48 bytes; TargetPalette, delay 3, flags 0x200,
	// over the engine's animations) kept for the zooms; when Target's file
	// is there, an MSShapeAnim of it (0x40 bytes; TargetPalette, delay 5,
	// looping, flags 0x200) at frames 0 to TargetDividingFrame - 1, made
	// the territory's label (Set_Label) and kept for the labels (each list
	// a DynamicVectorClass<MSAnim *>, 0x76F1C0, grown in line as AddItem).
	// Then while labels remain: Poll_Skip in line; while zooms remain, the
	// next one deleted when skipping, else "TargetZoom" played (in line),
	// the zoom added and waited for (Wait_For, 300000); the next label
	// added. Last ShownState Assigned `state`'s pointee. Named by behavior.
	void Show_State(rc_ptr<State> const & state, bool targets, bool unused);

	// (?) Territory `territory` shown (0x76DAD0, `ret 4`); answers whether a
	// conflict was chosen before (Chosen not empty) when nothing changes or
	// no territory is shown, else whether the territory has a conflict now.
	// The same territory as Shown: nothing. Otherwise the old one, if any,
	// loses Chosen (emptied when set), its highlight (Show_Highlight
	// false) and its label's lit frames (frames 0 to TargetDividingFrame -
	// 1, at 0). Shown Assigned the territory. None: the long description
	// as the name, the hint WDT:TerritorySelectToolTip (line 0x4CE), the
	// announcer's TerritorySelect voices (Say(1, false, 30)). One: the
	// announcer's Territory voice for its owner in ShownState (Say(3,
	// outcome, false, false, 30), the outcome 2 for owner 0 or 1, else
	// whether the owner is not the campaign's side); the hint by owner (1
	// WDT:TerritorySelDispToolTip line 0x2B5, 2 WDT:AlliedHeldTooltip 0x2AD,
	// 3 WDT:SovietHeldTooltip 0x2B1, else WDT:TerritorySelectToolTip
	// 0x2B9); its highlight shown; at the screen's Turn, the first conflict
	// of the campaign whose Key is the territory's Index (walked in line
	// with a ConflictCursor) becomes Chosen, its options text
	// (Conflict::Options_Text) is kept and the label set to its lit frames
	// (from TargetDividingFrame on, the last frame -1). Then the name
	// WDT:TerritoryPrefix + the territory's name + WDT:TerritorySuffix
	// (both line 0x2D7), the options text after it when not empty. Named by
	// behavior.
	bool Show_Territory(rc_ptr<Territory> const & territory);

	// (?) The mouse over the back button (0x76E180): unless hovered, it is
	// hovered (Set_Hover true), "MouseCancel" played (in line, Play_Sound's
	// body) and the hint WOL:WDTTerritoryBack (line 0x37E) shown. Named by
	// behavior.
	void Hover_Back();

	// (?) The turns since entry `entry` was last read played (0x76E2F0,
	// `ret 4`): no name; from Last_Day(entry), at most 8 turns back, to
	// the properties' Current_Turn: a day not before it replays the turns
	// (Replay), else the announcer's Status voice of the turn's outcome
	// (Say(2, Outcome, its emphasis, true, 0)); no name; Poll_Skip in line;
	// the map shown at the turn (Show_State with targets, `unused`
	// whether nothing was replayed); the entry marked read
	// (Campaign::Mark_Read). Named by behavior.
	void Show_Turn(int entry);

	// (?) The outcome of turn `turn` for the campaign's side (0x76E430,
	// `ret 8`): with a state of the turn (History::Get_State), the
	// territories the side holds (State::Count) at most LosingThreshold is
	// 1 (lost; `*mega` at most MegaLosingThreshold), at least
	// WinningThreshold 0 (won; `*mega` at least MegaWinningThreshold);
	// otherwise 2 with `*mega` false. Named by behavior.
	int Outcome(unsigned turn, bool * mega);

	// (?) Turns `from` to `to` shown one by one (0x76E4F0, `ret 8`): each
	// turn, after Poll_Skip in line (skipping ends the walk), the name
	// WDT:ReviewingHistory (line 0x3E3) + "\n" + WDT:ReviewingHistoryDay
	// (line 0x3EB) + " " + the turn + 1 in two digits (its second argument
	// 0 the first time, else the first part's length); the map shown at
	// the turn (Show_State without targets, `unused` whether it is the
	// first); the name waited for (Wait_For, 300000); up to five frames of
	// 5 (Run(5)), each after Poll_Skip in line, while not skipping.
	// Answers whether no turn was shown (true when `from` is past `to` or
	// skipping started before the first). Named by behavior.
	bool Play_Turns(int from, int to);

	// (?) The history since entry `entry` was last read (0x76E750, `ret
	// 4`): the name u"" (0x887734); from Last_Day(entry), at most 8 turns
	// back: with a state of that turn, the announcer's OldCycle voice by
	// the territories the side holds (at least MegaWinningThreshold:
	// outcome 0, emphasis from 30; above MegaLosingThreshold: outcome 2,
	// emphasis; else outcome 1, emphasis at 0 or fewer), counted, no
	// delay; the turns played (Play_Turns to Current_Turn); then frames of
	// 5 (Run(5), Poll_Skip in line) while VoxClass is busy (0x7717F0, a
	// thunk to VoxClass::IsBusy) and not skipping. Named by behavior.
	void Review_History(int entry);

	// (?) The change from turn `from` to `to` announced and played
	// (0x76E8B0, `ret 8`): d the territories the side holds at `to` less
	// at `from`; below -1 outcome 1, emphasis below -3 or at most
	// MegaLosingThreshold held; above 1 outcome 0, emphasis above 3 or at
	// least MegaWinningThreshold held; else outcome 2, emphasis when `to`'s
	// Outcome is 1 with its emphasis. The announcer's History voice of it
	// (Say(1, outcome, emphasis, true, 0)), then Play_Turns(from, to);
	// answers whether a turn was shown. Named by behavior.
	bool Replay(int from, int to);

	// (?) The engine paused while unfocused (Pause_While_Unfocused), then
	// every waiting key read (InputManagerClass Check and Get), Escape
	// (0x1B) setting Skip (0x76E9D0; most callers have it in line). Named
	// by behavior.
	void Poll_Skip();

	// (?) The name text: the old one, if shown, taken out of the engine
	// (MSEngine::Remove deletes it), its box restored on DSurface::Hidden
	// from DSurface::Alternate (Hidden's slot 2) and added to the dirty
	// rectangles, NameText cleared. Then, unless `text` is empty (Length
	// 0), a copy of it shown in NameBox (an MSBitPrintAnim, 0x34 bytes,
	// centred, kept) and added to the engine. The second argument (0 from
	// most callers, Play_Turns passes a length) is not read. Named by
	// behavior.
	void Set_Name(WideWstring const & text, int unused);

	// (?) The same for the hint text (HintText, HintBox read into a copy
	// first, not centred). The callers pass the tooltips of the string
	// table (WDT:TerritorySelectToolTip and the like). Named by behavior.
	void Set_Hint(WideWstring const & text);

	// (?) Sound `name` played (0x76EBE0, `ret 4`): when the name is not
	// null, the first of Sounds whose name differs from it (quirk kept: the
	// walk stops at the first mismatch, not the first match) is played
	// (MenuSound::Play, an empty function). Named by behavior.
	void Play_Sound(Wstring const & name);

	// (?) The history of entry `entry` of `campaign` reviewed (0x76ECD0; a
	// __fastcall, `campaign` ECX, `entry` EDX):
	// InputManagerClass::Instance->DoSomething, a screen of them on the
	// stack, Review_History(entry), the screen destroyed. Named by
	// behavior.
	static void Review(rc_ptr<Campaign> const & campaign, int entry);

	// (?) The player's territory chosen for entry `entry` of `campaign`
	// (0x76ED10; a __fastcall, `campaign` ECX, `entry` EDX): false without a
	// campaign. Else a screen of them on the stack: the long description
	// as the name, the hint WDT:TerritorySelectToolTip (line 0x4CE),
	// Show_Turn(entry), then Select. A territory picked: the session's
	// unknown_08 its Index and, when WOL::Ladder_Rules has a target for
	// it, the session's options from that target (UnitCount +0x0E,
	// TechLevel +0x0F into 0x822CF4, Money the word at +0x10, bits of
	// unknown_38: AlliesAllowed bit 2, Bases bit 4, MCVRedeploy bit 5,
	// Crates bit 8, SWAllowed bit 9, ShortGame bit 10; BridgeDestruction
	// set, HarvesterTruce, FogOfWar, BuildOffAlly and AIPlayers 0,
	// AIDifficulty 1); true then, else false. Named by behavior.
	static bool Choose(rc_ptr<Campaign> const & campaign, int entry);

	// (?) The screen brought up (0x76EEB0, the constructor's last step):
	// Unsorted::UserInputLocked cleared; a Theme (not null) played
	// (ThemeClass::Instance.Play of its FindIndex) and the theme set to
	// repeat (IsScoreRepeat); the mouse hidden, DSurface::Alternate and
	// Hidden filled with 0, Hidden copied whole onto Primary (slot 1,
	// (Hidden, false, true)); InputManagerClass::Instance->DoSomething; the
	// map's opening (SelectionLayout::Play_Opening with the announcer);
	// the mouse shown (slot 4) while its count is below 0. Named by
	// behavior.
	void Show();

	// Not game functions: the pointees of the reference pointers (each
	// `mov eax, [ecx+4]` in the executable).
	// Wave 26 (w26b11): pieces of Select, Click and the destructor the
	// executable also has out of line, none of them called. Named by
	// behavior.

	// (?) The territory under `point` picked (0x76D3A0): Click's path past
	// the back button (the map's Territory_At; when it differs from
	// Hovered, Hovered set and Show_Territory of its territory, Find_
	// Territory), then Show_Territory of Hovered's territory (Territory::
	// Find over the map's territories, copied) answered.
	bool Click_Territory(Point2D const * point);

	// (?) The territory under `point` hovered (0x76D470): when the map's
	// Territory_At differs from Hovered, Hovered set and Show_Territory of
	// its territory (Territory::Find over the map's territories).
	void Hover_Territory(Point2D const * point);

	// (?) Every territory's label taken (Territory::Take_Label) and removed
	// from the engine (MSEngine::Remove), the map's territories walked with
	// a TerritoryCursor: 0x76DED0 and 0x76DF50, two copies of one body (the
	// destructor has it twice in line): one definition, both markers.
	void Remove_Labels();

	// (?) The mouse entered the map (0x76DFD0): Play_Sound("MapEnter")
	// (its body in line).
	void Enter_Map();

	// (?) The mouse left the map (0x76E090): Play_Sound("MapLeave") (in
	// line), Hovered -1, Show_Territory of an empty pointer.
	void Leave_Map();

	// (?) The mouse left the back button (0x76E290): when the map's button
	// is hovered, the hover cleared (Set_Hover false) and the hint
	// WDT:TerritorySelectToolTip (WDTSel.cpp line 0x394).
	void Leave_Back();

	// (?) The campaign's prompt (0x76EC80): the name its properties'
	// LongDescription (Set_Name, 0) and the hint WDT:TerritorySelectToolTip
	// (WDTSel.cpp line 0x4CE): Select's opening.
	void Show_Prompt();

	// (?) The screens cleared (0x76EF80; `this` not read): the mouse
	// hidden, the theme queued -3, DSurface::Alternate and Hidden filled
	// with 0, then the mouse shown until its count is 0 or more: the
	// destructor's opening.
	static void Clear_Screens();

	Campaign * Tour() const;
	SelectionLayout * Layout() const;

	// The campaign shown (vtable 0x7F6F24; pointer +0x4C).
	rc_ptr<Campaign> CampaignRef;              // +0x48
	// (?) The conflict of the territory picked (vtable 0x7F6F34).
	rc_ptr<Conflict> Chosen;                   // +0x50
	// (?) The announcer.
	Voices Announcer;                          // +0x58
	// (?) The territory counts of the outcomes ([VoiceOvers] keys).
	int WinningThreshold = 0;                  // +0x434
	int LosingThreshold = 0;                   // +0x438
	int MegaWinningThreshold = 0;              // +0x43C
	int MegaLosingThreshold = 0;               // +0x440
	// (?) Set by Escape: the shows are skipped.
	bool Skip = false;                         // +0x444
	// (?) The mouse's point at the last round of Select.
	Point2D LastMouse{-1, -1};                 // +0x448
	// (?) The turn the screen was made at (Current_Turn).
	int Turn = 0;                              // +0x450
	// (?) Where the mouse is: 1 the map, 2 the back button, -1 not yet.
	int HoverState = -1;                       // +0x454
	// The map (vtable 0x7F712C; pointer +0x45C, a SelectionLayout).
	rc_ptr<Map> MapPointer;                    // +0x458
	// (?) The territory index under the mouse (-1 none).
	int Hovered = -1;                          // +0x460
	// (?) The territory shown (vtable 0x7F71C4; pointer +0x468).
	rc_ptr<Territory> Shown;                   // +0x464
	ConvertClass * TargetPalette = nullptr;    // +0x46C
	MSAnimEntry * ZoomingTarget = nullptr;     // +0x470
	MSAnimEntry * Target = nullptr;            // +0x474
	int TargetDividingFrame = 0x20;            // +0x478
	MSBitPrintAnim * NameText = nullptr;       // +0x47C
	MSBitPrintAnim * HintText = nullptr;       // +0x480
	MSFont * Font = nullptr;                   // +0x484
	// (?) The state the map shows (vtable 0x7F6F2C; pointer +0x48C).
	rc_ptr<State> ShownState;                  // +0x488
	// (?) The theme [SOUNDS] names.
	Wstring Theme;                             // +0x490
	DynamicVectorClass<MSSfxEntry *> Sounds;   // +0x494  vtable 0x7EEA54; Count +0x4A4
	// (?) BitFont::Instance's colour before the screen.
	int OldColor = 0;                          // +0x4AC
};

} // namespace WorldDominationTour

// A territory as the tour state holds it (RTTI WDTTerritory, vtable
// 0x7F7220: slot 0 the deleting destructor 0x76B6C0, slots 1 and 2
// RefCounted's). Its destructor frees nothing of its own, so no field is
// declared.
class WDTTerritory : public RefCounted
{
public:
	// The constructor (0x76AAF0): RefCounted's part, the vtable 0x7F7220
	// and the defaults below. Modelling: +0x15 to +0x1B (unknown_15
	// and Resources), which the executable leaves as the heap left them,
	// start zeroed. Wave 23u.
	WDTTerritory();

	// The vtable store and RefCounted's destructor (0x76B6C0, deleting).
	~WDTTerritory() override;

	// (?) A new territory (0x40 bytes, operator new; nothing when it fails)
	// in `result` (RefCountPtr's constructor, the vtable 0x7EBFA4 stored,
	// Assign; `result` in ECX; 0x76AAB0). Answers `result`. Wave 23u; named
	// by behavior.
	static rc_ptr<WDTTerritory> * Make(rc_ptr<WDTTerritory> * result);

	// The territory's fields, filled from the packet's MPVC records by
	// WDTState::Read_Territories (0x76B180, wave 24w; the record byte each
	// comes from in brackets); the defaults are the constructor's.
	// (?) The key Campaign::Find_Conflict matches (ConflictTarget::Key):
	// the record's index in the packet.
	int Key = 0;                    // +0x08
	// (?) [0, 1] big-endian.
	short unknown_0C = 0;           // +0x0C
	// (?) The unit count and tech level the tour's options show (the
	// getters 0x7667E0 and 0x7667F0 Init_Game_Options hands them).
	// [2] and [3], each less 0x80.
	unsigned char UnitCount = 10;   // +0x0E
	unsigned char TechLevel = 10;   // +0x0F
	// (?) [4, 5] big-endian.
	short unknown_10 = 10000;       // +0x10
	// (?) The map size MapSizeGameOption reads (its row and column): [8]
	// and [9], each less 0x80; unknown_14 [10] the same.
	unsigned char unknown_12 = 1;   // +0x12
	unsigned char unknown_13 = 1;   // +0x13
	unsigned char unknown_14 = 2;   // +0x14
	// Not written by the constructor or the packet reader.
	// Modelling: zeroed (the executable leaves the heap's bytes).
	unsigned char unknown_15[3] = {}; // +0x15
	// (?) The random map's resources (MapSeedClass::Apply_Ladder_Rules
	// copies it to MapSeedClass::Resources +0x40; named after that): [11]
	// less 0x80 as a word (-0x80 to 0x7F). Declared in wave 24w (read
	// through unknown_15[3..6] before). Modelling: zeroed by the
	// constructor (the executable leaves the heap's word).
	int Resources = 0;              // +0x18
	// (?) The random map's type, [6] less 0x80, its low four bits; its
	// theater (unknown_1D) the next four bits.
	unsigned char unknown_1C = 1;   // +0x1C
	unsigned char unknown_1D = 0;   // +0x1D
	// (?) [7] less 0x80.
	unsigned char unknown_1E = 0;   // +0x1E
	// (?) Eight triples (0, 100, 50) but the fifth's first byte 1. From
	// the record with the top bit cleared: [12..20] into [0..8], [27..29]
	// into [9..11], [21..26] into [12..17], [30..35] into [18..23].
	unsigned char unknown_1F[0x18] = {0, 100, 50, 0, 100, 50, 0, 100, 50, 0, 100, 50, 1, 100, 50, 0, 100, 50,
		0, 100, 50, 0, 100, 50}; // +0x1F
	// (?) The option switches FlagGameOption tests (its mask), all set;
	// [40..43] big-endian.
	int unknown_38 = -1;            // +0x38
	// (?) The lobby's option switches (lobby/lobbyoptions.cpp reads +0x3C
	// of the conflict's target), all set;
	// [36..39] big-endian.
	int unknown_3C = -1;            // +0x3C
};

// (?) Walks a vector by index (RTTI VectorCursor<T, V>, four slots). The
// cursor holds the vector and an index; it answers whether the index is
// inside the vector (a DynamicVectorClass's Count, a VectorClass's
// Capacity) and steps it by one either way.
template<class T, class V>
class VectorCursor
{
public:
	// The MSAnim cursor's constructor is inlined in the executable; the
	// other two are functions of their own (wdt.cpp).
	VectorCursor(V * vector, unsigned index) : Vector(vector), Index(index)
	{
	}
	// (?) A cursor at the start of `vector` (Index 0); a function of its
	// own only for RectCursor (0x769D70, `vector` in EDX), declared here
	// for it alone.
	explicit VectorCursor(V * vector);
	VectorCursor(VectorCursor const &) = default;
	// (?) Vector and Index copied (the vtable kept); RectCursor's is a
	// function of its own (0x769C20, `this` answered).
	VectorCursor & operator=(VectorCursor const & other)
	{
		Vector = other.Vector;
		Index = other.Index;
		return *this;
	}
	// Slot 0, the deleting destructor: the vtable store only.
	virtual ~VectorCursor();
	// Slot 1: Index below the vector's Count (Capacity for a VectorClass),
	// compared unsigned (so a negative Count is a huge one: `cmp; sbb;
	// neg`).
	virtual bool IsValid() const;
	// Slot 2: Index one up (the executable also leaves `this` in EAX; no
	// caller reads it).
	virtual void Next();
	// Slot 3: Index one down (the same).
	virtual void Previous();

	V * Vector;      // +0x04
	unsigned Index;  // +0x08
};

using SfxCursor = VectorCursor<MSSfxEntry *, DynamicVectorClass<MSSfxEntry *>>;
using TerritoryCursor = VectorCursor<rc_ptr<WorldDominationTour::Territory>,
	DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>>>;
using AnimCursor = VectorCursor<MSAnim *, DynamicVectorClass<MSAnim *>>;
using ConflictCursor = VectorCursor<rc_ptr<WorldDominationTour::Conflict>,
	DynamicVectorClass<rc_ptr<WorldDominationTour::Conflict>>>;
using OptionCursor = VectorCursor<rc_ptr<WorldDominationTour::GameOption>,
	DynamicVectorClass<rc_ptr<WorldDominationTour::GameOption>>>;
// RTTI VectorCursor<TRect<int>, VectorClass<TRect<int>>>: TRect<int> is
// RectangleStruct here.
using RectCursor = VectorCursor<RectangleStruct, VectorClass<RectangleStruct>>;
template<> RectCursor::VectorCursor(VectorClass<RectangleStruct> * vector);
template<> RectCursor & RectCursor::operator=(RectCursor const & other);

template<> SfxCursor::VectorCursor(DynamicVectorClass<MSSfxEntry *> * vector, unsigned index);
template<> SfxCursor::~VectorCursor();
template<> bool SfxCursor::IsValid() const;
template<> void SfxCursor::Next();
template<> void SfxCursor::Previous();
template<> TerritoryCursor::VectorCursor(DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>> * vector,
	unsigned index);
template<> TerritoryCursor::~VectorCursor();
template<> bool TerritoryCursor::IsValid() const;
template<> void TerritoryCursor::Next();
template<> void TerritoryCursor::Previous();
template<> AnimCursor::~VectorCursor();
template<> bool AnimCursor::IsValid() const;
template<> void AnimCursor::Next();
template<> void AnimCursor::Previous();
template<> ConflictCursor::~VectorCursor();
template<> bool ConflictCursor::IsValid() const;
template<> void ConflictCursor::Next();
template<> void ConflictCursor::Previous();

namespace WorldDominationTour
{

// The tour's campaign (RTTI WorldDominationTour::Campaign, vtable
// 0x7F6F3C: slot 0 the deleting destructor 0x765600, slots 1 and 2
// RefCounted's). Wave 22u declares its conflicts for the lookups below;
// nothing converted builds one.
class CampaignProperties;

// The tour map at one turn (RTTI WorldDominationTour::State, vtable
// 0x7F7314: slot 0 the deleting destructor 0x76F6C0, slots 1 and 2
// RefCounted's; 0x14 bytes, operator new). Wave 23u.
class State : public RefCounted
{
public:
	// (?) A state of nothing (0x76F560): RefCounted's part, an empty
	// StateRef, no row. Named by behavior.
	State();

	// (?) The state of turn `turn` of `state` (0x76F5A0): StateRef Assigned
	// `state`'s pointee, Row that state's grid row `turn` when there is a
	// state and `turn` is below its row count (unknown_24, unsigned), else
	// null. Named by behavior.
	State(rc_ptr<WDTState> const & state, unsigned turn);

	// The vtable store, StateRef released (its vtable 0x7F70EC stored, then
	// RefCountPtr's destructor) and RefCounted's destructor (0x76F650;
	// deleting 0x76F6C0).
	~State() override;

	// (?) A new State(state, turn) (0x14 bytes, operator new, its
	// constructor in line; nothing when it fails) in `result`
	// (RefCountPtr's constructor, the vtable 0x7F6F2C stored, Assign; a
	// __fastcall: `result` ECX, `state` EDX; 0x76F470). Answers `result`.
	// Named by behavior.
	static rc_ptr<State> * Make(rc_ptr<State> * result, rc_ptr<WDTState> const & state, unsigned turn);

	// (?) The same with a State() (0x76F500, `result` in ECX). Named by
	// behavior.
	static rc_ptr<State> * Make(rc_ptr<State> * result);

	// (?) Who holds territory `territory` at this turn (0x76F600): 0
	// without a state or a row, or for an index not below the state's
	// territory count (unknown_20, unsigned); else the row's value 0, 1 or
	// 2 answered as 1, 2 or 3 (any other value as 0). Named by behavior.
	int Owner(unsigned territory) const;

	// (?) How many territories `owner` (2 or 3, as Owner answers) holds at
	// this turn (0x76F670): the row's values 1 (for 2) or 2 (for 3) counted
	// over the state's territory count; 0 for any other `owner`, or
	// without a state or a row. Named by behavior.
	int Count(int owner) const;

	rc_ptr<WDTState> StateRef;    // +0x08  vtable 0x7F70EC; pointer +0x0C
	// (?) The state's grid row of the turn (WDTState::Grid[turn]); not
	// owned. Named by behavior.
	unsigned char * Row = nullptr; // +0x10
};

// The tour's history (RTTI WorldDominationTour::History, vtable 0x7F70DC:
// slot 0 the deleting destructor 0x767C10, slots 1 and 2 RefCounted's;
// 0x10 bytes, operator new): the tour state whose turns it answers. Wave
// 23u.
class History : public RefCounted
{
public:
	// (?) The history of `state` (0x767B70): RefCounted's part, StateRef
	// Assigned `state`'s pointee. Named by behavior.
	explicit History(rc_ptr<WDTState> const & state);

	// The vtable store, StateRef released (its vtable 0x7F70EC stored, then
	// RefCountPtr's destructor) and RefCounted's destructor (0x767BF0;
	// deleting 0x767C10).
	~History() override;

	// (?) A new History(state) (0x10 bytes, operator new, its constructor
	// in line; nothing when it fails) in `result` (RefCountPtr's
	// constructor, the vtable 0x7F6F74 stored, Assign; a __fastcall:
	// `result` ECX, `state` EDX; 0x767B00). Answers `result`. Named by
	// behavior.
	static rc_ptr<History> * Make(rc_ptr<History> * result, rc_ptr<WDTState> const & state);

	// (?) The state of turn `turn` (0x767BB0): State::Make(result,
	// StateRef, turn); answers `result`. Named by behavior.
	rc_ptr<State> * Get_State(rc_ptr<State> * result, unsigned turn) const;

	// (?) Whether the history has the state of turn `turn` (0x767BD0): a
	// state, and `turn` below its row count (unknown_24, unsigned). No
	// caller. Named by behavior.
	bool Has_State(unsigned turn) const;

	rc_ptr<WDTState> StateRef; // +0x08  vtable 0x7F70EC; pointer +0x0C
};

class Campaign : public RefCounted
{
public:
	// Not a game function: an empty campaign for tests (no properties, no
	// history, no conflicts).
	Campaign() = default;

	// (?) The campaign of `section` (0x764B90; WDTCamp.cpp): Properties
	// Assigned `properties`' pointee, the history of the properties' state
	// (History::Make), Conflicts made with room for 4 (CapacityIncrement
	// 10), unknown_44 0, Section a copy of `section`, LastDay zeroed. With a
	// state: the state of the properties' Current_Turn
	// (History::Get_State), then every territory of the tour state from the
	// last down to the first (WDTState::unknown_20 of them) whose owner
	// there is 1 (State::Owner) becomes a conflict (Conflict::Make over the
	// state's territory of that index, an empty one past its Count) added
	// to Conflicts (in line, as AddItem: grown by CapacityIncrement through
	// SetCapacity when full) when it refers to a territory. Then from
	// "WDTHist.INI" when the file is there: CampaignID from [Section]
	// CampaignID (default -1, a negative value 0); when that is the
	// properties' Campaign_ID, LastDay[0..3] from LastDay + the region code
	// of the index ("LastDayXX", "LastDayNA", "LastDayEU", "LastDayAS",
	// default 0, negative 0) and unknown_44 from PlayerFaction (default
	// unknown_44), else LastDay zeroed. Named by behavior.
	Campaign(Wstring const & section, rc_ptr<CampaignProperties> const & properties);

	// The vtable store, Section freed, the conflicts' VectorClass
	// destructor (the block deleted when owned), the history and the
	// properties released, RefCounted's destructor (0x764F30; deleting
	// 0x765600).
	~Campaign() override;

	// (?) A new campaign (0x4C bytes, operator new; nothing when it fails)
	// of `section` and `properties` in `result` (RefCountPtr's
	// constructor, the vtable 0x7F6F24 stored, Assign; a __fastcall:
	// `result` ECX, `section` EDX, `properties` on the stack; 0x764B30).
	// Without a properties object (its pointer null) nothing is made and
	// `result` stays empty. Answers `result`. Named by behavior.
	static rc_ptr<Campaign> * Make(rc_ptr<Campaign> * result, Wstring const & section,
		rc_ptr<CampaignProperties> const & properties);

	// (?) Entry `index` marked read (0x765000): CampaignID the properties'
	// Campaign_ID and LastDay[index] their Current_Turn, then both written
	// to "WDTHist.ini" under Section (CampaignID, and LastDay + the region
	// code of `index`): the file loaded (made first when missing, then
	// opened again for reading), closed, the two values written and the
	// whole file saved (opened for writing). Named by behavior.
	void Mark_Read(int index);

	// (?) The player's faction (0x765410): when `faction` differs from
	// unknown_44, unknown_44 set and written to "WDTHist.ini" as
	// [Section] PlayerFaction (the file loaded and saved as Mark_Read
	// does). Named by behavior.
	void Set_Player_Faction(int faction);

	// (?) A cursor on Conflicts at the first conflict whose Key is `key`
	// (the cursor past the last, index Count, when none is): walked with
	// the cursor's own IsValid and Next (slots 1 and 2, 0x765700 and
	// 0x765B40). The executable returns it through a hidden result
	// object. Named by behavior.
	ConflictCursor Find_Conflict(int key);

	// (?) Whether the tour moved to another campaign since this one was
	// read: the properties' Campaign_ID differs from CampaignID (0x764FA0).
	// Without properties the executable reads through a null pointer (see
	// FIX WDTCampaignNoProperties in wol/wdtprops.cpp). Wave 23w; named by
	// behavior.
	bool Is_Out_Of_Date() const;

	// (?) Whether entry `index` is out of date (0x764FC0): true when the
	// campaign is (Is_Out_Of_Date, in line), else LastDay[index] differs
	// from the properties' Current_Turn (the same guard). Wave 23w; named
	// by behavior.
	bool Is_Out_Of_Date(int index) const;

	// (?) LastDay[index] (0x764FF0). Wave 23w; named by behavior.
	int Last_Day(int index) const;

	// (?) The CampaignID "WDTHist.INI" keeps for `section` (0x764A20, a
	// __fastcall with `section` in ECX; no caller): -1 when the file is not
	// there, else [section] CampaignID read with a default of -1 (a
	// negative value kept, unlike the constructor's). Named by behavior.
	static int Saved_Campaign_ID(Wstring & section);

	// (?) The campaign's entry in "WDTHist.ini" cleared (0x7651D0; no
	// caller): the file loaded as Mark_Read does (made first when missing),
	// CampaignID and LastDay + the region code of each of the four entries
	// written as 0 under Section, the whole file saved. The members are
	// not touched. Named by behavior.
	void Clear_History();

	// The properties the campaign was read with (vtable 0x7F6F6C; pointer
	// +0x0C). Wave 23w (unknown_08 bytes before).
	rc_ptr<CampaignProperties> Properties; // +0x08
	// The campaign's history (vtable 0x7F6F74). Wave 23u (unknown_10
	// before).
	rc_ptr<History> Past; // +0x10
	// The conflicts (DynamicVectorClass<rc_ptr<Conflict>>, vtable
	// 0x7F6F4C, 0x18 bytes; its bodies wol/wdtvectors.cpp's). A real member
	// since wave 23u (a union before): tests that set Items and Count
	// directly leave IsAllocated false, so nothing of theirs is freed.
	DynamicVectorClass<rc_ptr<Conflict>> Conflicts; // +0x18
	// (?) The campaign's id when it was read (compared with the
	// properties' Campaign_ID). Wave 23w.
	int CampaignID = 0;   // +0x30
	// (?) Per entry the turn it was last read on (compared with the
	// properties' Current_Turn). Wave 23w.
	int LastDay[4] = {};  // +0x34
	// (?) The word Request_Match reads (wol/matchrequest.cpp, wol/
	// sinkjoin.cpp read it through `requires` guards; their MERGE note,
	// declared here in wave 23w).
	int unknown_44 = 0;   // +0x44
	// (?) The campaign's section name (WDTHist.INI). Wave 23w.
	Wstring Section;      // +0x48
};

} // namespace WorldDominationTour
template<> OptionCursor::~VectorCursor();
template<> bool OptionCursor::IsValid() const;
template<> void OptionCursor::Next();
template<> void OptionCursor::Previous();
template<> RectCursor::~VectorCursor();
template<> bool RectCursor::IsValid() const;
template<> void RectCursor::Next();
template<> void RectCursor::Previous();

// The World Domination Tour state the server sends (RTTI WDTState, vtable
// 0x7F7250, 0x4C bytes; built from the packet by 0x76AC90, wave 24w). Only
// the words the online code reads are named.
class WDTState : public RefCounted
{
public:
	// (?) An empty state (0x76ABE0): RefCounted's part, the territory
	// vector (CapacityIncrement 10) Assigned an empty one (VectorClass's
	// operator= 0x76B7B0, then Count and CapacityIncrement), Europe,
	// unknown_18, unknown_20, unknown_24 and Grid zeroed and unknown_28
	// 1000000. Modelling: unknown_08, unknown_0C, unknown_10, unknown_1C and
	// PreviousCycle, which the executable leaves as the heap left them,
	// keep their defaults here. No caller. Named by behavior.
	WDTState();

	// (?) The state of the tour packet `packet` (its wire form; 0x76AC90):
	// RefCounted's part, the territory vector (CapacityIncrement 10), the
	// words zeroed and the packet read (a PacketClass, operator new, deleted
	// after). With a NACK field nothing more. Else with TOTK a previous
	// cycle's state (PreviousCycle; unknown_1C and unknown_24 TOTK + 1),
	// without it the current cycle's (unknown_24 CRTK + 1, unknown_1C CYLN
	// + 1). The blocks of SDSC (unknown_08), LDSC (unknown_0C), WURL
	// (unknown_10), HSVC and, in the current cycle, MPVC are made of their
	// fields' sizes (operator new, zeroed; a missing field 0 bytes) and
	// filled; CMID is Europe, CYID unknown_18, TICC unknown_28 (0 in a
	// previous cycle's state). The current cycle's territories are read
	// from MPVC (Read_Territories), a previous cycle's count is 30; then the
	// grid is built from HSVC (Build_Grid) and the HSVC and MPVC blocks
	// freed. Modelling: PreviousCycle, which the executable leaves as the
	// heap left it when there is a NACK, starts false (the heap's byte
	// cannot be reproduced). Named by behavior.
	explicit WDTState(char const * packet);

	// (?) A new state of `packet` (0x4C bytes, operator new; nothing when
	// it fails) in `result` (RefCountPtr's constructor, the vtable 0x7F70EC
	// stored, Assign; a __fastcall: `result` ECX, `packet` EDX; 0x76ABA0).
	// Answers `result`. Caller: CNetUtilEventSink::OnWDTState 0x7A2FE0.
	// Named by behavior.
	static rc_ptr<WDTState> * Make(rc_ptr<WDTState> * result, char const * packet);

	// (?) The territories read from the packet's MPVC block, `length` bytes
	// at `data` (0x76B180): unknown_20 zeroed; false at once when `length`
	// is below 0x1C; then a record of 0x2C bytes at a time while one starts
	// below `length` (false, the territories so far kept, when fewer than
	// 0x1C bytes are left for it): a new WDTTerritory (WDTTerritory's
	// fields say which byte each comes from) whose Key is unknown_20,
	// added to Territories (in line, as AddItem: grown by
	// CapacityIncrement through SetCapacity when full; not added when the
	// vector cannot take it), unknown_20 one up either way. True. Quirk
	// kept: only 0x1C of a record's 0x2C bytes are checked against
	// `length`, so a short last record is read on past the block (FIX
	// WDTShortTerritoryRecord reads those bytes as 0). Named by behavior.
	bool Read_Territories(unsigned char const * data, int length);
	// Slot 0 is the deleting destructor 0x76B6F0 around 0x76AFC0 (wave
	// 22u): the territory vector cleared (+0x2C; its Clear 0x76B710), the
	// blocks at +0x0C, +0x08 and +0x10 freed in that
	// order (operator delete, each when not null), then when the grid was
	// built each of its unknown_24 rows (the count read each round; null
	// rows skipped) and the row table; RefCounted's destructor after.
	~WDTState() override;

	// The packet's SDSC, LDSC and WURL blocks (operator new, zeroed, then
	// filled; the packet constructor 0x76AC90), freed by the destructor
	// (0x76AFC0) in the order +0x0C, +0x08, +0x10. Wave 22u: pointers
	// (they were ints), so the destructor frees them on this host too.
	unsigned char * unknown_08 = nullptr; // +0x08
	unsigned char * unknown_0C = nullptr; // +0x0C
	unsigned char * unknown_10 = nullptr; // +0x10
	// (?) Nonzero when the tour is the European one: Choose_Best_Lobby
	// then reads the territory names of [Europe], otherwise
	// [NorthAmerica]. Zeroed by the packet constructor before the packet's
	// fields are read.
	unsigned char Europe = 0; // +0x14  CMID
	// (?) The campaign's id (CYID; CampaignProperties::Campaign_ID).
	int unknown_18 = 0;    // +0x18
	// (?) The cycle's length (CYLN plus one; TOTK plus one in a previous
	// cycle's state). Named after the packet tag.
	int unknown_1C = 0;    // +0x1C
	// The map grid's row length in cells (the builder 0x76B0A0): the
	// number of MPVC records read (Read_Territories), 30 in a previous
	// cycle's state.
	int unknown_20 = 0;    // +0x20
	// The grid's row count (CRTK plus one; TOTK plus one in a previous
	// cycle's state); also the number of rows the destructor frees.
	int unknown_24 = 0;    // +0x24
	// (?) TICC (0 in a previous cycle's state).
	int unknown_28 = 0;    // +0x28
	// The tour's territories (DynamicVectorClass<rc_ptr<WDTTerritory>>,
	// vtable 0x7F7260, CapacityIncrement 10; its bodies wol/wdtvectors.cpp's),
	// filled by Read_Territories; the campaign's constructor makes its
	// conflicts from them. A real member since wave 23u (bytes before).
	DynamicVectorClass<rc_ptr<WDTTerritory>> Territories; // +0x2C; Items +0x30, Count +0x3C
	// (?) The map grid (0x76B0A0: unknown_24 rows of unknown_20 bytes, two
	// bits a cell from the packet), null until built. Named by behavior.
	unsigned char ** Grid = nullptr; // +0x44
	// (?) Set when the packet carried TOTK: the state is a previous
	// cycle's. Named by behavior (OnWDTState's log).
	bool PreviousCycle = false; // +0x48

	// (?) Whether the map grid was built (0x76B080: +0x44 not null).
	// OnWDTState (0x7A2FE0, not converted) logs a NACK without it. Named
	// by behavior.
	bool Has_Grid() const;

	// (?) PreviousCycle (0x76B090, the byte at +0x48). OnWDTState logs
	// "Previous cycle data" when set, "Current cycle data" otherwise.
	// Named by behavior.
	bool Is_Previous_Cycle() const;

	// (?) The map grid built from the packet's `length` bytes at `bits`
	// (wave 22u; the packet constructor 0x76AC90 calls it):
	// false, nothing made, when length * 4 (32-bit, unsigned) is below
	// unknown_20 * unknown_24 (cells). Else a table of unknown_24 row
	// pointers (operator new; the earlier table, if any, is not freed) and
	// a block of unknown_20 bytes per row (operator new, not zeroed), each
	// cell two bits from `bits`, the low two of a byte first; every row
	// starts on a fresh byte (a part-used byte is skipped). True. The
	// counts are taken unsigned; bytes past `length` read as 0 (the
	// executable reads on into the packet). Named by behavior.
	bool Build_Grid(unsigned char const * bits, unsigned length);
};

namespace WorldDominationTour
{

// The tour's campaign properties (RTTI WorldDominationTour::
// CampaignProperties, vtable 0x7F7294: slot 0 the deleting destructor
// 0x76C030, slots 1 and 2 RefCounted's; 0x18 bytes, WDTProps.cpp). What a
// campaign reads of the tour state it was made with. Wave 23w.
class CampaignProperties : public RefCounted
{
public:
	// The constructor (0x76BF00): State Assigned `state`'s pointee, the
	// two descriptions the string table's texts of the labels
	// "\"WDT:DefaultShortDescription\"" and "\"WDT:DefaultLongDescription\""
	// (WDTProps.cpp lines 0x14 and 0x15; quirk kept: the labels carry the
	// quote marks, so the string table answers its missing-label text).
	explicit CampaignProperties(rc_ptr<WDTState> const & state);

	// The vtable store, the descriptions freed (+0x14, then +0x10), State
	// released (its vtable 0x7F70EC stored, RefCountPtr's destructor) and
	// RefCounted's destructor (0x76BED0; deleting 0x76C030).
	~CampaignProperties() override;

	// (?) A new CampaignProperties (0x18 bytes, operator new; nothing when
	// it fails) of `state` in `result` (RefCountPtr's constructor, the
	// vtable 0x7F6F6C stored, Assign; a __fastcall: `result` ECX, `state`
	// EDX; 0x76BE90). Answers `result`. Named by behavior.
	static rc_ptr<CampaignProperties> * Make(rc_ptr<CampaignProperties> * result, rc_ptr<WDTState> const & state);

	// (?) The state's word at +0x18 (0x76BFA0), 0 without a state. Named
	// by behavior.
	int Campaign_ID() const;

	// (?) Always true (0x76BFB0, `mov al, 1`). Named by behavior.
	bool Is_Available() const;

	// (?) The state's Europe byte (0x76BFC0), 1 without a state. Named by
	// behavior.
	unsigned char Is_Europe() const;

	// (?) The state's row count less one (unknown_24 - 1: CRTK, or TOTK in
	// a previous cycle's state; 0x76BFE0), 0 without a state. Named by
	// behavior.
	int Current_Turn() const;

	// (?) The state's WURL block as a narrow string (0x76BFF0, answered
	// through a hidden result), "" (0x889F64) without a state. No caller.
	// Named by behavior.
	Wstring URL() const;

	rc_ptr<WDTState> State;    // +0x08  vtable 0x7F70EC; pointer +0x0C
	WideWstring ShortDescription; // +0x10
	WideWstring LongDescription;  // +0x14
};

// (?) Loads WDTHist.ini into `ini` (INIClass::Load, not merged): a file
// that does not exist is made first (RawFileClass::CreateFile, closed and
// opened again for reading); closed after. ECX is not read, `ini` on the
// stack. No caller. Named by behavior.
void Load_History_File(INIClass & ini);

} // namespace WorldDominationTour

namespace WOL
{

// (?) The tour state last received (0xB77F58, rc_ptr<WDTState> with
// vtable 0x7F70EC; built by the start-up initializer 0x7B0110). Named by
// behavior.
extern rc_ptr<WDTState> CurrentWDTState; // 0xB77F58

// (?) The address of CurrentWDTState. Named by behavior.
rc_ptr<WDTState> * Current_WDT_State();

// (?) The tour state of the previous cycle (0xB77F70, rc_ptr<WDTState>
// with vtable 0x7F70EC; built by the start-up initializer 0x7B0150).
// Named by behavior.
extern rc_ptr<WDTState> PreviousWDTState; // 0xB77F70

// (?) The campaign of the previous cycle's state (0xB77F78, vtable
// 0x7F6F24; built by the start-up initializer 0x7B01D0). Named by
// behavior.
extern rc_ptr<WorldDominationTour::Campaign> PreviousCampaign; // 0xB77F78

// (?) The addresses of PreviousWDTState (0x7B0290) and PreviousCampaign
// (0x7B0380), as Current_WDT_State and Current_Campaign answer theirs. No
// caller in the executable. Wave 26 (w26b14); named by behavior.
rc_ptr<WDTState> * Previous_WDT_State();
rc_ptr<WorldDominationTour::Campaign> * Previous_Campaign();

// (?) `mov al, 1; ret` between Ladder_Rules and the faction control's
// code (0x7B0430); no caller and no pointer to it in the executable.
// Wave 26 (w26b14); named by behavior.
bool ReturnTrue();

// (?) `state` the tour state last received (0x7B0220; caller CNetUtil
// EventSink::OnWDTState 0x7A2FE0, for a current cycle's state):
// CurrentWDTState Assigned its pointee, then the campaign of the
// properties of `state` (CampaignProperties::Make, then Campaign::Make
// with the section InitialValues::g_b73e40, an empty Wstring) Assigned to
// CurrentCampaign (nothing when the properties could not be made). The
// temporaries released. A thiscall on `state` in the executable. Named by
// behavior.
void Set_Current_WDT_State(rc_ptr<WDTState> const & state);

// (?) The same into PreviousWDTState and PreviousCampaign (0x7B02A0; the
// caller's previous cycle's state). Named by behavior.
void Set_Previous_WDT_State(rc_ptr<WDTState> const & state);

// (?) A block the online code owns (0xB77F54 and 0xB77F60: zeroed by the
// start-up initializers 0x7B0090 and 0x7B00D0; their exit routines
// 0x7B00B0 and 0x7B00F0 delete the block when there is one; the getters
// WDT_Block_A and WDT_Block_B and the setters, which delete the old block
// first, have no callers). Named by behavior.
struct OwnedBlock
{
	OwnedBlock() = default;
	~OwnedBlock();
	OwnedBlock(OwnedBlock const &) = delete;
	OwnedBlock & operator=(OwnedBlock const &) = delete;

	void * Block = nullptr; // +0x00
};
extern OwnedBlock WDTBlockA; // 0xB77F54
extern OwnedBlock WDTBlockB; // 0xB77F60

// (?) The blocks' getters (0x7B0310, 0x7B0340: the pointer) and setters
// (0x7B0320, 0x7B0350, each a __fastcall with `block` in ECX: the old
// block deleted when there is one, then `block` kept). Wave 26 (w26b14);
// named by behavior.
void * WDT_Block_A();
void Set_WDT_Block_A(void * block);
void * WDT_Block_B();
void Set_WDT_Block_B(void * block);

// (?) The tour's campaign the online code holds (0xB77F68, an
// rc_ptr<WorldDominationTour::Campaign> with vtable 0x7F6F24, its pointer
// at 0xB77F6C; built by the start-up initializer 0x7B0190). Wave 22u.
// Named by behavior.
extern rc_ptr<WorldDominationTour::Campaign> CurrentCampaign; // 0xB77F68

// (?) The ladder rules an internet ladder game looks up (a __fastcall:
// `result` ECX, `key` EDX): what the campaign's conflict of key `key`
// refers to (its unknown_08's pointee), or nothing, put in `result`
// (Assign; the executable constructs `result`, here the caller's is
// already constructed and empty); answers `result`. Caller: NetShare::
// Show_Game_Options 0x5E3010 (directly since wave 24b). With no
// campaign (CurrentCampaign null) the executable reads through address
// 0x18 (see FIX WDTLadderRulesNoCampaign). Wave 22u; named by behavior.
RefCountPtr * Ladder_Rules(RefCountPtr * result, int key);

// (?) The wide name of the World Domination Tour territory picked for the
// quick lobby (0xB75E50): Choose_Best_Lobby stores a _wcsdup of it (the
// old copy is not freed). Named by behavior.
extern WideChar * WDTTerritoryName; // 0xB75E50

// (?) The tour's region codes: 1 "NA", 2 "EU", 3 "AS", any other "XX"
// (a __fastcall, the region in ECX). Each is a function-local static
// Wstring (guard bits in 0xB77EC4; the strings at 0xB77EC0, 0xB77EC8,
// 0xB77F1C and 0xB77EB0); the first three are made on the first call,
// "XX" on the first call that answers it. Named by behavior.
Wstring const & WDT_Region_Code(int region);

// (?) The tour's side codes: 1 "DIS", 2 "ALL", 3 "SOV", any other "xx"
// (lower case), made as WDT_Region_Code's are (guard bits in 0xB77F0C; the
// strings at 0xB77F20, 0xB77F08, 0xB77F30 and 0xB77EF0). The callers
// (0x7681E0 and the tour screens) put them into INI keys. Named by
// behavior.
Wstring const & WDT_Side_Code(int side);

} // namespace WOL
