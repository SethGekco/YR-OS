#pragma once

// Not game functions: the upper range's forwarding seams (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AbstractClass;
class BombClass;
class BuildingClass;
class BuildingTypeClass;
class CellClass;
class ConvertClass;
class FootClass;
class HouseClass;
class MapClass;
class ObjectClass;
class TechnoClass;
struct SHPStruct;

namespace Seam {

// (0x4BA5A0 DSurface::DSurface(int, int, bool, bool) was a seam here;
// converted in wave 13a, its caller ChronoScreenEffect::Start, 0x53B460,
// makes the surface with GameNew.)

// (0x5FF850 SpotlightClass::Draw was a seam here; converted in wave 14a,
// its caller ParticleSystemClass::DrawIt, 0x62E280, calls it.)

// (0x4690B0 BulletClass::Detonate was a seam here; converted in wave 14a,
// its caller TechnoClass::FireDeathWeapon, 0x70D690, calls it.)

// 0x438720 BombClass::Detonate() (YRpp's name; converted in wave 13b, the
// forwarder calls it): the bomb goes off.
// Called by TechnoClass::ReceiveDamage (0x701900) for the bomb attached
// to a dying object whose bomber is not its owner.
void BombClass_Detonate(BombClass * self);

// 0x560BF0, a __fastcall with the width in ECX and the height in EDX: the
// game's window and display mode are set to width x height (Win32 window
// styles, DirectDraw); whether it worked. Called (tail-called) by
// ScenarioClass::ToggleDisplayMode (0x6842F0).
bool sub_560BF0(int width, int height);

// (0x5C8500, the cipher's exponentiation, was a seam here; converted in
// wave 14a as XMP::ExponentMod, runtime/xmp.h.)

} // namespace Seam
