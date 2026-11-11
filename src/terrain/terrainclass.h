#pragma once

#include "object/objectclass.h"
#include "terraintype/terraintypeclass.h"

struct IStream;

// A terrain object (tree, rock): an ObjectClass followed by its type. Only
// the kind, the type and the slots converted so far are declared; the rest
// of its methods (0x71B000-0x71E000) are not converted yet, and it stays
// abstract (Mark pure). Names from YRpp's TerrainClass.h.
class TerrainClass : public ObjectClass
{
public:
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

	// Slot 53 (+0xD4). Pure: TerrainClass's body (0x71C930) is not
	// converted.
	bool Limbo() override = 0;

	// Slot 54 (+0xD8): ObjectClass's body; when that worked, each of the
	// eight cells around the one under `coords` counts one more blocked
	// neighbour, the words at +0xD8/+0xDC take where the object is drawn
	// in map pixels (the client position of GetRenderCoords plus the
	// view's corner), and ore under the object goes (a cell whose overlay
	// type is Tiberium loses its overlay).
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 61 (+0xF4): clears the type's occupation bits (Temperate or
	// Snow, by the scenario's theater: 1 -> 0x4, 2 -> 0x8, 4 -> 0x10) from
	// the ground flags of the cell under `coords` (MapClass::GetCellAt).
	void UnmarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 73 (+0x124). Pure: TerrainClass's body (0x71BFB0) moves the
	// object through MapClass::RemoveContentAt (0x5687F0) and AddContentAt
	// (0x5683C0), not converted.
	bool Mark(MarkType mark) override = 0;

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

	// Slot 91 (+0x16C). Pure: TerrainClass's body (0x71B920) waits for
	// the AnimClass constructor and MapClass::DamageArea.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override = 0;

	TerrainTypeClass * Type = nullptr; // +0xC8
	bool IsBurning = false;            // +0xCC  the terrain object has been ignited
	bool IsCrumbling = false;          // +0xCD  finish the animation, then go
	RectangleStruct unknown_rect_D0{}; // +0xD0  YRpp's name; zero until the unconverted constructor (MERGE). Unlimbo keeps a point in its last two words (+0xD8, +0xDC)
};
