#pragma once

#include "color/colorstruct.h"
#include "core/basicstructures.h"
#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"

class WarheadTypeClass;

// The executable's vector code for three-byte colours (RGBClass in its
// names, ColorStruct here) constructs its elements: RGBClass's
// constructor zeroes all three bytes. Three of its functions show it, and
// are these explicit specializations of runtime/vectorclass.h's templates
// (in particletypeclass.cpp): the constructor zeroes the `capacity`
// colours of its block (the caller's storage too), and both SetCapacity
// bodies zero the new block (or the caller's) before the kept colours are
// copied in. Every other function of these vectors is the template body.
// Declared here, before any use, so that each translation unit that uses
// the colour vectors sees them.
template<>
VectorClass<ColorStruct>::VectorClass(int capacity, ColorStruct * items);
template<>
bool VectorClass<ColorStruct>::SetCapacity(int capacity, ColorStruct * items);
template<>
bool DynamicVectorClass<ColorStruct>::SetCapacity(int capacity, ColorStruct * items);

// The type of a particle ([Particles] in rulesmd.ini; YRpp
// ParticleTypeClass.h): an ObjectTypeClass (0x294 bytes) and its own
// data, 0x318 bytes in all. Field names and offsets from YRpp, checked
// against the checksum body and the ParticleClass constructor. The vtable
// (0x7F0188) is ObjectTypeClass's 40 slots with eleven entries of its own:
// 3, 5, 6, 8, 10, 11, 12, 13, 25, 32 and 35.
//
// The default constructor is the loading path and the tests' (see
// AbstractTypeClass()).
class ParticleTypeClass : public ObjectTypeClass
{
public:
	// Every particle type: the DynamicVectorClass<ParticleTypeClass*> at
	// 0xA83D98. MERGE: defined here by value until tools/initializers.py
	// generates the global (it skipped it while the class did not exist).
	static DynamicVectorClass<ParticleTypeClass *> Array;

	// The loading path and the tests (see AbstractTypeClass()): not in
	// Array.
	ParticleTypeClass() = default;

	// A type named `id` (ObjectTypeClass's part first) with the INI
	// defaults: X and Y velocity, ZVelocityRange, MaxEC and NumLoopFrames
	// 1, StateAIAdvance 4, both translucency states 0xFF, NextParticle and
	// BehavesLike -1, everything else 0 (the colour list empty, growing by
	// 10). It joins Array and the invalid-type notification list (each an
	// inlined AddItem, which a full vector that cannot grow skips), and
	// IsLogic (+0x234) is cleared last.
	explicit ParticleTypeClass(char const * id);

	// The index in Array of the type named `name` (case-insensitive); one
	// is made (the constructor above) when there is none, and its index
	// answered. -1 for "<none>", and when the new type is not in Array
	// (no memory, or a full Array). A __fastcall static with the name in
	// ECX.
	static int FindOrAllocate(char const * name);

	// The type named `name` itself (case ignored, the first in Array); one
	// is made when there is none. Null for "<none>" and "none" and when no
	// memory is had. A __fastcall static (the name in ECX); the rules'
	// [Particles] list reads through it.
	static ParticleTypeClass * FindOrMake(char const * name);

	// Slot 8 (+0x20), the deleting destructor with the body inline: the
	// type is announced as gone, leaves the type listeners
	// (NotifyInvalidType, its first entry there) and Array; the colour
	// list gives its storage back; then ObjectTypeClass's destructor.
	~ParticleTypeClass() override;

	// (?) The loading constructor's body (0x644DD0, YRpp's noinit_t; Load
	// has it in line): ObjectTypeClass's (0x5F7320), ColorList made empty
	// (no storage, initialized, Count 0, increment 10, the TypeList
	// vtable), then the four vtable words. No caller. Named by behavior.
	void ConstructNoInit();

	// (?) The ID of the type at `index` in Array, null for an index past
	// the end (an unsigned compare: a negative one too). A __fastcall (the
	// index in ECX); no caller. Named by behavior.
	static char const * IDOf(int index);

	// Slot 3 (+0x0C), IPersist: the class id
	// {703E044B-0FB1-11D2-8172-006008055BB5}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 10 (+0x28): a dead warhead is forgotten. `removed` is not
	// read, and nothing of the base classes is called.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 5 (+0x14): ObjectTypeClass::Load (its error answered); the
	// colour list made again empty (growth 10; the loaded image's storage
	// is dropped), Warhead given to the swizzle manager, then a count and
	// that many three-byte colours from `stream`, each appended (an error
	// of a read answered); last the theater shape (LoadTheaterImage, no
	// voxels). 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): ObjectTypeClass::Save (its error answered), the
	// colour count (its error answered) and each colour's three bytes (a
	// failed write ends the loop). 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 25 (+0x64): the INI's lookup state is reset, ObjectTypeClass's
	// keys (false when they answer false), then the type's section:
	// ColorList (INIClass::ReadColorList with an empty list as the
	// default: a section without the key empties the list), MaxDC, MaxEC,
	// Damage, Warhead (WarheadTypeClass::FindOrAllocate of a value), the
	// frame, translucency, wind, Velocity and Deacc (doubles stored as
	// floats), Radius, DeleteOnStateLimit, EndStateAI, StartStateAI and
	// StateAIAdvance (defaults sign-extended), Translucent50State and
	// Translucent25State (zero-extended), Normalized, ColorSpeed, the
	// velocities, NextParticleOffset (INIClass::ReadCoordinates),
	// StartColor1, StartColor2, FinalDamageState (EndStateAI is its
	// default, a quirk), NextParticle (ParticleTypeClass::FindOrAllocate
	// inline, only when there is a value) and BehavesLike (-1 without a
	// value). True. The argument is a CCINIClass in the executable
	// (Read3Bytes).
	bool LoadFromINI(INIClass * ini) override;

	// Not game functions: the fields at their offsets in the saved image
	// (see AbstractClass::Pack_Image). The colour list is not in it (Load
	// reads the colours after the image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 11 (+0x2C). 0x645920: mov eax, 0x17.
	// gamemd 0x645920 ParticleTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::ParticleType; }

	// Slot 12 (+0x30): the object's size, 0x318 bytes.
	// gamemd 0x645910 ParticleTypeClass::Size() const
	int Size() const override { return 0x318; }

	// Slot 13 (+0x34): AbstractTypeClass's part, then MaxDC, MaxEC,
	// Damage, StartFrame, NumLoopFrames, Translucency, WindEffect,
	// Velocity, Deacc, Radius, DeleteOnStateLimit, the three state bytes
	// EndStateAI, StartStateAI and StateAIAdvance as bytes, the two
	// translucency states as ints, Normalized, NextParticle, BehavesLike
	// and last ColorSpeed. FinalDamageState is left out.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 32 (+0x80): a particle is not put on the map this way (xor al,
	// al).
	// gamemd 0x645930 ParticleTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override
	{
		(void)mapCoords;
		(void)owner;
		return false;
	}

	// Slot 35 (+0x8C): nor made this way (xor eax, eax).
	// gamemd 0x645940 ParticleTypeClass::CreateObject(HouseClass *)
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		(void)owner;
		return nullptr;
	}

	// (?) The BehavesLike number of a name: "Gas" 0, "Smoke" 1, "Fire" 2,
	// "Spark" 3, "Railgun" 4 (case-insensitive; the table at 0x8370BC),
	// -1 for any other. A __fastcall static with the name in ECX. Named
	// by behavior.
	static int FindBehavesLike(char const * name);

	CoordStruct NextParticleOffset{};      // +0x294
	int XVelocity = 0;                     // +0x2A0
	int YVelocity = 0;                     // +0x2A4
	int MinZVelocity = 0;                  // +0x2A8
	int ZVelocityRange = 0;                // +0x2AC
	double ColorSpeed = 0.0;               // +0x2B0
	// YRpp says TypeList<RGBClass*>; the executable's vector (vtable
	// 0x7F022C) holds three-byte colours, and the ParticleClass
	// constructor reads the first one's bytes straight from Items.
	DynamicVectorClass<ColorStruct> ColorList; // +0x2B8  (Items +0x2BC, Count +0x2C8)
	ColorStruct StartColor1{};             // +0x2D4
	ColorStruct StartColor2{};             // +0x2D7
	int MaxDC = 0;                         // +0x2DC
	int MaxEC = 0;                         // +0x2E0
	WarheadTypeClass * Warhead = nullptr;  // +0x2E4
	int Damage = 0;                        // +0x2E8
	int StartFrame = 0;                    // +0x2EC
	int NumLoopFrames = 0;                 // +0x2F0
	int Translucency = 0;                  // +0x2F4
	int WindEffect = 0;                    // +0x2F8
	float Velocity = 0.0f;                 // +0x2FC
	float Deacc = 0.0f;                    // +0x300
	int Radius = 0;                        // +0x304
	bool DeleteOnStateLimit = false;       // +0x308
	unsigned char EndStateAI = 0;          // +0x309
	unsigned char StartStateAI = 0;        // +0x30A
	unsigned char StateAIAdvance = 0;      // +0x30B
	unsigned char FinalDamageState = 0;    // +0x30C
	unsigned char Translucent25State = 0;  // +0x30D
	unsigned char Translucent50State = 0;  // +0x30E
	bool Normalized = false;               // +0x30F
	int NextParticle = -1;                 // +0x310  index into Array, -1 for none
	int BehavesLike = 0;                   // +0x314  YRpp enum BehavesLike: 0 gas, 1 smoke, 2 fire, 3 spark, 4 railgun
};
