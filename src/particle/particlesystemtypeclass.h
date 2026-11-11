#pragma once

#include "types/objecttypeclass.h"

// The type of a particle system (YRpp ParticleSystemTypeClass.h): an
// ObjectTypeClass and its own data, 0x310 bytes in all. A minimal
// declaration: what ParticleSystemClass's converted slots need (the class
// as an object type) and the class's small slots. The vtable (0x7F00A8)
// is ObjectTypeClass's 40 slots with ten entries of its own: 3, 5, 6, 8,
// 11, 12, 13, 25, 32 and 35.
//
// Not converted: the constructor (0x6440A0), the destructor (0x644960; the
// compiler's stands in), Load 0x6447E0 and Save 0x644830 (not declared),
// and the pure slots below. No field of its own is declared yet.
class ParticleSystemTypeClass : public ObjectTypeClass
{
public:
	// Slot 3 (+0x0C), IPersist: the class id
	// {703E044A-0FB1-11D2-8172-006008055BB5}; E_POINTER without `id`.
	long GetClassID(ClassID * id) const override;

	// Slot 11 (+0x2C). 0x644930: mov eax, 0x19.
	// gamemd 0x644930 ParticleSystemTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::ParticleSystemType; }

	// Slot 12 (+0x30): the object's size, 0x310 bytes.
	// gamemd 0x644920 ParticleSystemTypeClass::Size() const
	int Size() const override { return 0x310; }

	// Slot 13 (+0x34). Pure: the body (0x644700) is not converted.
	void ComputeCRC(CRCEngine & crc) const override = 0;

	// Slot 25 (+0x64). Pure: the body (0x6442D0) is not converted.
	bool LoadFromINI(INIClass * ini) override = 0;

	// Slot 32 (+0x80): a particle system is not put on the map this way
	// (xor al, al).
	// gamemd 0x644940 ParticleSystemTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override
	{
		(void)mapCoords;
		(void)owner;
		return false;
	}

	// Slot 35 (+0x8C): nor made this way (xor eax, eax).
	// gamemd 0x644950 ParticleSystemTypeClass::CreateObject(HouseClass *)
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		(void)owner;
		return nullptr;
	}
};
