#pragma once

#include "object/objectclass.h"

class IsometricTileTypeClass;

// A placed tile object (YRpp IsometricTileClass.h): an ObjectClass of 0xB0
// bytes with its type behind ObjectClass's fields. The vtable (0x7EC258)
// is ObjectClass's but for the slots declared here and the destructor
// (0x543B10, not converted). The slots below were converted in wave 16b
// (lower range), the constructor and the class array in wave 17a.
class IsometricTileClass : public ObjectClass
{
public:
	IsometricTileClass() = default;
	explicit IsometricTileClass(NoInit tag) : ObjectClass(tag) {}

	// A tile of the type `typeIndex` (IsometricTileTypeClass::Array, not
	// checked). Unless `mapCoords` is the zero cell (the word pair at
	// 0xAA06D0) it is put at the cell's centre on the ground (InLimbo
	// cleared, SetLocation, Mark(Down)) before it is appended to Array
	// (when the vector takes it).
	IsometricTileClass(int typeIndex, CellStruct const & mapCoords);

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
	long GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): ObjectClass::Load; on success the loading
	// constructor runs in place (ObjectClass's, 0x5F3B50: the vtables
	// only) and Type is swizzled. The result of ObjectClass::Load either
	// way.
	long Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's Internal_Save, called directly; 0
	// for any success.
	long Save(IStream * stream, int clearDirty) override;

	// Not game functions: ObjectClass's image, then Type as an id (an id
	// until swizzled on the way back).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	IsometricTileTypeClass * Type = nullptr; // +0xAC
};
