#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "runtime/vectorclass.h"

class ParticleSystemTypeClass;
class AnimTypeClass;

// A warhead's rules ([Warheads] in rulesmd.ini): an AbstractTypeClass (0x98
// bytes) followed by the warhead keys, 0x1D0 bytes in all. Only the fields
// the converted methods read are declared; names from YRpp's
// WarheadTypeClass.h. The INI constructor (0x75CEC0) waits for the
// lower-range helper 0x410230 it calls; FindOrAllocate (0x75E3B0) waits for
// the constructor. Converted: WhatAmI (0x75E500).
class WarheadTypeClass : public AbstractTypeClass
{
public:
	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x75E4F0 WarheadTypeClass::Size() const
	int Size() const override { return 0x1D0; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Items and Count of the DynamicVectorClass<WarheadTypeClass*>
	// WarheadTypeClass::Array at 0x8874C0 (MERGE when the vector exists).
	static WarheadTypeClass ** ArrayItems;  // 0x8874C4
	static int ArrayCount;                  // 0x8874D0

	// gamemd 0x75E500 WarheadTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::WarheadType; }

	double Deform = 0.0;       // +0x98
	double Verses[11] = {};    // +0xA0  damage multiplier per armor (YRpp Armor order)
	double ProneDamage = 1.0;  // +0xF8
	DynamicVectorClass<AnimTypeClass *> AnimList; // +0x104 YRpp TypeList (its DynamicVectorClass base, see technotypeclass.h): the explosions, weakest first
	float CellSpread = 0.0f;   // +0x124 the radius of the blast, in cells
	float PercentAtMax = 1.0f; // +0x12C the fraction of the damage dealt at that radius
	float CombatLightSize = 0.0f; // +0x13C the size of the blast's flash, as a fraction of the damage's own (MapClass::FlashbangWarheadAt)
	// YRpp declares it a ParticleTypeClass *; MapClass::DamageArea hands it
	// to the ParticleSystemClass constructor as its type.
	ParticleSystemTypeClass * Particle = nullptr; // +0x140 the particle system a blast starts
	bool Wall = false;         // +0x144 the blast destroys walls
	bool WallAbsoluteDestroyer = false; // +0x145 a wall hit goes at once, whatever its strength
	bool Wood = false;         // +0x147 the blast damages wooden (armor 6) walls
	bool Tiberium = false;     // +0x148 the blast sets off ore that needs it (see MapClass::DamageArea)
	bool Sparky = false;       // +0x14A YRpp's name: a hit on a building throws sparks (BuildingClass::ReceiveDamage)
	bool Rocker = false;       // +0x14E the blast rocks the vehicles around it
	bool Conventional = false; // +0x14D
	bool Bright = false;       // +0x150 the blast lights the ground up
	bool EMEffect = false;     // +0x154
	bool MindControl = false;  // +0x155  the weapon takes its target over (TechnoClass::Init gives the object a CaptureManager)
	bool IvanBomb = false;     // +0x157  the weapon attaches a bomb
	bool ElectricAssault = false; // +0x158  the weapon overpowers a tesla coil
	bool Parasite = false;     // +0x159  the weapon is a parasite (a foot gets its ParasiteClass)
	bool Temporal = false;     // +0x15A  the weapon warps its target out (the object gets a TemporalClass)
	bool IsLocomotor = false;  // +0x15B  the weapon moves its target (a locomotor warhead)
	bool Airstrike = false;    // +0x16C  the weapon calls an air strike
	bool Psychedelic = false;  // +0x16D  the weapon drives its target berserk
	bool BombDisarm = false;   // +0x16E  the weapon removes an attached bomb
};
