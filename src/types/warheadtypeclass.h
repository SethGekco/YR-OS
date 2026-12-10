#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "runtime/vectorclass.h"

class ParticleSystemTypeClass;
class AnimTypeClass;
class VoxelAnimTypeClass;

// A warhead's rules ([Warheads] in rulesmd.ini): an AbstractTypeClass (0x98
// bytes) followed by the warhead keys, 0x1D0 bytes in all. Only the fields
// the converted methods read are declared; names from YRpp's
// WarheadTypeClass.h. Converted: the INI constructor (0x75CEC0), WhatAmI
// (0x75E500). The member initializers are the default constructor's (the
// tests'), not the INI constructor's: that one stores its own values (all
// Verses 1.0, AffectsAllies, the delay-kill timer, the locomotor id).
class WarheadTypeClass : public AbstractTypeClass
{
public:
	WarheadTypeClass() = default;

	// The INI constructor: AbstractTypeClass's part named `id`, every key
	// at its default, then the type joins Array and the invalid-type
	// notification list.
	explicit WarheadTypeClass(char const * id);

	// The type named `name` (case ignored), made when there is none; null
	// for "<none>" or "none" (either case) and a failed allocation. YRpp's
	// FindOrAllocate.
	static WarheadTypeClass * FindOrAllocate(char const * name);

	// (?) The index in Array of the warhead of that name (any case), made
	// when there is none; -1 for "<none>" and "none" (either case) and for
	// a type that could not be made. A __fastcall static (the name in ECX)
	// that nothing in the executable calls. Named by behavior.
	static int FindOrAllocateIndex(char const * name);

	// (?) The ID of the warhead type at `index`; null for -1 or an index
	// not below the count (unsigned). No caller in the executable.
	static char const * NameOf(int index);

	// The type named `name` (case ignored, _stricmp against each ID in
	// Array order), or null; nothing is made. A __fastcall (the name in
	// ECX).
	static WarheadTypeClass * Find(char const * name);

	// (?) 0x75CE80: one Verses piece, the copy of what ReadINI does in
	// line: a piece with a '%' is its atoi times 0.01 (chopped), any other
	// its atof. A __fastcall static (the text in ECX). No caller.
	static double ReadVerse(char const * piece);

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x75E4F0 WarheadTypeClass::Size() const
	int Size() const override { return 0x1D0; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): DebrisTypes and DebrisMaximums emptied, then
	// AbstractClass::Internal_Load (whose failure is the answer); the UI
	// name resolved again (the no-init constructor); AnimList, DebrisTypes
	// and DebrisMaximums made again and read back (see SavedLists::Reader:
	// no read's answer is looked at); the animations', the debris types'
	// and Particle's pointers handed to the swizzle manager. 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass::Internal_Save (whose failure is the
	// answer), then AnimList, DebrisTypes and DebrisMaximums, each its
	// count and 4 bytes per entry, the write answers not looked at. 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 10 (+0x28): `object` going away: Particle forgotten when it is
	// that, and the first entry of AnimList that is it taken out (the
	// list's FindItemIndex, slot 4; the later entries move down one).
	// AbstractTypeClass's handling is not called, nor is `removed` read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// The saved image of the fields from +0x98 (see
	// AbstractClass::Pack_Image): the pointers as their 32-bit ids, the
	// lists and gaps zero.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Every warhead type (YRpp: WarheadTypeClass::Array), the
	// DynamicVectorClass<WarheadTypeClass*> at 0x8874C0 (Items +0x4, Count
	// +0x10).
	static DynamicVectorClass<WarheadTypeClass *> Array; // 0x8874C0

	// The destructor (slot 8, the deleting variant): the expired pointer
	// is announced (AbstractClass::AnnounceExpiredPointer, `removed`), the
	// type leaves Array and the invalid-type notification list, then the
	// member lists and AbstractTypeClass's part go.
	~WarheadTypeClass() override;

	// (?) The loading constructor's body (0x75D1B0, YRpp's noinit_t; Load
	// has it in line): AbstractTypeClass's (0x410960), AnimList made
	// empty (TypeList's constructor in line: no storage, increment 10),
	// the two debris lists' vtable words only (their image kept), then the
	// four vtable words (the language's). Named by behavior.
	void ConstructNoInit();

	// Slot 25 (+0x64): the type's own INI section, the fields the
	// defaults: false without the section (the INI's section cache is reset
	// first); else the keys from CellSpread to Verses, MinDebris at least 0
	// and MaxDebris at least MinDebris, unknown_bool_149 set when Verses[4]
	// and Verses[6] are both 0; true. Called by
	// RulesClass::Read_SpecialWeapons (0x668FB0) for every warhead.
	bool LoadFromINI(INIClass * ini) override;

	// gamemd 0x75E500 WarheadTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::WarheadType; }

	// Slot 13 (+0x34): AbstractTypeClass's part, then the keys that decide
	// the game in the executable's order: the flags from Wall to
	// CLDisableBlue (WallAbsoluteDestroyer and PenetratesBunker left out),
	// the deformation, the shake, the locomotor's 16 bytes, the eleven
	// Verses, the explosion count and InfDeath.
	void ComputeCRC(CRCEngine & crc) const override;

	double Deform = 0.0;       // +0x98
	double Verses[11] = {};    // +0xA0  damage multiplier per armor (YRpp Armor order)
	double ProneDamage = 1.0;  // +0xF8
	int DeformTreshold = 0;    // +0x100 YRpp's spelling
	DynamicVectorClass<AnimTypeClass *> AnimList; // +0x104 YRpp TypeList (its DynamicVectorClass base, see technotypeclass.h): the explosions, weakest first (Count +0x114)
	int InfDeath = 0;          // +0x120 YRpp InfDeath: how an infantry it kills dies
	float CellSpread = 0.0f;   // +0x124 the radius of the blast, in cells
	float CellInset = 0.0f;    // +0x128 YRpp's name: TechnoClass::TriggersCellInset takes it off CellSpread
	float PercentAtMax = 1.0f; // +0x12C the fraction of the damage dealt at that radius
	bool CausesDelayKill = false; // +0x130 YRpp's name: a building that may be (EligibleForDelayKill) goes on a timer instead of dying
	int DelayKillFrames = 0;   // +0x134 YRpp's name: that timer at the centre of the blast
	float DelayKillAtMax = 0.0f; // +0x138 YRpp's name: the factor on it at the edge (CellSpread)
	float CombatLightSize = 0.0f; // +0x13C the size of the blast's flash, as a fraction of the damage's own (MapClass::FlashbangWarheadAt)
	// YRpp declares it a ParticleTypeClass *; MapClass::DamageArea hands it
	// to the ParticleSystemClass constructor as its type.
	ParticleSystemTypeClass * Particle = nullptr; // +0x140 the particle system a blast starts
	bool Wall = false;         // +0x144 the blast destroys walls
	bool WallAbsoluteDestroyer = false; // +0x145 a wall hit goes at once, whatever its strength
	bool PenetratesBunker = false; // +0x146 YRpp's name: the blast reaches a bunker's occupant
	bool Wood = false;         // +0x147 the blast damages wooden (armor 6) walls
	bool Tiberium = false;     // +0x148 the blast sets off ore that needs it (see MapClass::DamageArea)
	bool unknown_bool_149 = false; // +0x149 YRpp's name
	bool Sparky = false;       // +0x14A YRpp's name: a hit on a building throws sparks (BuildingClass::ReceiveDamage)
	bool Sonic = false;        // +0x14B
	bool Fire = false;         // +0x14C
	bool Rocker = false;       // +0x14E the blast rocks the vehicles around it
	bool Conventional = false; // +0x14D
	bool DirectRocker = false; // +0x14F
	bool Bright = false;       // +0x150 the blast lights the ground up
	bool CLDisableRed = false;   // +0x151
	bool CLDisableGreen = false; // +0x152
	bool CLDisableBlue = false;  // +0x153
	bool EMEffect = false;     // +0x154
	bool MindControl = false;  // +0x155  the weapon takes its target over (TechnoClass::Init gives the object a CaptureManager)
	bool Poison = false;       // +0x156  YRpp's name: ImmuneToPoison types take none of it
	bool IvanBomb = false;     // +0x157  the weapon attaches a bomb
	bool ElectricAssault = false; // +0x158  the weapon overpowers a tesla coil
	bool Parasite = false;     // +0x159  the weapon is a parasite (a foot gets its ParasiteClass)
	bool Temporal = false;     // +0x15A  the weapon warps its target out (the object gets a TemporalClass)
	bool IsLocomotor = false;  // +0x15B  the weapon moves its target (a locomotor warhead)
	ClassID Locomotor{};       // +0x15C  the locomotor class id it gives
	bool Airstrike = false;    // +0x16C  the weapon calls an air strike
	bool Psychedelic = false;  // +0x16D  the weapon drives its target berserk
	bool BombDisarm = false;   // +0x16E  the weapon removes an attached bomb
	int Paralyzes = 0;         // +0x170  YRpp's name
	bool Culling = false;      // +0x174  YRpp's name
	bool MakesDisguise = false; // +0x175 YRpp's name
	bool NukeMaker = false;    // +0x176  YRpp's name
	bool Radiation = false;    // +0x177  YRpp's name: ImmuneToRadiation types take none of it
	bool PsychicDamage = false; // +0x178 YRpp's name: ImmuneToPsionicWeapons types take none of it
	bool AffectsAllies = false; // +0x179 YRpp's name: without it an ally's weapon does nothing
	bool Bullets = false;      // +0x17A  YRpp's name
	bool Veinhole = false;     // +0x17B
	int ShakeXlo = 0;          // +0x17C  the screen shake's range, in pixels
	int ShakeXhi = 0;          // +0x180
	int ShakeYlo = 0;          // +0x184
	int ShakeYhi = 0;          // +0x188
	// YRpp TypeLists (their DynamicVectorClass bases): the voxel debris
	// thrown and the most of each; read by LoadFromINI, freed by the
	// destructor.
	DynamicVectorClass<VoxelAnimTypeClass *> DebrisTypes; // +0x18C (Count +0x19C)
	DynamicVectorClass<int> DebrisMaximums; // +0x1A8 (Count +0x1B8)
	int MaxDebris = 0;         // +0x1C4
	int MinDebris = 0;         // +0x1C8
};

// (?) The armor type named `name`: its index among the eleven armor names
// (none, flak, plate, light, medium, heavy, wood, steel, concrete,
// special_1, special_2; the pointer table at 0x7E5210), compared without
// case; 0 (none) for a null or an unknown name. A __fastcall (the name in
// ECX). Named by behavior; INIClass::ReadArmorType (0x4753F0) calls it.
int ArmorType_FindIndex(char const * name);
