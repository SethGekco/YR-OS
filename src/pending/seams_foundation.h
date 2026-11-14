#pragma once

// Not game functions: the forwarding seams of the foundation pass (wave 13a;
// AGENTS.md, runtime/pending.h).
//
// A callee that belongs to another agent's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature (a
// reference parameter travels as a pointer). When the owner converts the
// function, the forwarder's callers call the real member and the forwarder
// goes.

#include "runtime/structures.h"

class Surface;

namespace Seam {

// 0x4BA770 DSurface::Create_Primary (the render pass's class), a
// __fastcall static with `backBuffer` in ECX: the primary surface is made
// from the DirectDraw object (a flipping chain with a back buffer when
// `backBuffer` is set; its interface noted in Platform::PaletteSurface)
// and answered. Called by Game::ChangeVideoMode (0x560BF0) with null.
Surface * DSurface_Create_Primary(Surface ** backBuffer);

// (0x6D03A0 TabClass::sub_6D03A0 was a seam here; converted in wave 16a
// as TabClass::Init_IO, sidebar/sidebarclass.h; its caller
// Game::ChangeVideoMode, 0x560BF0, calls it.)

// 0x608070, an OwnerDraw function (?): fades the owner-drawn dialog
// `window` out when it is shown and its entry in OwnerDraw::Dialogs asks
// for it (the entry's flag +0xC1 set and +0xB4 equal to 1): disabled, its
// children told, repainted, the message pump run until the fade is done or
// 5 seconds have passed (in a game the network serviced meanwhile), then
// enabled again; nonzero when it faded. Not while a game frame runs
// (SessionClass::IsInGameFrameActive). Called by UI::EndDialog (0x622720).
bool OwnerDraw_FadeDialog(void * window);

// (0x67E440 ScenarioClass::LoadGame was a seam here; converted in wave
// 16b, LoadOptionsClass::LoadMission calls it.)

// (0x67CEF0 ScenarioClass::SaveGame was a seam here; converted in wave
// 16a, LoadOptionsClass::SaveMission calls it.)

// (0x69B560 GameOptionsType::Save was a seam here; converted in wave 16b,
// session/sessionclass.h; Game::Save_All calls it.)

// (0x5410F0 IPXManagerClass::Send_Global_Message was a seam here this
// wave; converted by the network pass, BeaconManagerClass::PlaceBeacon
// calls it.)

// (0x75E950 WaveClass::WaveClass(CoordStruct const &, CoordStruct const &,
// TechnoClass *, WaveType, AbstractClass *) was a seam here; converted in
// wave 13b, its caller TechnoClass::Fire (0x6FDD50) makes the wave with
// GameNew.)

} // namespace Seam
