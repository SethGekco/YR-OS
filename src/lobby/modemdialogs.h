#pragma once

#include "platform/systemcall.h"
#include "core/basicstructures.h"

#include <cstdint>

// The multiplayer layer's small dialogs (the executable's MPLayer.CPP, by
// the path its string lookups name; wave 22a, lobby pass). Named by
// behavior.
namespace MPLayer {

// (?) `message` asked with an OK / Cancel box (0x5C60D0, a __fastcall:
// `message` in ECX): WWMessageBox::Process with the caption L" "
// (0x82083C), TXT_OK and TXT_CANCEL (loaded in that order reversed:
// TXT_CANCEL first) as its two buttons; whether OK (answer 0) was
// pressed. Game::ShowSpecialDialog (0x48C8B0) calls it.
bool OK_Cancel_Box(WideChar const * message);

// (?) A dialog procedure (0x5C6080, next to OK_Cancel_Box; no caller
// reaches it): UI::StandardWndProc first, its answer when it is not 0;
// else on WM_COMMAND (0x111) the low word of `wParam` (the control's id)
// into the int window long 8 points at (unchecked). 0 otherwise.
std::intptr_t OPENYR_CALLBACK Command_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace MPLayer
