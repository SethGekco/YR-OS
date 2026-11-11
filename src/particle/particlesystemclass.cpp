#include "particle/particlesystemclass.h"

#include "game/initialvalues.h"

#include "particle/particleclass.h"
#include "particle/particlesystemtypeclass.h"
#include "runtime/crc.h"

// gamemd 0x6301A0 ParticleSystemClass::GetClassID(ClassID *) const
long ParticleSystemClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0E272DC8, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassID{0x0E272DC8, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x62FE60 ParticleSystemClass::IsDead() const
bool ParticleSystemClass::IsDead() const
{
	return TimeToDie && Particles.Count == 0;
}

// gamemd 0x6301E0 ParticleSystemClass::UnInit()
void ParticleSystemClass::UnInit()
{
	TimeToDie = true;
}

// gamemd 0x62FE90 ParticleSystemClass::PointerExpired(AbstractClass *, bool)
void ParticleSystemClass::PointerExpired(AbstractClass * object, bool removed)
{
	ObjectClass::PointerExpired(object, removed); // 0x5F5230
	// The pointer is looked for among the particles whatever it is (the
	// vector's slot 4); RemoveItem inlined.
	ParticleClass * const particle = static_cast<ParticleClass *>(object);
	int const index = Particles.FindItemIndex(particle); // +0xBC
	if (index != -1 && index < Particles.Count) {
		Particles.RemoveItem(index);
	}
	if (object == Type) { // +0xAC
		Type = nullptr;
	}
	if (object == Target) { // +0xE4
		Target = nullptr;
	}
	if (object == Owner) { // +0xE0
		TimeToDie = true; // +0xF8
		Owner = nullptr;
	}
}

// gamemd 0x630100 ParticleSystemClass::ComputeCRC(CRCEngine &) const
void ParticleSystemClass::ComputeCRC(CRCEngine & crc) const
{
	ObjectClass::ComputeCRC(crc); // 0x5F6250
	for (int i = 0; i < Particles.Count; ++i) {
		crc(Particles.Items[i]->Fetch_ID());
	}
	if (Owner != nullptr) {
		crc(Owner->Fetch_ID());
	}
	if (Target != nullptr) {
		crc(Target->Fetch_ID());
	}
	// SpawnFrames goes through the float overload (0x4A1D70) in the
	// original and Lifetime through the int one: the same four bytes each.
	crc(SpawnFrames); // +0xE8
	crc(Lifetime);    // +0xEC
}

// gamemd 0x630220 ParticleSystemClass::GetType() const
ObjectTypeClass * ParticleSystemClass::GetType() const
{
	return Type; // +0xAC
}

DynamicVectorClass<ParticleSystemClass *> & ParticleSystemClass::Array = InitialValues::ParticleSystemClass_Array;
