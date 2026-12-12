#include "side/sideclass.h"
#include "runtime/fixes.h"

#include "game/initialvalues.h"
#include "text/stricmp.h"

DynamicVectorClass<SideClass *> & SideClass::Array = InitialValues::g_8b4120;

// gamemd 0x6A46D0 SideClass::FindIndex(char const *) (?)
int SideClass::FindIndex(char const * id)
{
	// The count is read again on every pass.
	for (int i = 0; i < Array.Count; ++i) {
		if (Game_stricmp(Array.Items[i]->ID, id) == 0) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x6A4550 SideClass::SideClass(char const *)
SideClass::SideClass(char const * id) : AbstractTypeClass(id)
{
	// HouseTypes starts empty (no storage, growing by 10).
	Create_ID();
	// DynamicVectorClass::AddItem inlined: when the list cannot grow the
	// side stays out of it.
	SideClass * const self = this;
	Array.AddItem(self);
}

// gamemd 0x6A4610 SideClass::~SideClass()
// gamemd 0x6A4930 SideClass::~SideClass() (deleting)
SideClass::~SideClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	SideClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// HouseTypes' destructor (inlined in the original), then
	// AbstractTypeClass::~AbstractTypeClass (0x4109C0).
}

// gamemd 0x6A4920 SideClass::WhatAmI() const
AbstractType SideClass::WhatAmI() const
{
	return AbstractType::Side;
}

// gamemd 0x6A4910 SideClass::Size() const
int SideClass::Size() const
{
	return 0xB4;
}

#include "runtime/crc.h"

// gamemd 0x6A4710 SideClass::ComputeCRC(CRCEngine &) const
void SideClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc);
	crc(HouseTypes.Count); // +0xA8
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for SideClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0250 VectorClass<SideClass *>::~VectorClass() (deleting)
// gamemd 0x4F02A0 DynamicVectorClass<SideClass *>::~DynamicVectorClass() (deleting)
template VectorClass<SideClass *>::~VectorClass();
// gamemd 0x4EC560 VectorClass<SideClass *>::operator==(VectorClass<SideClass *> const &) const
template bool VectorClass<SideClass *>::operator==(VectorClass<SideClass *> const &) const;
// gamemd 0x4EC5A0 VectorClass<SideClass *>::SetCapacity(int, SideClass * *)
template bool VectorClass<SideClass *>::SetCapacity(int, SideClass * *);
// gamemd 0x4EC6E0 DynamicVectorClass<SideClass *>::SetCapacity(int, SideClass * *)
template bool DynamicVectorClass<SideClass *>::SetCapacity(int, SideClass * *);
// gamemd 0x4EC650 VectorClass<SideClass *>::Clear()
template void VectorClass<SideClass *>::Clear();
// gamemd 0x4E8A80 DynamicVectorClass<SideClass *>::Clear()
template void DynamicVectorClass<SideClass *>::Clear();
// gamemd 0x4EC680 VectorClass<SideClass *>::FindItemIndex(SideClass * const &) const
template int VectorClass<SideClass *>::FindItemIndex(SideClass * const &) const;
// gamemd 0x4EC790 DynamicVectorClass<SideClass *>::FindItemIndex(SideClass * const &) const
template int DynamicVectorClass<SideClass *>::FindItemIndex(SideClass * const &) const;
// gamemd 0x4EC6C0 VectorClass<SideClass *>::GetItemIndex(SideClass * const *) const
// gamemd 0x4E8AB0 VectorClass<SideClass *>::GetItemIndex(SideClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SideClass *>::GetItemIndex(SideClass * const *) const;
// gamemd 0x4E8AD0 VectorClass<SideClass *>::GetItem(int) const
template SideClass * VectorClass<SideClass *>::GetItem(int) const;

#include "platform/com.h"

// gamemd 0x6A4780 SideClass::Load(IStream *)
long OPENYR_SYSTEM_CALL SideClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ConstructNoInit(); // 0x410960, then the vtables again
	// The TypeList is constructed again over the words it holds (twice in
	// the executable: the class's constructor shell and the member's own):
	// no storage, initialized, growth 10, the storage it had dropped, not
	// freed.
	if constexpr (Fixes::Enabled) {
		// FIX SideLoadListLeak: the executable constructs the house type
		// list again over the words it holds, so the storage it had before
		// the load is never freed (lost on each load); this frees it
		// first.
		HouseTypes.Clear();
	}
	HouseTypes.Items = nullptr;        // +0x9C
	HouseTypes.Capacity = 0;           // +0xA0
	HouseTypes.IsInitialized = true;   // +0xA4
	HouseTypes.IsAllocated = false;    // +0xA5
	HouseTypes.Count = 0;              // +0xA8
	HouseTypes.CapacityIncrement = 10; // +0xAC
	// The executable reads the count into the stream argument's stack slot
	// and each index into the this argument's, unchecked: a failed read
	// leaves what the slot held, the previous index, or at first the
	// pointer itself (0 here, for both slots).
	int count = 0;
	stream->Read(&count, 4, nullptr); // slot +0x0C
	int index = 0;
	for (int i = 0; i < count; ++i) {
		stream->Read(&index, 4, nullptr);
		HouseTypes.AddItem(index); // inlined
	}
	return 0;
}

// gamemd 0x6A48A0 SideClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL SideClass::Save(IStream * stream, int clearDirty)
{
	long const result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The count goes through the clearDirty argument's stack slot, and the
	// loop runs to what that slot holds (the count written).
	int const count = HouseTypes.Count; // +0xA8
	stream->Write(&count, 4, nullptr);   // slot +0x10
	for (int i = 0; i < count; ++i) {
		stream->Write(&HouseTypes.Items[i], 4, nullptr); // +0x9C
	}
	return 0;
}

// gamemd 0x6A4740 SideClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL SideClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: C53DD372, 11D2151E, 60007581, B55B0508.
	*id = ClassID{0xC53DD372u, 0x151E, 0x11D2, {0x81, 0x75, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "trigger/triggerimage.h"

void SideClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractTypeClass::Pack_Image(image);
	// The house list's words (its vtable at +0x98 stays zero).
	Put32(image, 0x9C, IdOf(HouseTypes.Items));
	Put32(image, 0xA0, static_cast<unsigned>(HouseTypes.Capacity));
	image[0xA4] = HouseTypes.IsInitialized ? 1 : 0;
	image[0xA5] = HouseTypes.IsAllocated ? 1 : 0;
	Put32(image, 0xA8, static_cast<unsigned>(HouseTypes.Count));
	Put32(image, 0xAC, static_cast<unsigned>(HouseTypes.CapacityIncrement));
	Put32(image, 0xB0, static_cast<unsigned>(HouseTypes.unknown_18));
}

void SideClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractTypeClass::Unpack_Image(image);
	// HouseTypes (+0x98 .. +0xAF): made anew by Load.
	HouseTypes.unknown_18 = static_cast<int>(Get32(image, 0xB0)); // the TypeList's last word
}
