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

#include "core/basicstructures.h"

#include <cstdint>


namespace Seam {

// (?) The middle range's 0x622610, a free function: one hold on the mouse
// released (the count at 0xAC48EC goes down, never below 0); when none is
// left and there is a mouse the game has not captured (WWMouseClass::
// Instance, slot 7), the mouse is captured (slot 6). Answers the count.
// Caller: GraphicMenu::Run.
int Mouse_Release_Hold();

// (?) The lower range's own 0x4E1FE0, the "Game Controls" dialog's
// procedure (a __stdcall DLGPROC of about 0x600 bytes, not converted yet):
// GameControlsDialog::Run hands it to BeginDialog. When it is converted
// Run takes its address and this forwarder goes.
std::intptr_t GameControls_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace Seam
