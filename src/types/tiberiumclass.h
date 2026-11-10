#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "runtime/vectorclass.h"

class AnimTypeClass;
class OverlayTypeClass;

// An ore type ([Tiberiums] in rulesmd.ini): an AbstractTypeClass followed
// by the ore keys. Only the field StorageClass::GetTotalValue reads is
// declared; name from YRpp's TiberiumClass.h. The INI constructor is not
// converted yet (MERGE); the default constructor is the loading path (see
// AbstractTypeClass()).
class TiberiumClass : public AbstractTypeClass
{
public:
	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x7236E0 TiberiumClass::Size() const
	int Size() const override { return 0x128; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Slot 7 (+0x1C), IPersistStream: AbstractClass's answer plus four
	// bytes for each debris animation and four for their count. The sum is
	// added to the low half of `size` only (no carry into the high half).
	long GetSizeMax(unsigned long long * size) const override;

	// Slot 10 (+0x28): `object` has died. It is taken out of the debris
	// list (every entry that is it) and forgotten as the image. `removed`
	// is not read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// gamemd 0x7236F0 TiberiumClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Tiberium; }

	// Slot 16 (+0x40).
	// gamemd 0x723700 TiberiumClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	int ArrayIndex = -1;  // +0x98

	// Items and Count of the DynamicVectorClass<TiberiumClass*>
	// TiberiumClass::Array at 0xB0F4E8 (MERGE when the vector exists); the
	// storage code indexes it by Tiberium type.
	static TiberiumClass ** ArrayItems;  // 0xB0F4EC
	static int ArrayCount;               // 0xB0F4F8

	int Value = 0;  // +0xB8 credits per unit of ore
	DynamicVectorClass<AnimTypeClass *> Debris;  // +0xC4  YRpp TypeList (Items +0xC8, Count +0xD4)
	OverlayTypeClass * Image = nullptr;  // +0xE0  the first of the ore's overlay types
	int NumFrames = 0;                   // +0xE4
	int NumImages = 0;                   // +0xE8  overlay types from Image on that are this ore
	int NumSlopes = 0;                   // +0xEC  the slope overlays after them
};
