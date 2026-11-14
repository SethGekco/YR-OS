#include "particle/particlesystemtypeclass.h"

// gamemd 0x6447A0 ParticleSystemTypeClass::GetClassID(CLSID *) const
long ParticleSystemTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords at 0x7E96D0: 703E044A, 11D20FB1, 60007281, B55B0508.
	*id = ClassID{0x703E044Au, 0x0FB1, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ParticleSystemTypeClass *:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0CF0 VectorClass<ParticleSystemTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0D40 DynamicVectorClass<ParticleSystemTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ParticleSystemTypeClass *>::~VectorClass();
// gamemd 0x4EEDC0 VectorClass<ParticleSystemTypeClass *>::operator==(VectorClass<ParticleSystemTypeClass *> const &) const
template bool VectorClass<ParticleSystemTypeClass *>::operator==(VectorClass<ParticleSystemTypeClass *> const &) const;
// gamemd 0x4EEE00 VectorClass<ParticleSystemTypeClass *>::SetCapacity(int, ParticleSystemTypeClass * *)
template bool VectorClass<ParticleSystemTypeClass *>::SetCapacity(int, ParticleSystemTypeClass * *);
// gamemd 0x4EEF40 DynamicVectorClass<ParticleSystemTypeClass *>::SetCapacity(int, ParticleSystemTypeClass * *)
template bool DynamicVectorClass<ParticleSystemTypeClass *>::SetCapacity(int, ParticleSystemTypeClass * *);
// gamemd 0x4EEEB0 VectorClass<ParticleSystemTypeClass *>::Clear()
template void VectorClass<ParticleSystemTypeClass *>::Clear();
// gamemd 0x4E90E0 DynamicVectorClass<ParticleSystemTypeClass *>::Clear()
template void DynamicVectorClass<ParticleSystemTypeClass *>::Clear();
// gamemd 0x4EEEE0 VectorClass<ParticleSystemTypeClass *>::FindItemIndex(ParticleSystemTypeClass * const &) const
template int VectorClass<ParticleSystemTypeClass *>::FindItemIndex(ParticleSystemTypeClass * const &) const;
// gamemd 0x4EEFF0 DynamicVectorClass<ParticleSystemTypeClass *>::FindItemIndex(ParticleSystemTypeClass * const &) const
template int DynamicVectorClass<ParticleSystemTypeClass *>::FindItemIndex(ParticleSystemTypeClass * const &) const;
// gamemd 0x4EEF20 VectorClass<ParticleSystemTypeClass *>::GetItemIndex(ParticleSystemTypeClass * const *) const
// gamemd 0x4E9110 VectorClass<ParticleSystemTypeClass *>::GetItemIndex(ParticleSystemTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ParticleSystemTypeClass *>::GetItemIndex(ParticleSystemTypeClass * const *) const;
// gamemd 0x4E9130 VectorClass<ParticleSystemTypeClass *>::GetItem(int) const
template ParticleSystemTypeClass * VectorClass<ParticleSystemTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for ParticleSystemTypeClass const
// *: each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x45A9C0 VectorClass<ParticleSystemTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x45AA10 DynamicVectorClass<ParticleSystemTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x717B70 TypeList<ParticleSystemTypeClass const *>::~TypeList() (deleting)
template VectorClass<ParticleSystemTypeClass const *>::~VectorClass();
// gamemd 0x45A180 VectorClass<ParticleSystemTypeClass const *>::operator==(VectorClass<ParticleSystemTypeClass const *> const &) const
template bool VectorClass<ParticleSystemTypeClass const *>::operator==(VectorClass<ParticleSystemTypeClass const *> const &) const;
// gamemd 0x45A1C0 VectorClass<ParticleSystemTypeClass const *>::SetCapacity(int, ParticleSystemTypeClass const * *)
template bool VectorClass<ParticleSystemTypeClass const *>::SetCapacity(int, ParticleSystemTypeClass const * *);
// gamemd 0x45A300 DynamicVectorClass<ParticleSystemTypeClass const *>::SetCapacity(int, ParticleSystemTypeClass const * *)
template bool DynamicVectorClass<ParticleSystemTypeClass const *>::SetCapacity(int, ParticleSystemTypeClass const * *);
// gamemd 0x459F90 DynamicVectorClass<ParticleSystemTypeClass const *>::Clear()
template void DynamicVectorClass<ParticleSystemTypeClass const *>::Clear();
// gamemd 0x45A2A0 VectorClass<ParticleSystemTypeClass const *>::FindItemIndex(ParticleSystemTypeClass const * const &) const
template int VectorClass<ParticleSystemTypeClass const *>::FindItemIndex(ParticleSystemTypeClass const * const &) const;
// gamemd 0x45A3B0 DynamicVectorClass<ParticleSystemTypeClass const *>::FindItemIndex(ParticleSystemTypeClass const * const &) const
template int DynamicVectorClass<ParticleSystemTypeClass const *>::FindItemIndex(ParticleSystemTypeClass const * const &) const;
// gamemd 0x45A2E0 VectorClass<ParticleSystemTypeClass const *>::GetItemIndex(ParticleSystemTypeClass const * const *) const
// gamemd 0x459FC0 VectorClass<ParticleSystemTypeClass const *>::GetItemIndex(ParticleSystemTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ParticleSystemTypeClass const *>::GetItemIndex(ParticleSystemTypeClass const * const *) const;
// gamemd 0x459FE0 VectorClass<ParticleSystemTypeClass const *>::GetItem(int) const
template ParticleSystemTypeClass const * VectorClass<ParticleSystemTypeClass const *>::GetItem(int) const;

#include "game/initialvalues.h"
#include "platform/stricmp.h"
#include "runtime/crc.h"

DynamicVectorClass<ParticleSystemTypeClass *> & ParticleSystemTypeClass::Array = InitialValues::g_a83d68;

// gamemd 0x6440A0 ParticleSystemTypeClass::ParticleSystemTypeClass(char const *)
ParticleSystemTypeClass::ParticleSystemTypeClass(char const * id)
	: ObjectTypeClass(id)
{
	HoldsWhat = -1;
	BehavesLike = -1;
	Lifetime = -1;
	Spawns = false;
	SpawnFrames = 1;
	Slowdown = 0.0f;
	ParticleCap = 50;
	SpawnRadius = 0;
	SpawnCutoff = 0.0f;
	SpawnTranslucencyCutoff = 0.0f;
	SpawnDirection[0] = 0.0f;
	SpawnDirection[1] = 0.0f;
	SpawnDirection[2] = 0.0f;
	ParticlesPerCoord = 0.1;        // 0x3FB999999999999A
	SpiralDeltaPerCoord = 0.025;    // 0x3F9999999999999A
	SpiralRadius = 25.0;            // 0x4039000000000000
	PositionPerturbationCoefficient = 0.0;
	MovementPerturbationCoefficient = 0.0;
	VelocityPerturbationCoefficient = 0.0;
	SpawnSparkPercentage = 0.0;
	SparkSpawnFrames = 0;
	LightSize = 0;
	LaserColor = ColorStruct{0, 0, 0};
	Laser = false;
	OneFrameLight = false;
	Create_ID();
	Array.AddItem(this);
	IsLogic = true; // +0x234
}

// gamemd 0x644960 ParticleSystemTypeClass::~ParticleSystemTypeClass() (deleting)
ParticleSystemTypeClass::~ParticleSystemTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	ParticleSystemTypeClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// ObjectTypeClass::~ObjectTypeClass (0x5F7400) follows.
}

// gamemd 0x644700 ParticleSystemTypeClass::ComputeCRC(CRCEngine &) const
void ParticleSystemTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(HoldsWhat);               // +0x294
	crc(Spawns);                  // +0x298
	crc(SpawnFrames);             // +0x29C
	crc(Slowdown);                // +0x2A0  the float overload
	crc(ParticleCap);             // +0x2A4
	crc(SpawnRadius);             // +0x2A8
	crc(SpawnCutoff);             // +0x2AC
	crc(SpawnTranslucencyCutoff); // +0x2B0
	crc(BehavesLike);             // +0x2B4
	crc(Lifetime);                // +0x2B8
}

// gamemd 0x644850 ParticleSystemTypeClass::FindBehavesLike(char const *) (?)
int ParticleSystemTypeClass::FindBehavesLike(char const * name)
{
	// The five names at 0x836EE0, in this order.
	static char const * const Names[5] = {"Smoke", "Gas", "Fire", "Spark", "Railgun"};
	for (int i = 0; i < 5; ++i) {
		if (Platform_Stricmp(name, Names[i]) == 0) {
			return i;
		}
	}
	return -1;
}

#include "runtime/gamenew.h"

// gamemd 0x644890 ParticleSystemTypeClass::FindOrAllocate(char const *)
ParticleSystemTypeClass * ParticleSystemTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA83D78, read again each step
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24
			return Array.Items[i];
		}
	}
	return GameNew<ParticleSystemTypeClass>(name); // 0x310 bytes; 0x6440A0
}
