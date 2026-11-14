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
class TabClass;

namespace Seam {

// 0x4BA770 DSurface::Create_Primary (the render pass's class), a
// __fastcall static with `backBuffer` in ECX: the primary surface is made
// from the DirectDraw object (a flipping chain with a back buffer when
// `backBuffer` is set; its interface noted in Platform::PaletteSurface)
// and answered. Called by Game::ChangeVideoMode (0x560BF0) with null.
Surface * DSurface_Create_Primary(Surface ** backBuffer);

// 0x6D03A0, a TabClass member of the Map object (the render pass's
// class): the sidebar's layout (0x6A5310), then, outside Armageddon mode
// and when 0xB0FC0C is set (0x72F430), the command bar's two thumb
// buttons (0xB0CC40 and 0xB0CCB0, ids 0xF1 and 0xF0) placed and given
// their shapes. Called by Game::ChangeVideoMode (0x560BF0).
void TabClass_sub_6D03A0(TabClass * self);

// 0x608070, an OwnerDraw function (?): fades the owner-drawn dialog
// `window` out when it is shown and its entry in OwnerDraw::Dialogs asks
// for it (the entry's flag +0xC1 set and +0xB4 equal to 1): disabled, its
// children told, repainted, the message pump run until the fade is done or
// 5 seconds have passed (in a game the network serviced meanwhile), then
// enabled again; nonzero when it faded. Not while a game frame runs
// (SessionClass::IsInGameFrameActive). Called by UI::EndDialog (0x622720).
bool OwnerDraw_FadeDialog(void * window);

// 0x67E440 ScenarioClass::LoadGame(char const *), a __fastcall static
// (`name` in ECX): the saved game `name` read back (its structured
// storage and the CONTENTS stream through the save's decompressor, then
// the game's objects, 0x67E730); true when it loaded. Called by
// LoadOptionsClass::LoadMission (0x559D60). Not converted: there is no
// structured-storage (compound file) shim on the host yet.
bool ScenarioClass_LoadGame(char const * name);

// 0x67CEF0 ScenarioClass::SaveGame(char const *, wchar_t const *, bool), a
// __fastcall static (`name` in ECX, `description` in EDX): the game saved
// as `name` (a structured storage file with the SavegameInformation
// properties and the CONTENTS stream through the compressor, the
// objects by 0x67D300); true when it saved. Called by
// LoadOptionsClass::SaveMission (0x559E40) with `barGraph` (YRpp's name)
// false. Not converted: as LoadGame.
bool ScenarioClass_SaveGame(char const * name, WideChar const * description, bool barGraph);

// (0x75E950 WaveClass::WaveClass(CoordStruct const &, CoordStruct const &,
// TechnoClass *, WaveType, AbstractClass *) was a seam here; converted in
// wave 13b, its caller TechnoClass::Fire (0x6FDD50) makes the wave with
// GameNew.)

} // namespace Seam
