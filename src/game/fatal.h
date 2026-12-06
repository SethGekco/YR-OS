#pragma once

// (?) A fatal error's end (no caller in the executable reaches it; it lies
// beside the tile vectors' code): Game::ShutDown, the message formatted
// into FatalText (vsprintf), then `format` itself printed on debug page 4
// (DebugPage::Printf, with no arguments of its own: quirk kept, the
// executable's Printf takes the return address, `format` and then the
// arguments from the stack, so only a format without conversions prints
// as written; FIX FatalPrintsText prints the formatted text instead), and
// Game::Exit(1). Named by behavior.
[[noreturn]] void Fatal(char const * format, ...);

// The text Fatal formats (0x87BF90; 0x540 bytes up to the next global the
// executable names, 0x87C4D0). Modelling: the executable's vsprintf
// writes a longer text on past it into the globals behind (not laid out
// as the executable's here); this one stops at its end.
extern char FatalText[0x540];
