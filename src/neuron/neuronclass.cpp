#include "neuron/neuronclass.h"

#include "game/globals.h"
#include "object/pointerexpirednotification.h"
#include "runtime/crc.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"
#include "types/technotypeclass.h" // ClassID

#include <initializer_list>

// gamemd 0x43A350 NeuronClass::NeuronClass()
NeuronClass::NeuronClass()
{
	// AbstractClass's constructor (0x410170) has run; the pointers are
	// null by their initializers.
	unknown_timer_30.StartTime = Unsorted::CurrentFrame; // +0x30; 0xA8ED84
	// Both appends are DynamicVectorClass::AddItem inlined.
	PointerExpiredNotification::NotifyInvalidTeam.Array.AddItem(this); // 0xB0F5D8
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this); // 0xB0F670
}

// gamemd 0x43A440 NeuronClass::~NeuronClass()
// gamemd 0x43A9C0 NeuronClass::~NeuronClass() (deleting)
NeuronClass::~NeuronClass()
{
	// DynamicVectorClass::RemoveItem inlined after each search (slot 4).
	for (DynamicVectorClass<AbstractClass *> * list : {&PointerExpiredNotification::NotifyInvalidType.Array,
			 &PointerExpiredNotification::NotifyInvalidTeam.Array}) {
		int const index = list->FindItemIndex(this);
		if (index != -1 && index < list->Count) {
			list->RemoveItem(index);
		}
	}
	// AbstractClass's destructor body (0x4101F0) follows.
}

// gamemd 0x43A500 NeuronClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL NeuronClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords at 0x7E9980: 0x241AB316, 0x11D24CF5, 0x100026BC,
	// 0x4DB08F4B.
	*id = ClassID{0x241AB316, 0x4CF5, 0x11D2, {0xBC, 0x26, 0x00, 0x10, 0x4B, 0x8F, 0xB0, 0x4D}};
	return 0;
}

// gamemd 0x43A540 NeuronClass::Load(IStream *)
long OPENYR_SYSTEM_CALL NeuronClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (0x4101C0) sets the vtables only.
	SwizzleManagerClass::Instance.Swizzle(&unknown_ptr_28); // 0x6CF240
	SwizzleManagerClass::Instance.Swizzle(&unknown_ptr_24);
	SwizzleManagerClass::Instance.Swizzle(&unknown_ptr_2C);
	return 0;
}

// gamemd 0x43A5B0 NeuronClass::Save(IStream *, int)
long OPENYR_SYSTEM_CALL NeuronClass::Save(IStream * stream, int clearDirty)
{
	long const result = Internal_Save(stream, clearDirty); // 0x410320
	return static_cast<int>(result) < 0 ? result : 0;
}

void NeuronClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, IdOf(unknown_ptr_24));
	Put32(image, 0x28, IdOf(unknown_ptr_28));
	Put32(image, 0x2C, IdOf(unknown_ptr_2C));
	Put32(image, 0x30, static_cast<unsigned>(unknown_timer_30.StartTime));
	Put32(image, 0x34, static_cast<unsigned>(unknown_timer_30.Clock));
}

void NeuronClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	unknown_ptr_24 = FromId<void>(Get32(image, 0x24));
	unknown_ptr_28 = FromId<void>(Get32(image, 0x28));
	unknown_ptr_2C = FromId<void>(Get32(image, 0x2C));
	unknown_timer_30.StartTime = static_cast<int>(Get32(image, 0x30));
	unknown_timer_30.Clock = static_cast<int>(Get32(image, 0x34));
}

// gamemd 0x43A5D0 NeuronClass::ComputeCRC(CRCEngine &) const
void NeuronClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc); // 0x410410
	crc(Unsorted::CurrentFrame - unknown_timer_30.StartTime); // 0x4A1D50
}

// gamemd 0x43A600 BrainClass::~BrainClass()
// gamemd 0x43AA90 BrainClass::~BrainClass() (deleting)
BrainClass::~BrainClass()
{
	int const count = Neurons.Count; // +0x14
	for (int i = 0; i < count; ++i) {
		NeuronClass * const neuron = Neurons.Items[i]; // +0x08
		if (neuron != nullptr) {
			delete neuron; // slot 8, the deleting destructor
		}
		Neurons.Items[i] = nullptr;
	}
	Neurons.Clear(); // slot 3
	// The list's destructor follows (inlined in the original: the memory
	// freed when it is the list's own).
}

// The vector functions the executable holds for NeuronClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x43ACB0 VectorClass<NeuronClass *>::~VectorClass() (deleting)
template VectorClass<NeuronClass *>::~VectorClass();
// gamemd 0x43AB30 VectorClass<NeuronClass *>::operator==(VectorClass<NeuronClass *> const &) const
template bool VectorClass<NeuronClass *>::operator==(VectorClass<NeuronClass *> const &) const;
// gamemd 0x43AB70 VectorClass<NeuronClass *>::SetCapacity(int, NeuronClass * *)
template bool VectorClass<NeuronClass *>::SetCapacity(int, NeuronClass * *);
// gamemd 0x43AC20 VectorClass<NeuronClass *>::Clear()
template void VectorClass<NeuronClass *>::Clear();
// gamemd 0x43AC50 VectorClass<NeuronClass *>::FindItemIndex(NeuronClass * const &) const
template int VectorClass<NeuronClass *>::FindItemIndex(NeuronClass * const &) const;
// gamemd 0x43AC90 VectorClass<NeuronClass *>::GetItemIndex(NeuronClass * const *) const
template int VectorClass<NeuronClass *>::GetItemIndex(NeuronClass * const *) const;
// gamemd 0x43AB20 VectorClass<NeuronClass *>::GetItem(int) const
template NeuronClass * VectorClass<NeuronClass *>::GetItem(int) const;
