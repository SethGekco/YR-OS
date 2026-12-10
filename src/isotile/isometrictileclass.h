#pragma once

#include "object/objectclass.h"

class IsometricTileTypeClass;

// A placed tile object (YRpp IsometricTileClass.h): an ObjectClass of 0xB0
// bytes with its type behind ObjectClass's fields. The vtable (0x7EC258)
// is ObjectClass's but for the slots declared here. The first slots were
// converted in wave 16b (lower range), the constructor and the class array
// in wave 17a, the destructor, Mark, Limbo, Unlimbo, GetType and DrawIt in
// wave 24a.
//
// A tile is only a vehicle for writing a tile type into the map's cells:
// Mark(Down) (or ChangeRedraw) of a tile whose type has a picture writes
// the type's cells into the map and then deletes the tile (see Mark).
class IsometricTileClass : public ObjectClass
{
public:
	IsometricTileClass() = default;
	explicit IsometricTileClass(NoInit tag) : ObjectClass(tag) {}

	// A tile of the type `typeIndex` (IsometricTileTypeClass::Array, not
	// checked). Unless `mapCoords` is the zero cell (the word pair at
	// 0xAA06D0) it is put at the cell's centre on the ground (InLimbo
	// cleared, SetLocation, Mark(Down)) before it is appended to Array
	// (when the vector takes it). Quirk kept: Mark(Down) is this class's
	// own (slot 73), which deletes a tile whose type has a picture once it
	// wrote the cells, so such a tile is freed inside its constructor and
	// Array (and the caller) get the freed address. Nothing reads Array
	// but the tiles' own removal search, which only compares addresses.
	IsometricTileClass(int typeIndex, CellStruct const & mapCoords);

	// Slot 8 (+0x20), the destructor (0x543B10 deleting; the plain one at
	// 0x543880 is not in the ledger): the pointer announced as expired
	// (AnnounceExpiredPointer, removed), in a running game a tile not in
	// limbo taken off the map as Limbo does (the same steps inline), Type
	// cleared, the tile removed from Array and from the invalid-type
	// notification list (PointerExpiredNotification::NotifyInvalidType,
	// which ObjectClass's constructor put it on; ~ObjectClass searches it
	// once more), then ~ObjectClass.
	~IsometricTileClass() override;

	// Slot 34 (+0x88): Type (+0xAC).
	ObjectTypeClass * GetType() const override;

	// Slot 53 (+0xD4): in a running game (Game::IsActive) and out of limbo:
	// deselected (slot 84), gone for good (slot 55, Disappear(true)),
	// marked up (slot 73), InLimbo set and NeedsRedraw cleared; true.
	// False otherwise. ObjectClass::Limbo is not called.
	bool Limbo() override;

	// Slot 54 (+0xD8): InLimbo cleared, the position stored (slot 109) and
	// the answer of Mark(Down) (slot 73). `facing` is not read; nothing is
	// checked (not the game, not the cell, not limbo).
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 69 (+0x114): nothing is drawn (`ret 8`).
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override;

	// Slot 73 (+0x124): false without a picture (slot 27: the type's tile
	// file) or when ObjectClass::Mark refuses. Otherwise, for every cell
	// of the type (CellsAcross by CellsDown, from the tile's cell, slot
	// 110) that is legal on the map and present in the file:
	// - Up: a map cell that shows this type's cell (IsoTileTypeIndex the
	//   type's ArrayIndex, SubTileIndex the cell's number) loses it
	//   (0xFFFF, 0) and its Level goes down by the cell's height (+0x28);
	// - Down or ChangeRedraw: the map cell gets the type and the cell's
	//   number (the clear tile, IsometricTileTypeClass::ClearTile, gives
	//   0xFFFF and 0) and its SlopeIndex (GetRampKind); in either slope
	//   set (SlopeSetPieces, SlopeSetPieces2) piece 5 at cells 0, 3, 6, 9
	//   becomes cell 0 of RampBase + 1 (MMRampBase + 1) and piece 8 at
	//   cells 0 to 3 cell 0 of RampBase (MMRampBase); the smudge goes
	//   (-1, 0); an overlay of the types 0x1B to 0x25 clears flag 0x20000
	//   and deletes the first animation of the overlay type's CellAnim at
	//   the cell's centre + (0x180, 0x180); the overlay goes (-1, 0); the
	//   Level goes up by the cell's height; the cell and its neighbours
	//   north, east, south and west set up their LATs (SetupLAT);
	// - every mark: the cell's attributes are recalculated
	//   (RecalcAttributes(-1)).
	// Then, for Down and ChangeRedraw, IsOnMap is cleared and the tile
	// deletes itself (slot 8). True.
	bool Mark(MarkType mark) override;

	// Every tile made (YRpp's name).
	static DynamicVectorClass<IsometricTileClass *> Array; // 0x87F750

	// Slot 11 (+0x2C).
	// gamemd 0x543AA0 IsometricTileClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Isotile; }

	// Slot 12 (+0x30): the saved image's size.
	// gamemd 0x543A90 IsometricTileClass::Size() const
	int Size() const override { return 0xB0; }

	// Slot 3 (+0x0C): {0E272DC0-9C0F-11D1-B709-00A024DDAFD1}; 0x80004003
	// (E_POINTER) for a null `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): ObjectClass::Load; on success the loading
	// constructor runs in place (ObjectClass's, 0x5F3B50: the vtables
	// only) and Type is swizzled. The result of ObjectClass::Load either
	// way.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's Internal_Save, called directly; 0
	// for any success.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: ObjectClass's image, then Type as an id (an id
	// until swizzled on the way back).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	IsometricTileTypeClass * Type = nullptr; // +0xAC
};
