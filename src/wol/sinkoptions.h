#pragma once

// The chat sink's user list and private game options (CChatEventSink
// OnUserList, slot 15, and OnPrivateGameOptions, slot 21, declared in
// wol/eventsinks.h; wave 23w, WOL pass): the globals only they use.

namespace WOL {

// (?) The users whose ladder records and high scores OnUserList asks for
// in one request (0xB78620, 512 bytes): each lower-cased name followed by
// ':'. Emptied when the slot starts and after each request of 21 names; a
// last partial batch is asked for at the end and left in place. Only that
// slot reads or writes it. Named by behavior.
extern char LadderBatch[0x200]; // 0xB78620

// (?) Whether the host has a map preview to send (0x8316D4, a byte, 1 in
// the image): the random map generator's dialog code (0x5E8590, not
// converted) sets it again when it makes RandMap.Sed and its preview;
// nothing clears it. OnPrivateGameOptions sends a guest's asked-for preview
// only while it is set. MERGE: declared here until 0x5E8590 is converted.
// Named by behavior.
extern bool PreviewReady; // 0x8316D4

} // namespace WOL
