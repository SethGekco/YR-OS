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
class BuildingTypeClass;
class CellClass;
class ConvertClass;
class FootClass;
class HouseClass;
class InfantryTypeClass;
class MapClass;
class ObjectClass;
class Surface;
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

// (0x438720 BombClass::Detonate had a forwarder here; converted in wave
// 13b, its caller TechnoClass::ReceiveDamage, 0x701900, calls it since
// wave 14b.)

// 0x560BF0, a __fastcall with the width in ECX and the height in EDX: the
// game's window and display mode are set to width x height (Win32 window
// styles, DirectDraw); whether it worked. Called (tail-called) by
// ScenarioClass::ToggleDisplayMode (0x6842F0).
bool sub_560BF0(int width, int height);

// (0x5C8500, the cipher's exponentiation, was a seam here; converted in
// wave 14a as XMP::ExponentMod, runtime/xmp.h.)

// (0x5BF450 was a seam here; converted in wave 14b as
// Game::StopInGameMovies, movie/movie.h; its caller SidebarClass::Activate,
// 0x6A7D70, calls it.)

// 0x4A66D0, a __fastcall with `result` in ECX and `text` in EDX: prints
// `text` as Simple_Text_Print_Wide does (0x4A5EB0, same arguments up to
// `style`, `result` the point it answers) in `color`, or, when `scheme`
// is not -1, in the colour of the colour scheme of that index (0xB054D4,
// its +0x308 colour packed with the display's shifts). Called by
// TechnoClass::DrawPipScalePips (0x709A90) for the group number.
Point2D * sub_4A66D0(Point2D * result, WideChar const * text, Surface * surface, RectangleStruct const * rect,
	Point2D const * position, unsigned color, unsigned backColor, unsigned style, int scheme, bool unknown);

// The type look-ups of the lower range the rules' type lists call (each
// a __fastcall static with the name in ECX: the type named so, case
// ignored, made when there is none; null for "<none>" and "none").
// Called by RulesClass::Read_InfantryTypes (0x672280) and
// Read_BuildingTypes (0x672660); the answers are not used there. (The
// country and overlay look-ups, 0x512680 and 0x5FEC70, were seams here;
// converted in wave 14b, Read_Countries and Read_OverlayTypes call them.)
// 0x524CB0 InfantryTypeClass::FindOrAllocate(char const *)
InfantryTypeClass * InfantryTypeClass_FindOrAllocate(char const * name);
// 0x4653C0 BuildingTypeClass::FindOrAllocate(char const *)
BuildingTypeClass * BuildingTypeClass_FindOrAllocate(char const * name);

// (0x5233A0, the _com_ptr_t<IPiggyback> assignment, was a seam here;
// converted in wave 14b as LocomotionClass::AssignPiggyback; its caller
// TechnoClass::ImbueLocomotor, 0x710000, calls it.)

// (0x525430 was a seam here; converted in wave 14b as
// INIClass::ReadSoundList; its caller RulesClass::Read_AudioVisual,
// 0x6691E0, calls it.)

} // namespace Seam
