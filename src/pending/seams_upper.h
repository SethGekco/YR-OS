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
class CCINIClass;
class CellClass;
class ConvertClass;
class DisplayClass;
class EvadeClass;
class FootClass;
class HouseClass;
class MapClass;
class MapSeedClass;
class MPGameModeClass;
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
// (0x534FA0 Game::Prepare_Side_Mixfiles was a seam here; converted in wave
// 17b by the middle range, game/sidemixfiles.h; Game::Load_All calls it.)

// (0x5BDF70 MouseClass::Load was a seam here; converted in wave 19g by
// the map-layers pass, map/mouseclass.h; Game::Load_All calls it, and
// Game::Save_All its partner MouseClass::Save, 0x5BE6D0, since wave 19a.)

// The scenario's clear (wave 17a), ScenarioClass::Clear_Scenario
// (0x6851F0):
//
// (0x534450 Game::Clear_All_Objects was a seam here; converted in wave
// 17b by the middle range, game/gameclear.h; Clear_Scenario calls it.)

// (0x52CB90 Game::Init_Campaigns and 0x5BDF50 MouseClass::Init_Clear
// were seams here; converted in wave 17b by the middle range,
// game/gameclear.h and MapClass::MouseInitClear; Clear_Scenario calls
// them.)

// (0x6370B0 PlanningTokenClass::Clear_All was a seam here; converted in
// wave 17b, planning/planningupdate.cpp; Clear_Scenario calls it.)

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

// (0x5E2820 List_Add_Text was a seam here; converted in wave 20 by the
// WOL pass, session/netsharechat.h: NetShare::List_Add_Text. Its callers
// NetQueue::Wait_For_Players and NetQueue::Vote_Kick call it.)

// (0x5F0120, the null-modem game's reconnection, was a seam here;
// converted in wave 20b as NullModemDialogs::Reconnect,
// ipx/nullmodemdialogs.h. NetQueue::Can_Continue (0x64B410) calls it.)

// (0x5BCC90 DebugPage::Clear and 0x5BD1F0 DebugPage::Printf were seams
// here; converted in wave 20a, game/debugpages.h. Their caller
// EventClass::Print_CRCs_Current_Player, 0x64DEA0, calls them.)

// (0x5CAFC0, the processor's speed, was a seam here; converted in wave 20a
// as CPU::Speed, platform/cpu.h; Game::SendStatisticsPacket, 0x6C6F50,
// calls it.)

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

// The scenario reader (wave 20b), ScenarioClass::Read_Scenario (0x684620),
// ReadScenarioINI (0x686B20) and Prepare_Houses (0x686890):

// (0x597A10 MapSeedClass::Load and 0x5009B0 HouseClass::LoadFromINIList
// were seams here; converted in wave 20b, mapseed/mapseedclass.h and
// house/houseclass.h. Read_Scenario calls the first for a .SED name,
// ReadScenarioINI the second.)

// (0x51FB00, InfantryClass's reader of the map's [Infantry], was a seam
// here; converted in wave 21a as InfantryClass::ReadINI,
// infantry/infantryini.cpp.)

// (0x5EE9D0, the starting points handed to the houses, was a seam here;
// converted in wave 21a by the lobby pass as
// NetShare::Assign_Starting_Points, session/netsharestarts.h.
// ReadScenarioINI calls it when the session's unknown_0C is 2.)

// (0x7283C0 was a seam here in wave 20b; converted as TubeClass::Read_INI,
// in tube/tubeclass.cpp.)

// (0x5D6D80, the game mode's starting units, was a seam here; converted
// in wave 21a as MPGameModeClass::CreateUnits,
// mpgamemode/mpgamemodeclass.cpp.)

// (?) The tubes written into `ini` (0x728280, 320 bytes, a static with the
// INI in ECX; TubeClass code at 0x727FD0 .. 0x7288FF is the middle
// range's, not converted): [Tubes] emptied, the tubes whose entry cell
// fails the cell test 0x484AB0 deleted and the rest numbered into their
// cells' TubeIndex, then each written as "<n>=<x>,<y>,<facing>,<exit x>,<exit
// y>,<100 directions>". The caller is ScenarioClass::Write_Scenario_INI
// (0x687CE0, wave 23b). Named after TubeClass::Read_INI.
void TubeClass_Write_INI(CCINIClass & ini);

} // namespace Seam
