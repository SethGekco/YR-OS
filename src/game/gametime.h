#pragma once

// When the current game started and how long it ran, from the system
// timer. Names from YRpp's Game namespace; the variables are globals at
// 0xB0BD28 (start), 0xB0BD2C (an uninitialized word stored beside it),
// 0xB0BD48 (duration) and 0xB0BDB4 (running flag). Converted from gamemd
// 0x6C87F0 / 0x6C8820.
namespace Game {

// Records the start: the timer's reading, and the running flag set.
void RegisterGameStartTime();

// Records the end: the duration since the start, and the flag cleared.
void RegisterGameEndTime();

// YRpp's name: the game's statistics sent to the online service (6,259
// bytes, not converted; wave 18a seam). A __fastcall: `flag` in CL (YRpp
// declares no argument; the body keeps CL), false from every converted
// caller.
void SendStatisticsPacket(bool flag);

// (?) Set once the game's statistics have been sent (SendStatisticsPacket
// sets it); Execute_DoList sends them only while it is clear. Named by
// behavior.
extern bool StatisticsSent; // 0xA8F900

// (?) The three words, named by behavior.
extern unsigned GameStartTime;        // 0xB0BD28
extern unsigned GameStartTimeHigh;    // 0xB0BD2C what the original stores here is an uninitialized stack word
extern unsigned GameDuration;         // 0xB0BD48
extern bool GameRunning;              // 0xB0BDB4

} // namespace Game
