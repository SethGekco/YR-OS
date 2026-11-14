#include "pending/seams_vehicle.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x5F92D0 ObjectTypeClass::LoadFromINI(CCINIClass *)
bool ObjectTypeClass_LoadFromINI(ObjectTypeClass * self, INIClass * ini)
{
	return Pending::Call<bool>(0x5F92D0, self, ini);
}

// pending 0x5F8110 ObjectTypeClass::LoadVoxel()
void ObjectTypeClass_LoadVoxel(ObjectTypeClass * self)
{
	Pending::Call<void>(0x5F8110, self);
}

// pending 0x428B80 AnimTypeClass::FindOrAllocate(char const *)
AnimTypeClass * AnimTypeClass_FindOrAllocate(char const * name)
{
	return Pending::Call<AnimTypeClass *>(0x428B80, name);
}

// pending 0x65B530 RadSiteClass::Add(int)
void RadSiteClass_Add(RadSiteClass * self, int amount)
{
	Pending::Call<void>(0x65B530, self, amount);
}

// pending 0x710000 TechnoClass::ImbueLocomotor(FootClass *, CLSID)
void TechnoClass_ImbueLocomotor(TechnoClass * self, FootClass * target, ClassID clsid)
{
	Pending::Call<void>(0x710000, self, target, clsid);
}

// pending 0x41D7E0 AirstrikeClass::CanStrike(TechnoClass *) (?)
bool AirstrikeClass_CanStrike(AirstrikeClass * self, TechnoClass * target)
{
	return Pending::Call<bool>(0x41D7E0, self, target);
}

// pending 0x41D830 AirstrikeClass::StartMission(ObjectClass *)
void AirstrikeClass_StartMission(AirstrikeClass * self, ObjectClass * target)
{
	Pending::Call<void>(0x41D830, self, target);
}

// pending 0x4251F0 NukeStrikeAt(int, CellStruct const *) (?)
void NukeStrikeAt(int house, CellStruct const * cell)
{
	Pending::Call<void>(0x4251F0, house, cell);
}

// pending 0x5F9720 ObjectTypeClass::Load(IStream *)
long ObjectTypeClass_Load(ObjectTypeClass * self, IStream * stream)
{
	return Pending::Call<long>(0x5F9720, self, stream);
}

// pending 0x5F9950 ObjectTypeClass::Save(IStream *, BOOL)
long ObjectTypeClass_Save(ObjectTypeClass * self, IStream * stream, int clearDirty)
{
	return Pending::Call<long>(0x5F9950, self, stream, clearDirty);
}

// pending 0x5B20F0 HomingFlightStep(CoordStruct *, Vector3D<double> *, CoordStruct const *, DirStruct *, bool, bool, bool, bool) (?)
int HomingFlightStep(CoordStruct * coord, Vector3D<double> * velocity, CoordStruct const * target, DirStruct * turn,
	bool targetIsAircraft, bool airburst, bool veryHigh, bool level)
{
	return Pending::Call<int>(0x5B20F0, coord, velocity, target, turn, targetIsAircraft, airburst, veryHigh, level);
}

// pending 0x5F7320 ObjectTypeClass::ObjectTypeClass(noinit_t)
void ObjectTypeClass_ConstructNoInit(ObjectTypeClass * self)
{
	Pending::Call<void>(0x5F7320, self);
}

} // namespace Seam
