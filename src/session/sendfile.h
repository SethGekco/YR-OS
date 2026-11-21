#pragma once

// The file sender of a network game (the executable's SendFile.CPP), wave
// 21b (upper range). Its name is the one its caller's log gives ("Calling
// Send_Remote_File to send the preview").

// (?) File `name` sent to the other players of a game of `gameMode` (the
// session's: 1 and 2 over the serial line, otherwise the global channel;
// a __fastcall, the name in ECX, the mode in EDX). Nothing for a file that
// does not exist. Each countdown runs on the system clock (16 ms ticks):
// - The file's announcement: on the channel command 0x11 (0x1C7 bytes:
//   the first node's name at +0x04, the size at +0xAF, the file's name at
//   +0xB3) to every other node (`toEveryone`) or to the nodes the session
//   lists (+0x8D8, +0x8E0), each tried until it goes or 3,600 ticks run
//   out, then the channel's sends waited for; on the serial line command
//   0x6F (0xFA bytes: the size at +0x9E, the name at +0xA3) and its sends
//   waited for. Time-out: false ("File info send timed out").
// - The answers waited for (3,600 ticks): on the channel until every
//   player sent 0x15, on the serial line the first 0x71.
// - The chunks of 0xC0 bytes (with `showProgress` the progress screen,
//   PROGBARM.SHP and GUI:MapTransfer): command 0x12 (0xDC bytes: the
//   sender's name at +0x04, the chunk's index and length at +0x18 and
//   +0x1A, its bytes at +0x1C) to the same players, each sent until it
//   goes, while fewer than 10 sends wait; 0x70 on the serial line while
//   fewer than 2 wait. On the internet (mode 4: 10,800 ticks, otherwise
//   3,600) the global channel's timing is 0xF0, -1, 0x4B0 meanwhile.
// True once every chunk went and no send waits.
bool Send_Remote_File(char const * name, int gameMode, bool toEveryone, bool showProgress);
