#pragma once

// The quick match server's messages (wave 21w, WOL pass): the match bot
// talks to the player in its channel (public messages) and privately
// while the session is in a quick match mode (the session's unknown_0C 1,
// 2 or 3).
namespace WOL {

// (?) The text after the server's "Start " (strncpy of at most 0xFF
// characters; the byte after them never written): the logged start
// command the waiting code reads when EventMatchStart comes. Named by
// behavior.
extern char MatchStartText[0x100]; // 0xB73714

// (?) A message of the quick match server (a __fastcall: `message` in ECX,
// `fromPrivate` in DL; the chat sink's OnPrivateMessage passes true,
// OnPublicMessage false). Its commands, compared without case on their
// first characters: private "Fail", "PingFail", "RankFail" and
// "WDTSideFail" print their WOL:MatchFail texts (colour 0x40FFFF) and set
// EventMatchFail; "Exit" prints WOL:MatchFailExit, leaves the channel,
// shows that text in NetShare's message box and sets EventAbort;
// "Working" moves a match in state 4 to state 5 (result 0, 180 seconds,
// the time now) and prints GUI:MatchingProgress2 (colour -1); "Info "
// prints the rest (widened; used as the format) and "Pool " the rest
// through WOL:MatchingPlayerPool (colour 0xFF8080); private "Start "
// keeps the rest in MatchStartText, logs it and sets EventMatchStart;
// "ack" and "nack" (whole) are ignored, "need " logged; anything else
// private prints WOL:MatchUnknownServerCommand. Named by behavior.
void Match_Server_Message(char const * message, bool fromPrivate);

} // namespace WOL
