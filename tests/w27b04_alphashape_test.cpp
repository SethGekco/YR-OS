// AlphaShapeClass's attaching constructor and its PointerExpired (slot 10).
// Expected values by hand from the disassembly:
// - 0x420960: AbstractClass's constructor, then +0x38, +0x3C cleared and
//   +0x24 the object; the object's GetType (slot 34) asked once, its
//   AlphaImage (+0xAC) kept at +0x38; the rectangle +0x28 .. +0x34 is
//   (x, y, image width, image height), both read with movsx (signed
//   words). Then DynamicVectorClass::AddItem in line on Array (0x88A0F0)
//   and on the expired-pointer listeners (0xB0F720): appended when
//   Count < Capacity, else only after a growth (allowed when the vector
//   owns its storage or has none, with a positive increment). Then, once
//   (the byte at 0x89A134), the 64K blend table: entry i is
//   (i >> 8) * (i & 0xFF) / 127 held to 0..255 (the magic-multiply
//   division read instruction by instruction; the sums below come from a
//   Python model of those instructions: 7,531,274, and 1,630,483,630 for
//   the sum of (i + 1) * entry mod 2^32).
// - 0x420E70: `cmp` of the argument with +0x24, +0x3C set to 1 on a match;
//   the second argument is not read (`ret 8`); nothing else written.
#include "fakes.h"
#include "w12a_typerules.h"

#include "alphashape/alphashapeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "graphics/shpstruct.h"
#include "object/pointerexpirednotification.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// An object that counts how often its type is asked for (slot 34).
class Owner : public FakeObject
{
public:
	ObjectTypeClass * GetType() const override
	{
		++TypeAsked;
		return TypePtr;
	}
	mutable int TypeAsked = 0;
};

bool TableIsTheModel()
{
	std::uint32_t sum = 0;
	std::uint32_t weighted = 0;
	for (std::uint32_t i = 0; i < 0x10000; ++i) {
		sum += AlphaShapeClass::BlendTable[i];
		weighted += (i + 1) * AlphaShapeClass::BlendTable[i];
	}
	unsigned char const * t = AlphaShapeClass::BlendTable;
	return sum == 7531274u && weighted == 1630483630u && t[0x0000] == 0 && t[0x00FF] == 0 && t[0x0100] == 0
		&& t[0x01FF] == 2 && t[0x7F01] == 1 && t[0x10FE] == 32 && t[0x3F7F] == 63 && t[0x7F7F] == 127
		&& t[0x8080] == 129 && t[0x7FFF] == 255 && t[0x80FF] == 255 && t[0xFFFF] == 255;
}

void TestConstructor()
{
	BuildingTypeClass type;
	SHPStruct image{0, 30, -3, 1}; // a height of 0xFFFD: movsx makes it -3
	type.AlphaImage = &image;
	Owner object;
	object.TypePtr = &type;

	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	int const shapesBefore = AlphaShapeClass::Array.Count;
	int const listenersBefore = listeners.Count;
	AlphaShapeClass::BlendTableBuilt = false;
	std::memset(AlphaShapeClass::BlendTable, 0xA5, sizeof AlphaShapeClass::BlendTable);
	{
		AlphaShapeClass shape(&object, 5, -6);
		Check("ctor: the type asked once", object.TypeAsked == 1);
		Check("ctor: the object, its image, not gone", shape.AttachedTo == &object && shape.AlphaImage == &image
			&& !shape.IsObjectGone);
		Check("ctor: the rectangle is (x, y) and the image's signed size", shape.Rect.X == 5 && shape.Rect.Y == -6
			&& shape.Rect.Width == 30 && shape.Rect.Height == -3);
		Check("ctor: appended to the shapes", AlphaShapeClass::Array.Count == shapesBefore + 1
			&& AlphaShapeClass::Array.Items[shapesBefore] == &shape);
		Check("ctor: appended to the expired-pointer listeners", listeners.Count == listenersBefore + 1
			&& listeners.Items[listenersBefore] == static_cast<AbstractClass *>(&shape));
		Check("ctor: the blend table built, the flag set", AlphaShapeClass::BlendTableBuilt && TableIsTheModel());

		// Built once: with the flag set, a second shape leaves the table.
		AlphaShapeClass::BlendTable[0x7F7F] = 0x11;
		image.Width = -2;
		AlphaShapeClass second(&object, 0, 0);
		Check("ctor: the table not built again", AlphaShapeClass::BlendTable[0x7F7F] == 0x11
			&& AlphaShapeClass::BlendTableBuilt);
		Check("ctor: the second shape after the first", AlphaShapeClass::Array.Count == shapesBefore + 2
			&& AlphaShapeClass::Array.Items[shapesBefore + 1] == &second && second.Rect.Width == -2
			&& listeners.Items[listenersBefore + 1] == static_cast<AbstractClass *>(&second));
		AlphaShapeClass::BlendTable[0x7F7F] = 127;
	}
	Check("dtor: both lists as before", AlphaShapeClass::Array.Count == shapesBefore
		&& listeners.Count == listenersBefore);

	// A full vector on storage it does not own cannot grow: the shape is
	// not appended to it, but still to the listeners.
	AlphaShapeClass * storage[1] = {nullptr};
	DynamicVectorClass<AlphaShapeClass *> & shapes = AlphaShapeClass::Array;
	AlphaShapeClass ** const savedItems = shapes.Items;
	int const savedCapacity = shapes.Capacity;
	bool const savedAllocated = shapes.IsAllocated;
	int const savedCount = shapes.Count;
	shapes.Items = storage;
	shapes.Capacity = 1;
	shapes.IsAllocated = false;
	shapes.Count = 1;
	{
		AlphaShapeClass shape(&object, 1, 2);
		Check("ctor: a full lent vector left as it is", shapes.Count == 1 && storage[0] == nullptr
			&& shapes.Items == storage);
		Check("ctor: the listeners still take it", listeners.Count == listenersBefore + 1
			&& listeners.Items[listenersBefore] == static_cast<AbstractClass *>(&shape));
		shapes.Count = 0; // the destructor finds nothing in it
	}
	shapes.Items = savedItems;
	shapes.Capacity = savedCapacity;
	shapes.IsAllocated = savedAllocated;
	shapes.Count = savedCount;
	Check("dtor: the listeners as before", listeners.Count == listenersBefore);
}

void TestPointerExpired()
{
	BuildingTypeClass type;
	SHPStruct image{0, 4, 4, 1};
	type.AlphaImage = &image;
	Owner object;
	object.TypePtr = &type;
	Owner other;
	AlphaShapeClass shape(&object, 7, 8);

	unsigned char before[sizeof(AlphaShapeClass)];
	std::memcpy(before, static_cast<void *>(&shape), sizeof before);
	shape.AlphaShapeClass::PointerExpired(&other, true);
	Check("expired: another object changes nothing",
		std::memcmp(before, static_cast<void *>(&shape), sizeof before) == 0);
	shape.AlphaShapeClass::PointerExpired(nullptr, false);
	Check("expired: null against an attached shape changes nothing",
		std::memcmp(before, static_cast<void *>(&shape), sizeof before) == 0);

	shape.AlphaShapeClass::PointerExpired(&object, false);
	Check("expired: the attached object, removed or not, orphans the shape", shape.IsObjectGone
		&& shape.AttachedTo == &object && shape.AlphaImage == &image && shape.Rect.X == 7 && shape.Rect.Y == 8);
	shape.AlphaShapeClass::PointerExpired(&other, true);
	Check("expired: the flag is only ever set", shape.IsObjectGone);

	// Through the vtable (slot 10), and a raw comparison: a shape attached
	// to nothing is orphaned by a null pointer.
	AlphaShapeClass loose;
	AbstractClass & slot = loose;
	slot.PointerExpired(&object, true);
	Check("expired: slot 10, another object", !loose.IsObjectGone);
	slot.PointerExpired(nullptr, true);
	Check("expired: slot 10, null matches no attachment", loose.IsObjectGone);
}

} // namespace

int main()
{
	RulesToTheEnd(); // building types die announcing themselves to the rules
	// VERIFIES 0x420960
	TestConstructor();
	// VERIFIES 0x420E70
	TestPointerExpired();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
