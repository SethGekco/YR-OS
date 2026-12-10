#pragma once

#include "object/objectclass.h"
#include "runtime/vectorclass.h"

class CCINIClass;
class OverlayTypeClass;

// An overlay placed on a cell (YRpp OverlayClass.h): an ObjectClass
// followed by its type. The vtable (0x7EF3D4) has ObjectClass's 122
// slots; the kind, the type, the constructor, Unlimbo, Mark, Load, Save
// and the destructor are declared: its other methods (0x5FC570-0x5FE000)
// are not all converted, so a slot it overrides in the executable that is
// not declared here still runs ObjectClass's body.
class OverlayClass : public ObjectClass
{
public:
	// Every overlay object, in creation order: the
	// DynamicVectorClass<OverlayClass*> at 0xA8EC50.
	static DynamicVectorClass<OverlayClass *> & Array; // 0xA8EC50

	// (?) The house index the overlay being placed by the constructor is
	// for, -1 outside it (0x8333BC). Only Mark reads it: any value but -1
	// makes a wall's cell take the display's placing house
	// (DisplayClass::CurrentBuildingOwnerArrayIndex).
	static int PlacingOwnerIndex;

	// The loading path: nothing but ObjectClass's construction.
	OverlayClass() = default;

	// An overlay of `type`: a new unique id (AbstractClass::Create_ID),
	// appended to Array; unless `mapCoords` is the zero cell (the
	// CellStruct at 0xAC1528) it is put on the map at the middle of that
	// cell at height 0 (Unlimbo below), with PlacingOwnerIndex holding
	// `ownerIndex` meanwhile and -1 afterwards.
	OverlayClass(OverlayTypeClass * type, CellStruct const & mapCoords, int ownerIndex);

	// Every pointer to the overlay is announced expired
	// (AnnounceExpiredPointer, removed too), the overlay leaves Array and,
	// while a game runs (Game::IsActive), the map (ObjectClass::Limbo,
	// called directly); Type is cleared before ObjectClass's destructor.
	~OverlayClass() override;

	// Slot 5 (+0x14), IPersistStream: ObjectClass's part (ObjectClass::
	// Load); on success Type is handed to the swizzle manager. The answer
	// is ObjectClass's.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass::Internal_Save and its answer
	// unchanged.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: ObjectClass's image and Type at +0xAC as the
	// four bytes a saved game holds (see AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 54 (+0xD8): false when the cell under `coords` (each
	// coordinate divided by 256 toward zero; MapClass::GetCellAt) holds a
	// terrain object (CellClass::GetTerrain(false)); else ObjectClass's
	// body.
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 73 (+0x124): ObjectClass's Mark first (false ends it); only
	// putting down (Down, ChangeRedraw) goes on, else false. The overlay
	// writes itself into the cell under it and is then gone (UnInit): the
	// overlay object never stays. Nothing but type 0xB2 goes on a cell
	// with a SlopeIndex above 4 (false). By type index: 0x18 / 0x19 lay a
	// concrete bridge (LayBridge 0 / 6), 0xED / 0xEE a wood one
	// (LayWoodBridge), each intact; 0xA7 on a cell fit for a vein hole
	// (VeinholeMonsterClass::IsCellEligibleForVeinHole) puts 0xB2 round it
	// and 0xA7 on it (data 0) and makes the monster; 0x7E outside scenario
	// set-up grows veins (GrowVeins). Otherwise: a railroad type (Land 9)
	// is written with data 0; a wall needs the cell to take it
	// (CanThisExistHere, speed type 1; else UnInit and false), is written
	// with data 0, joins its neighbours (UpdateWallConnections), redoes
	// the zones outside set-up, takes the placing house while
	// PlacingOwnerIndex is set, and each of the eight neighbours counts
	// one more blocked neighbour; a bridge head (0x7A..0x7D concrete,
	// 0xE9..0xEC wood) lays three head pieces where three cells are free
	// and, when the matching head lies ahead, the span between them (three
	// cells wide, random pieces of the axis's four); anything else is
	// written when the cell is clear for it (IsClearToMove on a bridge
	// too: the rules' water crate image with speed type 5, the two other
	// crate images with 1, the others with 1 ignoring infantry and
	// vehicles, 0x66 also not on a SlopeIndex above 4; always in set-up)
	// and no Overrides overlay lies there: data 0 (bridges keep theirs),
	// 1 and AdjustTiberium for ore, 0xFF for a crate. A type with a
	// CellAnim plays it at the middle of the cell (loop once, flags
	// 0x600), lit like the ore under it. In every case but the early
	// falses the cell's attributes are redone (RecalcAttributes -1),
	// IsOnMap cleared, InLimbo set, UnInit called and true answered.
	bool Mark(MarkType mark) override;

	// Slot 3 (+0x0C), IPersist: the class id
	// {0E272DC7-9C0F-11D1-B709-00A024DDAFD1}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// gamemd 0x5FDF50 OverlayClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Overlay; }

	// Slot 12 (+0x30): the object's size, 0xB0 bytes.
	// gamemd 0x5FDF00 OverlayClass::Size() const
	int Size() const override { return 0xB0; }

	// Slot 34 (+0x88): the overlay type.
	ObjectTypeClass * GetType() const override;

	// Slot 69 (+0x114): an overlay is drawn by its cell; nothing here
	// (ret 8).
	// gamemd 0x5FDF60 OverlayClass::DrawIt(Point2D *, RectangleStruct *) const
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override
	{
		(void)location;
		(void)bounds;
	}

	// Slot 70 (+0x118): the overlay's picture at `location`, frame 0,
	// centred and depth-tested (flags 0xE00) on DSurface::Temp within
	// `bounds`, 2 + AdjustForZ(the ground height under it) nearer the
	// viewer. The point is moved down by the view's top (DSurface::
	// ViewBounds.Y, not its left) and by GetDrawOffset's Y for the type.
	// - Tiberium: the first image of the ore type GetTiberiumType names
	//   (its first overlay type's picture, else the type's CellAnim's)
	//   through the ore colour scheme's light, brightness 1000;
	// - veins: the type's picture (38 pixels higher for type 0xA7) through
	//   the current player's colour scheme light at the brightness of the
	//   cell under it (Intensity_Terrain);
	// - otherwise the type's picture through the cell's own light
	//   (LightConvert) at its brightness. The cell is the one under the
	//   overlay when that is legal, else the one TacticalClass::
	//   CoordsToCell finds under the screen point when that is legal, else
	//   (1, MapRect.Width).
	// A type missing from OverlayTypeClass::Array draws nothing (see the
	// body).
	void DrawAgain(Point2D const & location, RectangleStruct const & bounds) const override;

	// The ore type (TiberiumClass ArrayIndex) whose images or slope images
	// include overlay type `overlayIndex`; -1 for no overlay or one that is
	// not Tiberium; 0 (after a debug log) for a Tiberium overlay no ore
	// type claims. A __fastcall free function in the executable (the index
	// in ECX); YRpp lists it here.
	static int GetTiberiumType(int overlayIndex);

	// (?) Where the picture of overlay type `overlayIndex` is drawn
	// relative to its cell's usual spot, in pixels: X always 0; Y -12 for
	// a Tiberium, Wall or Crate type and for the type whose own ArrayIndex
	// is 0x7E, one more up for a type on Railroad land and one more for
	// `overlayIndex` 0x7E. Written to `result`, which is also the answer
	// (CellClass 0x480110, not converted, is the only caller). The index
	// is not checked. A __fastcall free function in the executable (the
	// result in ECX, the index in EDX); named by behavior and kept here
	// beside GetTiberiumType.
	static Point2D * GetDrawOffset(Point2D * result, int overlayIndex);

	// (?) Every cell of the map holding veins (overlay 0x7E) loses them
	// (no overlay, frame 0); the centres among them (frame 0x30 on) are
	// then grown again (CellClass::GrowVeins, where CanVeinsGrowHere),
	// the last found first, which draws the edges afresh around them. The
	// scenario reader (0x686B20) calls it. Named by behavior.
	static void Rebuild_Veins();

	// (?) The scenario's overlays (the INI in ECX; named by behavior): the
	// INI's Reset first. With ScenarioClass::NewINIFormat above 1, a
	// 640 x 400 BSurface (two bytes a pixel) serves as the scratch block:
	// [OverlayPack] (ReadUUBlock, at most its whole buffer) is unpacked
	// through a BufferStraw and an LCWStraw (0x2000-byte blocks), a byte
	// per cell for the 512 x 512 cells (X the faster). A byte read and
	// other than 0xFF is an overlay type index: a type with a picture
	// (slot 39) or a CellAnim, and outside a campaign not a Crate, is
	// placed (a new OverlayClass at the cell, owner -1) where the
	// position is legal (MapClass::CoordinatesLegal); for the bridge
	// overlays 0x18, 0x19, 0xED and 0xEE the cell's OverlayData from
	// before is put back. Then [OverlayDataPack] (at most width x height
	// bytes, without the bytes per pixel) gives each legal cell its
	// OverlayData (0 for a byte not read). Always at the end, with any
	// format: AbstractClass::RemoveAllInactive (the placed overlays are
	// dead once they are marked into their cells).
	static void Read_INI(CCINIClass & ini);

	// (?) The other way (named by behavior): [OVERLAY], [OverlayPack] and
	// [OverlayDataPack] cleared; then each cell's OverlayTypeIndex (its
	// low byte) and OverlayData, 512 x 512 cells (X the faster, as
	// GetCellAt finds them), packed by an LCWPipe (0x2000-byte blocks)
	// into a BufferPipe over DSurface::Alternate's pixels (locked at 0, 0;
	// width x height bytes) and, when any bytes came out, written by
	// WriteUUBlock to [OverlayPack] / [OverlayDataPack]. The pipes are not
	// flushed: the 0x40000 bytes are 32 whole blocks.
	static void Write_INI(CCINIClass & ini);

	OverlayTypeClass * Type = nullptr; // +0xAC
};
