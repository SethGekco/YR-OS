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

// (?) The local scenario file named `fileName` (a __fastcall: `fileName`
// in ECX, also where the found name goes; `size` in EDX), looked for among
// the session's maps (MultiMission, the name compared without case; never
// RandMap.Sed): one of `size` bytes whose [Digest] 1 is `digest` (any
// digest when it is null or empty) is copied into `fileName`: true. A map
// whose file is missing asks for its CD first when `checkCD` (the CD that
// allows the players, else the map's first; Suspended raised meanwhile):
// false when it cannot be had. `unused` (the session's +0x8D0 at the one
// call here) is not read. False when none matches.
bool Find_Scenario_File(char * fileName, int size, char const * digest, bool unused, bool checkCD);

// (?) The file `name` of `size` bytes received from the host into a new
// file of that name (any old one deleted first): chunks of 0xC0 bytes, on
// the serial line command 0x70 (gameMode 1 and 2), else 0x12 from the host
// (From the session's route address; on the internet the first flagged
// user's name, without case). Each new chunk restarts the countdown (the
// serial line 1,800 ticks, the channel half of its 10,800 in mode 4, else
// of 3,600); with `showProgress` the progress screen as Send_Remote_File's.
// On the internet the global channel's timing is 0x78, -1, 0x4B0
// meanwhile. The file is written whether or not every chunk came, and
// deleted when not: true once every chunk came. A __fastcall (`name` in
// ECX, `size` in EDX).
bool Receive_Remote_File(char const * name, unsigned size, int gameMode, bool showProgress);

// (?) The scenario file fetched from the host ("Getting file from host"):
// the request (0x6E on the serial line; 0x10 with the first node's name
// on the channel, to the route address in GameMode 3, else to the host by
// name) and its sends waited for; the announcement (0x6F, or 0x11 from the
// host) waited for and its name copied into `fileName`; the
// acknowledgement (0x71, or 0x15 with the first node's name, to the host
// by name on the internet, else the route address) and its sends waited
// for; each step 3,600 ticks, false with its log line when one runs out.
// Then Receive_Remote_File of the announced size: its answer. A
// __fastcall (`fileName` in ECX, `gameMode` in EDX).
bool Get_Scenario_From_Host(char * fileName, int gameMode, bool showProgress);

// (?) The ticks a map transfer waits (0x693B50, a __fastcall: the mode in
// ECX): 10,800 for game mode 4 (the internet), 3,600 for every other. No
// caller in the executable: Get_Scenario_From_Host and
// Receive_Remote_File have it in line. Named by behavior.
int Transfer_Timeout(int gameMode);
