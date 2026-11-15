#pragma once

// (?) The game's debug print: its 414 callers pass a printf-style format
// and arguments ("Dropping off cargo", "Assigning Starting Locations",
// ...), and the release executable compiles it to a lone ret, so nothing
// is printed. The converted callers drop the call; it is here for the
// ones that keep it. Named by behavior.
namespace Debug {

void Log(char const * format, ...);

} // namespace Debug
