#pragma once

// Not game functions: the vehicle pass's forwarding seams (wave 14a; AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another class and is not converted yet is
// reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AirstrikeClass;
class AnimTypeClass;
class FootClass;
class INIClass;
class ObjectClass;
class ObjectTypeClass;
class RadSiteClass;
class TechnoClass;
struct IStream; // platform/com.h

namespace Seam {

// 0x5F92D0 ObjectTypeClass::LoadFromINI(CCINIClass *) (slot 25 of the
// object types): the keys every object type reads. Called by
// BulletTypeClass::LoadFromINI (0x46BEE0) first.
bool ObjectTypeClass_LoadFromINI(ObjectTypeClass * self, INIClass * ini);

// 0x5F8110 ObjectTypeClass::LoadVoxel() (YRpp's name): the type's voxel
// body is loaded. Called by BulletTypeClass::LoadFromINI (0x46BEE0) for a
// Voxel type.
void ObjectTypeClass_LoadVoxel(ObjectTypeClass * self);

// 0x428B80 AnimTypeClass::FindOrAllocate(char const *) (YRpp's name): the
// animation type of that name, made when there is none. Called by
// BulletTypeClass::LoadFromINI (0x46BEE0) for Trailer.
AnimTypeClass * AnimTypeClass_FindOrAllocate(char const * name);

// 0x65B530 RadSiteClass::Add(int) (YRpp's name): more radiation on a
// site that is already there. Called by BulletClass::Detonate (0x4690B0)
// and BulletClass::ApplyRadiationToCell (0x46ADE0).
void RadSiteClass_Add(RadSiteClass * self, int amount);

// 0x710000 TechnoClass::ImbueLocomotor(FootClass *, CLSID) (YRpp's
// name): the firer's locomotor warhead takes `target` over with a
// locomotor of class `clsid`. Called by BulletClass::Detonate (0x4690B0).
void TechnoClass_ImbueLocomotor(TechnoClass * self, FootClass * target, ClassID clsid);

// 0x41D7E0 (?) whether the air strike can start on `target` now: not
// on a mission and its delay since the last one run out, or a target
// other than its current one. Called by BulletClass::Detonate (0x4690B0).
bool AirstrikeClass_CanStrike(AirstrikeClass * self, TechnoClass * target);

// 0x41D830 AirstrikeClass::StartMission(ObjectClass *) (YRpp's name).
// Called by BulletClass::Detonate (0x4690B0).
void AirstrikeClass_StartMission(AirstrikeClass * self, ObjectClass * target);

// 0x4251F0 (?) a nuke goes off over `cell` without its animation: the
// rules' NukeWarhead damages the area around the cell's centre and,
// unless the scenario's flag at 0xA8B238 is set, the screen flashes.
// The first argument (a house index) is not read. Called by
// BulletClass::Detonate (0x4690B0) when its NukeWarhead explosion cannot
// be allocated.
void NukeStrikeAt(int house, CellStruct const * cell);

// 0x5F9720 ObjectTypeClass::Load(IStream *) (slot 5 of the object
// types): the voxel caches and bodies are released, then the image read
// (AbstractClass::Internal_Load) and the runtime fields cleared. Called by
// BulletTypeClass::Load (0x46C6A0) first.
long ObjectTypeClass_Load(ObjectTypeClass * self, IStream * stream);

// 0x5F9950 ObjectTypeClass::Save(IStream *, BOOL) (slot 6 of the object
// types). Called by BulletTypeClass::Save (0x46C730).
long ObjectTypeClass_Save(ObjectTypeClass * self, IStream * stream, int clearDirty);

// 0x5F7320 ObjectTypeClass::ObjectTypeClass(noinit_t) (YRpp's loading
// constructor): AbstractTypeClass's, then ObjectTypeClass's runtime fields
// (image, voxel bodies, caches) cleared, run in place on a loaded type.
// Called by BulletTypeClass::Load (0x46C6A0).
void ObjectTypeClass_ConstructNoInit(ObjectTypeClass * self);

// 0x5B20F0 (?) one frame of a homing projectile's flight: `*coord` moves
// along `*velocity`, which turns toward `*target` by up to `turn->Raw`
// (the turn in the high byte); answers a distance the caller compares
// with half the new speed. A __fastcall with six stack arguments (coord in
// ECX, velocity in EDX). Named by behavior. Called by BulletClass::Update
// (0x4666E0).
int HomingFlightStep(CoordStruct * coord, Vector3D<double> * velocity, CoordStruct const * target, DirStruct * turn,
	bool targetIsAircraft, bool airburst, bool veryHigh, bool level);

} // namespace Seam
