#include "alphashape/alphashapeclass.h"

#include "graphics/shpstruct.h"
#include "object/objectclass.h"
#include "object/pointerexpirednotification.h"
#include "types/objecttypeclass.h"

DynamicVectorClass<AlphaShapeClass *> AlphaShapeClass::Array;
unsigned char AlphaShapeClass::BlendTable[0x10000];
bool AlphaShapeClass::BlendTableBuilt = false;

// gamemd 0x420E70 AlphaShapeClass::PointerExpired(AbstractClass *, bool)
void AlphaShapeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (object == AttachedTo) {
		IsObjectGone = true;
	}
}

// gamemd 0x420960 AlphaShapeClass::AlphaShapeClass(ObjectClass*, int, int)
AlphaShapeClass::AlphaShapeClass(ObjectClass * object, int x, int y)
	: AttachedTo(object)
{
	// The type's AlphaImage, read through the object's GetType (slot 34)
	// without a null check on either.
	SHPStruct * const image = object->GetType()->AlphaImage;
	AlphaImage = image;
	Rect.X = x;
	Rect.Y = y;
	Rect.Width = image->Width;
	Rect.Height = image->Height;
	Array.AddItem(this); // both inlined in the original
	PointerExpiredNotification::NotifyInvalidObject.Array.AddItem(this);
	if (!BlendTableBuilt) {
		BlendTableBuilt = true;
		for (int index = 0; index < 0x10000; ++index) {
			// The high byte times the low byte over 127, clamped. (The
			// original's sign fix-ups never fire for these indices.)
			int value = ((index >> 8) * (index & 0xFF)) / 0x7F;
			if (value < 0) {
				value = 0;
			} else if (value > 0xFF) {
				value = 0xFF;
			}
			BlendTable[index] = static_cast<unsigned char>(value);
		}
	}
}
