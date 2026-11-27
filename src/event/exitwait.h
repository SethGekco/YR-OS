#pragma once

// The network game's leaving (wave 23b, upper range): the wait at the end
// of a LAN, Internet or modem game until every other player has sent its
// last frames. Kept apart from event/netqueue.cpp (another range's file);
// it uses that file's NetQueue helpers.

namespace NetQueue {

// (?) The end of a network game (0x648350; Do_Win and Do_Lose call it).
// The manager and its buffer by game mode (3 and 4 the LAN manager with
// the session's packet buffer, else the null modem with its own, its
// packet length less 14); OutList's commands sent (MySent counts them).
// Then, round and round: the resend countdown (15 ticks of the system
// clock) sends a FrameSync when it is up; the manager served; the wait's
// countdown (600 ticks) gives up when it is up. Up to 64 packets read: a
// modem game's looked at (Process_Serial) and not taken in, 0 reading on,
// 4 serving the manager and starting both countdowns again, anything else
// ending the wait at once; any other game's taken in
// (Process_Receive_Packet, the round trip from the wait's start), 3 (DoList
// full) ending the wait. The game's callback, then (no special dialog)
// the map's input, the battlefield and the map drawn. The least frame
// heard of the connections (from the frame now plus 1000, the count asked
// again each time round): when the frame is no later than it plus
// FrameSendRate, four FrameSyncs go out and the wait ends. Named by
// behavior (its first log line is "Waiting to exit game").
void Wait_To_Exit_Game();

} // namespace NetQueue
