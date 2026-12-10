#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"

// The type of a particle system (YRpp ParticleSystemTypeClass.h): an
// ObjectTypeClass and its own data, 0x310 bytes in all. A minimal
// declaration: what ParticleSystemClass's converted slots need (the class
// as an object type) and the class's small slots. The vtable (0x7F00A8)
// is ObjectTypeClass's 40 slots with ten entries of its own: 3, 5, 6, 8,
// 11, 12, 13, 25, 32 and 35.
//
// Field names and offsets from YRpp, checked against the constructor and
// the checksum body.
class ParticleSystemTypeClass : public ObjectTypeClass
{
public:
	// Every particle system type (0xA83D68): the generated g_a83d68 of
	// game/initialvalues.h.
	static DynamicVectorClass<ParticleSystemTypeClass *> & Array;

	// The loading path and the tests (see AbstractTypeClass()): not in
	// Array.
	ParticleSystemTypeClass() = default;

	// A type named `id`: ObjectTypeClass's defaults; holds no particle
	// type (-1), does not spawn, one spawn frame, a particle cap of 50, no
	// behaviour and no lifetime (-1 each), 0.1 particles per coordinate, a
	// spiral delta of 0.025 and radius of 25, everything else zero; a new
	// unique id; appended to Array; and a logic type (IsLogic).
	explicit ParticleSystemTypeClass(char const * id);

	// Slot 8 (+0x20), the deleting destructor with the body inline: the
	// type is announced as gone and leaves Array; then ObjectTypeClass's
	// destructor.
	~ParticleSystemTypeClass() override;

	// (?) The loading constructor's body (0x644220, YRpp's noinit_t; Load
	// has it in line): ObjectTypeClass's (0x5F7320), then the four vtable
	// words (the language's). No caller. Named by behavior.
	void ConstructNoInit();

	// (?) The ID of the type at `index` in Array, "<none>" for an index
	// past the end (an unsigned compare: a negative one too). A __fastcall
	// (the index in ECX); no caller. Named by behavior.
	static char const * IDOf(int index);

	// (?) The BehavesLike number of a name: "Smoke" 0, "Gas" 1, "Fire" 2,
	// "Spark" 3, "Railgun" 4 (case-insensitive; the table at 0x836EE0,
	// whose first two names are the other way round from the particle
	// types' table), -1 for any other. A __fastcall static with the name
	// in ECX. Named by behavior.
	static int FindBehavesLike(char const * name);

	// The type named `name` (case-insensitive) from Array, made with the
	// INI constructor (0x310 bytes) when there is none; null for "<none>"
	// or "none" (either case) and a failed allocation. YRpp's
	// FindOrAllocate; a __fastcall static with the name in ECX.
	static ParticleSystemTypeClass * FindOrAllocate(char const * name);

	// (?) The index in Array of the type named `name` (case-insensitive),
	// made with the INI constructor when there is none; -1 for "<none>"
	// (either case), an empty name, and a type that did not make it into
	// Array. A __fastcall static with the name in ECX. Named by behavior.
	static int FindIndexOrAllocate(char const * name);

	// Slot 3 (+0x0C), IPersist: the class id
	// {703E044A-0FB1-11D2-8172-006008055BB5}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): ObjectTypeClass::Load, then on success the no-init
	// constructor in place. Always 0, a failed load included.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): ObjectTypeClass::Save; always 0, a failure included.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Not game functions: the fields at their offsets in the saved image
	// (see AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 11 (+0x2C). 0x644930: mov eax, 0x19.
	// gamemd 0x644930 ParticleSystemTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::ParticleSystemType; }

	// Slot 12 (+0x30): the object's size, 0x310 bytes.
	// gamemd 0x644920 ParticleSystemTypeClass::Size() const
	int Size() const override { return 0x310; }

	// Slot 13 (+0x34): AbstractTypeClass's part, then HoldsWhat, Spawns,
	// SpawnFrames, Slowdown, ParticleCap, SpawnRadius, SpawnCutoff,
	// SpawnTranslucencyCutoff, BehavesLike and Lifetime.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 25 (+0x64): the INI's section cache reset, ObjectTypeClass's
	// keys (false when that fails), then HoldsWhat (a particle type, made
	// when there is none; an empty value is looked up as such), Spawns,
	// SpawnFrames, ParticleCap, SpawnRadius, Slowdown, SpawnCutoff,
	// SpawnTranslucencyCutoff, Lifetime, BehavesLike (-1 for a missing or
	// unknown name), SpawnDirection, the coefficients, Laser, LaserColor,
	// SparkSpawnFrames, LightSize, OneFrameLight and SpawnSparkPercentage,
	// the fields the defaults. True.
	bool LoadFromINI(INIClass * ini) override;

	// Slot 32 (+0x80): a particle system is not put on the map this way
	// (xor al, al).
	// gamemd 0x644940 ParticleSystemTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override
	{
		(void)mapCoords;
		(void)owner;
		return false;
	}

	// Slot 35 (+0x8C): nor made this way (xor eax, eax).
	// gamemd 0x644950 ParticleSystemTypeClass::CreateObject(HouseClass *)
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		(void)owner;
		return nullptr;
	}

	int HoldsWhat = 0;                    // +0x294  index into ParticleTypeClass::Array, -1 for none
	bool Spawns = false;                  // +0x298
	int SpawnFrames = 0;                  // +0x29C
	float Slowdown = 0.0f;                // +0x2A0
	int ParticleCap = 0;                  // +0x2A4
	int SpawnRadius = 0;                  // +0x2A8
	float SpawnCutoff = 0.0f;             // +0x2AC
	float SpawnTranslucencyCutoff = 0.0f; // +0x2B0
	int BehavesLike = 0;                  // +0x2B4  YRpp enum BehavesLike
	int Lifetime = 0;                     // +0x2B8
	float SpawnDirection[3] = {};         // +0x2BC  YRpp Vector3D<float>
	double ParticlesPerCoord = 0.0;       // +0x2C8
	double SpiralDeltaPerCoord = 0.0;     // +0x2D0
	double SpiralRadius = 0.0;            // +0x2D8
	double PositionPerturbationCoefficient = 0.0; // +0x2E0
	double MovementPerturbationCoefficient = 0.0; // +0x2E8
	double VelocityPerturbationCoefficient = 0.0; // +0x2F0
	double SpawnSparkPercentage = 0.0;    // +0x2F8
	int SparkSpawnFrames = 0;             // +0x300
	int LightSize = 0;                    // +0x304
	ColorStruct LaserColor{};             // +0x308
	bool Laser = false;                   // +0x30B
	bool OneFrameLight = false;           // +0x30C
};
