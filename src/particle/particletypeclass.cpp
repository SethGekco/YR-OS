#include "particle/particletypeclass.h"

#include "object/pointerexpirednotification.h"
#include "platform/stricmp.h"
#include "types/warheadtypeclass.h"
#include "runtime/crc.h"

DynamicVectorClass<ParticleTypeClass *> ParticleTypeClass::Array; // 0xA83D98

#include "runtime/gamenew.h"

// gamemd 0x644BE0 ParticleTypeClass::ParticleTypeClass(char const *)
ParticleTypeClass::ParticleTypeClass(char const * id)
	: ObjectTypeClass(id) // 0x5F7090
{
	NextParticleOffset = CoordStruct{0, 0, 0}; // +0x294
	XVelocity = 1;          // +0x2A0
	YVelocity = 1;          // +0x2A4
	MinZVelocity = 0;       // +0x2A8
	ZVelocityRange = 1;     // +0x2AC
	ColorSpeed = 0.0;       // +0x2B0
	// ColorList (+0x2B8): VectorClass<ColorStruct>(0, nullptr) (0x478850),
	// Count 0, CapacityIncrement 10 - the member's own construction.
	StartColor1 = ColorStruct{0, 0, 0}; // +0x2D4
	StartColor2 = ColorStruct{0, 0, 0}; // +0x2D7
	Translucent25State = 0xFF;  // +0x30D
	Translucent50State = 0xFF;  // +0x30E
	MaxDC = 0;              // +0x2DC
	MaxEC = 1;              // +0x2E0
	Warhead = nullptr;      // +0x2E4
	Damage = 0;             // +0x2E8
	StartFrame = 0;         // +0x2EC
	NumLoopFrames = 1;      // +0x2F0
	Translucency = 0;       // +0x2F4
	WindEffect = 0;         // +0x2F8
	Velocity = 0.0f;        // +0x2FC
	Deacc = 0.0f;           // +0x300
	Radius = 0;             // +0x304
	DeleteOnStateLimit = false; // +0x308
	EndStateAI = 0;         // +0x309
	StartStateAI = 0;       // +0x30A
	StateAIAdvance = 4;     // +0x30B
	FinalDamageState = 0;   // +0x30C
	Normalized = false;     // +0x30F
	NextParticle = -1;      // +0x310
	BehavesLike = -1;       // +0x314
	// DynamicVectorClass::AddItem inlined twice: the type array, then the
	// invalid-type notification list.
	Array.AddItem(this); // 0xA83D98
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this); // 0xB0F670
	IsLogic = false; // +0x234
}

// gamemd 0x645430 ParticleTypeClass::FindOrAllocate(char const *)
int ParticleTypeClass::FindOrAllocate(char const * name)
{
	if (Platform_Stricmp(name, "<none>") == 0) { // 0x817474
		return -1;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA83DA8
		if (Platform_Stricmp(name, Array.Items[i]->ID) == 0) { // 0xA83D9C; +0x24
			return i;
		}
	}
	ParticleTypeClass * const made = GameNew<ParticleTypeClass>(name); // 0x318 bytes
	// FindItemIndex inlined: a type that did not make it into Array is not
	// found. (Without memory the search is for null, which only a null
	// entry would match.)
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == made) {
			return i;
		}
	}
	return -1;
}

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

// gamemd 0x645820 ParticleTypeClass::FindOrMake(char const *) (?)
ParticleTypeClass * ParticleTypeClass::FindOrMake(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA83DA8, read anew each time
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // 0xA83D9C; +0x24
			return Array.Items[i];
		}
	}
	return GameNew<ParticleTypeClass>(name); // 0x318 bytes; 0x644BE0
}
