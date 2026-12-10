#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "runtime/vectorclass.h"

// A side (YRpp SideClass.h): a named group of countries (GDI, Nod,
// ThirdSide, ... in [Sides]), 0xB4 bytes in the executable: an
// AbstractTypeClass (0x98) and the list of its house types. The default
// constructor is the loading path (see AbstractTypeClass()). ComputeCRC
// (0x6A4710), Load (0x6A4780), Save (0x6A48A0) and GetClassID (0x6A4740)
// are converted.
class SideClass : public AbstractTypeClass
{
public:
	// Every side, in creation order: the DynamicVectorClass<SideClass*> at
	// 0x8B4120 (the generated g_8b4120 of game/initialvalues.h).
	static DynamicVectorClass<SideClass *> & Array;

	// The index in Array of the side named `id` (compared without case),
	// -1 when there is none.
	static int FindIndex(char const * id);

	// A side named `id`: an empty house list, a new unique id
	// (AbstractClass::Create_ID), and the side is appended to Array. The
	// word at +0xB0 is not written (0 here).
	explicit SideClass(char const * id);

	SideClass() = default;

	// The death is announced (AbstractClass::AnnounceExpiredPointer with
	// "removed"), the side leaves Array and the house list releases its
	// storage. The executable has only the deleting variant (slot 8).
	~SideClass() override;

	// Slot 11: AbstractType::Side.
	AbstractType WhatAmI() const override;

	// Slot 12: 0xB4.
	int Size() const override;

	// Slot 13 (+0x34): AbstractTypeClass's words, then the number of the
	// side's house types.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 5 (+0x14), IPersistStream: AbstractClass's part (Internal_Load;
	// its error answered), the AbstractTypeClass no-init constructor in
	// place, an empty house list (increment 10), then a count and that
	// many house type indices from `stream`, each appended. The reads are
	// not checked; 0 (S_OK).
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18), IPersistStream: AbstractClass's part (Internal_Save;
	// its error answered), then the number of house types and each index,
	// four bytes apiece. The writes are not checked; 0 (S_OK).
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: AbstractTypeClass's image, the house list's
	// words (its indices travel after the image, and Load makes the list
	// anew, so they are never read back) and the word at +0xB0 (see
	// AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 3 (+0x0C), IPersist: the class id
	// {C53DD372-151E-11D2-8175-006008055BB5}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	DynamicVectorClass<int> HouseTypes; // +0x98  YRpp TypeList: indices of the side's house types
	int unknown_B0 = 0;                 // +0xB0  the word after the TypeList's vector
};
