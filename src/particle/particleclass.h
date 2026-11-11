#pragma once

#include "object/objectclass.h"

// One particle of a particle system (YRpp ParticleClass.h): an ObjectClass
// (0xAC bytes) and its own data, 0x138 bytes in all. A minimal
// declaration: what ParticleSystemClass's converted slots need (the class
// as an object with an id) and the class's small slots. The vtable
// (0x7EF954) is ObjectClass's 122 slots and one more, with twelve entries
// of its own: 3, 5, 6, 8, 11, 12, 30, 34, 66, 69, 73 and 122.
//
// Not converted: the constructor (0x62B5E0), the destructor (0x62D9A0; the
// compiler's stands in), Load 0x62D7A0 and Save 0x62D810 (not declared),
// and the pure slots below. Only Type is declared of the fields.
class ParticleClass : public ObjectClass
{
public:
	// Slot 3 (+0x0C), IPersist: the class id
	// {0E272DCC-9C0F-11D1-B709-00A024DDAFD1}; E_POINTER without `id`.
	long GetClassID(ClassID * id) const override;

	// Slot 11 (+0x2C). 0x62D980: mov eax, 0x16.
	// gamemd 0x62D980 ParticleClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Particle; }

	// Slot 12 (+0x30): the object's size, 0x138 bytes.
	// gamemd 0x62D970 ParticleClass::Size() const
	int Size() const override { return 0x138; }

	// Slot 30 (+0x78): always the Air layer (mov eax, 3).
	// gamemd 0x62D770 ParticleClass::InWhichLayer() const
	Layer InWhichLayer() const override { return Layer::Air; }

	// Slot 34 (+0x88): the particle's type.
	// gamemd 0x62D990 ParticleClass::GetType() const
	ObjectTypeClass * GetType() const override { return Type; }

	// Slot 66 (+0x108). Pure: ParticleClass's body (0x62D710) is not
	// converted.
	CellStruct * GetFoundationData(bool includeBib) const override = 0;

	// Slot 69 (+0x114). Pure: ParticleClass's body (0x62CEC0) is not
	// converted.
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override = 0;

	// Slot 73 (+0x124): ObjectClass's Mark, its answer normalized to a
	// bool.
	bool Mark(MarkType mark) override;

	// Slot 122 (+0x1E8), the class's own, YRpp vt_entry_1E8. Pure: the
	// body (0x62D830) is not converted.
	virtual int vt_entry_1E8() = 0;

	// A ParticleTypeClass (YRpp); that class is not declared yet, so the
	// pointer is kept as its base (MERGE).
	ObjectTypeClass * Type = nullptr; // +0xAC
};
