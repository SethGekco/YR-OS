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
class BulletClass;
class BuildingTypeClass;
class CellClass;
class ConvertClass;
class FootClass;
class HouseClass;
class MapClass;
class ObjectClass;
class SpotlightClass;
class TechnoClass;
struct SHPStruct;

namespace Seam {

// (0x4BA5A0 DSurface::DSurface(int, int, bool, bool) was a seam here;
// converted in wave 13a, its caller ChronoScreenEffect::Start, 0x53B460,
// makes the surface with GameNew.)

// 0x5FF850 SpotlightClass::Draw (YRpp's name): the spotlight is drawn this
// frame. Called by ParticleSystemClass::DrawIt (0x62E280) for a
// one-frame light.
void SpotlightClass_Draw(SpotlightClass * self);

// 0x4690B0 BulletClass::Detonate(CoordStruct const &) (YRpp's name): the
// projectile goes off at `coords`. Called by TechnoClass::FireDeathWeapon
// (0x70D690) at the dying object's position.
void BulletClass_Detonate(BulletClass * self, CoordStruct const & coords);

// 0x438720 BombClass::Detonate() (YRpp's name): the bomb goes off.
// Called by TechnoClass::ReceiveDamage (0x701900) for the bomb attached
// to a dying object whose bomber is not its owner.
void BombClass_Detonate(BombClass * self);

// 0x560BF0, a __fastcall with the width in ECX and the height in EDX: the
// game's window and display mode are set to width x height (Win32 window
// styles, DirectDraw); whether it worked. Called (tail-called) by
// ScenarioClass::ToggleDisplayMode (0x6842F0).
bool sub_560BF0(int width, int height);

} // namespace Seam
