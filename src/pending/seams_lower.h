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
enum class RadioCommand : int;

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
class VeinholeMonsterClass;

namespace Seam {

// 0x74EF10 VeinholeMonsterClass::RemoveFrom(CellClass *) (YRpp's name): the
// monster gives up the veins on `cell`. Called by CellClass::ReduceVeins.
void VeinholeMonsterClass_RemoveFrom(VeinholeMonsterClass * self, CellClass * cell);

// 0x704E40 ObjectClass::DrawALinkTo(int, int, int, int, int, int,
// ColorStruct) (YRpp's name): a line in `color` from the source point to the
// destination point (world coordinates). Called by
// CaptureManagerClass::DrawLinks.
void ObjectClass_DrawALinkTo(ObjectClass * self, int srcX, int srcY, int srcZ, int dstX, int dstY, int dstZ, ColorStruct color);

// 0x4FAA10 HouseClass::AbandonProduction(AbstractType, int, bool, bool) (?):
// the house gives up what its primary factory for `rtti` (naval or not)
// builds, when it is of the type at `arrayIndex` (-1 any); answers 3 when
// there is no such factory, otherwise 0. Called by
// BuildingClass::Disappear.
int HouseClass_AbandonProduction(HouseClass * self, AbstractType rtti, int arrayIndex, bool naval, bool all);

// 0x50AF10 HouseClass::UpdateSuperWeaponsUnavailable() (?, YRpp's name):
// the house rechecks which of its superweapons it can no longer use.
// Called by BuildingClass::RemoveLastUpgrade.
void HouseClass_UpdateSuperWeaponsUnavailable(HouseClass * self);

// 0x6F4AB0 TechnoClass::ReceiveCommand(TechnoClass *, RadioCommand,
// AbstractClass *&) (slot 101 of TechnoClass, pure there): the techno's own
// answers to its radio; `data` by its address. Called by
// BuildingClass::ReceiveCommand.
RadioCommand TechnoClass_ReceiveCommand(TechnoClass * self, TechnoClass * from, RadioCommand command, AbstractClass ** data);

// 0x754BE0 (?): writes Matrix3D::VoxelDefaultMatrix (0xB44318, YRpp's
// name), the voxel camera's transform, to `result` and returns it (ECX
// is the result, no other argument). Called by BuildingClass::Draw.
Matrix3D * Matrix3D_GetVoxelDefaultMatrix(Matrix3D * result);

// 0x706640 TechnoClass::DrawVoxel (slot 273, YRpp's name; BuildingClass
// keeps TechnoClass's body): draws motion frame `frame` of `voxel` through
// `cache` under the cache key `key` (-1 for none) at `location`, cut to
// `bounds`, transformed by `matrix`, lit by `intensity` and tinted with
// `tint`. Called by BuildingClass::Draw.
void TechnoClass_DrawVoxel(TechnoClass * self, VoxelStruct const * voxel, int frame, int key,
	IndexClass<VoxelCacheStruct *> * cache, RectangleStruct const * bounds, Point2D const * location,
	Matrix3D const * matrix, int intensity, int tint, int unknown10);

// 0x6F6AC0 TechnoClass::Limbo() (slot 53 of TechnoClass): the techno's own
// part of leaving the map, ending in RadioClass's and ObjectClass's;
// answers whether it left. Called by BuildingClass::Limbo.
bool TechnoClass_Limbo(TechnoClass * self);

// 0x50A490 HouseClass::ForgetBaseNode(BuildingClass *) (?): outside
// Armageddon mode (0xA8ED6B), the house's base plan (Base, +0x5700) finds
// the node of `building`'s type at the building's cell; every other node at
// that cell gets the cell held at 0xA8EF98, and in a multiplayer game
// (0xA8B238) a type with the byte at +0x1706 set loses the node itself too
// (type -1, that cell). Called by BuildingClass::Limbo.
void HouseClass_ForgetBaseNode(HouseClass * self, BuildingClass * building);

// 0x585F40 MapClass::ZoneThreat(HouseClass *, int, unsigned, unsigned) (?):
// the threat `house` meets stepping from subzone `from` to subzone `to` of
// path-finder level `level` (0 none; 1 the threat at the target subzone's
// threat index, HouseClass +0x57E4; 2 summed over the cells between).
// ECX is the map, which the body does not read. Called by
// AStarClass::FindHierarchicalPath.
int MapClass_ZoneThreat(MapClass * self, HouseClass * house, int level, unsigned from, unsigned to);

// 0x5840C0 MapClass::FloodSubzone(CellClass *, int, DynamicVectorClass<
// unsigned short> &, FootClass *) (?): floods the subzone of `cell` on
// path-finder level `level` as `foot` could move through it; true when
// part of the subzone is not reached, otherwise false with the
// neighbouring subzones the flood could not step into added to
// `neighbours` (by its address here). Called by
// AStarClass::BlockFailedConnections.
bool MapClass_FloodSubzone(MapClass * self, CellClass * cell, int level, DynamicVectorClass<unsigned short> * neighbours,
	FootClass * foot);

} // namespace Seam
