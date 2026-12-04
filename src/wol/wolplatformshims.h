#pragma once

// Platform shims, not conversions: stand in for the Win32 calls the online
// code (wave 25b) imports that no platform shim covers yet. There is no
// Windows here: each answers through the handler a test installs, and
// without one as said at each. MERGE: kept with the online code until the
// platform shims take them.

namespace Platform {

// GetComputerNameA (kernel32, 0x7E1194): the machine's name and its
// terminator into `buffer`, whose size in bytes `*size` gives; `*size`
// becomes the name's length. When the buffer is too small, 0 with `*size`
// the size needed (the terminator included) and nothing written. Without
// a handler, the host's name (gethostname) upper-cased and cut to 15
// characters (MAX_COMPUTERNAME_LENGTH), as Windows answers its NetBIOS
// name; an empty name when the host has none.
int Get_Computer_Name(char * buffer, unsigned * size);
extern int (*ComputerNameHandler)(char * buffer, unsigned * size);

} // namespace Platform
