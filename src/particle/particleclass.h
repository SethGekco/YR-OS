#pragma once

#include "core/basicstructures.h"
#include "object/objectclass.h"
#include "particle/particletypeclass.h"
#include "runtime/vectorclass.h"

struct IStream;

class ParticleSystemClass;
// (ParticleTypeClass is defined in particle/particletypeclass.h, included above.)

// One particle of a particle system (YRpp ParticleClass.h): an ObjectClass
// (0xAC bytes) and its own data, 0x138 bytes in all. A minimal
// declaration: what ParticleSystemClass's converted slots need (the class
// as an object with an id) and the class's small slots. The vtable
// (0x7EF954) is ObjectClass's 122 slots and one more, with twelve entries
// of its own: 3, 5, 6, 8, 11, 12, 30, 34, 66, 69, 73 and 122.
//
// Not converted: Load 0x62D7A0 and Save 0x62D810 (they answer
// AbstractClass's 0) and the pure slots below (DrawIt and the class's own
// slot 122), so the class is still abstract: game code makes particles
// through GameNew (runtime/gamenew.h), which makes none until those two
// bodies exist. Field names from YRpp where it has them; the rest by what
// the constructor stores.
class ParticleClass : public ObjectClass
{
public:
	// Slot 6 (+0x18): AbstractClass's part (Internal_Save) and its answer;
	// the byte at +0x130 is set afterwards, whatever the answer. (No class
	// of the chain packs fields of its own yet: MERGE.)
	long Save(IStream * stream, int clearDirty) override;

	// Every particle (0xA83DC8): the generated vector of
	// game/initialvalues.h, which the name list calls
	// VeinholeMonsterClass_IsCurrentPosAffected (the name looks wrong; the
	// constructor and destructor here are what use it).
	static DynamicVectorClass<ParticleClass *> & Array;

	// The loading path and the tests: nothing but ObjectClass's
	// construction.
	ParticleClass() = default;

	// A particle of `type` at `coords`, heading for `target`, in `system`.
	// - Speed is the type's Velocity; a Smoke type (BehavesLike 1) adds -1,
	//   0 or 1 drawn from the scenario's generator (a draw's remainder by 2,
	//   sign kept).
	// - RemainingDC is the type's MaxDC; RemainingEC the type's MaxEC plus
	//   the absolute remainder of a draw by MaxEC, or by 10 for a Railgun
	//   type (BehavesLike 4), both as 16-bit numbers.
	// - The particle stands at `coords`, lifted to the ground's height
	//   there when below it (MapClass::GetZPos, asked twice).
	// - Direction is the vector from `coords` to `target` made a unit
	//   vector (left as it is when its length is 0); Position is `coords`
	//   as floats.
	// - For a Normalized type StateAIAdvance becomes the number of frames
	//   per state on the way: the smaller of |dx| / |Direction.X * Speed|
	//   and |dy| / |Direction.Y * Speed| (each only when the divisor,
	//   truncated to a whole number, is above 0.000001; 9999 when neither
	//   is), divided by FinalDamageState + 1, plus 1, truncated to a byte.
	// - With a colour list the colour is its first entry, or, when either
	//   start colour is not black, a blend of the two start colours by a
	//   drawn fraction.
	// - The particle gets a unique id, joins Array and is put on the map
	//   (ObjectClass::Unlimbo, called directly).
	// The original divides by a MaxEC of 0 (a fault); the remainder is 0
	// here then.
	ParticleClass(ParticleTypeClass * type, CoordStruct const * coords, CoordStruct const * target,
		ParticleSystemClass * system);

	// Slot 8 (+0x20), the deleting destructor with the body inline: the
	// particle is taken off the map (ObjectClass::Limbo, called directly)
	// and announced as gone, forgets its type and leaves Array; then
	// ObjectClass's destructor.
	~ParticleClass() override;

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

	// Slot 66 (+0x108): a one-entry list holding only the (0x7FFF, 0x7FFF)
	// terminator (a static of the executable at 0xAC49D0, made on the
	// first call): a particle covers no cell.
	CellStruct * GetFoundationData(bool includeBib) const override;

	// Slot 69 (+0x114). Pure: ParticleClass's body (0x62CEC0) is not
	// converted.
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override = 0;

	// Slot 73 (+0x124): ObjectClass's Mark, its answer normalized to a
	// bool.
	bool Mark(MarkType mark) override;

	// Slot 122 (+0x1E8), the class's own, YRpp vt_entry_1E8. Pure: the
	// body (0x62D830) is not converted.
	virtual int vt_entry_1E8() = 0;

	ParticleTypeClass * Type = nullptr;      // +0xAC
	ColorStruct Color{};                     // +0xB0  (?) YRpp unknown_B0..B2: the colour picked by the constructor
	int unknown_B4 = 0;                      // +0xB4
	int unknown_B8 = 0;                      // +0xB8
	int unknown_BC = 0;                      // +0xBC
	CoordStruct Velocity{};                  // +0xC0  YRpp's name; the constructor zeroes it
	int unknown_CC = 0;                      // +0xCC
	int unknown_D0 = 0;                      // +0xD0  YRpp reads +0xD0 as a double; the constructor stores a dword 0 here
	float unknown_D4 = 0.0f;                 // +0xD4  and the float -1.0 here
	int unknown_D8 = 0;                      // +0xD8
	int unknown_DC = 0;                      // +0xDC
	int unknown_E0 = 0;                      // +0xE0
	float Speed = 0.0f;                      // +0xE4
	CoordStruct TargetCoords{};              // +0xE8  (?) YRpp unknown_coords_E8: the constructor's `target`
	CoordStruct StartCoords{};               // +0xF4  (?) YRpp unknown_coords_F4: the constructor's `coords`
	CoordStruct unknown_coords_100{};        // +0x100 the zero coordinates at 0xAC49D8
	float Direction[3] = {};                 // +0x10C (?) YRpp unknown_vector3d_10C: unit vector toward the target
	float Position[3] = {};                  // +0x118 (?) YRpp unknown_vector3d_118: `coords` as floats
	ParticleSystemClass * ParticleSystem = nullptr; // +0x124
	short RemainingEC = 0;                   // +0x128
	short RemainingDC = 0;                   // +0x12A
	unsigned char StateAIAdvance = 0;        // +0x12C
	unsigned char unknown_12D = 0;           // +0x12D
	unsigned char StartStateAI = 0;          // +0x12E
	unsigned char Translucency = 0;          // +0x12F
	unsigned char unknown_130 = 0;           // +0x130
	unsigned char unknown_131 = 0;           // +0x131
};
