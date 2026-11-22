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
	rc_ptr() = default;
	// The copy (0x76F030, one function for every T, wave 23w): RefCountPtr's
	// constructor, the vtable 0x7F71C4 stored and Assign of the other's
	// pointer (its reference count raised). The marker is on the explicit
	// instantiation in wdtmap.cpp.
	rc_ptr(rc_ptr const & other) : RefCountPtr()
	{
		Assign(other.Pointer);
	}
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

// (?) A palette of the map's animations by file name (the executable's
// WorldDominationTour::Map::AnimationPalette, 8 bytes, operator new; made
// by Find_Palette, freed with its palette by the map's destructor). MERGE:
// runtime/uppervectors.h declares the class nested in Map, whose body is
// not there (NEEDS: this body there); until then this stand-in, with its
// own vector type in the map. Named by behavior.
struct MapAnimationPalette
{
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
class CampaignProperties;

class Campaign : public RefCounted
{
public:
	Campaign() : unknown_18{} {}
	// The executable's (0x765600 around 0x764F30) is not converted: the
	// references are released and the section freed as the members go;
	// the conflicts (in the union) are not.
	~Campaign() override;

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
	// (?) The campaign's history (rc_ptr<History>, vtable 0x7F6F74; its
	// class is not declared here).
	RefCountPtr unknown_10; // +0x10
	// The conflicts (DynamicVectorClass<rc_ptr<Conflict>>, vtable
	// 0x7F6F4C, 0x18 bytes). In a union, never constructed or destroyed
	// here (its Count and Items are set directly, as
	// tests/w22w_woltemplates_test.cpp's cursors do); its bodies are
	// wol/wdtvectors.cpp's since wave 23w.
	union {
		unsigned char unknown_18[0x18];
		DynamicVectorClass<rc_ptr<Conflict>> Conflicts; // +0x18
	};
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
