#pragma once

// Not game functions: the forwarding seams of the vehicle and locomotor pass
// (AGENTS.md, runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another agent's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature (a
// reference parameter travels as a pointer). When the owner converts the
// function, the forwarder's callers call the real member and the forwarder
// goes.

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AbstractClass;
class BuildingTypeClass;
class BulletClass;
class FootClass;
class HouseClass;
class LightConvertClass;
class TechnoClass;

namespace Seam {

// 0x6FDD50 TechnoClass::Fire(AbstractClass *, int) (slot 243, 7,167
// bytes): the shot itself; the bullet made, or null. Called by
// UnitClass::Fire.
BulletClass * TechnoClass_Fire(TechnoClass * self, AbstractClass * target, int weaponIndex);

// 0x705D70 TechnoClass::GetRemapColour() const (slot 121, 138 bytes;
// YRpp's GetDrawer): the palette of the object's house colour scheme (the
// type's own scheme first). TechnoClass declares no override yet, so the
// slot would reach ObjectClass's body. Called by UnitClass::Deploy and
// UnitClass::Undeploy.
LightConvertClass * TechnoClass_GetRemapColour(TechnoClass const * self);

// 0x464AC0 BuildingTypeClass::CanPlaceHere(CellStruct *, HouseClass *)
// (slot 42, 33 bytes): whether the building could stand with its corner
// at `cell` for `owner`. Called by UnitClass::GotoClearSpot.
bool BuildingTypeClass_CanPlaceHere(BuildingTypeClass * self, CellStruct * cell, HouseClass * owner);

// 0x4DBDF0 FootClass::GetDestination(CoordStruct *, TechnoClass *) const
// (slot 19, 222 bytes): where the foot is heading, its position when it
// stands. FootClass declares no override yet. Called by
// UnitClass::Scatter.
CoordStruct * FootClass_GetDestination(FootClass const * self, CoordStruct * result, TechnoClass * docker);

} // namespace Seam
