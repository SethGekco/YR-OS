#pragma once

// Not game functions: the forwarding seams of the lower range (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature (a
// reference parameter travels as a pointer). When the owner converts the
// function, the forwarder's callers call the real member and the forwarder
// goes.

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AbstractClass;
class BuildingClass;
class CellClass;
template<class T> class DynamicVectorClass;
class FootClass;
template<class T> class IndexClass;
struct Matrix3D;
struct VoxelCacheStruct;
struct VoxelStruct;
class HouseClass;
class MapClass;
class ObjectClass;
class TechnoClass;

namespace Seam {

// 0x706640 TechnoClass::DrawVoxel (slot 273, YRpp's name; BuildingClass
// keeps TechnoClass's body): draws motion frame `frame` of `voxel` through
// `cache` under the cache key `key` (-1 for none) at `location`, cut to
// `bounds`, transformed by `matrix`, lit by `intensity` and tinted with
// `tint`. Called by BuildingClass::Draw.
void TechnoClass_DrawVoxel(TechnoClass * self, VoxelStruct const * voxel, int frame, int key,
	IndexClass<VoxelCacheStruct *> * cache, RectangleStruct const * bounds, Point2D const * location,
	Matrix3D const * matrix, int intensity, int tint, int unknown10);

// 0x70AA60 TechnoClass::DrawExtraInfo (YRpp's name; slot 278, +0x458,
// which TechnoClass's header does not declare yet): the text and pips over
// a selected techno at `location` (`original` the position it was asked
// for), cut to `bounds`. BuildingClass's slot 278 is TechnoClass's body.
// Called by BuildingClass::DrawInfoTipAndSpiedSelection.
void TechnoClass_DrawExtraInfo(TechnoClass * self, Point2D const * location, Point2D const * original,
	RectangleStruct const * bounds);

} // namespace Seam
