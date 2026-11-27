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

class MSBitPrintAnim;

class MSSfxEntry;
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
	// the text without it). Deliberate change: the buffer is bounded at 64
	// characters (unbounded in the executable).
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
	// 2 at (1, 2) and (2, 1), 0 elsewhere. Deliberate change: indexes past
	// the table's 16 words (the executable reads on) answer 0.
	int Value(rc_ptr<WDTTerritory> const & territory) const override;

	// Slot 4 (0x767740): with a `prefix`, prefix + ", " + the string
	// table's text of the size label of unknown_12 ("WDTGameOptions.cpp"
	// line 0x81); without, the text of the size label of unknown_13 (line
	// 0x83; quirk kept: the two branches read different bytes). The labels
	// (0x7F7088): WDT:SmallMap, WDT:MediumMap, WDT:LargeMap,
	// WDT:VeryLargeMap, then "" (the table's fifth word). Deliberate change:
	// a byte past them reads "" (the executable reads the vtable after).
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
	// overlays and unknown_2C start null. Named by behavior.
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

	int Index = 0;                       // +0x08
	// (?) The territory's name (the string table's text). Wave 22w.
	WideWstring unknown_0C;              // +0x0C
	Point2D Target{0, 0};                // +0x10
	Point2D Origin{0, 0};                // +0x18
	// (?) The overlay shape's file name. Wave 22w.
	Wstring unknown_20;                  // +0x20
	MSOverlayAnim * Overlay = nullptr;   // +0x24
	MSOverlayAnim * Highlight = nullptr; // +0x28
	int unknown_2C = 0;                  // +0x2C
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

	// (?) The key of what the conflict refers to (wave 22u): the word at
	// +0x08 of unknown_08's pointee (ConflictTarget::Key), 0 when it
	// refers to nothing. Named by behavior.
	int Key() const;

	// (?) What the conflict refers to: a territory of the tour state (an
	// rc_ptr whose vtable, 0x7EBFA4, has no RTTI name; the campaign's
	// constructor fills it from WDTState::Territories, so ConflictTarget
	// below is a WDTTerritory: MERGE).
	rc_ptr<WDTTerritory> unknown_08; // +0x08
};

// (?) What a conflict refers to (wave 22u): the RefCounted pointee of its
// unknown_08, whose word at +0x08 is the key Campaign::Find_Conflict
// matches. The lobby reads the same object's option switches at +0x3C
// (through NetShare::LadderOptionsStandIn in lobby/lobby.h until
// AllowedOptions is declared here). Named by behavior.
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
	SelectionLayout() = default;

	// The constructor (0x768000): unknown_08, unknown_0C and Side from the
	// arguments, the pointers and words zeroed, OverlayPrefix "", the
	// territories (no capacity, CapacityIncrement 10) and the palettes
	// (IsInitialized set, CapacityIncrement 10). Deliberate change: the
	// points and boxes the executable leaves as the heap left them (Load
	// reads the boxes with themselves as the defaults) start zeroed.
	SelectionLayout(int key, int unknown, int side);

	// (?) A new map (0xD4 bytes, operator new; nothing when it fails) of
	// `key`, `unknown` and `side` in `result` (RefCountPtr's constructor,
	// the vtable 0x7F712C stored, Assign; a __fastcall: `result` ECX, `key`
	// EDX; 0x767FB0). Answers `result`. Wave 23u; named by behavior.
	static rc_ptr<Map> * Make(rc_ptr<Map> * result, int key, int unknown, int side);

	// (?) The territory at screen point `point` (0x769330): -1 unless the
	// point less Origin lies inside ClickMap (0 to its width and height,
	// slots 31 and 32, less one), else ClickMap's pixel there (slot 10).
	// Deliberate change: no click map (the executable reads through null)
	// answers -1. Wave 23u; named by behavior.
	int Territory_At(Point2D const * point) const;

	// (?) The destructor (0x7680C0): ClickMap, OverlayPalette, every
	// palette entry (its palette, its name, the entry) and
	// BackButtonPalette deleted (each when not null; the entries between
	// the overlay palette and the back button's palette), DSurface::
	// Alternate and DSurface::Hidden filled with 0 (slot 6) and Hidden
	// copied whole onto DSurface::Primary (slot 1, (Hidden, false, true)),
	// then the vectors, OverlayPrefix and RefCounted. The animations belong
	// to the screen's engine. Deliberate change: a missing surface is
	// skipped (the executable's are always there on the tour screens).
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
	Point2D HelpBarPosition{0, 0};              // +0x4C
	RectangleStruct BackButtonRect{};           // +0x54
	MSOverlayAnim * BackButton = nullptr;       // +0x64
	bool Hover = false;                         // +0x68
	int NormalFrame = 0;                        // +0x6C
	int DepressedFrame = 0;                     // +0x70
	bool Pressed = false;                       // +0x74
	ConvertClass * BackButtonPalette = nullptr; // +0x78
	RectangleStruct NameBox{};                  // +0x7C  TextRect
	RectangleStruct HintBox{};                  // +0x8C  TooltipRect
	RectangleStruct TitleBox{};                 // +0x9C  TitleRect
	RectangleStruct BackTextBox{};              // +0xAC  BackTextRect
	DynamicVectorClass<MapAnimationPalette *> Palettes; // +0xBC  vtable 0x7F7144; Count +0xCC
};

// The tour's selection screen (RTTI WorldDominationTour::Selection,
// vtable 0x7F72B4: slot 0 the deleting destructor 0x76EFE0, slots 1 and 2
// MSEngine's stubs), an MSEngine. Wave 22u declares only what its two
// text setters use; nothing converted builds one (its constructor
// 0x76C290 is not converted).
class Selection : public MSEngine
{
public:
	// (?) The name text: the old one, if shown, taken out of the engine
	// (MSEngine::Remove deletes it), its box restored on DSurface::Hidden
	// from DSurface::Alternate (Hidden's slot 2) and added to the dirty
	// rectangles, NameText cleared. Then, unless `text` is empty (Length
	// 0), a copy of it shown in NameBox (an MSBitPrintAnim, 0x34 bytes,
	// centred, kept) and added to the engine. The second argument (0 from
	// every caller) is not read. Named by behavior.
	void Set_Name(WideWstring const & text, int unused);

	// (?) The same for the hint text (HintText, HintBox read into a copy
	// first, not centred). The callers pass the tooltips of the string
	// table (WDT:TerritorySelectToolTip and the like). Named by behavior.
	void Set_Hint(WideWstring const & text);

	SelectionLayout * Layout = nullptr;  // +0x45C
	MSBitPrintAnim * NameText = nullptr; // +0x47C
	MSBitPrintAnim * HintText = nullptr; // +0x480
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
	// and the defaults below. Deliberate change: +0x15 to +0x1B, which the
	// executable leaves as the heap left them, start zeroed. Wave 23u.
	WDTTerritory();

	// The vtable store and RefCounted's destructor (0x76B6C0, deleting).
	~WDTTerritory() override;

	// (?) A new territory (0x40 bytes, operator new; nothing when it fails)
	// in `result` (RefCountPtr's constructor, the vtable 0x7EBFA4 stored,
	// Assign; `result` in ECX; 0x76AAB0). Answers `result`. Wave 23u; named
	// by behavior.
	static rc_ptr<WDTTerritory> * Make(rc_ptr<WDTTerritory> * result);

	// The territory's fields, filled from the packet by 0x76B180 (not
	// converted); only the constructor's defaults are known. Wave 23u.
	// (?) The key Campaign::Find_Conflict matches (ConflictTarget::Key).
	int Key = 0;                    // +0x08
	short unknown_0C = 0;           // +0x0C
	// (?) The unit count and tech level the tour's options show (the
	// getters 0x7667E0 and 0x7667F0 Init_Game_Options hands them).
	unsigned char UnitCount = 10;   // +0x0E
	unsigned char TechLevel = 10;   // +0x0F
	short unknown_10 = 10000;       // +0x10
	// (?) The map size MapSizeGameOption reads (its row and column).
	unsigned char unknown_12 = 1;   // +0x12
	unsigned char unknown_13 = 1;   // +0x13
	unsigned char unknown_14 = 2;   // +0x14
	unsigned char unknown_15[7] = {}; // +0x15  not set by the constructor
	unsigned char unknown_1C = 1;   // +0x1C
	unsigned char unknown_1D = 0;   // +0x1D
	unsigned char unknown_1E = 0;   // +0x1E
	// (?) Eight triples (0, 100, 50) but the fifth's first byte 1.
	unsigned char unknown_1F[0x18] = {0, 100, 50, 0, 100, 50, 0, 100, 50, 0, 100, 50, 1, 100, 50, 0, 100, 50,
		0, 100, 50, 0, 100, 50}; // +0x1F
	// (?) The option switches FlagGameOption tests (its mask), all set.
	int unknown_38 = -1;            // +0x38
	// (?) The lobby's option switches (NetShare::LadderOptionsStandIn,
	// lobby/lobby.h, reads +0x3C of the conflict's target), all set.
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
	// Deliberate change: without properties (the executable reads through
	// a null pointer) the id is taken as 0. Wave 23w; named by behavior.
	bool Is_Out_Of_Date() const;

	// (?) Whether entry `index` is out of date (0x764FC0): true when the
	// campaign is (Is_Out_Of_Date, in line), else LastDay[index] differs
	// from the properties' Current_Turn (the same guard). Wave 23w; named
	// by behavior.
	bool Is_Out_Of_Date(int index) const;

	// (?) LastDay[index] (0x764FF0). Wave 23w; named by behavior.
	int Last_Day(int index) const;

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
// 0x7F7250; built from the packet by 0x76AC90, not converted). Only the
// words the online code reads are named.
class WDTState : public RefCounted
{
public:
	WDTState() = default;
	// Slot 0 is the deleting destructor 0x76B6F0 around 0x76AFC0 (wave
	// 22u): the territory vector cleared (+0x2C; its Clear 0x76B710), the
	// blocks at +0x0C, +0x08 and +0x10 freed in that
	// order (operator delete, each when not null), then when the grid was
	// built each of its unknown_24 rows (the count read each round; null
	// rows skipped) and the row table; RefCounted's destructor after.
	~WDTState() override;

	// The packet's SDSC, LDSC and WURL blocks (operator new, zeroed, then
	// filled), freed by the destructor (0x76AFC0) in the order +0x0C,
	// +0x08, +0x10. Wave 22u: pointers (they were ints), so the destructor
	// frees them on this host too.
	unsigned char * unknown_08 = nullptr; // +0x08
	unsigned char * unknown_0C = nullptr; // +0x0C
	unsigned char * unknown_10 = nullptr; // +0x10
	// (?) Nonzero when the tour is the European one: Choose_Best_Lobby
	// then reads the territory names of [Europe], otherwise
	// [NorthAmerica]. Zeroed by the packet constructor before the packet's
	// fields are read.
	unsigned char Europe = 0; // +0x14
	int unknown_18 = 0;    // +0x18
	// (?) The cycle's length (CYLN plus one; TOTK plus one in a previous
	// cycle's state). Named after the packet tag.
	int unknown_1C = 0;    // +0x1C
	// The map grid's row length in cells (the builder 0x76B0A0).
	int unknown_20 = 0;    // +0x20
	// The grid's row count (CRTK plus one; TOTK plus one in a previous
	// cycle's state); also the number of rows the destructor frees.
	int unknown_24 = 0;    // +0x24
	int unknown_28 = 0;    // +0x28
	// The tour's territories (DynamicVectorClass<rc_ptr<WDTTerritory>>,
	// vtable 0x7F7260, CapacityIncrement 10; its bodies wol/wdtvectors.cpp's),
	// filled by the packet constructor 0x76AC90 (not converted); the
	// campaign's constructor makes its conflicts from them. A real member
	// since wave 23u (bytes before).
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
	// (wave 22u; the packet constructor 0x76AC90, not converted, calls it):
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

	rc_ptr<WDTState> State;    // +0x08  vtable 0x7F70EC; pointer +0x0C
	WideWstring ShortDescription; // +0x10
	WideWstring LongDescription;  // +0x14
};

} // namespace WorldDominationTour

namespace WOL
{

// (?) The tour state last received (0xB77F58, rc_ptr<WDTState> with
// vtable 0x7F70EC; built by the start-up initializer 0x7B0110). Named by
// behavior.
extern rc_ptr<WDTState> CurrentWDTState; // 0xB77F58

// (?) The address of CurrentWDTState. Named by behavior.
rc_ptr<WDTState> * Current_WDT_State();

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
// Show_Game_Options 0x5E3010 (through Seam::WOL_Ladder_Rules). Deliberate
// change: no campaign (CurrentCampaign null, where the executable reads
// through address 0x18) answers nothing. Wave 22u; named by behavior.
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
