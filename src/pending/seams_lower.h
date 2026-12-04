#pragma once

// Not game functions: the lower range's forwarding seams (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

// (0x7B84D0 WWMouseClass::UpdateActive had a forwarder here; converted in
// wave 20a, Audio::Service calls it directly.)

// (0x500300 HouseClass::Nearest_Enemy_Unit had a forwarder here; converted
// in wave 21a, AircraftClass::Mission_Guard calls it directly.)

// (0x623CD0, the "insert the disc" dialog, had a forwarder here; converted
// in wave 22a as UI::InsertCDDialog, CD::InsertCDDialog calls it.)

// (0x6B0DB0, the slave manager moving on, had a forwarder here; converted
// in wave 22a as SlaveManagerClass::Relocate, BuildingClass::
// Mission_Selling calls it.)
// (0x5D0470, 0x5D0580 and 0x5D0590, MenuSound's constructor, destructor
// and play, had forwarders here; converted in wave 22b by the middle range
// (shell/menusound.h), the graphic menu items call them directly.)

// (0x622610 Mouse_Release_Hold had a forwarder here; converted in wave
// 23a, ui/wwmouseclass.h, GraphicMenu::Run calls it directly.)

#include "core/basicstructures.h"

#include <cstdint>

class SliderClass;

namespace Seam {

// DropListClass::operator= (0x4B5210; wave 25b, ui/droplistclass.cpp):
// SliderClass's assignment 0x4B56E0 (ui/sliderclass, the upper range's;
// not declared there): LinkClass's assignment (0x556600), then every
// field from +0x0C to +0x50 as it is. Answers `self` (not read).
// pending 0x4B56E0 SliderClass::operator=(SliderClass &)
void SliderClass_Assign(SliderClass & self, SliderClass & other);

// Game::Main_Game (0x48CCC0; wave 23b, game/maingame.cpp): its callees of
// the other ranges not converted yet.

// (0x55CFD0, the end of a round handled, was a seam here; converted in
// wave 24a as Game::Handle_End, game/mainloop.h.)

// (0x72DFB0, the dialog frame's art reloaded, had a forwarder here;
// converted in wave 23b by the upper range as OwnerDraw::ReloadFrame,
// ui/ownerdraw.h, which Main_Game calls directly.)

// (?) The "Game Controls" dialog's procedure 0x4E1FE0, converted in wave
// 23a (GameControlsDialog::Procedure): GameControlsDialog::Run hands this
// forwarder to BeginDialog, which calls the procedure. MERGE: Run can
// pass GameControlsDialog::Procedure itself, and this forwarder go.
std::intptr_t GameControls_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace Seam
