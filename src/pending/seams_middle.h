#pragma once

// Not game functions: the middle range's forwarding seams (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class AbstractClass;
class AnimClass;
class BuildingClass;
class CaptureManagerClass;
class CellClass;
class FactoryClass;
class FootClass;
class HouseClass;
class ObjectClass;
class SidebarClass;
class SuperClass;
class TechnoClass;
class TechnoTypeClass;
struct StorageClass;

namespace Seam {

// 0x4DF7F0 FootClass::ChronoWarpTo(CoordStruct) and 0x522FE0, InfantryClass's
// body of the same slot (322, +0x508; the lower range has not declared it).
// Called by HouseClass::ChronoWarpForcesTo for vehicles and for infantry.
bool FootClass_ChronoWarpTo(FootClass * self, CoordStruct coords);
bool InfantryClass_ChronoWarpTo(FootClass * self, CoordStruct coords);

// 0x53C280 ScenarioClass::UpdateLighting(), a static: the map's light from
// the storm, nuke flash and dominator states. Called by
// LightningStorm::Start.
void ScenarioClass_UpdateLighting();

// 0x426590 AnimClass's deleting destructor (vtable slot 8, flag 1; its body
// 0x4228E0 takes the animation off AnimClass::Array, among other things).
// Called by MapClass::Overpass, whose loop counts on the removal.
void AnimClass_DeletingDestructor(AnimClass * self, unsigned flags);

// 0x688380 ScenarioClass::StartingCells(?), a static: the multiplayer
// start cells (the scenario's start waypoints, topped up with random free
// cells when there are more players than waypoints), built into the vector
// at ECX; the DL argument its callers load is not read. Called by
// MPGameModeClass::StartingPositionsToHouseBaseCells and ...Cells2, which
// hand it an empty vector.
void ScenarioClass_StartingCells(DynamicVectorClass<CellStruct> * out);

// 0x487E80 CellClass's deleting destructor (vtable slot 8, flag 1; its
// body 0x47BB60 deletes what the cell owns at +0x28 and +0xFC and lets go
// of its tube). Called by MapClass::DestructCells.
void CellClass_DeletingDestructor(CellClass * self, unsigned flags);

} // namespace Seam
