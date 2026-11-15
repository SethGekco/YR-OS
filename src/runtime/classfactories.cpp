// The class objects of the upper range's classes (wave 15b): explicit
// instantiations of locomotion/classfactory.h's TClassFactory, each
// member marked with its address (the six of a class lie together: the
// constructor 0x10 bytes before QueryInterface). A class whose
// constructor the factory calls is not converted yet (HouseClass and
// LightSourceClass now) has only the four members that do not need it:
// its constructor would emit the vtable and with it CreateInstance.
// TerrainClass, ParticleClass, ParticleSystemClass, AnimClass and
// DiskLaserClass have all six since wave 18a; SuperClass, TemporalClass,
// SlaveManagerClass, ParasiteClass and VoxelAnimClass since wave 18b.

#include "runtime/classfactories.h"

#include "airstrike/airstrikeclass.h"
#include "aitrigger/aitriggertypeclass.h"
#include "alphashape/alphashapeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bomb/bombclass.h"
#include "building/buildingclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "campaign/campaignclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "disklaser/disklaserclass.h"
#include "empulse/empulseclass.h"
#include "factory/factoryclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "lighting/lightsourceclass.h"
#include "map/waypointpathclass.h"
#include "neuron/neuronclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "parasite/parasiteclass.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "radsite/radsiteclass.h"
#include "saveload/cstreamclass.h"
#include "side/sideclass.h"
#include "smudge/smudgetypeclass.h"
#include "spawn/slavemanagerclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "temporal/temporalclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "tube/tubeclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"
#include "wave/waveclass.h"

// The class factory's constructor of each: the C++ default constructor's
// object (ObjectClass's part, 0x5F3900), then the members, the lists.
AnimClass * TClassFactory_Make<AnimClass>::Make()
{
	AnimClass * const made = GameNew<AnimClass>(); // 0x7C8E17 with 0x1C8
	if (made != nullptr) {
		made->ConstructNoInit(); // 0x422720
	}
	return made;
}

ParticleClass * TClassFactory_Make<ParticleClass>::Make()
{
	ParticleClass * const made = GameNew<ParticleClass>(); // 0x7C8E17 with 0x138
	if (made != nullptr) {
		made->ConstructNoInit(); // 0x62BB20
	}
	return made;
}

ParticleSystemClass * TClassFactory_Make<ParticleSystemClass>::Make()
{
	ParticleSystemClass * const made = GameNew<ParticleSystemClass>(); // 0x7C8E17 with 0x100
	if (made != nullptr) {
		made->ConstructNoInit(); // 0x62DF20
	}
	return made;
}

TerrainClass * TClassFactory_Make<TerrainClass>::Make()
{
	TerrainClass * const made = GameNew<TerrainClass>(); // 0x7C8E17 with 0xE0
	if (made != nullptr) {
		made->ConstructNoInit(); // 0x71BDF0
	}
	return made;
}

SuperWeaponTypeClass * TClassFactory_Make<SuperWeaponTypeClass>::Make()
{
	return GameNew<SuperWeaponTypeClass>(static_cast<char const *>(nullptr));
}

TiberiumClass * TClassFactory_Make<TiberiumClass>::Make()
{
	return GameNew<TiberiumClass>(static_cast<char const *>(nullptr));
}

TriggerClass * TClassFactory_Make<TriggerClass>::Make()
{
	return GameNew<TriggerClass>(static_cast<TriggerTypeClass *>(nullptr));
}

TriggerTypeClass * TClassFactory_Make<TriggerTypeClass>::Make()
{
	return GameNew<TriggerTypeClass>(static_cast<char const *>(nullptr));
}

TagClass * TClassFactory_Make<TagClass>::Make()
{
	return GameNew<TagClass>(static_cast<TagTypeClass *>(nullptr));
}

TagTypeClass * TClassFactory_Make<TagTypeClass>::Make()
{
	return GameNew<TagTypeClass>(static_cast<char const *>(nullptr));
}

ScriptClass * TClassFactory_Make<ScriptClass>::Make()
{
	return GameNew<ScriptClass>(static_cast<ScriptTypeClass *>(nullptr));
}

ScriptTypeClass * TClassFactory_Make<ScriptTypeClass>::Make()
{
	return GameNew<ScriptTypeClass>(static_cast<char const *>(nullptr));
}

TeamClass * TClassFactory_Make<TeamClass>::Make()
{
	return GameNew<TeamClass>(static_cast<TeamTypeClass *>(nullptr), static_cast<HouseClass *>(nullptr), 0);
}

TeamTypeClass * TClassFactory_Make<TeamTypeClass>::Make()
{
	return GameNew<TeamTypeClass>(static_cast<char const *>(nullptr));
}

TaskForceClass * TClassFactory_Make<TaskForceClass>::Make()
{
	return GameNew<TaskForceClass>(static_cast<char const *>(nullptr));
}

UnitTypeClass * TClassFactory_Make<UnitTypeClass>::Make()
{
	return GameNew<UnitTypeClass>(static_cast<char const *>(nullptr));
}

UnitClass * TClassFactory_Make<UnitClass>::Make()
{
	return GameNew<UnitClass>(static_cast<UnitTypeClass *>(nullptr), static_cast<HouseClass *>(nullptr));
}

SmudgeTypeClass * TClassFactory_Make<SmudgeTypeClass>::Make()
{
	return GameNew<SmudgeTypeClass>(static_cast<char const *>(nullptr));
}

VoxelAnimTypeClass * TClassFactory_Make<VoxelAnimTypeClass>::Make()
{
	return GameNew<VoxelAnimTypeClass>(static_cast<char const *>(nullptr));
}

WarheadTypeClass * TClassFactory_Make<WarheadTypeClass>::Make()
{
	return GameNew<WarheadTypeClass>(static_cast<char const *>(nullptr));
}

WeaponTypeClass * TClassFactory_Make<WeaponTypeClass>::Make()
{
	return GameNew<WeaponTypeClass>(static_cast<char const *>(nullptr));
}

ParticleTypeClass * TClassFactory_Make<ParticleTypeClass>::Make()
{
	return GameNew<ParticleTypeClass>(static_cast<char const *>(nullptr));
}

ParticleSystemTypeClass * TClassFactory_Make<ParticleSystemTypeClass>::Make()
{
	return GameNew<ParticleSystemTypeClass>(static_cast<char const *>(nullptr));
}

SideClass * TClassFactory_Make<SideClass>::Make()
{
	return GameNew<SideClass>(static_cast<char const *>(nullptr));
}

// Wave 18b: the five loading constructors of the upper range's classes.
SuperClass * TClassFactory_Make<SuperClass>::Make()
{
	SuperClass * const made = GameNew<SuperClass>(); // 0x7C8E17 with 0x80
	if (made != nullptr) {
		made->ConstructNoInit(); // 0x6CAEC0
	}
	return made;
}

TemporalClass * TClassFactory_Make<TemporalClass>::Make()
{
	TemporalClass * const made = GameNew<TemporalClass>(); // 0x7C8E17 with 0x50
	if (made != nullptr) {
		made->ConstructNoInit(); // 0x71A450
	}
	return made;
}

SlaveManagerClass * TClassFactory_Make<SlaveManagerClass>::Make()
{
	SlaveManagerClass * const made = GameNew<SlaveManagerClass>(); // 0x7C8E17 with 0x64
	if (made != nullptr) {
		made->ConstructNoInit(); // 0x6AF360
	}
	return made;
}

ParasiteClass * TClassFactory_Make<ParasiteClass>::Make()
{
	return GameNew<ParasiteClass>(AbstractClass::NoInit{}); // 0x7C8E17 with 0x58; 0x629210
}

VoxelAnimClass * TClassFactory_Make<VoxelAnimClass>::Make()
{
	VoxelAnimClass * const made = GameNew<VoxelAnimClass>(); // 0x7C8E17 with 0x148
	if (made != nullptr) {
		made->ConstructNoInit(); // 0x7498D0
	}
	return made;
}

// Wave 18b: the other ranges' classes with arguments.
TerrainTypeClass * TClassFactory_Make<TerrainTypeClass>::Make()
{
	return GameNew<TerrainTypeClass>(static_cast<char const *>(nullptr));
}

TubeClass * TClassFactory_Make<TubeClass>::Make()
{
	// 0xB0BC68: a cell the initializer 0x6BB210 zeroes, never written
	// otherwise.
	static CellStruct const zero{InitialValues::g_b0bc68, InitialValues::g_b0bc6a};
	return GameNew<TubeClass>(&zero, 0);
}

CampaignClass * TClassFactory_Make<CampaignClass>::Make()
{
	return GameNew<CampaignClass>(static_cast<char const *>(nullptr));
}

BuildingLightClass * TClassFactory_Make<BuildingLightClass>::Make()
{
	return GameNew<BuildingLightClass>(static_cast<TechnoClass *>(nullptr));
}

BuildingTypeClass * TClassFactory_Make<BuildingTypeClass>::Make()
{
	return GameNew<BuildingTypeClass>(static_cast<char const *>(nullptr));
}

InfantryTypeClass * TClassFactory_Make<InfantryTypeClass>::Make()
{
	return GameNew<InfantryTypeClass>(static_cast<char const *>(nullptr));
}

BulletTypeClass * TClassFactory_Make<BulletTypeClass>::Make()
{
	return GameNew<BulletTypeClass>(static_cast<char const *>(nullptr));
}

IsometricTileTypeClass * TClassFactory_Make<IsometricTileTypeClass>::Make()
{
	return GameNew<IsometricTileTypeClass>(0, 0, 0, static_cast<char const *>(nullptr), false);
}

OverlayTypeClass * TClassFactory_Make<OverlayTypeClass>::Make()
{
	return GameNew<OverlayTypeClass>(static_cast<char const *>(nullptr));
}

BuildingClass * TClassFactory_Make<BuildingClass>::Make()
{
	return GameNew<BuildingClass>(static_cast<BuildingTypeClass *>(nullptr), static_cast<HouseClass *>(nullptr));
}

InfantryClass * TClassFactory_Make<InfantryClass>::Make()
{
	return GameNew<InfantryClass>(static_cast<InfantryTypeClass *>(nullptr), static_cast<HouseClass *>(nullptr));
}

AnimTypeClass * TClassFactory_Make<AnimTypeClass>::Make()
{
	return GameNew<AnimTypeClass>(static_cast<char const *>(nullptr));
}

HouseTypeClass * TClassFactory_Make<HouseTypeClass>::Make()
{
	return GameNew<HouseTypeClass>(static_cast<char const *>(nullptr));
}

AITriggerTypeClass * TClassFactory_Make<AITriggerTypeClass>::Make()
{
	return GameNew<AITriggerTypeClass>(static_cast<char const *>(nullptr));
}

// The save stream's class object (vtable 0x7F3768; the object is 0x2C
// bytes, made by CStreamClass's constructor 0x4A2820).
// gamemd 0x6BEE40 TClassFactory<CStreamClass>::TClassFactory()
// gamemd 0x6BEE50 TClassFactory<CStreamClass>::QueryInterface(REFIID, void **)
// gamemd 0x6BEEC0 TClassFactory<CStreamClass>::AddRef()
// gamemd 0x6BEEE0 TClassFactory<CStreamClass>::Release()
// gamemd 0x6BEF10 TClassFactory<CStreamClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6BEF90 TClassFactory<CStreamClass>::LockServer(BOOL)
template class TClassFactory<CStreamClass>;

// gamemd 0x6BEFC0 TClassFactory<WaveClass>::TClassFactory()
// gamemd 0x6BEFD0 TClassFactory<WaveClass>::QueryInterface(REFIID, void **)
// gamemd 0x6BF040 TClassFactory<WaveClass>::AddRef()
// gamemd 0x6BF060 TClassFactory<WaveClass>::Release()
// gamemd 0x6BF090 TClassFactory<WaveClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6BF110 TClassFactory<WaveClass>::LockServer(BOOL)
template class TClassFactory<WaveClass>;

// gamemd 0x6BF2C0 TClassFactory<TerrainClass>::TClassFactory()
// gamemd 0x6BF2D0 TClassFactory<TerrainClass>::QueryInterface(REFIID, void **)
// gamemd 0x6BF340 TClassFactory<TerrainClass>::AddRef()
// gamemd 0x6BF360 TClassFactory<TerrainClass>::Release()
// gamemd 0x6BF390 TClassFactory<TerrainClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6BF410 TClassFactory<TerrainClass>::LockServer(BOOL)
template class TClassFactory<TerrainClass>;

// gamemd 0x6BF440 TClassFactory<SuperWeaponTypeClass>::TClassFactory()
// gamemd 0x6BF450 TClassFactory<SuperWeaponTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6BF4C0 TClassFactory<SuperWeaponTypeClass>::AddRef()
// gamemd 0x6BF4E0 TClassFactory<SuperWeaponTypeClass>::Release()
// gamemd 0x6BF510 TClassFactory<SuperWeaponTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6BF590 TClassFactory<SuperWeaponTypeClass>::LockServer(BOOL)
template class TClassFactory<SuperWeaponTypeClass>;

// gamemd 0x6BF5C0 TClassFactory<SuperClass>::TClassFactory()
// gamemd 0x6BF5D0 TClassFactory<SuperClass>::QueryInterface(REFIID, void **)
// gamemd 0x6BF640 TClassFactory<SuperClass>::AddRef()
// gamemd 0x6BF660 TClassFactory<SuperClass>::Release()
// gamemd 0x6BF690 TClassFactory<SuperClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6BF710 TClassFactory<SuperClass>::LockServer(BOOL)
template class TClassFactory<SuperClass>;

// gamemd 0x6BF740 TClassFactory<TacticalClass>::TClassFactory()
// gamemd 0x6BF750 TClassFactory<TacticalClass>::QueryInterface(REFIID, void **)
// gamemd 0x6BF7C0 TClassFactory<TacticalClass>::AddRef()
// gamemd 0x6BF7E0 TClassFactory<TacticalClass>::Release()
// gamemd 0x6BF810 TClassFactory<TacticalClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6BF890 TClassFactory<TacticalClass>::LockServer(BOOL)
template class TClassFactory<TacticalClass>;

// gamemd 0x6BFEC0 TClassFactory<TiberiumClass>::TClassFactory()
// gamemd 0x6BFED0 TClassFactory<TiberiumClass>::QueryInterface(REFIID, void **)
// gamemd 0x6BFF40 TClassFactory<TiberiumClass>::AddRef()
// gamemd 0x6BFF60 TClassFactory<TiberiumClass>::Release()
// gamemd 0x6BFF90 TClassFactory<TiberiumClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C0010 TClassFactory<TiberiumClass>::LockServer(BOOL)
template class TClassFactory<TiberiumClass>;

// gamemd 0x6C0640 TClassFactory<TemporalClass>::TClassFactory()
// gamemd 0x6C0650 TClassFactory<TemporalClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C06C0 TClassFactory<TemporalClass>::AddRef()
// gamemd 0x6C06E0 TClassFactory<TemporalClass>::Release()
// gamemd 0x6C0710 TClassFactory<TemporalClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C0790 TClassFactory<TemporalClass>::LockServer(BOOL)
template class TClassFactory<TemporalClass>;

// gamemd 0x6C0AC0 TClassFactory<SlaveManagerClass>::TClassFactory()
// gamemd 0x6C0AD0 TClassFactory<SlaveManagerClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C0B40 TClassFactory<SlaveManagerClass>::AddRef()
// gamemd 0x6C0B60 TClassFactory<SlaveManagerClass>::Release()
// gamemd 0x6C0B90 TClassFactory<SlaveManagerClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C0C10 TClassFactory<SlaveManagerClass>::LockServer(BOOL)
template class TClassFactory<SlaveManagerClass>;

// gamemd 0x6C0DC0 TClassFactory<DiskLaserClass>::TClassFactory()
// gamemd 0x6C0DD0 TClassFactory<DiskLaserClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C0E40 TClassFactory<DiskLaserClass>::AddRef()
// gamemd 0x6C0E60 TClassFactory<DiskLaserClass>::Release()
// gamemd 0x6C0E90 TClassFactory<DiskLaserClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C0F10 TClassFactory<DiskLaserClass>::LockServer(BOOL)
// (0x40 bytes, DiskLaserClass::DiskLaserClass() 0x4A7A30; the size's
// one-byte encoding makes this CreateInstance three bytes shorter.)
template class TClassFactory<DiskLaserClass>;

// gamemd 0x6C0F40 TClassFactory<ParasiteClass>::TClassFactory()
// gamemd 0x6C0F50 TClassFactory<ParasiteClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C0FC0 TClassFactory<ParasiteClass>::AddRef()
// gamemd 0x6C0FE0 TClassFactory<ParasiteClass>::Release()
// gamemd 0x6C1010 TClassFactory<ParasiteClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C1090 TClassFactory<ParasiteClass>::LockServer(BOOL)
template class TClassFactory<ParasiteClass>;

// gamemd 0x6C1240 TClassFactory<RadSiteClass>::TClassFactory()
// gamemd 0x6C1250 TClassFactory<RadSiteClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C12C0 TClassFactory<RadSiteClass>::AddRef()
// gamemd 0x6C12E0 TClassFactory<RadSiteClass>::Release()
// gamemd 0x6C1310 TClassFactory<RadSiteClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C1390 TClassFactory<RadSiteClass>::LockServer(BOOL)
template class TClassFactory<RadSiteClass>;

// gamemd 0x6C13C0 TClassFactory<TEventClass>::TClassFactory()
// gamemd 0x6C13D0 TClassFactory<TEventClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C1440 TClassFactory<TEventClass>::AddRef()
// gamemd 0x6C1460 TClassFactory<TEventClass>::Release()
// gamemd 0x6C1490 TClassFactory<TEventClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C1510 TClassFactory<TEventClass>::LockServer(BOOL)
template class TClassFactory<TEventClass>;

// gamemd 0x6C1840 TClassFactory<TActionClass>::TClassFactory()
// gamemd 0x6C1850 TClassFactory<TActionClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C18C0 TClassFactory<TActionClass>::AddRef()
// gamemd 0x6C18E0 TClassFactory<TActionClass>::Release()
// gamemd 0x6C1910 TClassFactory<TActionClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C1990 TClassFactory<TActionClass>::LockServer(BOOL)
template class TClassFactory<TActionClass>;

// gamemd 0x6C19C0 TClassFactory<TriggerClass>::TClassFactory()
// gamemd 0x6C19D0 TClassFactory<TriggerClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C1A40 TClassFactory<TriggerClass>::AddRef()
// gamemd 0x6C1A60 TClassFactory<TriggerClass>::Release()
// gamemd 0x6C1A90 TClassFactory<TriggerClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C1B10 TClassFactory<TriggerClass>::LockServer(BOOL)
template class TClassFactory<TriggerClass>;

// gamemd 0x6C1B40 TClassFactory<TriggerTypeClass>::TClassFactory()
// gamemd 0x6C1B50 TClassFactory<TriggerTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C1BC0 TClassFactory<TriggerTypeClass>::AddRef()
// gamemd 0x6C1BE0 TClassFactory<TriggerTypeClass>::Release()
// gamemd 0x6C1C10 TClassFactory<TriggerTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C1C90 TClassFactory<TriggerTypeClass>::LockServer(BOOL)
template class TClassFactory<TriggerTypeClass>;

// gamemd 0x6C1FC0 TClassFactory<TagClass>::TClassFactory()
// gamemd 0x6C1FD0 TClassFactory<TagClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C2040 TClassFactory<TagClass>::AddRef()
// gamemd 0x6C2060 TClassFactory<TagClass>::Release()
// gamemd 0x6C2090 TClassFactory<TagClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C2110 TClassFactory<TagClass>::LockServer(BOOL)
template class TClassFactory<TagClass>;

// gamemd 0x6C2140 TClassFactory<TagTypeClass>::TClassFactory()
// gamemd 0x6C2150 TClassFactory<TagTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C21C0 TClassFactory<TagTypeClass>::AddRef()
// gamemd 0x6C21E0 TClassFactory<TagTypeClass>::Release()
// gamemd 0x6C2210 TClassFactory<TagTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C2290 TClassFactory<TagTypeClass>::LockServer(BOOL)
template class TClassFactory<TagTypeClass>;

// gamemd 0x6C1CC0 TClassFactory<ScriptClass>::TClassFactory()
// gamemd 0x6C1CD0 TClassFactory<ScriptClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C1D40 TClassFactory<ScriptClass>::AddRef()
// gamemd 0x6C1D60 TClassFactory<ScriptClass>::Release()
// gamemd 0x6C1D90 TClassFactory<ScriptClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C1E10 TClassFactory<ScriptClass>::LockServer(BOOL)
template class TClassFactory<ScriptClass>;

// gamemd 0x6C1E40 TClassFactory<ScriptTypeClass>::TClassFactory()
// gamemd 0x6C1E50 TClassFactory<ScriptTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C1EC0 TClassFactory<ScriptTypeClass>::AddRef()
// gamemd 0x6C1EE0 TClassFactory<ScriptTypeClass>::Release()
// gamemd 0x6C1F10 TClassFactory<ScriptTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C1F90 TClassFactory<ScriptTypeClass>::LockServer(BOOL)
template class TClassFactory<ScriptTypeClass>;

// gamemd 0x6C22C0 TClassFactory<TeamClass>::TClassFactory()
// gamemd 0x6C22D0 TClassFactory<TeamClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C2340 TClassFactory<TeamClass>::AddRef()
// gamemd 0x6C2360 TClassFactory<TeamClass>::Release()
// gamemd 0x6C2390 TClassFactory<TeamClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C2410 TClassFactory<TeamClass>::LockServer(BOOL)
template class TClassFactory<TeamClass>;

// gamemd 0x6C2440 TClassFactory<TeamTypeClass>::TClassFactory()
// gamemd 0x6C2450 TClassFactory<TeamTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C24C0 TClassFactory<TeamTypeClass>::AddRef()
// gamemd 0x6C24E0 TClassFactory<TeamTypeClass>::Release()
// gamemd 0x6C2510 TClassFactory<TeamTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C2590 TClassFactory<TeamTypeClass>::LockServer(BOOL)
template class TClassFactory<TeamTypeClass>;

// gamemd 0x6C25C0 TClassFactory<TaskForceClass>::TClassFactory()
// gamemd 0x6C25D0 TClassFactory<TaskForceClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C2640 TClassFactory<TaskForceClass>::AddRef()
// gamemd 0x6C2660 TClassFactory<TaskForceClass>::Release()
// gamemd 0x6C2690 TClassFactory<TaskForceClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C2710 TClassFactory<TaskForceClass>::LockServer(BOOL)
template class TClassFactory<TaskForceClass>;

// gamemd 0x6C2740 TClassFactory<UnitTypeClass>::TClassFactory()
// gamemd 0x6C2750 TClassFactory<UnitTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C27C0 TClassFactory<UnitTypeClass>::AddRef()
// gamemd 0x6C27E0 TClassFactory<UnitTypeClass>::Release()
// gamemd 0x6C2810 TClassFactory<UnitTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C2890 TClassFactory<UnitTypeClass>::LockServer(BOOL)
template class TClassFactory<UnitTypeClass>;

// gamemd 0x6C3340 TClassFactory<UnitClass>::TClassFactory()
// gamemd 0x6C3350 TClassFactory<UnitClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C33C0 TClassFactory<UnitClass>::AddRef()
// gamemd 0x6C33E0 TClassFactory<UnitClass>::Release()
// gamemd 0x6C3410 TClassFactory<UnitClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C3490 TClassFactory<UnitClass>::LockServer(BOOL)
template class TClassFactory<UnitClass>;

// gamemd 0x6C3940 TClassFactory<AnimClass>::TClassFactory()
// gamemd 0x6C3950 TClassFactory<AnimClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C39C0 TClassFactory<AnimClass>::AddRef()
// gamemd 0x6C39E0 TClassFactory<AnimClass>::Release()
// gamemd 0x6C3A10 TClassFactory<AnimClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C3A90 TClassFactory<AnimClass>::LockServer(BOOL)
template class TClassFactory<AnimClass>;

// gamemd 0x6C31C0 TClassFactory<SmudgeTypeClass>::TClassFactory()
// gamemd 0x6C31D0 TClassFactory<SmudgeTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C3240 TClassFactory<SmudgeTypeClass>::AddRef()
// gamemd 0x6C3260 TClassFactory<SmudgeTypeClass>::Release()
// gamemd 0x6C3290 TClassFactory<SmudgeTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C3310 TClassFactory<SmudgeTypeClass>::LockServer(BOOL)
template class TClassFactory<SmudgeTypeClass>;

// gamemd 0x6C1540 TClassFactory<VoxelAnimTypeClass>::TClassFactory()
// gamemd 0x6C1550 TClassFactory<VoxelAnimTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C15C0 TClassFactory<VoxelAnimTypeClass>::AddRef()
// gamemd 0x6C15E0 TClassFactory<VoxelAnimTypeClass>::Release()
// gamemd 0x6C1610 TClassFactory<VoxelAnimTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C1690 TClassFactory<VoxelAnimTypeClass>::LockServer(BOOL)
template class TClassFactory<VoxelAnimTypeClass>;

// gamemd 0x6C16C0 TClassFactory<VoxelAnimClass>::TClassFactory()
// gamemd 0x6C16D0 TClassFactory<VoxelAnimClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C1740 TClassFactory<VoxelAnimClass>::AddRef()
// gamemd 0x6C1760 TClassFactory<VoxelAnimClass>::Release()
// gamemd 0x6C1790 TClassFactory<VoxelAnimClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C1810 TClassFactory<VoxelAnimClass>::LockServer(BOOL)
template class TClassFactory<VoxelAnimClass>;

// gamemd 0x6C52C0 TClassFactory<WarheadTypeClass>::TClassFactory()
// gamemd 0x6C52D0 TClassFactory<WarheadTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C5340 TClassFactory<WarheadTypeClass>::AddRef()
// gamemd 0x6C5360 TClassFactory<WarheadTypeClass>::Release()
// gamemd 0x6C5390 TClassFactory<WarheadTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C5410 TClassFactory<WarheadTypeClass>::LockServer(BOOL)
template class TClassFactory<WarheadTypeClass>;

// gamemd 0x6C5440 TClassFactory<WeaponTypeClass>::TClassFactory()
// gamemd 0x6C5450 TClassFactory<WeaponTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C54C0 TClassFactory<WeaponTypeClass>::AddRef()
// gamemd 0x6C54E0 TClassFactory<WeaponTypeClass>::Release()
// gamemd 0x6C5510 TClassFactory<WeaponTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C5590 TClassFactory<WeaponTypeClass>::LockServer(BOOL)
template class TClassFactory<WeaponTypeClass>;

// gamemd 0x6C55C0 TClassFactory<ParticleClass>::TClassFactory()
// gamemd 0x6C55D0 TClassFactory<ParticleClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C5640 TClassFactory<ParticleClass>::AddRef()
// gamemd 0x6C5660 TClassFactory<ParticleClass>::Release()
// gamemd 0x6C5690 TClassFactory<ParticleClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C5710 TClassFactory<ParticleClass>::LockServer(BOOL)
template class TClassFactory<ParticleClass>;

// gamemd 0x6C5740 TClassFactory<ParticleTypeClass>::TClassFactory()
// gamemd 0x6C5750 TClassFactory<ParticleTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C57C0 TClassFactory<ParticleTypeClass>::AddRef()
// gamemd 0x6C57E0 TClassFactory<ParticleTypeClass>::Release()
// gamemd 0x6C5810 TClassFactory<ParticleTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C5890 TClassFactory<ParticleTypeClass>::LockServer(BOOL)
template class TClassFactory<ParticleTypeClass>;

// gamemd 0x6C58C0 TClassFactory<ParticleSystemClass>::TClassFactory()
// gamemd 0x6C58D0 TClassFactory<ParticleSystemClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C5940 TClassFactory<ParticleSystemClass>::AddRef()
// gamemd 0x6C5960 TClassFactory<ParticleSystemClass>::Release()
// gamemd 0x6C5990 TClassFactory<ParticleSystemClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C5A10 TClassFactory<ParticleSystemClass>::LockServer(BOOL)
template class TClassFactory<ParticleSystemClass>;

// gamemd 0x6C5A40 TClassFactory<ParticleSystemTypeClass>::TClassFactory()
// gamemd 0x6C5A50 TClassFactory<ParticleSystemTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C5AC0 TClassFactory<ParticleSystemTypeClass>::AddRef()
// gamemd 0x6C5AE0 TClassFactory<ParticleSystemTypeClass>::Release()
// gamemd 0x6C5B10 TClassFactory<ParticleSystemTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C5B90 TClassFactory<ParticleSystemTypeClass>::LockServer(BOOL)
template class TClassFactory<ParticleSystemTypeClass>;

// gamemd 0x6BFD40 TClassFactory<SideClass>::TClassFactory()
// gamemd 0x6BFD50 TClassFactory<SideClass>::QueryInterface(REFIID, void **)
// gamemd 0x6BFDC0 TClassFactory<SideClass>::AddRef()
// gamemd 0x6BFDE0 TClassFactory<SideClass>::Release()
// gamemd 0x6BFE10 TClassFactory<SideClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6BFE90 TClassFactory<SideClass>::LockServer(BOOL)
template class TClassFactory<SideClass>;

// Wave 18b: the class objects of the other ranges' classes that lie in
// the upper range (their constructors converted by their owners). The
// argument-free constructors' sizes and addresses are given here; the
// others' are with their TClassFactory_Make in the header.

// gamemd 0x6BF140 TClassFactory<TerrainTypeClass>::TClassFactory()
// gamemd 0x6BF150 TClassFactory<TerrainTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6BF1C0 TClassFactory<TerrainTypeClass>::AddRef()
// gamemd 0x6BF1E0 TClassFactory<TerrainTypeClass>::Release()
// gamemd 0x6BF210 TClassFactory<TerrainTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6BF290 TClassFactory<TerrainTypeClass>::LockServer(BOOL)
template class TClassFactory<TerrainTypeClass>;

// (0x148 bytes, CellClass::CellClass() 0x47BBF0.)
// gamemd 0x6BF8C0 TClassFactory<CellClass>::TClassFactory()
// gamemd 0x6BF8D0 TClassFactory<CellClass>::QueryInterface(REFIID, void **)
// gamemd 0x6BF940 TClassFactory<CellClass>::AddRef()
// gamemd 0x6BF960 TClassFactory<CellClass>::Release()
// gamemd 0x6BF990 TClassFactory<CellClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6BFA10 TClassFactory<CellClass>::LockServer(BOOL)
template class TClassFactory<CellClass>;

// (0x34 bytes, EMPulseClass::EMPulseClass() 0x4C5370.)
// gamemd 0x6BFA40 TClassFactory<EMPulseClass>::TClassFactory()
// gamemd 0x6BFA50 TClassFactory<EMPulseClass>::QueryInterface(REFIID, void **)
// gamemd 0x6BFAC0 TClassFactory<EMPulseClass>::AddRef()
// gamemd 0x6BFAE0 TClassFactory<EMPulseClass>::Release()
// gamemd 0x6BFB10 TClassFactory<EMPulseClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6BFB90 TClassFactory<EMPulseClass>::LockServer(BOOL)
template class TClassFactory<EMPulseClass>;

// gamemd 0x6C0040 TClassFactory<TubeClass>::TClassFactory()
// gamemd 0x6C0050 TClassFactory<TubeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C00C0 TClassFactory<TubeClass>::AddRef()
// gamemd 0x6C00E0 TClassFactory<TubeClass>::Release()
// gamemd 0x6C0110 TClassFactory<TubeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C0190 TClassFactory<TubeClass>::LockServer(BOOL)
template class TClassFactory<TubeClass>;

// gamemd 0x6C01C0 TClassFactory<CampaignClass>::TClassFactory()
// gamemd 0x6C01D0 TClassFactory<CampaignClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C0240 TClassFactory<CampaignClass>::AddRef()
// gamemd 0x6C0260 TClassFactory<CampaignClass>::Release()
// gamemd 0x6C0290 TClassFactory<CampaignClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C0310 TClassFactory<CampaignClass>::LockServer(BOOL)
template class TClassFactory<CampaignClass>;

// gamemd 0x6C0340 TClassFactory<BuildingLightClass>::TClassFactory()
// gamemd 0x6C0350 TClassFactory<BuildingLightClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C03C0 TClassFactory<BuildingLightClass>::AddRef()
// gamemd 0x6C03E0 TClassFactory<BuildingLightClass>::Release()
// gamemd 0x6C0410 TClassFactory<BuildingLightClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C0490 TClassFactory<BuildingLightClass>::LockServer(BOOL)
template class TClassFactory<BuildingLightClass>;

// (0x40 bytes, WaypointPathClass::WaypointPathClass() 0x763730.)
// gamemd 0x6C04C0 TClassFactory<WaypointPathClass>::TClassFactory()
// gamemd 0x6C04D0 TClassFactory<WaypointPathClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C0540 TClassFactory<WaypointPathClass>::AddRef()
// gamemd 0x6C0560 TClassFactory<WaypointPathClass>::Release()
// gamemd 0x6C0590 TClassFactory<WaypointPathClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C0610 TClassFactory<WaypointPathClass>::LockServer(BOOL)
template class TClassFactory<WaypointPathClass>;

// (0x60 bytes, AirstrikeClass::AirstrikeClass() 0x41D300.)
// gamemd 0x6C07C0 TClassFactory<AirstrikeClass>::TClassFactory()
// gamemd 0x6C07D0 TClassFactory<AirstrikeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C0840 TClassFactory<AirstrikeClass>::AddRef()
// gamemd 0x6C0860 TClassFactory<AirstrikeClass>::Release()
// gamemd 0x6C0890 TClassFactory<AirstrikeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C0910 TClassFactory<AirstrikeClass>::LockServer(BOOL)
template class TClassFactory<AirstrikeClass>;

// (0x50 bytes, CaptureManagerClass::CaptureManagerClass() 0x471890.)
// gamemd 0x6C0C40 TClassFactory<CaptureManagerClass>::TClassFactory()
// gamemd 0x6C0C50 TClassFactory<CaptureManagerClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C0CC0 TClassFactory<CaptureManagerClass>::AddRef()
// gamemd 0x6C0CE0 TClassFactory<CaptureManagerClass>::Release()
// gamemd 0x6C0D10 TClassFactory<CaptureManagerClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C0D90 TClassFactory<CaptureManagerClass>::LockServer(BOOL)
template class TClassFactory<CaptureManagerClass>;

// (0x5C bytes, BombClass::BombClass() 0x4385D0.)
// gamemd 0x6C10C0 TClassFactory<BombClass>::TClassFactory()
// gamemd 0x6C10D0 TClassFactory<BombClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C1140 TClassFactory<BombClass>::AddRef()
// gamemd 0x6C1160 TClassFactory<BombClass>::Release()
// gamemd 0x6C1190 TClassFactory<BombClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C1210 TClassFactory<BombClass>::LockServer(BOOL)
template class TClassFactory<BombClass>;

// gamemd 0x6C28C0 TClassFactory<BuildingTypeClass>::TClassFactory()
// gamemd 0x6C28D0 TClassFactory<BuildingTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C2940 TClassFactory<BuildingTypeClass>::AddRef()
// gamemd 0x6C2960 TClassFactory<BuildingTypeClass>::Release()
// gamemd 0x6C2990 TClassFactory<BuildingTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C2A10 TClassFactory<BuildingTypeClass>::LockServer(BOOL)
template class TClassFactory<BuildingTypeClass>;

// gamemd 0x6C2BC0 TClassFactory<InfantryTypeClass>::TClassFactory()
// gamemd 0x6C2BD0 TClassFactory<InfantryTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C2C40 TClassFactory<InfantryTypeClass>::AddRef()
// gamemd 0x6C2C60 TClassFactory<InfantryTypeClass>::Release()
// gamemd 0x6C2C90 TClassFactory<InfantryTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C2D10 TClassFactory<InfantryTypeClass>::LockServer(BOOL)
template class TClassFactory<InfantryTypeClass>;

// gamemd 0x6C2D40 TClassFactory<BulletTypeClass>::TClassFactory()
// gamemd 0x6C2D50 TClassFactory<BulletTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C2DC0 TClassFactory<BulletTypeClass>::AddRef()
// gamemd 0x6C2DE0 TClassFactory<BulletTypeClass>::Release()
// gamemd 0x6C2E10 TClassFactory<BulletTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C2E90 TClassFactory<BulletTypeClass>::LockServer(BOOL)
template class TClassFactory<BulletTypeClass>;

// gamemd 0x6C2EC0 TClassFactory<IsometricTileTypeClass>::TClassFactory()
// gamemd 0x6C2ED0 TClassFactory<IsometricTileTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C2F40 TClassFactory<IsometricTileTypeClass>::AddRef()
// gamemd 0x6C2F60 TClassFactory<IsometricTileTypeClass>::Release()
// gamemd 0x6C2F90 TClassFactory<IsometricTileTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C3010 TClassFactory<IsometricTileTypeClass>::LockServer(BOOL)
template class TClassFactory<IsometricTileTypeClass>;

// gamemd 0x6C3040 TClassFactory<OverlayTypeClass>::TClassFactory()
// gamemd 0x6C3050 TClassFactory<OverlayTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C30C0 TClassFactory<OverlayTypeClass>::AddRef()
// gamemd 0x6C30E0 TClassFactory<OverlayTypeClass>::Release()
// gamemd 0x6C3110 TClassFactory<OverlayTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C3190 TClassFactory<OverlayTypeClass>::LockServer(BOOL)
template class TClassFactory<OverlayTypeClass>;

// gamemd 0x6C34C0 TClassFactory<BuildingClass>::TClassFactory()
// gamemd 0x6C34D0 TClassFactory<BuildingClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C3540 TClassFactory<BuildingClass>::AddRef()
// gamemd 0x6C3560 TClassFactory<BuildingClass>::Release()
// gamemd 0x6C3590 TClassFactory<BuildingClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C3610 TClassFactory<BuildingClass>::LockServer(BOOL)
template class TClassFactory<BuildingClass>;

// gamemd 0x6C37C0 TClassFactory<InfantryClass>::TClassFactory()
// gamemd 0x6C37D0 TClassFactory<InfantryClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C3840 TClassFactory<InfantryClass>::AddRef()
// gamemd 0x6C3860 TClassFactory<InfantryClass>::Release()
// gamemd 0x6C3890 TClassFactory<InfantryClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C3910 TClassFactory<InfantryClass>::LockServer(BOOL)
template class TClassFactory<InfantryClass>;

// gamemd 0x6C3AC0 TClassFactory<AnimTypeClass>::TClassFactory()
// gamemd 0x6C3AD0 TClassFactory<AnimTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C3B40 TClassFactory<AnimTypeClass>::AddRef()
// gamemd 0x6C3B60 TClassFactory<AnimTypeClass>::Release()
// gamemd 0x6C3B90 TClassFactory<AnimTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C3C10 TClassFactory<AnimTypeClass>::LockServer(BOOL)
template class TClassFactory<AnimTypeClass>;

// gamemd 0x6C3C40 TClassFactory<HouseTypeClass>::TClassFactory()
// gamemd 0x6C3C50 TClassFactory<HouseTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C3CC0 TClassFactory<HouseTypeClass>::AddRef()
// gamemd 0x6C3CE0 TClassFactory<HouseTypeClass>::Release()
// gamemd 0x6C3D10 TClassFactory<HouseTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C3D90 TClassFactory<HouseTypeClass>::LockServer(BOOL)
template class TClassFactory<HouseTypeClass>;

// (0x160 bytes, BulletClass::BulletClass() 0x466380.)
// gamemd 0x6C4FC0 TClassFactory<BulletClass>::TClassFactory()
// gamemd 0x6C4FD0 TClassFactory<BulletClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C5040 TClassFactory<BulletClass>::AddRef()
// gamemd 0x6C5060 TClassFactory<BulletClass>::Release()
// gamemd 0x6C5090 TClassFactory<BulletClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C5110 TClassFactory<BulletClass>::LockServer(BOOL)
template class TClassFactory<BulletClass>;

// (0x74 bytes, FactoryClass::FactoryClass() 0x4C98B0.)
// gamemd 0x6C5140 TClassFactory<FactoryClass>::TClassFactory()
// gamemd 0x6C5150 TClassFactory<FactoryClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C51C0 TClassFactory<FactoryClass>::AddRef()
// gamemd 0x6C51E0 TClassFactory<FactoryClass>::Release()
// gamemd 0x6C5210 TClassFactory<FactoryClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C5290 TClassFactory<FactoryClass>::LockServer(BOOL)
template class TClassFactory<FactoryClass>;

// gamemd 0x6C5BC0 TClassFactory<AITriggerTypeClass>::TClassFactory()
// gamemd 0x6C5BD0 TClassFactory<AITriggerTypeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C5C40 TClassFactory<AITriggerTypeClass>::AddRef()
// gamemd 0x6C5C60 TClassFactory<AITriggerTypeClass>::Release()
// gamemd 0x6C5C90 TClassFactory<AITriggerTypeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C5D10 TClassFactory<AITriggerTypeClass>::LockServer(BOOL)
template class TClassFactory<AITriggerTypeClass>;

// (0x38 bytes, NeuronClass::NeuronClass() 0x43A350.)
// gamemd 0x6C5D40 TClassFactory<NeuronClass>::TClassFactory()
// gamemd 0x6C5D50 TClassFactory<NeuronClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C5DC0 TClassFactory<NeuronClass>::AddRef()
// gamemd 0x6C5DE0 TClassFactory<NeuronClass>::Release()
// gamemd 0x6C5E10 TClassFactory<NeuronClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C5E90 TClassFactory<NeuronClass>::LockServer(BOOL)
template class TClassFactory<NeuronClass>;

// (0x78 bytes, FoggedObjectClass::FoggedObjectClass() 0x4D08B0.)
// gamemd 0x6C5EC0 TClassFactory<FoggedObjectClass>::TClassFactory()
// gamemd 0x6C5ED0 TClassFactory<FoggedObjectClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C5F40 TClassFactory<FoggedObjectClass>::AddRef()
// gamemd 0x6C5F60 TClassFactory<FoggedObjectClass>::Release()
// gamemd 0x6C5F90 TClassFactory<FoggedObjectClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C6010 TClassFactory<FoggedObjectClass>::LockServer(BOOL)
template class TClassFactory<FoggedObjectClass>;

// (0x40 bytes, AlphaShapeClass::AlphaShapeClass() 0x420AF0.)
// gamemd 0x6C6040 TClassFactory<AlphaShapeClass>::TClassFactory()
// gamemd 0x6C6050 TClassFactory<AlphaShapeClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C60C0 TClassFactory<AlphaShapeClass>::AddRef()
// gamemd 0x6C60E0 TClassFactory<AlphaShapeClass>::Release()
// gamemd 0x6C6110 TClassFactory<AlphaShapeClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C6190 TClassFactory<AlphaShapeClass>::LockServer(BOOL)
template class TClassFactory<AlphaShapeClass>;

// The class factory's constructor (LightSourceClass::LightSourceClass() 0x554830, 0x4C bytes) is not converted: the
// four members that do not need it.
// gamemd 0x6BFBD0 TClassFactory<LightSourceClass>::QueryInterface(REFIID, void **)
template long TClassFactory<LightSourceClass>::QueryInterface(ClassID const &, void **);
// gamemd 0x6BFC40 TClassFactory<LightSourceClass>::AddRef()
template unsigned long TClassFactory<LightSourceClass>::AddRef();
// gamemd 0x6BFC60 TClassFactory<LightSourceClass>::Release()
template unsigned long TClassFactory<LightSourceClass>::Release();
// gamemd 0x6BFD10 TClassFactory<LightSourceClass>::LockServer(BOOL)
template long TClassFactory<LightSourceClass>::LockServer(int);

// The class factory's constructor (HouseClass::HouseClass() 0x4F54A0, 0x160B8 bytes) is not converted: the
// four members that do not need it.
// gamemd 0x6C3DD0 TClassFactory<HouseClass>::QueryInterface(REFIID, void **)
template long TClassFactory<HouseClass>::QueryInterface(ClassID const &, void **);
// gamemd 0x6C3E40 TClassFactory<HouseClass>::AddRef()
template unsigned long TClassFactory<HouseClass>::AddRef();
// gamemd 0x6C3E60 TClassFactory<HouseClass>::Release()
template unsigned long TClassFactory<HouseClass>::Release();
// gamemd 0x6C3F10 TClassFactory<HouseClass>::LockServer(BOOL)
template long TClassFactory<HouseClass>::LockServer(int);
