#pragma once

#include "abstract/abstractclass.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class ObjectTypeClass;

// What the fog of war keeps showing of an object that stood where the
// player can no longer see: 0x78 bytes, an AbstractClass (vtable 0x7E8B38,
// its 24 slots and one more). YRpp only names the class, so every field
// name here is chosen by behavior (?). A minimal declaration: the fields
// CellClass::ClearFoggedObjects and GetFoundationData read, the kind, the
// size and the class id.
//
// Not converted: the constructors (0x4D08B0 the plain one, 0x4D0EF0 from a
// building and its siblings), which also list the object in the vector at
// 0x8B3D10 and in the sorted table at 0x8B3CC0, and the destructor
// (0x4D1650), which takes it out of both, clears the building's fogged
// marks and dirties the picture's rectangle; Load 0x4D2510, Save 0x4D24A0,
// ComputeCRC 0x4D2810 and the class's own slot 24 (0x4D28D0, the cell of
// Location). The compiler's constructor and destructor stand in: an object
// starts as the plain constructor leaves it (no kind, no pictures) and is
// in no list.
class FoggedObjectClass : public AbstractClass
{
public:
	// One picture the object draws (RTTI: FoggedObjectClass::DrawRecord),
	// 16 bytes; the vector's search (0x4D2CD0) compares the first two
	// dwords.
	struct DrawRecord
	{
		ObjectTypeClass * Type = nullptr; // +0x00 the type whose picture it is
		int Frame = 0;                    // +0x04 (?) a building's shape number
		bool Flag08 = false;              // +0x08 (?)
		int Unknown0C = 0;                // +0x0C

		friend bool operator==(DrawRecord const & left, DrawRecord const & right)
		{
			return left.Type == right.Type && left.Frame == right.Frame;
		}
	};

	// Slot 3 (+0x0C), IPersist: the class id
	// {1C470B0E-69D7-11D2-B8F2-006008C809ED}; E_POINTER without `id`.
	long GetClassID(ClassID * id) const override;

	// Slot 11 (+0x2C). 0x4D27B0: mov eax, 0x3D.
	// gamemd 0x4D27B0 FoggedObjectClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::FoggedObject; }

	// Slot 12 (+0x30): the object's size, 0x78 bytes.
	// gamemd 0x4D27C0 FoggedObjectClass::Size() const
	int Size() const override { return 0x78; }

	// (?) The cells a fogged building covers: the foundation list (cell
	// offsets ended by (0x7FFF, 0x7FFF)) of the type of its first picture,
	// without the bib; null for every other kind. Named by behavior.
	CellStruct * GetFoundationData() const;

	AbstractType CoveredType = AbstractType::None; // +0x30 (?) the kind of the object under the fog
	CoordStruct Location{};                        // +0x34 (?) where it stood
	DynamicVectorClass<DrawRecord> DrawRecords;    // +0x5C (?) its pictures
};
