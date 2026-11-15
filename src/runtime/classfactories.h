#pragma once

// The class objects (TClassFactory<T>, locomotion/classfactory.h) of the
// upper range's classes: the constructors CreateInstance calls (wave 15b).
// Each is the template's body instruction for instruction but for the
// size, the vtable and the constructor with its arguments (null ones),
// read from each CreateInstance's disassembly. Include this header before
// using TClassFactory<T> for one of these classes, so that every
// translation unit sees the same TClassFactory_Make.

#include "locomotion/classfactory.h"

class AnimClass;
class DiskLaserClass;
class HouseClass;
class ParasiteClass;
class ParticleClass;
class ParticleSystemClass;
class ParticleSystemTypeClass;
class ParticleTypeClass;
class RadSiteClass;
class ScriptClass;
class ScriptTypeClass;
class SideClass;
class SlaveManagerClass;
class SmudgeTypeClass;
class SuperClass;
class SuperWeaponTypeClass;
class TActionClass;
class TEventClass;
class TacticalClass;
class TagClass;
class TagTypeClass;
class TaskForceClass;
class TeamClass;
class TeamTypeClass;
class TemporalClass;
class TerrainClass;
class TiberiumClass;
class TriggerClass;
class TriggerTypeClass;
class UnitClass;
class UnitTypeClass;
class VoxelAnimClass;
class VoxelAnimTypeClass;
class WarheadTypeClass;
class WaveClass;
class WeaponTypeClass;

// CreateInstance 0x6BF510: SuperWeaponTypeClass with a null name.
template<>
struct TClassFactory_Make<SuperWeaponTypeClass>
{
	static SuperWeaponTypeClass * Make();
};

// CreateInstance 0x6BFF90: TiberiumClass with a null name.
template<>
struct TClassFactory_Make<TiberiumClass>
{
	static TiberiumClass * Make();
};

// CreateInstance 0x6C1A90: TriggerClass with null arguments.
template<>
struct TClassFactory_Make<TriggerClass>
{
	static TriggerClass * Make();
};

// CreateInstance 0x6C1C10: TriggerTypeClass with a null name.
template<>
struct TClassFactory_Make<TriggerTypeClass>
{
	static TriggerTypeClass * Make();
};

// CreateInstance 0x6C2090: TagClass with null arguments.
template<>
struct TClassFactory_Make<TagClass>
{
	static TagClass * Make();
};

// CreateInstance 0x6C2210: TagTypeClass with a null name.
template<>
struct TClassFactory_Make<TagTypeClass>
{
	static TagTypeClass * Make();
};

// CreateInstance 0x6C1D90: ScriptClass with null arguments.
template<>
struct TClassFactory_Make<ScriptClass>
{
	static ScriptClass * Make();
};

// CreateInstance 0x6C1F10: ScriptTypeClass with a null name.
template<>
struct TClassFactory_Make<ScriptTypeClass>
{
	static ScriptTypeClass * Make();
};

// CreateInstance 0x6C2390: TeamClass with a null type and owner and 0.
template<>
struct TClassFactory_Make<TeamClass>
{
	static TeamClass * Make();
};

// CreateInstance 0x6C2510: TeamTypeClass with a null name.
template<>
struct TClassFactory_Make<TeamTypeClass>
{
	static TeamTypeClass * Make();
};

// CreateInstance 0x6C2690: TaskForceClass with a null name.
template<>
struct TClassFactory_Make<TaskForceClass>
{
	static TaskForceClass * Make();
};

// CreateInstance 0x6C2810: UnitTypeClass with a null name.
template<>
struct TClassFactory_Make<UnitTypeClass>
{
	static UnitTypeClass * Make();
};

// CreateInstance 0x6C3410: UnitClass with null arguments.
template<>
struct TClassFactory_Make<UnitClass>
{
	static UnitClass * Make();
};

// CreateInstance 0x6C3290: SmudgeTypeClass with a null name.
template<>
struct TClassFactory_Make<SmudgeTypeClass>
{
	static SmudgeTypeClass * Make();
};

// CreateInstance 0x6C1610: VoxelAnimTypeClass with a null name.
template<>
struct TClassFactory_Make<VoxelAnimTypeClass>
{
	static VoxelAnimTypeClass * Make();
};

// CreateInstance 0x6C5390: WarheadTypeClass with a null name.
template<>
struct TClassFactory_Make<WarheadTypeClass>
{
	static WarheadTypeClass * Make();
};

// CreateInstance 0x6C5510: WeaponTypeClass with a null name.
template<>
struct TClassFactory_Make<WeaponTypeClass>
{
	static WeaponTypeClass * Make();
};

// CreateInstance 0x6C5810: ParticleTypeClass with a null name.
template<>
struct TClassFactory_Make<ParticleTypeClass>
{
	static ParticleTypeClass * Make();
};

// CreateInstance 0x6C5B10: ParticleSystemTypeClass with a null name.
template<>
struct TClassFactory_Make<ParticleSystemTypeClass>
{
	static ParticleSystemTypeClass * Make();
};

// CreateInstance 0x6BFE10: SideClass with a null name.
template<>
struct TClassFactory_Make<SideClass>
{
	static SideClass * Make();
};

// The four classes whose argument-free constructor (the one their class
// factory calls) is ConstructNoInit over the object the C++ default
// constructor made (wave 18a): the operator new block, then that
// constructor. While the class is abstract GameNew answers null and
// CreateInstance reports out of memory.

// CreateInstance 0x6C3A10: 0x1C8 bytes, AnimClass::AnimClass() 0x422720.
template<>
struct TClassFactory_Make<AnimClass>
{
	static AnimClass * Make();
};

// CreateInstance 0x6C5690: 0x138 bytes, ParticleClass::ParticleClass()
// 0x62BB20.
template<>
struct TClassFactory_Make<ParticleClass>
{
	static ParticleClass * Make();
};

// CreateInstance 0x6C5990: 0x100 bytes, ParticleSystemClass::
// ParticleSystemClass() 0x62DF20.
template<>
struct TClassFactory_Make<ParticleSystemClass>
{
	static ParticleSystemClass * Make();
};

// CreateInstance 0x6BF390: 0xE0 bytes, TerrainClass::TerrainClass()
// 0x71BDF0.
template<>
struct TClassFactory_Make<TerrainClass>
{
	static TerrainClass * Make();
};
