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

#include "runtime/vectorclass.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "particle/particletypeclass.h"
#include "runtime/gamenew.h"
#include "techno/technoclass.h"
#include "trigger/destroyedobjects.h"

#include <cstring>

// gamemd 0x62DC50 ParticleSystemClass::ParticleSystemClass(ParticleSystemTypeClass*, const CoordStruct&, AbstractClass*, ObjectClass*, const CoordStruct&, HouseClass*)
ParticleSystemClass::ParticleSystemClass(ParticleSystemTypeClass * type, CoordStruct const & coords,
	AbstractClass * target, ObjectClass * owner, CoordStruct const & targetCoords, HouseClass * ownerHouse)
{
	Type = type;
	SpawnDistanceToOwner = CoordStruct{0, 0, 0};
	TargetCoords = CoordStruct{InitialValues::g_ac4a58, InitialValues::g_ac4a5c, InitialValues::g_ac4a60}; // the zero coordinates at 0xAC4A58
	Owner = nullptr;
	Target = nullptr;
	// fild / fstp: the type's int as a float (see the field's note).
	float const frames = static_cast<float>(type->SpawnFrames); // type +0x29C
	std::memcpy(&SpawnFrames, &frames, sizeof frames);
	Lifetime = type->Lifetime;                 // type +0x2B8
	SparkSpawnFrames = type->SparkSpawnFrames; // type +0x300
	SpotlightRadius = 29;
	TimeToDie = false;
	unknown_bool_F9 = false;
	OwnerHouse = nullptr;
	Create_ID();
	Array.AddItem(this); // 0xA80208
	Particles.Clear();   // slot 3
	OwnerHouse = ownerHouse;
	if (target == nullptr) {
		TargetCoords = targetCoords;
	} else {
		CoordStruct buffer;
		TargetCoords = *target->GetCoords(&buffer); // slot 18
		// The target's coordinates are asked for again for the cell.
		CoordStruct const * const where = target->GetCoords(&buffer);
		CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{where->X, where->Y});
		if ((cell->Flags & 0x100) != 0 && target->WhatAmI() == AbstractType::Cell) { // +0x140; kind 11
			TargetCoords.Z += InitialValues::g_ac4a8c; // the bridge height
		}
	}
	CoordStruct const place = coords;
	if (owner == nullptr) {
		Owner = nullptr;
		Target = target;
	} else {
		Owner = owner;
		TechnoClass const * const techno = AbstractClass::AsTechno(owner); // 0x40DD70
		if (techno != nullptr) {
			Target = techno->Target; // +0x2B4
		}
	}
	ObjectClass::Unlimbo(place, DirType::North); // a direct call of 0x5F4EC0; the answer is dropped
	if (Owner != nullptr) {
		CoordStruct buffer;
		CoordStruct const * const base = Owner->GetCoords(&buffer); // slot 18
		SpawnDistanceToOwner = CoordStruct{Location.X - base->X, Location.Y - base->Y, Location.Z - base->Z}; // +0x9C
	}
	// A second entry in the object listeners (0xB0F720).
	PointerExpiredNotification::NotifyInvalidObject.Array.AddItem(this);
}

// gamemd 0x62E070 ParticleSystemClass::~ParticleSystemClass()
// gamemd 0x630230 ParticleSystemClass::~ParticleSystemClass() (deleting)
ParticleSystemClass::~ParticleSystemClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	ObjectClass::Limbo(); // a direct call of 0x5F4D30
	while (Particles.Count != 0) { // +0xCC
		ParticleClass * const first = Particles.Items[0];
		if (first != nullptr) {
			delete first; // slot 8 with the delete flag
		}
		// The first entry is read again (see the quirk in the header):
		// whatever stands there now leaves DestroyedObjects (0xB0F698)...
		AbstractClass * const key = Particles.Items[0];
		int index = DestroyedObjects.FindItemIndex(key); // slot 4
		if (index != -1 && index < DestroyedObjects.Count) {
			DestroyedObjects.RemoveItem(index);
		}
		// ... and the list (the search is given the first entry itself).
		index = Particles.FindItemIndex(Particles.Items[0]);
		if (index != -1 && index < Particles.Count) {
			Particles.RemoveItem(index);
		}
	}
	Type = nullptr;
	// Three DynamicVectorClass::RemoveItem bodies inlined after their
	// searches (slot 4).
	ParticleSystemClass * const self = this;
	int index = Array.FindItemIndex(self); // 0xA80208
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	AbstractClass * const listener = this;
	DynamicVectorClass<AbstractClass *> & types = PointerExpiredNotification::NotifyInvalidType.Array; // 0xB0F670
	index = types.FindItemIndex(listener);
	if (index != -1 && index < types.Count) {
		types.RemoveItem(index);
	}
	DynamicVectorClass<AbstractClass *> & objects = PointerExpiredNotification::NotifyInvalidObject.Array; // 0xB0F720
	index = objects.FindItemIndex(listener);
	if (index != -1 && index < objects.Count) {
		objects.RemoveItem(index);
	}
	// Particles' destructor (inlined in the original), then
	// ObjectClass::~ObjectClass (0x5F3B80).
}

// gamemd 0x62E380 ParticleSystemClass::SpawnParticle(const CoordStruct&, const CoordStruct&)
ParticleClass * ParticleSystemClass::SpawnParticle(CoordStruct const * coords, CoordStruct const * target)
{
	if (Type->HoldsWhat == -1) { // type +0x294
		return nullptr;
	}
	// operator new(0x138), then the constructor with the type at that
	// index of ParticleTypeClass::Array (0xA83D9C), unchecked.
	ParticleClass * const particle =
		GameNew<ParticleClass>(ParticleTypeClass::Array.Items[Type->HoldsWhat], coords, target, this);
	if (particle == nullptr) {
		return nullptr;
	}
	Particles.AddItem(particle); // inlined
	return particle;
}

// gamemd 0x62E430 ParticleSystemClass::SpawnParticle(ParticleTypeClass*, const CoordStruct&)
ParticleClass * ParticleSystemClass::SpawnParticle(ParticleTypeClass * type, CoordStruct const * coords)
{
	// The target is the zero CoordStruct at 0xAC4A58.
	CoordStruct const nowhere{InitialValues::g_ac4a58, InitialValues::g_ac4a5c, InitialValues::g_ac4a60};
	ParticleClass * const particle = GameNew<ParticleClass>(type, coords, &nowhere, this);
	if (particle == nullptr) {
		return nullptr;
	}
	Particles.AddItem(particle); // inlined
	return particle;
}

// The vector functions the executable holds for ParticleSystemClass *: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EFB70 VectorClass<ParticleSystemClass *>::~VectorClass() (deleting)
// gamemd 0x4EFBC0 DynamicVectorClass<ParticleSystemClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ParticleSystemClass *>::~VectorClass();
// gamemd 0x4EAB40 VectorClass<ParticleSystemClass *>::operator==(VectorClass<ParticleSystemClass *> const &) const
template bool VectorClass<ParticleSystemClass *>::operator==(VectorClass<ParticleSystemClass *> const &) const;
// gamemd 0x4EAB80 VectorClass<ParticleSystemClass *>::SetCapacity(int, ParticleSystemClass * *)
template bool VectorClass<ParticleSystemClass *>::SetCapacity(int, ParticleSystemClass * *);
// gamemd 0x4EACC0 DynamicVectorClass<ParticleSystemClass *>::SetCapacity(int, ParticleSystemClass * *)
template bool DynamicVectorClass<ParticleSystemClass *>::SetCapacity(int, ParticleSystemClass * *);
// gamemd 0x4EAC30 VectorClass<ParticleSystemClass *>::Clear()
template void VectorClass<ParticleSystemClass *>::Clear();
// gamemd 0x4E8660 DynamicVectorClass<ParticleSystemClass *>::Clear()
template void DynamicVectorClass<ParticleSystemClass *>::Clear();
// gamemd 0x4EAC60 VectorClass<ParticleSystemClass *>::FindItemIndex(ParticleSystemClass * const &) const
template int VectorClass<ParticleSystemClass *>::FindItemIndex(ParticleSystemClass * const &) const;
// gamemd 0x4EAD70 DynamicVectorClass<ParticleSystemClass *>::FindItemIndex(ParticleSystemClass * const &) const
template int DynamicVectorClass<ParticleSystemClass *>::FindItemIndex(ParticleSystemClass * const &) const;
// gamemd 0x4EACA0 VectorClass<ParticleSystemClass *>::GetItemIndex(ParticleSystemClass * const *) const
// gamemd 0x4E8690 VectorClass<ParticleSystemClass *>::GetItemIndex(ParticleSystemClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ParticleSystemClass *>::GetItemIndex(ParticleSystemClass * const *) const;
// gamemd 0x4E86B0 VectorClass<ParticleSystemClass *>::GetItem(int) const
template ParticleSystemClass * VectorClass<ParticleSystemClass *>::GetItem(int) const;
