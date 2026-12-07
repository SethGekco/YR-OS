#pragma once

// (?) The game's debug print: its 414 callers pass a printf-style format
// and arguments ("Dropping off cargo", "Assigning Starting Locations",
// ...), and the release executable compiles it to a lone ret, so nothing
// is printed. The converted callers drop the call; it is here for the
// ones that keep it. Named by behavior.
namespace Debug {

void Log(char const * format, ...);

// Modelling: not in the executable, a development hook, null unless a
// tool installs one (app/main.cpp does when OPENYR_LOG names a file).
// Null, Log prints nothing, as the executable; installed, it gets each
// message formatted (vsnprintf, cut at 1023 characters). No mod sees it:
// the game never installs one, and an installed one only writes the log.
extern void (*LogSink)(char const * text);

// (?) `text` (in ECX: a fastcall, or a thiscall's object) handed to Log
// as its format (`push ecx`, the call, `pop ecx`). Nothing calls it
// (0x4129B0, before AircraftTrackerClass::AppendList). Named by behavior.
void LogText(char const * text);

} // namespace Debug
