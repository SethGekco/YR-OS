#pragma once

#include "core/basicstructures.h"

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

} // namespace MPLayer
