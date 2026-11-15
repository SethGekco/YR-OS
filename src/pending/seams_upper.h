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
class EvadeClass;
class FootClass;
class HouseClass;
class MapClass;
class ObjectClass;
class Surface;
class TechnoClass;
class WWMouseClass;
struct IStream;
struct SHPStruct;

namespace Seam {

// The saved game's reader (wave 16b), Game::Load_All (0x67E730) and the
// globals reader (0x67F9C0):
//
// 0x534FA0 (?), a __fastcall free function (`side` in ECX), named after its
// log line "Preparing Mixfiles for Side %02d": the side's sidebar and
// speech mixfiles (SIDEC%02dMD.MIX, SIDEC%02d.MIX ...) released and loaded
// again for `side` (2 counts as 1); false when it fails. Game::Load_All
// calls it with the loaded scenario's PlayerSideIndex and fails the load
// on false.
bool Game_Prepare_Side_Mixfiles(int side);

// 0x5BDF70 MouseClass::Load(IStream *) (the map object's layers, thiscall
// on 0x87F7E8; MouseClass::Save 0x5BE6D0 is its partner): the map read
// back. Game::Load_All calls it on the display after the animation types
// and drops the answer.
long MouseClass_Load(DisplayClass * self, IStream * stream);

// The scenario's clear (wave 17a), ScenarioClass::Clear_Scenario
// (0x6851F0):
//
// 0x534450 (?), a __fastcall free function without arguments: every game
// object and every type deleted, list by list (each list's front entry
// deleted until the list is empty, 0x725C70 between lists), the tactical
// view deleted and the map's cells destructed, with the counter at
// 0xA8E7AC raised meanwhile. Clear_Scenario calls it after taking the
// isometric tile types out of AbstractTypeClass::Array (they survive it)
// and puts them back after.
void Game_Clear_All_Objects();

// 0x52CB90 (?), a __fastcall free function without arguments, named after
// Clear_Scenario's log line "Init_Campaigns()": the campaign list read
// again (BATTLEMD.INI through CCINIClass::ReadCCFile, 0x4741F0, then
// CampaignClass::CreateFromINIList).
void Game_Init_Campaigns();

// 0x6370B0 (?), the planning mode's state cleared (every planning token
// deleted, the per-house counts and the token lists emptied); a
// __thiscall whose `this` is not used (Clear_Scenario leaves ECX as the
// previous call left it). Named by behavior.
void PlanningTokenClass_Clear_All();

// 0x5BDF50 MouseClass::Init_Clear() (?), on the map object (0x87F7E8),
// named after Clear_Scenario's log line "Map.Init_Clear()": the sidebar's
// Init_Clear (0x6A5030, down through the radar's and the map's) and then
// the mouse's +0x555C (byte) and +0x5564 cleared.
void MouseClass_Init_Clear(DisplayClass * self);

// (0x4C6320 EvadeClass::Load, 0x751710 VocClass::LoadTracked and
// 0x4A8930 DisplayClass::Init_IO were seams here; converted in wave 17a:
// Game::Load_All and RadarClass::Init_IO call them.)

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

// (0x60C4A0 OwnerDraw::UpdateControlPosition was a seam here; converted
// in wave 16a, ui/ownerdraw.h; its caller Game::ChangeVideoMode, 0x560BF0,
// calls it. Its callback 0x60C0C0 is a seam in ui/ownerdrawposition.cpp.)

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
