#pragma once

#include "object/objectclass.h"
#include "runtime/vectorclass.h"

class OverlayTypeClass;

// An overlay placed on a cell (YRpp OverlayClass.h): an ObjectClass
// followed by its type. The vtable (0x7EF3D4) has ObjectClass's 122
// slots; the kind, the type, the constructor and Unlimbo are declared: its
// other methods (0x5FC570-0x5FE000) are not converted, so every other slot
// it overrides in the executable still runs ObjectClass's body here. That
// includes Mark (slot 73, 0x5FC570), which is where the executable writes
// the overlay into its cell: an overlay made by the constructor is only
// marked down the way a plain object is until that body is converted.
class OverlayClass : public ObjectClass
{
public:
	// Every overlay object, in creation order: the
	// DynamicVectorClass<OverlayClass*> at 0xA8EC50.
	static DynamicVectorClass<OverlayClass *> & Array;

	// (?) The house index the overlay being placed by the constructor is
	// for, -1 outside it (0x8333BC). Only the unconverted Mark (0x5FC570)
	// reads it: any value but -1 makes the cell take the wall owner.
	static int PlacingOwnerIndex;

	// The loading path: nothing but ObjectClass's construction.
	OverlayClass() = default;

	// An overlay of `type`: a new unique id (AbstractClass::Create_ID),
	// appended to Array; unless `mapCoords` is the zero cell (the
	// CellStruct at 0xAC1528) it is put on the map at the middle of that
	// cell at height 0 (Unlimbo below), with PlacingOwnerIndex holding
	// `ownerIndex` meanwhile and -1 afterwards.
	OverlayClass(OverlayTypeClass * type, CellStruct const & mapCoords, int ownerIndex);

	// Slot 54 (+0xD8): false when the cell under `coords` (each
	// coordinate divided by 256 toward zero; MapClass::GetCellAt) holds a
	// terrain object (CellClass::GetTerrain(false)); else ObjectClass's
	// body.
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 3 (+0x0C), IPersist: the class id
	// {0E272DC7-9C0F-11D1-B709-00A024DDAFD1}; E_POINTER without `id`.
	long GetClassID(ClassID * id) const override;

	// gamemd 0x5FDF50 OverlayClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Overlay; }

	// Slot 12 (+0x30): the object's size, 0xB0 bytes.
	// gamemd 0x5FDF00 OverlayClass::Size() const
	int Size() const override { return 0xB0; }

	// Slot 34 (+0x88): the overlay type.
	ObjectTypeClass * GetType() const override;

	// Slot 91 (+0x16C). MERGE: OverlayClass's vtable holds ObjectClass's
	// entry (0x5F5390), which is not converted and pure on ObjectClass.
	// OverlayTypeClass::CreateObject makes overlay objects, so the class
	// stays concrete: until that body exists an overlay object takes no
	// damage (nothing is changed, the answer is Unaffected).
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override
	{
		(void)damage; (void)distance; (void)warhead; (void)attacker;
		(void)ignoreDefenses; (void)preventPassengerEscape; (void)attackingHouse;
		return DamageState::Unaffected;
	}

	// Slot 69 (+0x114): an overlay is drawn by its cell; nothing here
	// (ret 8).
	// gamemd 0x5FDF60 OverlayClass::DrawIt(Point2D *, RectangleStruct *) const
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override
	{
		(void)location;
		(void)bounds;
	}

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

	OverlayTypeClass * Type = nullptr; // +0xAC
};
