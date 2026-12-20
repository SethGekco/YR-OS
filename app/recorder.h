#pragma once

// Not a conversion: the freeze recorder, a development tool of the game
// executable (Windows only; app/main.cpp starts it when OPENYR_RECORD
// names a folder, tools/play.sh sets it). Nothing the game computes
// depends on it; it only watches and writes files.
//
// It keeps in memory what the game asked of DirectDraw (every surface's
// Blt, Lock, Unlock, IsLost, Restore, made and released, through
// Platform::SurfaceTrace), the game window's messages, every C++ throw
// and first-chance exception, with who called (the code addresses on
// the caller's stack), and samples where the game's thread is 20 times
// a second (OPENYR_RECORD_RATE= sets another rate, up to 1,000, on a
// thread of its own; a dump's samples.txt then makes a profile, by place
// and by function on the stack). Each second it writes a line to
// <folder>/<session>/summary.log (frame, focus, window, presents, draws and locks per surface, what is
// held locked and by which thread, messages, exceptions, memory). When
// the picture stops while the game goes on (no present for 3 seconds
// while the frames advance, presents failing, a surface held locked for
// 2 seconds, a surface released while locked, the battlefield surface
// left undrawn, the game thinking it lost the focus while its window has
// it, or its thread silent), when an exception nothing handles is about
// to end the game, or when Ctrl+Shift+F12 is pressed, it writes
// a dump folder beside the summary: report.txt, events.txt (the memory
// decoded, with function names from the executable's own symbols),
// threads.txt (every thread's place and stack), samples.txt and two
// pictures of every surface two seconds apart, and the desktop's.
namespace Recorder {

// Starts the recorder on the game's thread, writing under `folder`
// (relative to the current folder; created as needed). Nothing for a
// null or empty folder or "0".
void Start(char const * folder);

} // namespace Recorder
