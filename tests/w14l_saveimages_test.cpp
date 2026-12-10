// VERIFIES 0x421730
// VERIFIES 0x420C80 (AlphaShapeClass::~AlphaShapeClass, the plain destructor: the same body)
// VERIFIES 0x420DE0
// VERIFIES 0x420E40
// VERIFIES 0x4A7C90
// VERIFIES 0x4A7B00 (DiskLaserClass::~DiskLaserClass, the plain destructor: the same body)
// VERIFIES 0x4A7B90
// VERIFIES 0x4A7C10
// AlphaShapeClass's and DiskLaserClass's destructors, Load and Save (wave
// 14b, lower range). Expected values by hand from the disassembly: the
// destructors leave their lists (the alpha shape also the objects told of
// expired ObjectClass pointers); Save writes the address and the 0x40-byte
// image (AbstractClass::Internal_Save) and answers 0 for the alpha shape,
// Internal_Save's own answer for the laser; Load reads it back, answers
// Internal_Load's result and swizzles the pointers (the alpha shape's
// image pointer dropped).
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "alphashape/alphashapeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "disklaser/disklaserclass.h"
#include "graphics/shpstruct.h"
#include "object/pointerexpirednotification.h"
#include "swizzle/swizzlemanagerclass.h"
#include "techno/technoclass.h"
#include "types/weapontypeclass.h"

#include <cstdint>
#include <cstdio>

using namespace W12n;

namespace {

struct FailingStream : ByteStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override
	{
		return static_cast<long>(static_cast<int>(0x80004005u));
	}
};

// A stream that takes the writes and answers S_FALSE (1).
struct FalseStream : ByteStream
{
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		ByteStream::Write(buffer, count, written);
		return 1;
	}
};

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

bool Listening(AbstractClass const * object)
{
	return PointerExpiredNotification::NotifyInvalidObject.Array.FindItemIndex(const_cast<AbstractClass *>(object))
		!= -1;
}

void TestAlphaShape()
{
	BuildingTypeClass shapeType;
	SHPStruct image{0, 30, 40, 1};
	shapeType.AlphaImage = &image;
	FakeObject object;
	object.TypePtr = &shapeType;

	int const shapes = AlphaShapeClass::Array.Count;
	AlphaShapeClass * const first = new AlphaShapeClass(&object, 5, 6);
	AlphaShapeClass * const second = new AlphaShapeClass(&object, 7, 8);
	Check("two shapes listed", AlphaShapeClass::Array.Count == shapes + 2 && Listening(first) && Listening(second));
	delete first;
	Check("delete: out of both lists, the other kept", AlphaShapeClass::Array.Count == shapes + 1
		&& AlphaShapeClass::Array.FindItemIndex(first) == -1 && !Listening(first)
		&& AlphaShapeClass::Array.FindItemIndex(second) != -1 && Listening(second));

	second->AttachedTo = Fake<ObjectClass>(0x2400);
	second->Rect = RectangleStruct{11, -22, 33, 44};
	second->IsObjectGone = true;
	second->Dirty = true;
	ByteStream stream;
	long const saved = second->AlphaShapeClass::Save(&stream, 1);
	Check("save: 0, the address and the 0x40-byte image", saved == 0 && stream.Bytes.size() == 4 + 0x40);
	if (stream.Bytes.size() == 4 + 0x40) {
		Check("save: the attachment and the rectangle at their offsets", stream.Word(4 + 0x24) == 0x2400
			&& stream.Word(4 + 0x28) == 11 && stream.Word(4 + 0x2C) == static_cast<unsigned>(-22)
			&& stream.Word(4 + 0x30) == 33 && stream.Word(4 + 0x34) == 44 && stream.Bytes[4 + 0x3C] == 1);
	}
	Check("save: dirty cleared", !second->Dirty);
	// S_FALSE from the writes: 0 all the same.
	FalseStream falsely;
	CheckIs("save: a success answers 0", second->AlphaShapeClass::Save(&falsely, 0), 0);

	AlphaShapeClass back(&object, 1, 2);
	long const loaded = back.AlphaShapeClass::Load(&stream);
	Check("load: Internal_Load's 0", loaded == 0);
	Check("load: the rectangle back, the image pointer dropped", back.Rect.X == 11 && back.Rect.Y == -22
		&& back.Rect.Width == 33 && back.Rect.Height == 44 && back.AlphaImage == nullptr && back.IsObjectGone);
	FakeObject target;
	SwizzleManagerClass::Instance.Here_I_Am(0x2400, static_cast<ObjectClass *>(&target));
	SwizzleManagerClass::Instance.Reset();
	Check("load: the attachment resolved", back.AttachedTo == &target);

	// A failed read: its answer, nothing swizzled or dropped.
	AlphaShapeClass empty(&object, 3, 4);
	FailingStream nothing;
	long const failed = empty.AlphaShapeClass::Load(&nothing);
	Check("load: a failed read, its answer, the shape as it was", static_cast<unsigned>(failed) == 0x80004005u
		&& empty.Rect.X == 3 && empty.AlphaImage == &image && empty.AttachedTo == &object);
	ClearSwizzles();
	SwizzleManagerClass::Instance.Reset();
	delete second;
	Check("all gone again", AlphaShapeClass::Array.Count == shapes + 2); // back and empty remain until scope end
}

void TestDiskLaser()
{
	int const lasers = DiskLaserClass::Array.Count;
	DiskLaserClass * const first = new DiskLaserClass;
	DiskLaserClass * const second = new DiskLaserClass;
	Check("two lasers listed", DiskLaserClass::Array.Count == lasers + 2);
	delete first;
	Check("delete: out of the list, the other kept", DiskLaserClass::Array.Count == lasers + 1
		&& DiskLaserClass::Array.FindItemIndex(first) == -1 && DiskLaserClass::Array.FindItemIndex(second) != -1);

	second->Owner = Fake<TechnoClass>(0x3100);
	second->Target = Fake<AbstractClass>(0x3200);
	second->Weapon = Fake<WeaponTypeClass>(0x3300);
	second->Progress = 4;
	second->Facing = 9;
	second->unknown_38 = -3;
	second->Damage = 250;
	ByteStream stream;
	long const saved = second->DiskLaserClass::Save(&stream, 1);
	Check("save: 0, the address and the 0x40-byte image", saved == 0 && stream.Bytes.size() == 4 + 0x40);
	if (stream.Bytes.size() == 4 + 0x40) {
		Check("save: the fields at their offsets", stream.Word(4 + 0x24) == 0x3100 && stream.Word(4 + 0x28) == 0x3200
			&& stream.Word(4 + 0x2C) == 0x3300 && stream.Word(4 + 0x30) == 4 && stream.Word(4 + 0x34) == 9
			&& stream.Word(4 + 0x38) == static_cast<unsigned>(-3) && stream.Word(4 + 0x3C) == 250);
	}
	// Internal_Save's answer as it is: S_FALSE stays 1.
	FalseStream falsely;
	CheckIs("save: S_FALSE answered as it is", second->DiskLaserClass::Save(&falsely, 0), 1);

	DiskLaserClass back;
	long const loaded = back.DiskLaserClass::Load(&stream);
	Check("load: 0, the values back", loaded == 0 && back.Progress == 4 && back.Facing == 9 && back.unknown_38 == -3
		&& back.Damage == 250);
	FakeTechno owner(AbstractType::Unit);
	FakeObject target;
	WeaponTypeClass weapon;
	SwizzleManagerClass::Instance.Here_I_Am(0x3100, static_cast<TechnoClass *>(&owner));
	SwizzleManagerClass::Instance.Here_I_Am(0x3200, static_cast<AbstractClass *>(&target));
	SwizzleManagerClass::Instance.Here_I_Am(0x3300, &weapon);
	SwizzleManagerClass::Instance.Reset();
	Check("load: the firer, the target and the weapon resolved", back.Owner == &owner && back.Target == &target
		&& back.Weapon == &weapon);
	DiskLaserClass empty;
	empty.Damage = 7;
	FailingStream nothing;
	long const failed = empty.DiskLaserClass::Load(&nothing);
	Check("load: a failed read, its answer", static_cast<unsigned>(failed) == 0x80004005u && empty.Damage == 7);
	ClearSwizzles();
	SwizzleManagerClass::Instance.Reset();
	back.Owner = nullptr;
	back.Target = nullptr;
	back.Weapon = nullptr;
	delete second;
	Check("the lists back", DiskLaserClass::Array.Count == lasers + 2); // back and empty remain until scope end
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	RulesClass::Instance = new RulesClass; // never deleted: the type destructors announce to it
	TestAlphaShape();
	TestDiskLaser();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
