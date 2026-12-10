#pragma once

#include "object/objectclass.h"
#include "runtime/vectorclass.h"
#include "stage/stageclass.h"
#include "terraintype/terraintypeclass.h"

class CCINIClass;
class ConvertClass;
struct IStream;

// A terrain object (tree, rock): an ObjectClass followed by its type. The
// destructor, ReceiveDamage, Update, the scenario section and Load are in
// src/terrain/terrainlogic.cpp; the default constructor the class factory
// uses (0x71BDF0) is not converted (this one is the loading path's and
// the tests'). Names from YRpp's TerrainClass.h.
class TerrainClass : public ObjectClass
{
public:
	// Every terrain object: the DynamicVectorClass<TerrainClass*> at
	// 0xA8E988, bound to the generated initial value.
	static DynamicVectorClass<TerrainClass *> & Array; // 0xA8E988

	// The tests' doubles. The executable's argument-free constructor, the
	// one its class factory makes a saved game's terrain objects with, is
	// ConstructNoInit.
	TerrainClass() = default;

	// 0x71BDF0, the class factory's constructor (CreateInstance 0x6BF390)
	// run over an object the C++ default constructor made (ObjectClass's
	// part, 0x5F3900, ran there): the animation stage at 0 with its timer
	// started now, no type, not burning or crumbling, the rectangle
	// zeroed; the object joins Array and TargetIndex under the id it has
	// (IndexClass::Add_Index inlined; a table that cannot grow leaves it
	// out). No id is made.
	void ConstructNoInit();

	// A terrain object of `type` (its Strength the health, unchecked): the
	// animation stage at 0 with its timer started now, not burning or
	// crumbling, an id. Placed at the centre of `cell` (height 0, facing
	// 0) unless it is the zero cell (the CellStruct at 0xB0ECF0); when that
	// fails it is uninitialized at once. Then the animation timer is
	// started again, the object joins Array and the target index.
	TerrainClass(TerrainTypeClass * type, CellStruct const & cell);

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save) and its answer,
	// nothing else.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14): the object leaves TargetIndex under the id it has
	// before the read; ObjectClass's Load (a failure is answered as it
	// is); it joins TargetIndex under the loaded id and its type is
	// swizzled. ObjectClass's answer.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Not game functions: the fields at their offsets in the saved image
	// (see AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 8 (+0x20): the object is announced as gone
	// (AnnounceExpiredPointer, removed) and leaves Array; in a game an
	// object with a type is flagged alive (quirk kept) and leaves the map
	// (TerrainClass::Limbo, called directly); it leaves TargetIndex; then
	// ObjectClass's destructor.
	~TerrainClass() override;

	// Slot 23 (+0x5C): ObjectClass's Update; an animated type standing
	// still starts its animation (stage 0, AnimationRate) when a draw's
	// absolute value modulo 1,000,000, times 1e-06, is below
	// AnimationProbability. Then the stage counter's step: nothing changes
	// (HasChanged cleared) while its timer runs or its rate is 0; else
	// the stage advances and the timer restarts. A crumbling object at
	// its shape's last frame is gone (slot 62); an animated ore-spawning
	// type half way through its shape stands still again (stage 0, rate
	// 0) and the cell under it spreads ore (CellClass::SpreadTiberium,
	// forced).
	void Update() override;

	// (?) The scenario's [Terrain] section: each entry with a value (read
	// into 128 bytes) names a terrain type (TerrainTypeClass::
	// FindOrAllocate) placed at the cell its key numbers (X + Y * 1000
	// from NewINIFormat 4, else X + Y * 128) by the TerrainClass
	// constructor. The INI's section cache is reset first. Named by
	// behavior.
	static void Read_INI(CCINIClass & ini);

	// (?) [Terrain] written afresh: every terrain object in Array that is
	// out of limbo and alive, keyed by its cell's number (X + Y * 1000),
	// valued by its type's ID. Named by behavior.
	static void Write_INI(CCINIClass & ini);

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x71D2F0 TerrainClass::Size() const
	int Size() const override { return 0xE0; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// 0x71D300: mov eax, 0x24.
	// gamemd 0x71D300 TerrainClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Terrain; }

	// Slot 34 (+0x88): the terrain type.
	// gamemd 0x71D150 TerrainClass::GetType() const
	ObjectTypeClass * GetType() const override { return Type; }

	// Slot 10 (+0x28): ObjectClass's handling, then a dead type is forgotten.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): ObjectClass's words, then the type's kind and id,
	// the burning and crumbling flags and the first two words of the
	// rectangle at +0xD0.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 53 (+0xD4): a terrain object on the map first gives back the
	// blocked-neighbour counts Unlimbo added around its cell and clears
	// the object bit (0x40) of the occupation flags of the cell under
	// Location. Then ObjectClass's Limbo (its answer is this one's), the
	// cell's attributes worked out again (RecalcAttributes(-1)) and, out of
	// scenario start-up, the map's zones and subzones redone around the
	// cell and the radar told.
	bool Limbo() override;

	// Slot 54 (+0xD8): ObjectClass's body; when that worked, each of the
	// eight cells around the one under `coords` counts one more blocked
	// neighbour, the words at +0xD8/+0xDC take where the object is drawn
	// in map pixels (the client position of GetRenderCoords plus the
	// view's corner), and ore under the object goes (a cell whose overlay
	// type is Tiberium loses its overlay).
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 60 (+0xF0): the twin of slot 61: sets the type's occupation
	// bits (Temperate or Snow by the theater: 1 -> 0x4, 2 -> 0x8, 4 ->
	// 0x10) in the ground flags of the cell under `coords`.
	void MarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 61 (+0xF4): clears the type's occupation bits (Temperate or
	// Snow, by the scenario's theater: 1 -> 0x4, 2 -> 0x8, 4 -> 0x10) from
	// the ground flags of the cell under `coords` (MapClass::GetCellAt).
	void UnmarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 73 (+0x124): ObjectClass's Mark; when that did something the
	// object leaves its cell's contents (Up) or joins them (Down,
	// ChangeRedraw), where it also notes again where it is drawn, as
	// Unlimbo does (+0xD8, +0xDC). True then.
	bool Mark(MarkType mark) override;

	// Slot 75 (+0x12C): the rectangle the object is drawn in, in view
	// pixels: the bounds of the shape's first frame joined with those of
	// its middle frame (Frames / 2; Drawing::Union with its extra pixel),
	// moved by half the shape's width and height up and left of the point
	// Unlimbo noted (the last two words of the rectangle at +0xD0, map
	// pixels) less the view's corner. An object without a shape
	// (ObjectClass::GetImage) answers the empty rectangle. The original
	// reads the tactical view unchecked; without one the corner is (0, 0)
	// here. tests/fakes.h keeps its recorder; the body is tested by its
	// qualified name.
	RectangleStruct * GetRenderDimensions(RectangleStruct * result) override;

	// Slot 65 (+0x104): draws the object when it needs it. Unless the
	// game has no window or is in Armageddon mode, only an object that is
	// on the map, not in limbo and either flagged for a redraw or
	// `force`d goes on. NeedsRedraw is cleared and `*bounds` becomes its
	// overlap with the battlefield's rectangle (Drawing::Intersect). When
	// the object's render rectangle (slot 75, moved by the battlefield's
	// corner) meets that, the object is drawn (slot 69) at its render
	// position on the screen (slot 43 through CoordsToClient), moved left
	// and up by what `bounds` starts beyond the battlefield's corner;
	// true then. `unknown` is not read. tests/fakes.h keeps its recorder;
	// the body is tested by its qualified name.
	bool DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown) override;

	// Slot 69 (+0x114): draws the tree at `location` within `bounds` on
	// DSurface::Temp, then (with TechnoClass::DrawShadows) its shadow, the
	// frame half the shape's frame count further on. The frame: an
	// animated type's stage; a crumbling object's stage plus one; frame 1
	// below 2 health; else 0. Raised by the object's height
	// (TacticalClass::AdjustForZ), through the cell's light (made first
	// when the cell has none) at its terrain brightness; a type that
	// spawns ore goes through TiberiumPalette at the cell's normal
	// brightness, 16 pixels higher. Flags 0x2E00 when animated or
	// crumbling, else 0x4E00; the shadow the same plus 1, through the
	// cell's light at brightness 1000. Nothing without a shape.
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override;

	// Slot 70 (+0x118): DrawIt's drawing for a second pass: the frame is
	// the stage plus one while crumbling, else 0 (neither the animated
	// type nor the health counts), flags 0xE00 and 4 depth units closer
	// (the shadow: 0x601, 2 closer); the rest as DrawIt.
	void DrawAgain(Point2D const & location, RectangleStruct const & bounds) const override;

	// (?) 0x87F6BC, YRpp FileSystem::GRFTXT_TIBERIUM_PAL: the palette an
	// ore-spawning tree is drawn through. Lives here until the file
	// system's globals have a home (MERGE).
	static ConvertClass * TiberiumPalette;

	// Slot 91 (+0x16C): only a warhead that hurts wood (Wood) harms a type
	// that is not Immune (else Unaffected, as for no warhead). Then
	// ObjectClass's ReceiveDamage, whose answer is this one's; when that
	// kills the object, an ore-spawning type bursts (the damage animation
	// C4Warhead makes for 100 points on its ground, then 100 points of
	// C4Warhead around it), a burning one lets its fire animations end
	// (AnimClass::EndAnimsFollowing), else it starts to crumble (stage
	// 0, rate 2) unless it is already; then its rectangle is redrawn and
	// it disappears for good (slot 55) and is gone (slot 62).
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override;

	// Slot 94 (+0x178): sets a wooden tree (type Armor 6, not
	// SpawnsTiberium) on fire unless it burns or crumbles already: one of
	// the first two RulesClass::TreeFire animations (a scenario draw, its
	// low bit) at the object's position 0x50 leptons up, looping 255
	// times (flags 0x600), owned by the object and drawn 20 lower
	// (ZAdjust -= 0x14); IsBurning is set and the answer is true. False
	// otherwise. Quirk kept: the TreeFire list is not checked for two
	// entries.
	bool Ignite() override;

	// Slot 95 (+0x17C): a burning object stops burning; when it is not
	// crumbling already and has no Health left, it disappears for good
	// (slot 55), is marked Change (slot 73) and, when it still is not
	// crumbling, starts to: IsCrumbling set, the stage at 0 and its timer
	// started now for 2 frames at rate 2.
	void Extinguish() override;

	// (?) 0x71C8E0, no caller: Extinguish's start of the fall on its own:
	// unless already crumbling, IsCrumbling set, the stage's timer started
	// now for 2 frames at rate 2 and the stage at 0 (the timer's Clock
	// word gets a stack word in the executable and is left alone here).
	// Named by behavior.
	void StartCrumbling();

	// Slot 107 (+0x1AC): whether the object fits at `destination`: each
	// foundation cell (slot 66, offsets from destination's MapCoords up to
	// the (0x7FFF, 0x7FFF) end, 16-bit sums) must be able to hold it
	// (CellClass::CanThisExistHere, speed type 5 for a WaterBound type,
	// else 1, no building type, no house); 7 at the first that cannot, 0
	// when all can. The other arguments are not read.
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override;

	StageClass Animation;              // +0xAC  YRpp's name (a ProgressTimer there)
	TerrainTypeClass * Type = nullptr; // +0xC8
	bool IsBurning = false;            // +0xCC  the terrain object has been ignited
	bool IsCrumbling = false;          // +0xCD  finish the animation, then go
	RectangleStruct unknown_rect_D0{}; // +0xD0  YRpp's name; zero from the constructor. Unlimbo and Mark keep a point in its last two words (+0xD8, +0xDC)
};
