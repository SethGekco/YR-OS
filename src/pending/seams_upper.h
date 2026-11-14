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
class BuildingClass;
class CellClass;
class ConvertClass;
class DisplayClass;
class FootClass;
class HouseClass;
class MapClass;
class ObjectClass;
class Surface;
class TechnoClass;
class WWMouseClass;
struct OwnerDrawLayoutSize;
struct SHPStruct;

namespace Seam {

// (0x4BA5A0 DSurface::DSurface(int, int, bool, bool) was a seam here;
// converted in wave 13a, its caller ChronoScreenEffect::Start, 0x53B460,
// makes the surface with GameNew.)

// (0x5FF850 SpotlightClass::Draw was a seam here; converted in wave 14a,
// its caller ParticleSystemClass::DrawIt, 0x62E280, calls it.)

// (0x4690B0 BulletClass::Detonate was a seam here; converted in wave 14a,
// its caller TechnoClass::FireDeathWeapon, 0x70D690, calls it.)

// (0x438720 BombClass::Detonate had a forwarder here; converted in wave
// 13b, its caller TechnoClass::ReceiveDamage, 0x701900, calls it since
// wave 14b.)

// (0x560BF0 was a seam here; converted in wave 15a as
// Game::ChangeVideoMode, game/game.h; its caller
// ScenarioClass::ToggleDisplayMode, 0x6842F0, calls it. Its unconverted
// callees were six seams here; one is left, 0x60C4A0 below.)

// (0x4A42F0 Set_Video_Mode and 0x533FD0 Allocate_Surfaces were seams
// here; converted in wave 15b, drawing/videomodeset.h and
// Game::Allocate_Surfaces, game/game.h; their caller
// Game::ChangeVideoMode, 0x560BF0, calls them.)

// (0x7B8730, WWMouseClass's constructor, was a seam here; converted in
// wave 15b, ui/wwmouseclass.h; its caller Game::ChangeVideoMode,
// 0x560BF0, makes the mouse with new.)

// (0x4A8960 DisplayClass::Set_View_Dimensions was a seam here; converted
// in wave 15b, display/displayclass.h; its caller Game::ChangeVideoMode,
// 0x560BF0, calls it.)

// 0x60C4A0, YRpp OwnerDraw::UpdateControlPosition, a __fastcall with the
// window in ECX and `baseSize` in EDX: `window` is moved to (0, 0) and
// sized to Drawing::RenderWidth x RenderHeight (MoveWindow, no repaint),
// noted at 0xAC48A8, and each child window laid out again from
// `baseSize`, the size it was laid out for (EnumChildWindows with the
// callback at 0x60C0C0). Called by Game::ChangeVideoMode (0x560BF0) for
// every dialog on the dialog stack.
void OwnerDraw_UpdateControlPosition(void * window, OwnerDrawLayoutSize * baseSize);

// (0x5C8500, the cipher's exponentiation, was a seam here; converted in
// wave 14a as XMP::ExponentMod, runtime/xmp.h.)

// (0x5BF450 was a seam here; converted in wave 14b as
// Game::StopInGameMovies, movie/movie.h; its caller SidebarClass::Activate,
// 0x6A7D70, calls it.)

// (0x4A66D0 was a seam here; converted in wave 15a as
// Scheme_Text_Print_Wide, drawing/textprint.h; its caller
// TechnoClass::DrawPipScalePips, 0x709A90, calls it.)

// (The type look-ups 0x524CB0 InfantryTypeClass::FindOrAllocate and
// 0x4653C0 BuildingTypeClass::FindOrAllocate were seams here; converted in
// wave 15a, RulesClass::Read_InfantryTypes and Read_BuildingTypes call
// them. The country and overlay look-ups, 0x512680 and 0x5FEC70, were
// converted in wave 14b.)

// (0x5233A0, the _com_ptr_t<IPiggyback> assignment, was a seam here;
// converted in wave 14b as LocomotionClass::AssignPiggyback; its caller
// TechnoClass::ImbueLocomotor, 0x710000, calls it.)

// (0x525430 was a seam here; converted in wave 14b as
// INIClass::ReadSoundList; its caller RulesClass::Read_AudioVisual,
// 0x6691E0, calls it.)

} // namespace Seam
