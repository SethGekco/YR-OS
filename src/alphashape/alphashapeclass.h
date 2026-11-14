#pragma once

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

class ObjectClass;
struct SHPStruct;

// The alpha-light shape an object casts (YRpp AlphaShapeClass.h), an
// AbstractClass (0x24 bytes) followed by the attachment, 0x40 bytes in
// all. Only the fields the converted functions touch are declared.
class AlphaShapeClass : public AbstractClass
{
public:
	// Attaches the object's type's AlphaImage to `object`, placed at (x, y)
	// with the image's size, and registers in the two lists (the alpha
	// shapes', and the objects told of expired ObjectClass pointers); the
	// first construction also builds the blend table.
	AlphaShapeClass(ObjectClass * object, int x, int y);

	// Leaves the alpha shapes' list and the objects told of expired
	// ObjectClass pointers (the searches and removals inlined).
	~AlphaShapeClass() override;

	// Slots 5 and 6 (+0x14, +0x18), IPersistStream: the address and the
	// 0x40-byte image (AbstractClass::Internal_Load / Internal_Save);
	// after a load the attached object is swizzled and the image pointer
	// dropped (fetched again from the type). Both answer Internal_*'s
	// result, a failure as it is (Save turns any success into 0).
	long Load(IStream * stream) override;
	long Save(IStream * stream, int clearDirty) override;
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// gamemd 0x420D80 AlphaShapeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::AlphaShape; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x40).
	// gamemd 0x420D90 AlphaShapeClass::Size() const
	int Size() const override { return 0x40; }

	// Slot 13 (+0x34): the base's values, then the rectangle's four.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// Slot 10 (+0x28): the attached object going away marks the shape as
	// orphaned.
	void PointerExpired(AbstractClass * object, bool removed) override;

	ObjectClass * AttachedTo = nullptr;  // +0x24
	RectangleStruct Rect{};              // +0x28  where the shape is drawn: the position and the image's size
	SHPStruct * AlphaImage = nullptr;    // +0x38
	bool IsObjectGone = false;           // +0x3C

	// Every alpha shape (YRpp: Array, the DynamicVectorClass at 0x88A0F0).
	static DynamicVectorClass<AlphaShapeClass *> Array;

	// (?) The blend table at 0x88A118, 64K bytes indexed by (pixel << 8 |
	// alpha): pixel * alpha / 127, held to 0..255. Built by the first
	// constructor call (the flag at 0x89A134). Named by behavior.
	static unsigned char BlendTable[0x10000];
	static bool BlendTableBuilt;
};
