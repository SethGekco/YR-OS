#include "particle/particlesystemclass.h"

#include "game/initialvalues.h"

#include "particle/particleclass.h"
#include "particle/particlesystemtypeclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"

// gamemd 0x6301A0 ParticleSystemClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL ParticleSystemClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0E272DC8, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassID{0x0E272DC8, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <cstring>

// gamemd 0x62FF20 ParticleSystemClass::Load(IStream *)
long OPENYR_SYSTEM_CALL ParticleSystemClass::Load(IStream * stream)
{
	// FIX ParticleLoadStaleOwnerHouse: the executable takes back OwnerHouse
	// (+0xFC) as the saving game wrote it (it is not handed to the swizzle
	// manager), a stale pointer C++ cannot reproduce (the default takes the
	// image's word back as the pointer); this takes it back as null.
	long result = ObjectClass::Load(stream); // 0x5F5E80
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor in place: ObjectClass's (0x5F3B50; the
	// object has it), then the particle vector constructed again over the
	// image (VectorClass's constructor 0x6302A0 with no items; increment
	// 10, count 0), which drops the image's stale pointer without freeing
	// it. Here the vector held nothing loaded; one it held is freed.
	Particles.Clear();
	Particles.IsInitialized = true;   // +0xC8
	Particles.CapacityIncrement = 10; // +0xD0
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110
	swizzle.Swizzle(reinterpret_cast<void **>(&Type));   // +0xAC; 0x6CF240
	swizzle.Swizzle(reinterpret_cast<void **>(&Target)); // +0xE4
	swizzle.Swizzle(reinterpret_cast<void **>(&Owner));  // +0xE0
	// The count goes through the this argument's stack slot, zeroed first.
	int count = 0;
	result = stream->Read(&count, 4, nullptr); // slot +0x0C
	if (static_cast<int>(result) < 0) {
		return result;
	}
	while (count-- != 0) {
		// Each address through the stream argument's slot, zeroed first
		// (the bytes read go to a local nothing reads).
		unsigned id = 0;
		unsigned long read = 0;
		result = stream->Read(&id, 4, &read);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		// DynamicVectorClass::AddItem inlined: a full vector that may not
		// grow drops the entry.
		ParticleClass * const particle = TriggerImage::FromId<ParticleClass>(id);
		Particles.AddItem(particle);
	}
	for (int i = 0; i < Particles.Count; ++i) { // +0xCC, read again each step
		swizzle.Swizzle(reinterpret_cast<void **>(&Particles.Items[i])); // +0xC0
	}
	return 0;
}

// gamemd 0x630090 ParticleSystemClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL ParticleSystemClass::Save(IStream * stream, int clearDirty)
{
	// AbstractClass's part straight away: ObjectClass's Save is skipped.
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The count goes through the clearDirty argument's stack slot, and the
	// loop runs to what that slot holds.
	int const count = Particles.Count; // +0xCC
	result = stream->Write(&count, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		unsigned const id = TriggerImage::IdOf(Particles.Items[i]); // +0xC0, the address cut to 32 bits
		result = stream->Write(&id, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}
	// The last write's answer (or the count's), not 0.
	return result;
}

void ParticleSystemClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectClass::Pack_Image(image);
	if (Size() < 0x100) {
		return;
	}
	unsigned spawnFrames = 0;
	std::memcpy(&spawnFrames, &SpawnFrames, 4);
	Put32(image, 0xAC, IdOf(Type));
	Put32(image, 0xB0, static_cast<unsigned>(SpawnDistanceToOwner.X));
	Put32(image, 0xB4, static_cast<unsigned>(SpawnDistanceToOwner.Y));
	Put32(image, 0xB8, static_cast<unsigned>(SpawnDistanceToOwner.Z));
	// The particle vector's words (its vtable at +0xBC stays zero).
	Put32(image, 0xC0, IdOf(Particles.Items));
	Put32(image, 0xC4, static_cast<unsigned>(Particles.Capacity));
	image[0xC8] = Particles.IsInitialized ? 1 : 0;
	image[0xC9] = Particles.IsAllocated ? 1 : 0;
	Put32(image, 0xCC, static_cast<unsigned>(Particles.Count));
	Put32(image, 0xD0, static_cast<unsigned>(Particles.CapacityIncrement));
	Put32(image, 0xD4, static_cast<unsigned>(TargetCoords.X));
	Put32(image, 0xD8, static_cast<unsigned>(TargetCoords.Y));
	Put32(image, 0xDC, static_cast<unsigned>(TargetCoords.Z));
	Put32(image, 0xE0, IdOf(Owner));
	Put32(image, 0xE4, IdOf(Target));
	Put32(image, 0xE8, spawnFrames);
	Put32(image, 0xEC, static_cast<unsigned>(Lifetime));
	Put32(image, 0xF0, static_cast<unsigned>(SparkSpawnFrames));
	Put32(image, 0xF4, static_cast<unsigned>(SpotlightRadius));
	image[0xF8] = TimeToDie ? 1 : 0;
	image[0xF9] = unknown_bool_F9 ? 1 : 0;
	Put32(image, 0xFC, IdOf(OwnerHouse));
}

void ParticleSystemClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectClass::Unpack_Image(image);
	if (Size() < 0x100) {
		return;
	}
	Type = FromId<ParticleSystemTypeClass>(Get32(image, 0xAC)); // an id until swizzled
	SpawnDistanceToOwner = CoordStruct{static_cast<int>(Get32(image, 0xB0)), static_cast<int>(Get32(image, 0xB4)),
		static_cast<int>(Get32(image, 0xB8))};
	// The particle vector (+0xBC .. +0xD3) is made anew by Load.
	TargetCoords = CoordStruct{static_cast<int>(Get32(image, 0xD4)), static_cast<int>(Get32(image, 0xD8)),
		static_cast<int>(Get32(image, 0xDC))};
	Owner = FromId<ObjectClass>(Get32(image, 0xE0));
	Target = FromId<AbstractClass>(Get32(image, 0xE4));
	unsigned const spawnFrames = Get32(image, 0xE8);
	std::memcpy(&SpawnFrames, &spawnFrames, 4);
	Lifetime = static_cast<int>(Get32(image, 0xEC));
	SparkSpawnFrames = static_cast<int>(Get32(image, 0xF0));
	SpotlightRadius = static_cast<int>(Get32(image, 0xF4));
	TimeToDie = image[0xF8] != 0;
	unknown_bool_F9 = image[0xF9] != 0;
	// Load does not swizzle OwnerHouse, so the executable keeps the saving
	// process's address there, a stale pointer a gas particle's damage later
	// reads (ParticleClass::UpdateGas 0x62BD50, +0xFC). By default the
	// image's word is taken back as the pointer (see FIX
	// ParticleLoadStaleOwnerHouse in Load 0x62FF20).
	if constexpr (Fixes::Enabled) {
		OwnerHouse = nullptr;
	} else {
		OwnerHouse = FromId<HouseClass>(Get32(image, 0xFC));
	}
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

// gamemd 0x62E5D0 ParticleSystemClass::Remove_Particle(int) (?)
// (?) no caller in the executable.
bool ParticleSystemClass::Remove_Particle(int index)
{
	if (index >= Particles.Count) { // +0xCC, signed
		return false;
	}
	Particles.Items[index]->UnInit(); // +0xC0; slot 62
	// Then the entry now at index looked for (the vector's slot 4) and
	// removed (RemoveItem in line).
	int const found = Particles.FindItemIndex(Particles.Items[index]);
	if (found != -1 && found < Particles.Count) {
		Particles.RemoveItem(found);
	}
	return true;
}

// gamemd 0x62E650 ParticleSystemClass::UnInit_All_Particles() (?)
void ParticleSystemClass::UnInit_All_Particles()
{
	for (int i = Particles.Count - 1; i >= 0; --i) { // +0xCC
		if (i >= Particles.Count) {
			continue; // the list shrank under the index
		}
		Particles.Items[i]->UnInit(); // +0xC0; slot 62
		// Then the entry now at i looked for (the vector's slot 4) and
		// removed (RemoveItem in line).
		int const index = Particles.FindItemIndex(Particles.Items[i]);
		if (index != -1) {
			Particles.RemoveItem(index);
		}
	}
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
	// SpawnFrames goes through the float overload (0x4A1D70), Lifetime
	// through the int one.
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
	// fild / fstp: the type's int as a float.
	SpawnFrames = static_cast<float>(type->SpawnFrames); // type +0x29C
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

// gamemd 0x62DF20 ParticleSystemClass::ParticleSystemClass()
void ParticleSystemClass::ConstructNoInit()
{
	// ObjectClass's constructor (0x5F3900) ran when the C++ object was
	// made. The members, in the executable's words:
	Type = nullptr; // +0xAC
	// The particle list's constructor, inlined (vtable 0x7E9D64): no
	// storage, initialized, not allocated, growing by 10. What the list
	// held is forgotten, nothing freed.
	Particles.Items = nullptr;         // +0xC0
	Particles.Capacity = 0;            // +0xC4
	Particles.IsInitialized = true;    // +0xC8
	Particles.IsAllocated = false;     // +0xC9
	Particles.CapacityIncrement = 10;  // +0xD0
	Particles.Count = 0;               // +0xCC
	TargetCoords = CoordStruct{InitialValues::g_ac4a58, InitialValues::g_ac4a5c, InitialValues::g_ac4a60}; // +0xD4; the zero coordinates at 0xAC4A58
	Owner = nullptr;                   // +0xE0
	Target = nullptr;                  // +0xE4
	SpawnFrames = 0.0f;                // +0xE8 (a zero dword)
	Lifetime = 0;                      // +0xEC
	SparkSpawnFrames = 0;              // +0xF0
	SpotlightRadius = 0;               // +0xF4
	TimeToDie = false;                 // +0xF8
	unknown_bool_F9 = false;           // +0xF9
	// The four vtable words (0x7EFB9C, 0x7EFB80, 0x7EFB78, 0x7EFB70) are
	// the language's part.
	Particles.Clear(); // slot 3: nothing in it
	Array.AddItem(this); // 0xA80208, inlined
	// A second entry in the object listeners (0xB0F720), inlined: quirk
	// kept, ObjectClass's constructor listed the system already.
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
