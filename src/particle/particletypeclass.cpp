#include "particle/particletypeclass.h"

#include "object/pointerexpirednotification.h"
#include "platform/stricmp.h"
#include "types/warheadtypeclass.h"
#include "runtime/crc.h"

DynamicVectorClass<ParticleTypeClass *> ParticleTypeClass::Array; // 0xA83D98

// gamemd 0x645950 ParticleTypeClass::~ParticleTypeClass() (deleting)
ParticleTypeClass::~ParticleTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	// Two DynamicVectorClass::RemoveItem bodies inlined after their
	// searches (slot 4): the type listeners, then the type array.
	AbstractClass * const listener = this;
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array; // 0xB0F670
	int index = listeners.FindItemIndex(listener);
	if (index != -1 && index < listeners.Count) {
		listeners.RemoveItem(index);
	}
	ParticleTypeClass * const self = this;
	index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// ColorList's destructor (inlined in the original), then
	// ObjectTypeClass::~ObjectTypeClass (0x5F7400).
}

// gamemd 0x645620 ParticleTypeClass::GetClassID(CLSID *) const
long ParticleTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 703E044B, 11D20FB1, 60007281, B55B0508.
	*id = ClassID{0x703E044Bu, 0x0FB1, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x6458B0 ParticleTypeClass::PointerExpired(AbstractClass *, bool)
void ParticleTypeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (static_cast<AbstractClass *>(Warhead) == object) { // +0x2E4, compared as addresses
		Warhead = nullptr;
	}
}

// gamemd 0x6454E0 ParticleTypeClass::ComputeCRC(CRCEngine &) const
void ParticleTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(MaxDC);                                       // +0x2DC
	crc(MaxEC);                                       // +0x2E0
	crc(Damage);                                      // +0x2E8
	crc(StartFrame);                                  // +0x2EC
	crc(NumLoopFrames);                               // +0x2F0
	crc(Translucency);                                // +0x2F4
	crc(WindEffect);                                  // +0x2F8
	crc(Velocity);                                    // +0x2FC  the float overload
	crc(Deacc);                                       // +0x300
	crc(Radius);                                      // +0x304
	crc(DeleteOnStateLimit);                          // +0x308
	crc(static_cast<char>(EndStateAI));               // +0x309  the byte overload (0x4A1C10)
	crc(static_cast<char>(StartStateAI));             // +0x30A
	crc(static_cast<char>(StateAIAdvance));           // +0x30B
	crc(static_cast<int>(Translucent25State));        // +0x30D  zero-extended to an int
	crc(static_cast<int>(Translucent50State));        // +0x30E
	crc(Normalized);                                  // +0x30F
	crc(NextParticle);                                // +0x310
	crc(BehavesLike);                                 // +0x314
	crc(ColorSpeed);                                  // +0x2B0  the double overload
}

// gamemd 0x6458D0 ParticleTypeClass::FindBehavesLike(char const *) (?)
int ParticleTypeClass::FindBehavesLike(char const * name)
{
	// The five names at 0x8370BC, in this order.
	static char const * const Names[5] = {"Gas", "Smoke", "Fire", "Spark", "Railgun"};
	for (int i = 0; i < 5; ++i) {
		if (Platform_Stricmp(name, Names[i]) == 0) {
			return i;
		}
	}
	return -1;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ParticleTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0C50 VectorClass<ParticleTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0CA0 DynamicVectorClass<ParticleTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ParticleTypeClass *>::~VectorClass();
// gamemd 0x4EEB60 VectorClass<ParticleTypeClass *>::operator==(VectorClass<ParticleTypeClass *> const &) const
template bool VectorClass<ParticleTypeClass *>::operator==(VectorClass<ParticleTypeClass *> const &) const;
// gamemd 0x4EEBA0 VectorClass<ParticleTypeClass *>::SetCapacity(int, ParticleTypeClass * *)
template bool VectorClass<ParticleTypeClass *>::SetCapacity(int, ParticleTypeClass * *);
// gamemd 0x4EECE0 DynamicVectorClass<ParticleTypeClass *>::SetCapacity(int, ParticleTypeClass * *)
template bool DynamicVectorClass<ParticleTypeClass *>::SetCapacity(int, ParticleTypeClass * *);
// gamemd 0x4EEC50 VectorClass<ParticleTypeClass *>::Clear()
template void VectorClass<ParticleTypeClass *>::Clear();
// gamemd 0x4E9080 DynamicVectorClass<ParticleTypeClass *>::Clear()
template void DynamicVectorClass<ParticleTypeClass *>::Clear();
// gamemd 0x4EEC80 VectorClass<ParticleTypeClass *>::FindItemIndex(ParticleTypeClass * const &) const
template int VectorClass<ParticleTypeClass *>::FindItemIndex(ParticleTypeClass * const &) const;
// gamemd 0x4EED90 DynamicVectorClass<ParticleTypeClass *>::FindItemIndex(ParticleTypeClass * const &) const
template int DynamicVectorClass<ParticleTypeClass *>::FindItemIndex(ParticleTypeClass * const &) const;
// gamemd 0x4EECC0 VectorClass<ParticleTypeClass *>::GetItemIndex(ParticleTypeClass * const *) const
// gamemd 0x4E90B0 VectorClass<ParticleTypeClass *>::GetItemIndex(ParticleTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ParticleTypeClass *>::GetItemIndex(ParticleTypeClass * const *) const;
// gamemd 0x4E90D0 VectorClass<ParticleTypeClass *>::GetItem(int) const
template ParticleTypeClass * VectorClass<ParticleTypeClass *>::GetItem(int) const;
