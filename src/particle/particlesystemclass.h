#pragma once

#include "object/objectclass.h"
#include "runtime/vectorclass.h"

class ParticleClass;
class ParticleSystemTypeClass;
class ParticleTypeClass;

// A particle system (smoke, fire, sparks, a railgun's trail; YRpp
// ParticleSystemClass.h): an ObjectClass (0xAC bytes) followed by its
// particles, 0x100 bytes in all. The vtable (0x7EFB9C) is ObjectClass's
// 122 slots with fourteen entries of its own: 3, 5, 6, 8, 10 to 13, 17,
// 23, 30, 34, 62 and 69. Load and Save (0x62FF20, 0x630090; they answer
// AbstractClass's 0), Update (slot 23) and DrawIt (slot 69) are not
// converted, so the class is still abstract: game code makes systems
// through GameNew (runtime/gamenew.h), which makes none until those two
// bodies exist. Field names from YRpp.
class ParticleSystemClass : public ObjectClass
{
public:
	// The loading path and the tests: nothing but ObjectClass's
	// construction.
	ParticleSystemClass() = default;

	// A system of `type` at `coords`. SpawnFrames (as a float), Lifetime
	// and SparkSpawnFrames come from the type; the spotlight radius is 29.
	// The system gets a unique id, joins Array and takes `ownerHouse`.
	// - Without a `target` the target coordinates are `targetCoords`; with
	//   one they are the target's (slot 18), lifted by the bridge height
	//   (the int at 0xAC4A8C) when the target is a cell (kind 11) and the
	//   cell under those coordinates has flag 0x100.
	// - With an `owner` the system belongs to it and aims at the owner's
	//   own target when the owner is a techno (at nothing otherwise);
	//   without one it aims at `target`.
	// - It is put on the map at `coords` (ObjectClass::Unlimbo, called
	//   directly), and with an owner remembers where it stands relative to
	//   the owner (SpawnDistanceToOwner).
	// - Last it registers once more with the object listeners
	//   (NotifyInvalidObject, where ObjectClass's constructor listed it
	//   already): quirk kept; the destructor takes that entry out again.
	ParticleSystemClass(ParticleSystemTypeClass * type, CoordStruct const & coords, AbstractClass * target,
		ObjectClass * owner, CoordStruct const & targetCoords, HouseClass * ownerHouse);

	// The destructor (0x62E070) and, in the vtable (slot 8, 0x630230), its
	// deleting variant. The system is announced as gone and taken off the
	// map (ObjectClass::Limbo, called directly). Then, while it lists
	// particles: the first one is deleted (when not null), the entry that
	// is first after that is taken out of DestroyedObjects, and the first
	// entry is dropped from the list. The type is forgotten; the system
	// leaves Array, the type listeners (NotifyInvalidType) and the object
	// listeners (one entry each); then ObjectClass's destructor.
	// Quirk kept: a deleted particle announces itself, on which the system
	// drops it from its list (PointerExpired), so the "first entry" read
	// after the delete is already the next particle, and that one is
	// dropped from the list without being deleted: every second particle
	// survives its system.
	~ParticleSystemClass() override;

	// A new particle of the type's own particle type (HoldsWhat, an index
	// into ParticleTypeClass::Array that is not checked) at `coords`
	// heading for `target`, appended to Particles. Null when the type
	// holds none (-1), without memory, and while ParticleClass cannot be
	// made (see the class comment).
	ParticleClass * SpawnParticle(CoordStruct const * coords, CoordStruct const * target);

	// A new particle of `type` at `coords`, heading for the zero
	// coordinates at 0xAC4A58, appended to Particles. Null as above.
	ParticleClass * SpawnParticle(ParticleTypeClass * type, CoordStruct const * coords);

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Slot 10 (+0x28): `object` has died. ObjectClass's part, then a dead
	// particle leaves Particles, a dead type or target is forgotten, and
	// with a dead owner the system is told to die (TimeToDie).
	void PointerExpired(AbstractClass * object, bool removed) override;

	// gamemd 0x630210 ParticleSystemClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::ParticleSystem; }

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x630200 ParticleSystemClass::Size() const
	int Size() const override { return 0x100; }

	// Slot 13 (+0x34): ObjectClass's words, then every particle's id, the
	// owner's and the target's when there is one, SpawnFrames and
	// Lifetime.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 17 (+0x44): a system told to die (TimeToDie) is dead once its
	// last particle is gone. IsAlive is not asked.
	bool IsDead() const override;

	// Slot 23 (+0x5C). Pure: ParticleSystemClass's body (0x62FD60) is not
	// converted.
	void Update() override = 0;

	// Slot 30 (+0x78): always the ground layer.
	// gamemd 0x62FE80 ParticleSystemClass::InWhichLayer() const
	Layer InWhichLayer() const override { return Layer::Ground; }

	// Slot 34 (+0x88): the system's type.
	ObjectTypeClass * GetType() const override;

	// Slot 62 (+0xF8): the system is only told to die; it goes when its
	// particles are gone (IsDead). Nothing of ObjectClass::UnInit happens:
	// no pointer is announced, the object stays where it is.
	void UnInit() override;

	// Slot 69 (+0x114). Pure: ParticleSystemClass's body (0x62E280) is not
	// converted.
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override = 0;

	// Every particle system (YRpp ParticleSystemClass::Array, 0xA80208):
	// the generated ParticleSystemClass_Array of game/initialvalues.h.
	static DynamicVectorClass<ParticleSystemClass *> & Array;

	ParticleSystemTypeClass * Type = nullptr;        // +0xAC
	CoordStruct SpawnDistanceToOwner{};              // +0xB0  where the system stands, relative to its owner
	DynamicVectorClass<ParticleClass *> Particles;   // +0xBC
	CoordStruct TargetCoords{};                      // +0xD4
	ObjectClass * Owner = nullptr;                   // +0xE0  what the system belongs to; it dies with it
	AbstractClass * Target = nullptr;                // +0xE4  YRpp: a cell or a techno
	// MERGE: +0xE8 holds a float in the executable (the constructor
	// converts the type's int with fild / fstp, ComputeCRC goes through
	// the float overload). It is still declared int because
	// tests/w8a_particle_test.cpp (not this range's file) pins the
	// checksum with an int; the constructor stores the float's bits.
	int SpawnFrames = 0;                             // +0xE8  from the type (YRpp)
	int Lifetime = 0;                                // +0xEC  from the type (YRpp)
	int SparkSpawnFrames = 0;                        // +0xF0  from the type (YRpp)
	int SpotlightRadius = 0;                         // +0xF4  29 from the constructor
	bool TimeToDie = false;                          // +0xF8  set by UnInit, and when the owner expires
	bool unknown_bool_F9 = false;                    // +0xF9  YRpp's name
	HouseClass * OwnerHouse = nullptr;               // +0xFC
};
