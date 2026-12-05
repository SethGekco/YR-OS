#pragma once

#include "core/basicstructures.h"

// (?) Adds `text` to the message list as an unnamed line (id 0) in the
// current player's colour scheme (3 without a current player), style
// 0x4046, silently. A `timeout` of -1 becomes 0xF0 ticks. A __fastcall
// with the text in ECX and the timeout in EDX; its twelve callers lie at
// 0x637270-0x63AD50. Named by behavior.
void PrintMessage(WideChar const * text, int timeout);

// (?) PrintMessage's two constants, each a function of its own beside it:
// the style 0x4046 (0x730AD0) and the default timeout 0xF0 ticks
// (0x730AE0). Nothing calls them. Named by behavior.
int PrintMessageStyle();
int PrintMessageTimeout();
