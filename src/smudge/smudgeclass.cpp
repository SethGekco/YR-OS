#include "smudge/smudgeclass.h"

#include "game/globals.h"
#include "smudge/smudgetypeclass.h"

#include <cstdint>

DynamicVectorClass<SmudgeClass *> SmudgeClass::Array; // 0xA8B1E0
int SmudgeClass::PlacingOwnerIndex = -1;             // 0x83FFD8

// gamemd 0x6B4A50 SmudgeClass::SmudgeClass(SmudgeTypeClass *, CoordStruct const &, int)
SmudgeClass::SmudgeClass(SmudgeTypeClass * type, CoordStruct const & coords, int ownerIndex)
	: Type(type)
{
	Create_ID();
	Array.AddItem(this);
	// The zero coordinates at 0xB0B728 mean "put it nowhere".
	if (coords.X != 0 || coords.Y != 0 || coords.Z != 0) {
		PlacingOwnerIndex = ownerIndex;
		// Direct calls of ObjectClass's bodies, not through the vtable.
		if (!ObjectClass::Unlimbo(coords, DirType::North)) {
			// Quirk kept: the index is not set back on this path.
			ObjectClass::UnInit();
			return;
		}
		PlacingOwnerIndex = -1;
	}
}

// gamemd 0x6B4FA0 SmudgeClass::~SmudgeClass() (deleting)
SmudgeClass::~SmudgeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	SmudgeClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	if (Game::IsActive) { // 0xA8E9A0
		ObjectClass::Limbo(); // a direct call
	}
	Type = nullptr;
	// ObjectClass::~ObjectClass (0x5F3B80) follows.
}

// gamemd 0x6B4F50 SmudgeClass::GetClassID(CLSID *) const
long SmudgeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 0E272DC5, 11D19C0F, A00009B7, D1AFDD24.
	*id = ClassID{0x0E272DC5u, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x6B4F00 SmudgeClass::Save(IStream *, BOOL)
long SmudgeClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

// gamemd 0x6B4F20 SmudgeClass::GetType() const
ObjectTypeClass * SmudgeClass::GetType() const
{
	return Type;
}

// gamemd 0x6B4BE0 SmudgeClass::Mark(MarkType)
bool SmudgeClass::Mark(MarkType mark)
{
	if (!ObjectClass::Mark(mark) || (mark != MarkType::Down && mark != MarkType::ChangeRedraw)) {
		return false;
	}
	CellStruct buffer;
	CellStruct const cell = *GetMapCoords(&buffer); // slot 110
	// During scenario setup and in Armageddon mode the cells are not
	// asked.
	if (Unsorted::ScenarioInit > 0 || Unsorted::ArmageddonMode || Type->CanPlaceHere(&cell, true)) { // 0xA8E7AC, 0xA8ED6B
		Type->PlaceAt(&cell);
	}
	IsOnMap = false; // +0x74
	UnInit();        // slot 62
	return true;
}

namespace {

void Put32(unsigned char * image, int offset, unsigned value)
{
	image[offset] = static_cast<unsigned char>(value);
	image[offset + 1] = static_cast<unsigned char>(value >> 8);
	image[offset + 2] = static_cast<unsigned char>(value >> 16);
	image[offset + 3] = static_cast<unsigned char>(value >> 24);
}

} // namespace

void SmudgeClass::Pack_Image(unsigned char * image) const
{
	AbstractClass::Pack_Image(image);
	// The pointer as a four-byte id: the low 32 bits of the host address.
	Put32(image, 0xAC, static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(Type)));
}

void SmudgeClass::Unpack_Image(unsigned char const * image)
{
	AbstractClass::Unpack_Image(image);
	// The type's id cannot be turned back into a pointer here; Load (slot
	// 5, 0x6B4EA0, not converted) hands it to the swizzle manager.
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for SmudgeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EFD50 VectorClass<SmudgeClass *>::~VectorClass() (deleting)
// gamemd 0x4EFDA0 DynamicVectorClass<SmudgeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<SmudgeClass *>::~VectorClass();
// gamemd 0x4EB260 VectorClass<SmudgeClass *>::operator==(VectorClass<SmudgeClass *> const &) const
template bool VectorClass<SmudgeClass *>::operator==(VectorClass<SmudgeClass *> const &) const;
// gamemd 0x4EB2A0 VectorClass<SmudgeClass *>::SetCapacity(int, SmudgeClass * *)
template bool VectorClass<SmudgeClass *>::SetCapacity(int, SmudgeClass * *);
// gamemd 0x4EB3E0 DynamicVectorClass<SmudgeClass *>::SetCapacity(int, SmudgeClass * *)
template bool DynamicVectorClass<SmudgeClass *>::SetCapacity(int, SmudgeClass * *);
// gamemd 0x4EB350 VectorClass<SmudgeClass *>::Clear()
template void VectorClass<SmudgeClass *>::Clear();
// gamemd 0x4E8780 DynamicVectorClass<SmudgeClass *>::Clear()
template void DynamicVectorClass<SmudgeClass *>::Clear();
// gamemd 0x4EB380 VectorClass<SmudgeClass *>::FindItemIndex(SmudgeClass * const &) const
template int VectorClass<SmudgeClass *>::FindItemIndex(SmudgeClass * const &) const;
// gamemd 0x4EB490 DynamicVectorClass<SmudgeClass *>::FindItemIndex(SmudgeClass * const &) const
template int DynamicVectorClass<SmudgeClass *>::FindItemIndex(SmudgeClass * const &) const;
// gamemd 0x4EB3C0 VectorClass<SmudgeClass *>::GetItemIndex(SmudgeClass * const *) const
// gamemd 0x4E87B0 VectorClass<SmudgeClass *>::GetItemIndex(SmudgeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SmudgeClass *>::GetItemIndex(SmudgeClass * const *) const;
// gamemd 0x4E87D0 VectorClass<SmudgeClass *>::GetItem(int) const
template SmudgeClass * VectorClass<SmudgeClass *>::GetItem(int) const;
