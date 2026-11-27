#pragma once

// A page shown in the system's web browser from the online lobby's
// embedded browser (wave 23b, middle range).

// (?) `url` opened in the program the system has for .html files (0x551630,
// a __fastcall with `url` in ECX; WebBrowser::Show_Topic calls it): false
// for a null or empty url. A temporary file is made in the Windows
// directory (GetTempFileNameA, prefix "WWS"; it stays behind), its name's
// extension replaced by ".html" and that file written with
// "<title>ViewHTML</title>" (no terminator); the program that opens it is
// asked for (FindExecutableA) and the .html file deleted. Without one
// (an answer of 32 or less) false. Otherwise the program started with the
// command line "[open] <url>" (CreateProcessA, no flags, the start-up
// information zeroed with its size 0x44): true when it started. The
// process handles are never closed. Deliberate changes: the command line
// is bounded (the executable's sprintf is not); a temporary name without
// a '.' gets ".html" appended (the executable copies through the null
// strrchr answer). Named by behavior.
bool View_Html_External(char const * url);
