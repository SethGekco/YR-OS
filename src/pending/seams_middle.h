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

class AbstractClass;
class BuildingClass;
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

// 0x4C9EA0 FactoryClass::Unsuspend(bool) and 0x4CA5A0
// FactoryClass::StartProduction(). Called by
// HouseClass::Update_FactoriesQueues.
bool FactoryClass_Unsuspend(FactoryClass * self, bool manual);
void FactoryClass_StartProduction(FactoryClass * self);

// 0x6A6300 SidebarClass::AddCameo(AbstractType, int). Called by
// HouseClass::AISupers.
bool SidebarClass_AddCameo(SidebarClass * self, AbstractType kind, int index);

} // namespace Seam
