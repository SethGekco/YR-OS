#pragma once

#include "object/objectclass.h"
#include "runtime/vectorclass.h"

class ParticleClass;
class ParticleSystemTypeClass;

// A particle system (smoke, fire, sparks, a railgun's trail; YRpp
// ParticleSystemClass.h): an ObjectClass (0xAC bytes) followed by its
// particles, 0x100 bytes in all. The vtable (0x7EFB9C) is ObjectClass's
// 122 slots with fourteen entries of its own: 3, 5, 6, 8, 10 to 13, 17,
// 23, 30, 34, 62 and 69. The constructor, the destructor (0x630230, needs
// 0x62E070), Load and Save (0x62FF20, 0x630090), Update (slot 23) and
// DrawIt (slot 69) are not converted, so the class cannot be built by the
// game code yet; the other slots are. Only the fields the converted
// functions touch are declared.
class ParticleSystemClass : public ObjectClass
{
public:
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
	DynamicVectorClass<ParticleClass *> Particles;   // +0xBC
	ObjectClass * Owner = nullptr;                   // +0xE0  what the system belongs to; it dies with it
	AbstractClass * Target = nullptr;                // +0xE4  YRpp: a cell or a techno
	int SpawnFrames = 0;                             // +0xE8  from the type (YRpp)
	int Lifetime = 0;                                // +0xEC  from the type (YRpp)
	bool TimeToDie = false;                          // +0xF8  set by UnInit, and when the owner expires
};
