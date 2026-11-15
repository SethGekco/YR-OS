#pragma once

// The class objects (TClassFactory<T>, locomotion/classfactory.h) of the
// upper range's classes: the constructors CreateInstance calls (wave 15b);
// and (wave 18b) those of the other classes whose class objects lie in the
// upper range, 0x6BF140-0x6C61C0.
// Each is the template's body instruction for instruction but for the
// size, the vtable and the constructor with its arguments (null ones),
// read from each CreateInstance's disassembly. Include this header before
// using TClassFactory<T> for one of these classes, so that every
// translation unit sees the same TClassFactory_Make.

#include "locomotion/classfactory.h"

class AITriggerTypeClass;
class AnimClass;
class AnimTypeClass;
class BuildingClass;
class BuildingLightClass;
class BuildingTypeClass;
class BulletTypeClass;
class CampaignClass;
class DiskLaserClass;
class HouseClass;
class HouseTypeClass;
class InfantryClass;
class InfantryTypeClass;
class IsometricTileTypeClass;
class OverlayTypeClass;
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
class TerrainTypeClass;
class TiberiumClass;
class TriggerClass;
class TriggerTypeClass;
class TubeClass;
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

// Wave 18b: the other ranges' classes whose class objects lie in the
// upper range and whose constructors take arguments (the argument-free
// ones, CellClass, EMPulseClass, WaypointPathClass, AirstrikeClass,
// CaptureManagerClass, BombClass, BulletClass, FactoryClass, NeuronClass,
// FoggedObjectClass and AlphaShapeClass, use the template's GameNew<T>()).

// CreateInstance 0x6BF210: 0x2BC bytes,
// TerrainTypeClass::TerrainTypeClass(char const *) 0x71DA80 with a null
// name.
template<>
struct TClassFactory_Make<TerrainTypeClass>
{
	static TerrainTypeClass * Make();
};

// CreateInstance 0x6C0110: 0x1C4 bytes, TubeClass::TubeClass(CellStruct
// const *, int) 0x727FD0 with the zero cell at 0xB0BC68 and 0.
template<>
struct TClassFactory_Make<TubeClass>
{
	static TubeClass * Make();
};

// CreateInstance 0x6C0290: 0x3A0 bytes, CampaignClass::CampaignClass(char
// const *) 0x46CB60 with a null name.
template<>
struct TClassFactory_Make<CampaignClass>
{
	static CampaignClass * Make();
};

// CreateInstance 0x6C0410: 0xE8 bytes,
// BuildingLightClass::BuildingLightClass(ObjectClass *) 0x435820 with a
// null owner.
template<>
struct TClassFactory_Make<BuildingLightClass>
{
	static BuildingLightClass * Make();
};

// CreateInstance 0x6C2990: 0x1798 bytes,
// BuildingTypeClass::BuildingTypeClass(char const *) 0x45DD90 with a null
// name.
template<>
struct TClassFactory_Make<BuildingTypeClass>
{
	static BuildingTypeClass * Make();
};

// CreateInstance 0x6C2C90: 0xED0 bytes,
// InfantryTypeClass::InfantryTypeClass(char const *) 0x5236A0 with a null
// name.
template<>
struct TClassFactory_Make<InfantryTypeClass>
{
	static InfantryTypeClass * Make();
};

// CreateInstance 0x6C2E10: 0x2F8 bytes,
// BulletTypeClass::BulletTypeClass(char const *) 0x46BBC0 with a null
// name.
template<>
struct TClassFactory_Make<BulletTypeClass>
{
	static BulletTypeClass * Make();
};

// CreateInstance 0x6C2F90: 0x30C bytes, IsometricTileTypeClass's
// constructor 0x5447C0 with five zeros (index 0, 0, 0, a null name,
// listed).
template<>
struct TClassFactory_Make<IsometricTileTypeClass>
{
	static IsometricTileTypeClass * Make();
};

// CreateInstance 0x6C3110: 0x2BC bytes,
// OverlayTypeClass::OverlayTypeClass(char const *) 0x5FE250 with a null
// name.
template<>
struct TClassFactory_Make<OverlayTypeClass>
{
	static OverlayTypeClass * Make();
};

// CreateInstance 0x6C3E90: 0x160B8 bytes,
// HouseClass::HouseClass(HouseTypeClass *) 0x4F54A0 with a null type
// (wave 19a).
template<>
struct TClassFactory_Make<HouseClass>
{
	static HouseClass * Make();
};

// CreateInstance 0x6C3590: 0x720 bytes,
// BuildingClass::BuildingClass(BuildingTypeClass *, HouseClass *) 0x43B740
// with a null type and owner.
template<>
struct TClassFactory_Make<BuildingClass>
{
	static BuildingClass * Make();
};

// CreateInstance 0x6C3890: 0x6F0 bytes,
// InfantryClass::InfantryClass(InfantryTypeClass *, HouseClass *) 0x517A50
// with a null type and owner.
template<>
struct TClassFactory_Make<InfantryClass>
{
	static InfantryClass * Make();
};

// CreateInstance 0x6C3B90: 0x378 bytes, AnimTypeClass::AnimTypeClass(char
// const *) 0x427530 with a null name.
template<>
struct TClassFactory_Make<AnimTypeClass>
{
	static AnimTypeClass * Make();
};

// CreateInstance 0x6C3D10: 0x1B0 bytes,
// HouseTypeClass::HouseTypeClass(char const *) 0x5113F0 with a null name.
template<>
struct TClassFactory_Make<HouseTypeClass>
{
	static HouseTypeClass * Make();
};

// CreateInstance 0x6C5C90: 0x110 bytes,
// AITriggerTypeClass::AITriggerTypeClass(char const *) 0x41E350 with a
// null name.
template<>
struct TClassFactory_Make<AITriggerTypeClass>
{
	static AITriggerTypeClass * Make();
};

// Wave 18b: the five upper-range classes whose argument-free constructor
// (the one their class factory calls) is ConstructNoInit over the object
// the C++ default constructor made, or for the parasite its NoInit
// constructor: the operator new block, then that constructor. While the
// class is abstract GameNew answers null and CreateInstance reports out
// of memory.
// CreateInstance 0x6BF690: 0x80 bytes, SuperClass::SuperClass() 0x6CAEC0.
template<>
struct TClassFactory_Make<SuperClass>
{
	static SuperClass * Make();
};

// CreateInstance 0x6C0710: 0x50 bytes, TemporalClass::TemporalClass()
// 0x71A450.
template<>
struct TClassFactory_Make<TemporalClass>
{
	static TemporalClass * Make();
};

// CreateInstance 0x6C0B90: 0x64 bytes, SlaveManagerClass::
// SlaveManagerClass() 0x6AF360.
template<>
struct TClassFactory_Make<SlaveManagerClass>
{
	static SlaveManagerClass * Make();
};

// CreateInstance 0x6C1010: 0x58 bytes, ParasiteClass::ParasiteClass()
// 0x629210.
template<>
struct TClassFactory_Make<ParasiteClass>
{
	static ParasiteClass * Make();
};

// CreateInstance 0x6C1790: 0x148 bytes, VoxelAnimClass::VoxelAnimClass()
// 0x7498D0.
template<>
struct TClassFactory_Make<VoxelAnimClass>
{
	static VoxelAnimClass * Make();
};
