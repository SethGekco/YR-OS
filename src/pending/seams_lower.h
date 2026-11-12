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

enum class AbstractType : int;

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
class TechnoTypeClass;

namespace Seam {

// 0x4FAA10 HouseClass::AbandonProduction(AbstractType, int, bool, bool) (?):
// the house gives up what its primary factory for `rtti` (naval or not)
// builds, when it is of the type at `arrayIndex` (-1 any); answers 3 when
// there is no such factory, otherwise 0. Called by
// BuildingClass::Disappear.
int HouseClass_AbandonProduction(HouseClass * self, AbstractType rtti, int arrayIndex, bool naval, bool all);

// 0x706640 TechnoClass::DrawVoxel (slot 273, YRpp's name; BuildingClass
// keeps TechnoClass's body): draws motion frame `frame` of `voxel` through
// `cache` under the cache key `key` (-1 for none) at `location`, cut to
// `bounds`, transformed by `matrix`, lit by `intensity` and tinted with
// `tint`. Called by BuildingClass::Draw.
void TechnoClass_DrawVoxel(TechnoClass * self, VoxelStruct const * voxel, int frame, int key,
	IndexClass<VoxelCacheStruct *> * cache, RectangleStruct const * bounds, Point2D const * location,
	Matrix3D const * matrix, int intensity, int tint, int unknown10);

} // namespace Seam
