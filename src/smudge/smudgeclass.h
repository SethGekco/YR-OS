#pragma once

#include "object/objectclass.h"
#include "runtime/vectorclass.h"

class SmudgeTypeClass;

// A smudge being laid (YRpp SmudgeClass.h): an ObjectClass (0xAC bytes)
// and its type, 0xB0 bytes in all. The object only carries the smudge to
// the map: marking it down writes the type into the cells and removes the
// object again. The vtable (0x7F32FC) is ObjectClass's 122 slots with
// nine entries of its own: 3, 5, 6, 8, 11, 12, 34, 69 and 73.
//
// Not converted: Load (slot 5, 0x6B4EA0; AbstractClass's answer 0
// meanwhile).
class SmudgeClass : public ObjectClass
{
public:
	// Every smudge object: the DynamicVectorClass<SmudgeClass*> at
	// 0xA8B1E0. MERGE: defined here by value until tools/initializers.py
	// generates the global (it skipped it while the class did not exist).
	static DynamicVectorClass<SmudgeClass *> Array;

	// (?) The third constructor argument while the constructor puts the
	// smudge on the map, -1 otherwise (0x83FFD8). Nothing in the
	// executable reads it. Named after OverlayClass's twin.
	static int PlacingOwnerIndex;

	// The loading path: nothing but ObjectClass's construction.
	SmudgeClass() = default;

	// A smudge of `type`: a new unique id, appended to Array; unless
	// `coords` are the zero coordinates (0xB0B728) it is put on the map
	// there (ObjectClass::Unlimbo, facing 0), with PlacingOwnerIndex
	// holding `ownerIndex` meanwhile. A smudge that could not be placed
	// is removed again (ObjectClass::UnInit, called directly; the index
	// then keeps `ownerIndex`: quirk kept).
	SmudgeClass(SmudgeTypeClass * type, CoordStruct const & coords, int ownerIndex);

	// Slot 8 (+0x20), the deleting destructor with the body inline: the
	// object is announced as gone and leaves Array; while the game runs
	// (Game::IsActive) it is taken off the map (ObjectClass::Limbo,
	// called directly); the type is forgotten; then ObjectClass's
	// destructor.
	~SmudgeClass() override;

	// Slot 3 (+0x0C), IPersist: the class id
	// {0E272DC5-9C0F-11D1-B709-00A024DDAFD1}; E_POINTER without `id`.
	long GetClassID(ClassID * id) const override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save) and its answer,
	// nothing else.
	long Save(IStream * stream, int clearDirty) override;

	// Slot 11 (+0x2C). 0x6B4F40: mov eax, 0x1D.
	// gamemd 0x6B4F40 SmudgeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Smudge; }

	// Slot 12 (+0x30): the object's size, 0xB0 bytes.
	// gamemd 0x6B4F30 SmudgeClass::Size() const
	int Size() const override { return 0xB0; }

	// Slot 34 (+0x88): the smudge's type.
	ObjectTypeClass * GetType() const override;

	// Slot 69 (+0x114): a smudge object draws nothing (0x6B4F90 is a bare
	// return).
	// gamemd 0x6B4F90 SmudgeClass::DrawIt(Point2D const *, RectangleStruct const *) const
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override
	{
		(void)location;
		(void)bounds;
	}

	// Slot 73 (+0x124): ObjectClass's Mark; false when that refuses or
	// the mark is neither Down nor ChangeRedraw. Else the type is written
	// into the cells from the object's cell on (SmudgeTypeClass::PlaceAt)
	// - during scenario setup (Unsorted::ScenarioInit above 0) or in
	// Armageddon mode without asking, otherwise only where
	// CanPlaceHere(cell, true) allows - and the object, its work done, is
	// flagged off the map (IsOnMap false) and removed (UnInit, slot 62).
	// True then.
	bool Mark(MarkType mark) override;

	// Slot 91 (+0x16C). MERGE: SmudgeClass's vtable holds ObjectClass's
	// entry (0x5F5390), which is not converted and pure on ObjectClass.
	// SmudgeTypeClass makes smudge objects (CreateObject, the random
	// creators), so the class stays concrete: until that body exists a
	// smudge object takes no damage (nothing is changed, the answer is
	// Unaffected). Invented behavior, as for OverlayClass.
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override
	{
		(void)damage; (void)distance; (void)warhead; (void)attacker;
		(void)ignoreDefenses; (void)preventPassengerEscape; (void)attackingHouse;
		return DamageState::Unaffected;
	}

	// Not game functions: AbstractClass's image plus the type's id at
	// +0xAC. (ObjectClass packs nothing of its own yet: MERGE.)
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	SmudgeTypeClass * Type = nullptr; // +0xAC
};
