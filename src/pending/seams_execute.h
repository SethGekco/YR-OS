#pragma once

// Not game functions: the forwarding seams of the trigger actions (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// TActionClass::Execute and its handlers call into the house, the map, the
// sidebar, the weather and the movie player. A callee that belongs to another
// class and is not converted yet is reached through a free function here:
// Seam::Class_Method(self, args...) whose whole body is
// Pending::Call<R>(0xADDRESS, self, args...). The call aborts unless a test
// installed a handler of that exact signature (a reference parameter
// travels as a pointer). When the owner converts the function, the
// forwarder's callers call the real member and the forwarder goes.
//
// A function without a known name is named by its address (sub_XXXXXX), with
// the class of the object it is called on in front when it has one. The
// map object at 0x87F7E8 is one object in the executable; here the layer the
// function's address lies in gives the type of `self`.

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/structures.h"

class MapClass;
class RadarClass;
class TeamTypeClass;

namespace Seam {

// --- the map object --------------------------------------------------------

// 0x4F4480 GScreenClass::Render(): the screen is drawn now. Called by
// ZoomIn and ZoomOut.
void GScreenClass_Render(MapClass * self);

// 0x655990: called after the playable area changed. Called by
// ResizePlayerView.
void RadarClass_sub_655990(RadarClass * self);

// --- lighting, screen effects ------------------------------------------------

// ScenarioClass::RecalcLighting (0x53AD00) is converted; this name is kept
// as a plain call for the middle range's supereffects.cpp until that caller
// calls ScenarioClass::RecalcLighting itself. Not a seam.
void ScenarioClass_RecalcLighting(int red, int green, int blue, bool tint);

// 0x53B460 ChronoScreenEffect::Start(int), the duration in ECX. Called by
// SetChronoScreenEffectState.
void ChronoScreenEffect_Start(int duration);

// --- teams -------------------------------------------------------------------

// 0x65D8E0 and 0x65EC30, __fastcalls with the team type in ECX and a
// waypoint in EDX (-1: the type's own): the team arrives as
// reinforcements, or (0x65EC30) chronoshifts in; whether it did. Called by
// SpawnTeam, SpawnTeamAtWP and ChronoInTeam.
bool sub_65D8E0(TeamTypeClass * type, int waypoint);
bool sub_65EC30(TeamTypeClass * type, int waypoint);

// --- movies --------------------------------------------------------------------

// 0x72DDB0 / 0x72DEF0 (before and after a movie), 0x6842F0 (a __fastcall
// with a flag in CL: false before, true after) and 0x5BF260 (a __fastcall:
// the movie's number in ECX, -1 in EDX, three 1s on the stack). Called by
// PlayMovie.
void sub_72DDB0();
void sub_72DEF0();
void sub_6842F0(bool flag);
void sub_5BF260(int movie, int theme, int first, int second, int third);

// 0x5BF390, a __fastcall: the movie's number in ECX, a flag in DL (whether
// the game pauses). Called by PlayMovieInSidebar and
// PlayMovieInSidebarPauseGame.
void sub_5BF390(int movie, bool pause);

} // namespace Seam
