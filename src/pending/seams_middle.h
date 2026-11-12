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

// 0x688380 ScenarioClass::StartingCells(?), a static: the multiplayer
// start cells (the scenario's start waypoints, topped up with random free
// cells when there are more players than waypoints), built into the vector
// at ECX; the DL argument its callers load is not read. Called by
// MPGameModeClass::StartingPositionsToHouseBaseCells and ...Cells2, which
// hand it an empty vector.
void ScenarioClass_StartingCells(DynamicVectorClass<CellStruct> * out);

} // namespace Seam
