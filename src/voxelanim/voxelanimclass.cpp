#include "voxelanim/voxelanimclass.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "object/pointerexpirednotification.h"
#include "particle/particlesystemclass.h"
#include "runtime/crc.h"
#include "voxelanim/voxelanimtypeclass.h"

DynamicVectorClass<VoxelAnimClass *> VoxelAnimClass::Array; // 0x887388

// gamemd 0x7499F0 VoxelAnimClass::~VoxelAnimClass()
// gamemd 0x74AB50 VoxelAnimClass::~VoxelAnimClass() (deleting)
VoxelAnimClass::~VoxelAnimClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	VoxelAnimClass * const self = this;
	int index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	if (AttachedSystem != nullptr) { // +0x108
		AttachedSystem->UnInit(); // slot 62
		AttachedSystem = nullptr;
	}
	if (Game::IsActive) { // 0xA8E9A0
		ObjectClass::Limbo(); // a direct call of 0x5F4D30
	}
	Audio3.EndLooping(); // +0x114; 0x406060
	Audio4.EndLooping(); // +0x128
	// (The two controllers' destructors, 0x405C00, run here in the
	// original; the members' destructors run after this body.)
	AbstractClass * const listener = this;
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array; // 0xB0F670
	index = listeners.FindItemIndex(listener);
	if (index != -1 && index < listeners.Count) {
		listeners.RemoveItem(index);
	}
	Type = nullptr;
	// ObjectClass::~ObjectClass (0x5F3B80) follows.
}

// gamemd 0x74AAD0 VoxelAnimClass::GetClassID(CLSID *) const
long VoxelAnimClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 0E272DC1, 11D19C0F, A00009B7, D1AFDD24.
	*id = ClassID{0x0E272DC1u, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x74AA10 VoxelAnimClass::Save(IStream *, BOOL)
long VoxelAnimClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

// gamemd 0x74AB30 VoxelAnimClass::GetType() const
ObjectTypeClass * VoxelAnimClass::GetType() const
{
	return Type;
}

// gamemd 0x74AA30 VoxelAnimClass::ComputeCRC(CRCEngine &) const
void VoxelAnimClass::ComputeCRC(CRCEngine & crc) const
{
	ObjectClass::ComputeCRC(crc); // 0x5F6250
	crc(unknown_int_100); // +0x100
	// The ids come through the IRTTITypeInfo interface at +0x04 of the
	// other object (its slot 4), which is Fetch_ID here. The type and the
	// house are not checked in the original.
	if (Type != nullptr) { // +0x104
		crc(Type->Fetch_ID());
	}
	if (AttachedSystem != nullptr) { // +0x108
		crc(AttachedSystem->Fetch_ID());
	}
	if (OwnerHouse != nullptr) { // +0x10C
		crc(OwnerHouse->Fetch_ID());
	}
	crc(TimeToDie); // +0x110
	crc(Invisible); // +0x13C
	crc(Duration);  // +0x140
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for VoxelAnimClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x40F180 VectorClass<VoxelAnimClass *>::~VectorClass() (deleting)
// gamemd 0x40F1D0 DynamicVectorClass<VoxelAnimClass *>::~DynamicVectorClass() (deleting)
template VectorClass<VoxelAnimClass *>::~VectorClass();
// gamemd 0x40EF20 VectorClass<VoxelAnimClass *>::operator==(VectorClass<VoxelAnimClass *> const &) const
template bool VectorClass<VoxelAnimClass *>::operator==(VectorClass<VoxelAnimClass *> const &) const;
// gamemd 0x40EF60 VectorClass<VoxelAnimClass *>::SetCapacity(int, VoxelAnimClass * *)
template bool VectorClass<VoxelAnimClass *>::SetCapacity(int, VoxelAnimClass * *);
// gamemd 0x40F0A0 DynamicVectorClass<VoxelAnimClass *>::SetCapacity(int, VoxelAnimClass * *)
template bool DynamicVectorClass<VoxelAnimClass *>::SetCapacity(int, VoxelAnimClass * *);
// gamemd 0x40F010 VectorClass<VoxelAnimClass *>::Clear()
template void VectorClass<VoxelAnimClass *>::Clear();
// gamemd 0x40EEC0 DynamicVectorClass<VoxelAnimClass *>::Clear()
template void DynamicVectorClass<VoxelAnimClass *>::Clear();
// gamemd 0x40F040 VectorClass<VoxelAnimClass *>::FindItemIndex(VoxelAnimClass * const &) const
template int VectorClass<VoxelAnimClass *>::FindItemIndex(VoxelAnimClass * const &) const;
// gamemd 0x40F150 DynamicVectorClass<VoxelAnimClass *>::FindItemIndex(VoxelAnimClass * const &) const
template int DynamicVectorClass<VoxelAnimClass *>::FindItemIndex(VoxelAnimClass * const &) const;
// gamemd 0x40F080 VectorClass<VoxelAnimClass *>::GetItemIndex(VoxelAnimClass * const *) const
// gamemd 0x40EEF0 VectorClass<VoxelAnimClass *>::GetItemIndex(VoxelAnimClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<VoxelAnimClass *>::GetItemIndex(VoxelAnimClass * const *) const;
// gamemd 0x40EF10 VectorClass<VoxelAnimClass *>::GetItem(int) const
template VoxelAnimClass * VectorClass<VoxelAnimClass *>::GetItem(int) const;

#include "cell/cellclass.h"
#include "map/mapclass.h"

// gamemd 0x749B20 VoxelAnimClass::DrawIfVisible(RectangleStruct *, bool, DWORD)
// (Ghidra's FUN_00749B20; slot 65 of VoxelAnimClass's vtable.)
bool VoxelAnimClass::DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown)
{
	(void)unknown; // 0 is handed on in its place
	CoordStruct where;
	GetCoords(&where); // slot 18
	if ((MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y})->AltFlags & static_cast<unsigned>(AltCellFlag::NoFog)) != 0) { // +0x12C, 0x10
		NeedsRedraw = true; // +0x80
	}
	return ObjectClass::DrawIfVisible(bounds, force, 0);
}
