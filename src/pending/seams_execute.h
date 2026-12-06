#pragma once

// Not game functions: the forwarding seams of the trigger actions
// (AGENTS.md, runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// TActionClass::Execute and its handlers call into the house, the map, the
// sidebar, the weather and the movie player. A callee that belongs to
// another class and was not converted yet was reached through a free
// function here: Seam::Class_Method(self, args...) whose whole body was
// Pending::Call<R>(0xADDRESS, self, args...). The call aborted unless a
// test had installed a handler of that exact signature (a reference
// parameter travelled as a pointer). When the owner converted the function,
// the forwarder's callers called the real member and the forwarder went.
//
// A function without a known name is named by its address (sub_XXXXXX),
// with the class of the object it is called on in front when it has one.
// The map object at 0x87F7E8 is one object in the executable; here the
// layer the function's address lies in gives the type of `self`.
//
// No forwarder is open here: every callee is converted (the ledger lists no
// pending seams).

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/structures.h"

namespace Seam {

// --- teams -------------------------------------------------------------------

// (0x65D8E0, the reinforcements of SpawnTeam and SpawnTeamAtWP, and
// 0x65EC30, those of ChronoInTeam, were seams here; converted in wave 14a
// as Reinforcements::Send and Reinforcements::ChronoIn,
// team/reinforcements.h.)

// --- movies --------------------------------------------------------------------

// (0x5BF390, the movie of PlayMovieInSidebar and
// PlayMovieInSidebarPauseGame, was a seam here; converted in wave 15b as
// Game::PlayMovieInSidebar, movie/movie.h.)

} // namespace Seam
