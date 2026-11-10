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
// 0x62E070), Load and Save (0x62FF20, 0x630090) are not converted, so the
// class cannot be built by the game code yet; the six small slots are.
// Only the fields the converted functions touch are declared.
class ParticleSystemClass : public ObjectClass
{
public:
	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Slot 10 (+0x28). Pure: ParticleSystemClass's body (0x62FE90) is not
	// converted (it takes the pointer out of Particles, which waits for
	// ParticleClass).
	void PointerExpired(AbstractClass * object, bool removed) override = 0;

	// gamemd 0x630210 ParticleSystemClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::ParticleSystem; }

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x630200 ParticleSystemClass::Size() const
	int Size() const override { return 0x100; }

	// Slot 13 (+0x34). Pure: ParticleSystemClass's body (0x630100) is not
	// converted (it adds every particle's id).
	void ComputeCRC(CRCEngine & crc) const override = 0;

	// Slot 17 (+0x44): a system told to die (TimeToDie) is dead once its
	// last particle is gone. IsAlive is not asked.
	bool IsDead() const override;

	// Slot 23 (+0x5C). Pure: ParticleSystemClass's body (0x62FD60) is not
	// converted.
	void Update() override = 0;

	// Slot 30 (+0x78): always the ground layer.
	// gamemd 0x62FE80 ParticleSystemClass::InWhichLayer() const
	Layer InWhichLayer() const override { return Layer::Ground; }

	// Slot 34 (+0x88). Pure: ParticleSystemClass's body (0x630220, which
	// answers Type) waits for ParticleSystemTypeClass.
	ObjectTypeClass * GetType() const override = 0;

	// Slot 62 (+0xF8): the system is only told to die; it goes when its
	// particles are gone (IsDead). Nothing of ObjectClass::UnInit happens:
	// no pointer is announced, the object stays where it is.
	void UnInit() override;

	// Slot 69 (+0x114). Pure: ParticleSystemClass's body (0x62E280) is not
	// converted.
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override = 0;

	ParticleSystemTypeClass * Type = nullptr;        // +0xAC
	DynamicVectorClass<ParticleClass *> Particles;   // +0xBC
	bool TimeToDie = false;                          // +0xF8  set by UnInit, and when the owner expires
};
