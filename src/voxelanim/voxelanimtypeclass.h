#pragma once

#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"

class AnimTypeClass;
class ParticleSystemTypeClass;
class WarheadTypeClass;

// The type of a voxel debris animation ([VoxelAnims] in rulesmd.ini; YRpp
// VoxelAnimTypeClass.h): an ObjectTypeClass (0x294 bytes) and its own
// data, 0x308 bytes in all. Field names and offsets from YRpp, checked
// against the constructor and the checksum body. The vtable (0x7F6548) is
// ObjectTypeClass's 40 slots with eleven entries of its own: 3, 5, 6, 8,
// 10, 11, 12, 13, 25, 32 and 35.
class VoxelAnimTypeClass : public ObjectTypeClass
{
public:
	// Every voxel animation type: the
	// DynamicVectorClass<VoxelAnimTypeClass*> at 0xA8EB28. MERGE: defined
	// here by value until tools/initializers.py generates the global (it
	// skipped it while the class did not exist).
	static DynamicVectorClass<VoxelAnimTypeClass *> Array;

	// The loading path and the tests (see AbstractTypeClass()): not in
	// Array.
	VoxelAnimTypeClass() = default;

	// A type named `id`: ObjectTypeClass's defaults; no sounds (-1 each);
	// 30 frames; elasticity 0.8 (the float, widened), angular velocity 0
	// to 0.17452777..., Z velocity 3.5 to 5, XY velocity up to 15;
	// everything else zero or null; a new unique id; RadarInvisible,
	// Selectable, Insignificant, Immune and IsLogic on, LegalTarget and
	// AllowCellContent off; one more entry among the type listeners
	// (NotifyInvalidType, where AbstractTypeClass's part does not list a
	// type); appended to Array.
	explicit VoxelAnimTypeClass(char const * id);

	// The type named `name` (case ignored, the first in Array); one is
	// made when there is none. Null for "<none>" and "none" and when no
	// memory is had. A __fastcall static (the name in ECX).
	static VoxelAnimTypeClass * FindOrAllocate(char const * name);

	// (?) 0x74B640: the index in Array of the type named `name` (case
	// ignored, the first; the count read again each step), -1 for none and
	// for a null name. A __fastcall static (the name in ECX); nothing in
	// the executable calls it. Named by behavior.
	static int FindIndex(char const * name);

	// (?) 0x74B620, no caller: the ID of type `index`, the empty string
	// (0x889F64) for an index past the count (unsigned; the count itself
	// passes and reads the word after the last item, as in the
	// executable). A __fastcall. Named by behavior.
	static char const * NameAt(unsigned index);

	// (?) The same search over `array` instead of Array (the name in ECX,
	// the list in EDX, its count and items read anew for each entry: a
	// second copy of the template, which LoadFromINI calls with Array). A
	// type it does not hold is still made with the INI constructor, which
	// adds it to Array. Named by behavior (as AnimTypeClass's).
	static VoxelAnimTypeClass * FindOrAllocateIn(char const * name,
		DynamicVectorClass<VoxelAnimTypeClass *> const & array);

	// Slot 25 (+0x64): `ini` is reset, ObjectTypeClass's reader runs (its
	// false is answered), then the section named ID: Normalized,
	// Translucent, IsTiberium, IsMeteor, Elasticity; Min- and
	// MaxAngularVelocity in degrees (default -1: an absent key stores -1
	// degree in radians; 0 keeps the field); Duration, MinZVel, MaxZVel,
	// MaxXYVel; Spawns (FindOrAllocateIn), SpawnCount; ShareBodyData,
	// ShareTurretData, ShareBarrelData (false by default, not kept);
	// VoxelIndex; StartSound, StopSound (a name no sound has keeps the
	// index); BounceAnim, ExpireAnim, TrailerAnim, Damage, DamageRadius,
	// Warhead, AttachedSystem (a value replaces the pointer, null for
	// "none"). SourceShared is whether any Share key is set. Not shared:
	// "<ImageFile>.VXL" replaces MainVoxel's body (the old one deleted;
	// the motion kept). Shared: ShareSource names a techno type
	// (INIClass::GetTechnoType) whose main voxel (body data), else turret
	// voxel, else barrel voxel pair becomes MainVoxel; both pointers null
	// without one. True.
	bool LoadFromINI(INIClass * ini) override;

	// Slot 8 (+0x20), the deleting destructor with the body inline: the
	// type is announced as gone, leaves the type listeners (one entry) and
	// Array; a type that shares its voxel (SourceShared) forgets the two
	// pointers of MainVoxel first, so ObjectTypeClass's destructor, which
	// follows, does not free them.
	~VoxelAnimTypeClass() override;

	// Slot 3 (+0x0C), IPersist: the class id
	// {2EBB6D66-0D4D-11D2-8172-006008055BB5}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): ObjectTypeClass's part (whose failure is the
	// answer), the six pointers handed to the swizzle manager (Warhead,
	// BounceAnim, ExpireAnim, TrailerAnim, Spawns, AttachedSystem, in that
	// order), the voxel loaded (ObjectTypeClass::LoadVoxel). 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): ObjectTypeClass's part; a failure is the answer,
	// anything else 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// The saved image of the fields from +0x294 (see
	// AbstractClass::Pack_Image): the pointers as their 32-bit ids, the
	// doubles as their 8 bytes, the gaps zero.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 10 (+0x28): a dead warhead, bounce, expire or trailer
	// animation type, spawned type or attached particle system type is
	// forgotten. `removed` is not read, and nothing of the base classes
	// is called.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 11 (+0x2C). 0x74B9F0: mov eax, 0x2A.
	// gamemd 0x74B9F0 VoxelAnimTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::VoxelAnimType; }

	// Slot 12 (+0x30): the object's size, 0x308 bytes.
	// gamemd 0x74BA00 VoxelAnimTypeClass::Size() const
	int Size() const override { return 0x308; }

	// Slot 13 (+0x34): AbstractTypeClass's part, then Normalized,
	// Translucent, SourceShared, VoxelIndex, Duration, the six doubles
	// from Elasticity to MaxXYVel, IsMeteor, SpawnCount, StartSound,
	// StopSound, Damage, DamageRadius and IsTiberium.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 32 (+0x80): a voxel animation is not put on the map this way
	// (xor al, al).
	// gamemd 0x74BA10 VoxelAnimTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override
	{
		(void)mapCoords;
		(void)owner;
		return false;
	}

	// Slot 35 (+0x8C): nor made this way (xor eax, eax).
	// gamemd 0x74BA20 VoxelAnimTypeClass::CreateObject(HouseClass *)
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		(void)owner;
		return nullptr;
	}

	bool Normalized = false;                 // +0x294
	bool Translucent = false;                // +0x295
	bool SourceShared = false;               // +0x296
	int VoxelIndex = 0;                      // +0x298
	int Duration = 0;                        // +0x29C
	double Elasticity = 0.0;                 // +0x2A0
	double MinAngularVelocity = 0.0;         // +0x2A8
	double MaxAngularVelocity = 0.0;         // +0x2B0
	double MinZVel = 0.0;                    // +0x2B8
	double MaxZVel = 0.0;                    // +0x2C0
	double MaxXYVel = 0.0;                   // +0x2C8
	bool IsMeteor = false;                   // +0x2D0
	VoxelAnimTypeClass * Spawns = nullptr;   // +0x2D4
	int SpawnCount = 0;                      // +0x2D8
	int StartSound = 0;                      // +0x2DC  sound index, -1 for none
	int StopSound = 0;                       // +0x2E0
	AnimTypeClass * BounceAnim = nullptr;    // +0x2E4
	AnimTypeClass * ExpireAnim = nullptr;    // +0x2E8
	AnimTypeClass * TrailerAnim = nullptr;   // +0x2EC
	int Damage = 0;                          // +0x2F0
	int DamageRadius = 0;                    // +0x2F4
	WarheadTypeClass * Warhead = nullptr;    // +0x2F8
	ParticleSystemTypeClass * AttachedSystem = nullptr; // +0x2FC
	bool IsTiberium = false;                 // +0x300
};
