#pragma once

// The window placement helpers of the dialog support code (wave 26,
// w26b12): the code that saves and restores a dialog's place and its
// list and tree views' state in an INI (0x7768F0 to 0x776CD0, not
// converted yet) names its keys with this. No caller in the executable
// reaches it. Named by behavior.
namespace WindowPlacement {

// (?) The key buffer (0xB73060, 32 bytes before the next global; here
// room for wsprintfA's 1,024 characters, see Key_Name).
extern char KeyBuffer[0x401];

// (?) `prefix` and `number` as "%s%d", or `number` alone ("%d") for a
// null prefix (0x776D40, `prefix` ECX, `number` EDX), written to
// KeyBuffer (wsprintfA), which is the answer. A text past 31 characters
// overruns the executable's 32 bytes (FIX WindowKeyNameBound stops there).
char * Key_Name(char const * prefix, int number);

} // namespace WindowPlacement
