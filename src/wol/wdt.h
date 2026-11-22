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

// (?) rc_ptr<T>: a RefCountPtr whose getter answers the pointee as a T.
// The executable has one such getter per T, all `mov eax, [ecx+4]; ret`
// (0x76F020, 0x76F070, 0x76F080); which T each belongs to is read off its
// callers (wdt.cpp). Only the getter is declared: the copy constructor
// 0x76F030 and the destructor 0x76F060 (vtable 0x7F71C4) are not
// converted.
template<class T>
class rc_ptr : public RefCountPtr
{
public:
	T * operator->() const;
};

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
	// 0x766A60). ValueGameOption<unsigned char>'s destructor (0x766B90,
	// not converted) ends in it too.
	~GameOption() override;
	virtual void Unknown_0C() = 0; // slot 3, pure in the executable
	virtual void Unknown_10() = 0; // slot 4, pure in the executable
};

// A territory of the tour map (RTTI WorldDominationTour::Territory, vtable
// 0x7F7334, slot 0 the deleting destructor 0x770020). Only the two
// strings its destructor frees are declared (the words at +0x08 and
// +0x10 to +0x1F are not); nothing here creates one from a packet.
class Territory : public RefCounted
{
public:
	// The vtable store, the strings freed (+0x20, then +0x0C) and
	// RefCounted's destructor (0x770020, deleting).
	~Territory() override;

	WideWstring unknown_0C; // +0x0C
	Wstring unknown_20;     // +0x20
};

// A conflict of the tour (RTTI WorldDominationTour::Conflict, vtable
// 0x7F6FC4, slot 0 the deleting destructor 0x7667A0). Only the reference
// its destructor drops is declared; nothing here creates one.
class Conflict : public RefCounted
{
public:
	// The vtable store, the reference at +0x08 dropped (its own vtable
	// 0x7EBFA4 stored, then RefCountPtr's destructor) and RefCounted's
	// destructor (0x7667A0, deleting).
	~Conflict() override;

	// (?) The key of what the conflict refers to (wave 22u): the word at
	// +0x08 of unknown_08's pointee (ConflictTarget::Key), 0 when it
	// refers to nothing. Named by behavior.
	int Key() const;

	// (?) A reference whose pointee type is not known (an rc_ptr whose
	// vtable, 0x7EBFA4, has no RTTI name; ConflictTarget below).
	rc_ptr<RefCounted> unknown_08; // +0x08
};

// (?) What a conflict refers to (wave 22u): the RefCounted pointee of its
// unknown_08, whose word at +0x08 is the key Campaign::Find_Conflict
// matches. The lobby reads the same object's option switches at +0x3C as
// NetShare::LadderRules (lobby/lobby.h; MERGE: one class). Named by
// behavior.
class ConflictTarget : public RefCounted
{
public:
	int Key = 0; // +0x08
};

// (?) What the selection screen's +0x45C points to (its constructor
// 0x76C290, not converted, reads it): the screen's boxes, the name's at
// +0x7C and the hint's at +0x8C (more at +0x9C and +0xAC, not declared).
// Wave 22u; named by behavior.
struct SelectionLayout
{
	unsigned char unknown_00[0x7C] = {}; // +0x00
	RectangleStruct NameBox;             // +0x7C
	RectangleStruct HintBox;             // +0x8C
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
	// The vtable store and RefCounted's destructor (0x76B6C0, deleting).
	~WDTTerritory() override;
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
class Campaign : public RefCounted
{
public:
	Campaign() : unknown_08{} {}
	// The executable's (0x765600) is not converted: nothing is freed here.
	~Campaign() override;

	// (?) A cursor on Conflicts at the first conflict whose Key is `key`
	// (the cursor past the last, index Count, when none is): walked with
	// the cursor's own IsValid and Next (slots 1 and 2, 0x765700 and
	// 0x765B40). The executable returns it through a hidden result
	// object. Named by behavior.
	ConflictCursor Find_Conflict(int key);

	unsigned char unknown_08[0x10]; // +0x08
	// The conflicts (DynamicVectorClass<rc_ptr<Conflict>>, vtable
	// 0x7F6F4C, 0x18 bytes). In a union, never constructed or destroyed
	// here: its rc_ptr items are not copyable, so the vector's slots
	// cannot be instantiated; its Count and Items are set directly (as
	// tests/w22w_woltemplates_test.cpp's cursors do).
	union {
		unsigned char unknown_18[0x18];
		DynamicVectorClass<rc_ptr<Conflict>> Conflicts; // +0x18
	};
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
	// 22u): the territory vector cleared (+0x2C; its Clear 0x76B710, see
	// unknown_2C), the blocks at +0x0C, +0x08 and +0x10 freed in that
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
	// +0x2C: a DynamicVectorClass<rc_ptr<WDTTerritory>> (vtable 0x7F7260,
	// CapacityIncrement 10); not declared (its rc_ptr items are not
	// copyable here), its 0x18 bytes kept as bytes.
	unsigned char unknown_2C[0x18] = {}; // +0x2C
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
