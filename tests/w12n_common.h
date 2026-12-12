#pragma once

// What the wave 12a vehicle tests share (not a game function): the wave 10a
// world, a vehicle whose fire error, cell checks and occupation the test
// scripts, a locomotor whose motion the test sets, and the clean-up of
// animations the code under test really makes.

#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "game/globals.h"
#include "graphics/matrix3d.h"
#include "locomotion/locomotionclass.h"
#include "platform/com.h"
#include "runtime/fpu.h"
#include "swizzle/swizzlemanagerclass.h"
#include "object/pointerexpirednotification.h"
#include "trigger/destroyedobjects.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <initializer_list>
#include <vector>

namespace W12n {

using namespace W10a;

// A vehicle whose fire error (slot 240) and cell question (slot 107) are
// scripted: ErrorScripted answers FireError; Occupied answers the cell
// question and records it.
struct Vehicle : FakeUnit
{
	int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange) override
	{
		if (!ErrorScripted) {
			return UnitClass::GetFireError(target, weaponIndex, checkRange);
		}
		++FireErrorsAsked;
		return FireError;
	}
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		if (!OccupiedScripted) {
			return UnitClass::IsCellOccupied(destination, facing, level, source, alt);
		}
		++OccupiedAsked;
		LastOccupiedCell = destination;
		LastOccupiedFacing = static_cast<int>(facing);
		LastOccupiedSource = source;
		LastOccupiedAlt = alt;
		return Occupied;
	}
	bool ErrorScripted = false;
	int FireError = 0;
	int FireErrorsAsked = 0;
	bool OccupiedScripted = false;
	int Occupied = 0;
	mutable int OccupiedAsked = 0;
	mutable CellClass * LastOccupiedCell = nullptr;
	mutable int LastOccupiedFacing = -1;
	mutable CellClass * LastOccupiedSource = nullptr;
	mutable bool LastOccupiedAlt = false;
};

// A locomotor that is moving, and powered, when the test says so.
struct Motor : FakeLocomotion
{
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return Moving; }
	bool OPENYR_SYSTEM_CALL Is_Powered() override { return Powered; }
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override
	{
		*id = Id;
		return 0;
	}
	// Where the unit is heading (slot 6): Heading when HeadScripted, else
	// the base's answer (the linked object's Location). Counted.
	CoordStruct OPENYR_SYSTEM_CALL Head_To_Coord() override
	{
		++HeadAsked;
		return HeadScripted ? Heading : LocomotionClass::Head_To_Coord();
	}
	bool Moving = false;
	bool Powered = true;
	ClassID Id{};
	bool HeadScripted = false;
	CoordStruct Heading{};
	int HeadAsked = 0;
};

inline CoordStruct Centre(int x, int y, int z = 0)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, z};
}

inline void Place(ObjectClass & object, CoordStruct const & where)
{
	object.Location = where;
	object.InLimbo = false;
	object.IsOnMap = true;
	object.IsAlive = true;
	object.Health = 100;
}

inline bool Alive(AbstractClass const * object)
{
	DynamicVectorClass<AbstractClass *> const & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	for (int i = 0; i < listeners.Count; ++i) {
		if (listeners.Items[i] == object) {
			return true;
		}
	}
	return false;
}

// The animations made since `count` go again (deleted while they still
// listen for announcements), and the destroyed-objects list is cut back.
inline void DropAnims(int count, int destroyed)
{
	while (AnimClass::Array.Count > count) {
		AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
		--AnimClass::Array.Count;
		if (Alive(anim)) {
			delete anim;
		}
	}
	DestroyedObjects.Count = destroyed;
}

inline DirStruct Dir(unsigned short raw)
{
	DirStruct d;
	d.Raw = raw;
	d.Padding = 0;
	return d;
}

inline unsigned short Desired(FacingClass const & facing)
{
	DirStruct d;
	facing.GetDesired(&d);
	return d.Raw;
}

// A stream over a byte vector (for the locomotors' Save and Load).
struct ByteStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned Word(std::size_t offset) const
	{
		return static_cast<unsigned>(Bytes[offset]) | static_cast<unsigned>(Bytes[offset + 1]) << 8
			| static_cast<unsigned>(Bytes[offset + 2]) << 16 | static_cast<unsigned>(Bytes[offset + 3]) << 24;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
};

// The swizzle requests a load leaves behind, dropped.
inline void ClearSwizzles()
{
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

inline bool SameId(ClassID const & id, unsigned data1, unsigned short data2, unsigned short data3,
	std::initializer_list<unsigned char> data4)
{
	if (id.Data1 != data1 || id.Data2 != data2 || id.Data3 != data3 || data4.size() != 8) {
		return false;
	}
	int i = 0;
	for (unsigned char const byte : data4) {
		if (id.Data4[i++] != byte) {
			return false;
		}
	}
	return true;
}

inline bool SameMatrix(Matrix3D const & a, Matrix3D const & b)
{
	return std::memcmp(&a, &b, sizeof(Matrix3D)) == 0;
}

} // namespace W12n
