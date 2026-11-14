#pragma once

#include "object/objectclass.h"
#include "runtime/vectorclass.h"
#include "stage/stageclass.h"
#include "terraintype/terraintypeclass.h"

class ConvertClass;
struct IStream;

// A terrain object (tree, rock): an ObjectClass followed by its type. Only
// the kind, the type and the slots converted so far are declared; the rest
// of its methods (0x71B000-0x71E000) are not converted yet, and it stays
// abstract (ReceiveDamage pure). Names from YRpp's TerrainClass.h.
class TerrainClass : public ObjectClass
{
public:
	// Every terrain object: the DynamicVectorClass<TerrainClass*> at
	// 0xA8E988, bound to the generated initial value.
	static DynamicVectorClass<TerrainClass *> & Array;

	// The loading path and the tests.
	TerrainClass() = default;

	// A terrain object of `type` (its Strength the health, unchecked): the
	// animation stage at 0 with its timer started now, not burning or
	// crumbling, an id. Placed at the centre of `cell` (height 0, facing
	// 0) unless it is the zero cell (the CellStruct at 0xB0ECF0); when that
	// fails it is uninitialized at once. Then the animation timer is
	// started again, the object joins Array and the target index.
	TerrainClass(TerrainTypeClass * type, CellStruct const & cell);

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save) and its answer,
	// nothing else. (No class of the chain packs fields of its own yet:
	// MERGE.)
	long Save(IStream * stream, int clearDirty) override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x71D2F0 TerrainClass::Size() const
	int Size() const override { return 0xE0; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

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

	// Slot 91 (+0x16C). Pure: TerrainClass's body (0x71B920) waits for
	// the AnimClass constructor and MapClass::DamageArea.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override = 0;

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
