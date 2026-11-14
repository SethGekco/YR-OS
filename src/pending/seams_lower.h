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
class SidebarClass;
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

// 0x707E60 TechnoClass::GetGuardRange (slot 199, YRpp's name; every techno
// class's entry): how far (leptons) the object guards around itself for
// `mode` (-1 answers -1). Called by FootClass::Mission_AreaGuard with 1.
// Converted in wave 13b (technoslots13.cpp): a call through the table.
int TechnoClass_GetGuardRange(TechnoClass const * self, int mode);

// (?) 0x6AC210 SidebarClass::GetToolTip(unsigned int) (named after the
// DisplayClass function that forwards to it; 454 bytes, Sidebar.cpp's
// strings): the tooltip text of gadget `id` (the strip's tabs and
// cameos among others), null for an id it does not know. Called by
// DisplayClass::GetToolTip on the same map object.
WideChar const * SidebarClass_GetToolTip(SidebarClass * self, unsigned id);

// 0x574000 MapClass::DestroyConcreteBridgeAt (YRpp's name): the concrete
// bridge at `cell` is destroyed. Called by BombClass::Detonate for a
// bridge repair hut.
void MapClass_DestroyConcreteBridgeAt(MapClass * self, CellStruct const & cell);

// 0x574C20 MapClass::DestroyWoodBridgeAt (YRpp's name): the same for a
// wooden bridge. Called by BombClass::Detonate.
void MapClass_DestroyWoodBridgeAt(MapClass * self, CellStruct const & cell);

} // namespace Seam
