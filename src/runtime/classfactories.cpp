// The class objects of the upper range's classes (wave 15b): explicit
// instantiations of locomotion/classfactory.h's TClassFactory, each
// member marked with its address (the six of a class lie together: the
// constructor 0x10 bytes before QueryInterface). A class whose
// constructor the factory calls is not converted yet (SuperClass,
// TemporalClass, SlaveManagerClass, ParasiteClass, VoxelAnimClass) has
// only the four members that do not need it: its constructor would emit
// the vtable and with it CreateInstance. TerrainClass, ParticleClass,
// ParticleSystemClass, AnimClass and DiskLaserClass have all six since
// wave 18a.

#include "runtime/classfactories.h"

#include "anim/animclass.h"
#include "disklaser/disklaserclass.h"
#include "house/houseclass.h"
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
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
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

// gamemd 0x6BF5D0 TClassFactory<SuperClass>::QueryInterface(REFIID, void **)
template long TClassFactory<SuperClass>::QueryInterface(ClassID const &, void **);
// gamemd 0x6BF640 TClassFactory<SuperClass>::AddRef()
template unsigned long TClassFactory<SuperClass>::AddRef();
// gamemd 0x6BF660 TClassFactory<SuperClass>::Release()
template unsigned long TClassFactory<SuperClass>::Release();
// gamemd 0x6BF710 TClassFactory<SuperClass>::LockServer(BOOL)
template long TClassFactory<SuperClass>::LockServer(int);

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

// gamemd 0x6C0650 TClassFactory<TemporalClass>::QueryInterface(REFIID, void **)
template long TClassFactory<TemporalClass>::QueryInterface(ClassID const &, void **);
// gamemd 0x6C06C0 TClassFactory<TemporalClass>::AddRef()
template unsigned long TClassFactory<TemporalClass>::AddRef();
// gamemd 0x6C06E0 TClassFactory<TemporalClass>::Release()
template unsigned long TClassFactory<TemporalClass>::Release();
// gamemd 0x6C0790 TClassFactory<TemporalClass>::LockServer(BOOL)
template long TClassFactory<TemporalClass>::LockServer(int);

// gamemd 0x6C0AD0 TClassFactory<SlaveManagerClass>::QueryInterface(REFIID, void **)
template long TClassFactory<SlaveManagerClass>::QueryInterface(ClassID const &, void **);
// gamemd 0x6C0B40 TClassFactory<SlaveManagerClass>::AddRef()
template unsigned long TClassFactory<SlaveManagerClass>::AddRef();
// gamemd 0x6C0B60 TClassFactory<SlaveManagerClass>::Release()
template unsigned long TClassFactory<SlaveManagerClass>::Release();
// gamemd 0x6C0C10 TClassFactory<SlaveManagerClass>::LockServer(BOOL)
template long TClassFactory<SlaveManagerClass>::LockServer(int);

// gamemd 0x6C0DC0 TClassFactory<DiskLaserClass>::TClassFactory()
// gamemd 0x6C0DD0 TClassFactory<DiskLaserClass>::QueryInterface(REFIID, void **)
// gamemd 0x6C0E40 TClassFactory<DiskLaserClass>::AddRef()
// gamemd 0x6C0E60 TClassFactory<DiskLaserClass>::Release()
// gamemd 0x6C0E90 TClassFactory<DiskLaserClass>::CreateInstance(IUnknown *, REFIID, void **)
// gamemd 0x6C0F10 TClassFactory<DiskLaserClass>::LockServer(BOOL)
// (0x40 bytes, DiskLaserClass::DiskLaserClass() 0x4A7A30; the size's
// one-byte encoding makes this CreateInstance three bytes shorter.)
template class TClassFactory<DiskLaserClass>;

// gamemd 0x6C0F50 TClassFactory<ParasiteClass>::QueryInterface(REFIID, void **)
template long TClassFactory<ParasiteClass>::QueryInterface(ClassID const &, void **);
// gamemd 0x6C0FC0 TClassFactory<ParasiteClass>::AddRef()
template unsigned long TClassFactory<ParasiteClass>::AddRef();
// gamemd 0x6C0FE0 TClassFactory<ParasiteClass>::Release()
template unsigned long TClassFactory<ParasiteClass>::Release();
// gamemd 0x6C1090 TClassFactory<ParasiteClass>::LockServer(BOOL)
template long TClassFactory<ParasiteClass>::LockServer(int);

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

// gamemd 0x6C16D0 TClassFactory<VoxelAnimClass>::QueryInterface(REFIID, void **)
template long TClassFactory<VoxelAnimClass>::QueryInterface(ClassID const &, void **);
// gamemd 0x6C1740 TClassFactory<VoxelAnimClass>::AddRef()
template unsigned long TClassFactory<VoxelAnimClass>::AddRef();
// gamemd 0x6C1760 TClassFactory<VoxelAnimClass>::Release()
template unsigned long TClassFactory<VoxelAnimClass>::Release();
// gamemd 0x6C1810 TClassFactory<VoxelAnimClass>::LockServer(BOOL)
template long TClassFactory<VoxelAnimClass>::LockServer(int);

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
