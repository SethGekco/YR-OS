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
class Surface;
class TechnoClass;
struct SHPStruct;

namespace Seam {

// 0x4BA5A0 DSurface::DSurface(int, int, bool, bool): a DirectDraw surface
// of `width` x `height`, in system memory with `system` (and in video
// memory with `video` when the display allows it). The callers allocate
// the 0x24 bytes (operator new) and run this constructor on them; the
// seam stands for both and answers the surface (null when the allocation
// failed). DirectDraw is not modelled yet. Called by
// ChronoScreenEffect::Start (0x53B460).
Surface * DSurface_New(int width, int height, bool system, bool video);

// 0x5FF850 SpotlightClass::Draw (YRpp's name): the spotlight is drawn this
// frame. Called by ParticleSystemClass::DrawIt (0x62E280) for a
// one-frame light.
void SpotlightClass_Draw(SpotlightClass * self);

// 0x45EE70 BuildingTypeClass::FlushForPlacement(CellStruct *, HouseClass *)
// (?), named by behavior: each foundation cell of the type (slot 36) put
// at `cell` is looked at; a cell where `owner`'s allied foot objects stand
// in the way has them scattered (CellClass::ScatterContent, 0x481670).
// 0 for the zero cell, 2 when something there cannot be moved, otherwise
// whether anything was asked to move. Called by
// TeamClass::Step_Deploy (0x6ED4D0), which drops the answer.
int BuildingTypeClass_FlushForPlacement(BuildingTypeClass * self, CellStruct * cell, HouseClass * owner);

// 0x4CBC40, a __thiscall on a foot: from the facing of `from` toward `to`
// (the x87 atan2, 0x4CAE30) it looks for a cell `nearest` up to (not
// including) `farthest` cells from `to`, answered in `result` (the zero
// cell when none). Called by TeamClass::RegroupNearBase (0x6EA0D0) on the
// team's leader with 2 and 4.
CellStruct * FootClass_sub_4CBC40(FootClass * self, CellStruct * result, CellStruct const * from, CellStruct const * to,
	int nearest, int farthest);

// 0x580BC0, a __thiscall on the map: a cell near `object` (its
// coordinates, slot 18) for a team that runs from it (script action 22,
// heading for the shroud); a cell of the map or the static cell 0xABDC50.
// Called by TeamClass::Update (0x6E9140) with the team's spawn cell, or
// its first member when it has none.
CellClass * MapClass_sub_580BC0(MapClass * self, AbstractClass * object);

// 0x4D97A0, a __thiscall on a foot: how much the foot is worth sending
// against `attacker` (0 for no answer; the negated threat of a foot
// already after it, which counts against the threat left to meet).
// Called by TechnoClass::BaseIsAttacked (0x708080) for each infantry and
// vehicle of the attacked object's house.
int FootClass_sub_4D97A0(FootClass * self, TechnoClass * attacker);

// 0x4690B0 BulletClass::Detonate(CoordStruct const &) (YRpp's name): the
// projectile goes off at `coords`. Called by TechnoClass::FireDeathWeapon
// (0x70D690) at the dying object's position.
void BulletClass_Detonate(BulletClass * self, CoordStruct const & coords);

// 0x438720 BombClass::Detonate() (YRpp's name): the bomb goes off.
// Called by TechnoClass::ReceiveDamage (0x701900) for the bomb attached
// to a dying object whose bomber is not its owner.
void BombClass_Detonate(BombClass * self);

// 0x44D760 and 0x4D98C0, slot 238 (+0x3B8, YRpp Destroyed(ObjectClass *))
// of BuildingClass and of FootClass (also the Unit, Infantry and Aircraft
// entry): the object was destroyed by `killer` (the player hears of a
// loss). TechnoClass does not declare the slot (pure in the executable;
// its entry is the return-zero stub 0x4C9150: MERGE), so the callers,
// which know the kind, name the body. Called by TemporalClass::Update
// (0x71A760) for the target it erased.
void BuildingClass_Destroyed(BuildingClass * self, ObjectClass * killer);
void FootClass_Destroyed(FootClass * self, ObjectClass * killer);

// 0x560BF0, a __fastcall with the width in ECX and the height in EDX: the
// game's window and display mode are set to width x height (Win32 window
// styles, DirectDraw); whether it worked. Called (tail-called) by
// ScenarioClass::ToggleDisplayMode (0x6842F0).
bool sub_560BF0(int width, int height);

} // namespace Seam
