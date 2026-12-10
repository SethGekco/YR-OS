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

	// (?) What the executable's no-init constructor (0x420C50) does:
	// AbstractClass's (0x4101C0), then the four vtable words: nothing.
	// The C++ object is made by its own constructor first.
	void ConstructNoInit();

	// Slots 5 and 6 (+0x14, +0x18), IPersistStream: the address and the
	// 0x40-byte image (AbstractClass::Internal_Load / Internal_Save);
	// after a load the attached object is swizzled and the image pointer
	// dropped (fetched again from the type). Both answer Internal_*'s
	// result, a failure as it is (Save turns any success into 0).
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;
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
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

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

	// (?) The blend table built whatever the flag says (the flag set
	// first): the out-of-line copy of what the constructors and
	// DeleteOrphans do in line when the flag is clear. No caller in the
	// executable. Named by behavior.
	static void FillBlendTable();

	// The constructor the class factory (0x6C6110) makes a shape to load
	// into with: no object, an empty rectangle and no image; it registers
	// in the same two lists and builds the blend table like the other one.
	AlphaShapeClass();

	// (?) Builds the blend table when it is not built yet, then deletes
	// every shape whose object went away (IsObjectGone), from the last to
	// the first. Called once a frame by LogicClass::Update.
	static void DeleteOrphans();

	// (?) Shades every shape whose object is still there into the alpha
	// buffer, but only inside the 60 by 30 cell diamond whose top-left is
	// `where` and inside `bounds` (both in screen pixels). Each shape's
	// rectangle is placed on the screen (less TacticalClass::TacticalPos,
	// plus the view's corner) and cut by `bounds` and by the 60 by 30 box;
	// the pixels of its image's frame 0 that fall in the cut blend each
	// covered buffer word through BlendTable (image byte << 8 | word),
	// where CellMask is not blank. Quirks kept: the mask starts at the
	// cut's corner and steps 60 less the cut's width a row, while the
	// pixels start where the image begins inside the cut, so an image that
	// does not cover the whole cut reads the mask shifted; the buffer is
	// addressed at the cut's x without taking off the view's x. The
	// __fastcall caller is the tactical view's cell redraw (0x6D3660).
	static void DrawIntoCell(Point2D const & where, RectangleStruct const & bounds);

	// (?) Shades every shape, orphaned or not, into `area` of the alpha
	// buffer (screen pixels), unmasked: as DrawIntoCell without the cell
	// box, the buffer addressed at the cut less the view's corner. A shape
	// without an image (one loaded from a saved game) takes its object's
	// type's AlphaImage first. The rows end at the bottom of `area` or of
	// the image, the columns at the right of `area` or of the image. The
	// caller is the tactical view's area redraw (0x6D71E0).
	static void DrawIntoArea(RectangleStruct const & area);

	// The 60 by 30 cell diamond at 0x7E2B20, a row of 60 bytes after
	// another: ' ' outside the diamond, 0xDB (here '#') inside; only the
	// blanks are tested.
	static char const CellMask[30 * 60 + 1];
};
