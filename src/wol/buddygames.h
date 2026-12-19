#pragma once

// Joining and hosting internet games from the lobby and the buddy list
// (wave 23w, WOL pass, fork C2): the game joined (with the resolution
// limit and the password asked), the game channel made, the match
// opponent shown, the buddy list's host and guest flows.

#include "platform/systemcall.h"
#include "core/basicstructures.h"

#include <cstdint>

namespace WOL {

struct TChannel;

// (?) The game `channel` joined (a __fastcall: `channel` in ECX,
// `observer` in EDX): nothing (false) unless it may be joined
// (Can_Join_Game with the failure reported, `observer` as given). A game
// that limits the screen (the channel's flags word +0x20: bit 0x400 to
// 800 wide, else bit 0x200 to 640, else 1,024) while the screen is wider
// asks first (WOL:ResolutionLimited800 for the 800 limit, else
// WOL:ResolutionLimited640, in NetShare's yes/no box, kind 4, the online
// pump as its service): yes (6) sets the screen to 800 x 600 for the 800
// limit, else to 640 x 480 (quirk kept: a 1,024 limit sets 640 x 480),
// and saves the settings; false when the screen is still too wide. A
// password game (the channel's +0x1C bit 0x100) draws the dialog frame
// and runs the password dialog (0xE1, Password_Dialog_Proc, a
// WonlineStringDialogControl): cancelled (2) answers false, else its
// text with every space turned into '_' is the key. Then the channel
// joined with the key and TXT_JOINLOB (Join_Channel): true when that
// answers 0. Named by behavior.
bool Join_Game(TChannel * channel, bool observer);

// The password dialog's procedure (0x78E030, not in the ledger, from the
// disassembly; no marker): WM_INITDIALOG keeps the control (the init
// data's +4) as the dialog's DWL_USER before UI::StandardWndProc, whose
// answer is taken when not 0. WM_DRAWITEM OwnerDraw::DrawItem, 1;
// WM_PAINT the owner-draw paint, the pending fade-out and the window
// validated; WM_COMMAND (the notification word not read) from IDOK the
// edit field's (0x72C) text kept in the control's Text and the dialog
// ended with 1, from IDCANCEL ended with 2, from the field (with a
// control handle) the OK button enabled while its text holds none of
// " ,;"; message 0x497 the field told 0x4D1 (1, 0) and 0x4B4 (0, "") and
// limited to 8 characters (EM_LIMITTEXT) and given the focus; message
// 0x4DA a click posted to the OK button (BM_CLICK). 0 otherwise.
std::intptr_t OPENYR_CALLBACK Password_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The match opponent shown in the chat output (colour 0xC0FFFF):
// WOL:MatchFoundWith with the opponent's name (the narrow string
// 0xB76AC4); then, the name looked for in Users without regard to case,
// WOL:MatchOpponentPing with his average ping (NetUtil's GetAvgPing of his
// address, -1 when it has none) or WOL:MatchOpponentPingUnknown (under the
// lines 0x7073 when he is not listed, 0x707A for an address of 0 and
// 0x7082 for no ping; one label, three lines). Quirk kept: the name
// lower-cased is looked up in Ladders and the record found is not used.
// Named by behavior.
void Show_Match_Opponent();

} // namespace WOL

namespace WOL {

// (?) The most users of the game channel made (0xB77DC4): 2 for a match
// (Create_Game), else what the creation dialog (0xC3) leaves, 6 when that
// is under 2. Named by behavior.
extern int GameMaxPlayers; // 0xB77DC4

// (?) The game channel made and the host's setup started (no arguments):
// the session's resolution limit (WOLLimitResolution) cleared for a
// screen 1,024 or more wide; a CreateGameDialogControl with the limit and
// the observer choice (ObserverMode 1) in its option bytes; GameStartSent
// cleared. A match (the session's unknown_0C 3, 1 or 2) makes a channel
// for 2 (GameMaxPlayers); anything else draws the dialog frame and runs
// the creation dialog (0xC3, WOL::Create_Game_Proc): cancelled (2) is
// false, else its text with every space turned into '_' is the key.
// The channel left (Chat slot +0x24); a channel (type 0x29, from 1 user
// to GameMaxPlayers, 6 when that is under 2) named "<nick>'s_game" with
// the key and the extra info (Build_ExInfo, cut to 40 characters). The
// tournament word and the flags: an Internet tour match (GameMode 4,
// unknown_0C 3) 1 and 0x1000, another match 1 (3, 1) or 0 (2) and 0x800,
// else the dialog's tournament byte (+0x10), 0x100 for its byte +0x11,
// and for its resolution byte (+0x12, kept as the session's limit) 0x400
// on an 800-wide screen, else 0x200; the lobby's number (LobbyNumber)
// added. While a join is awaited (ChannelJoinPending) the channel left
// again ("Leave_Channel ..." logged) with WOL:LeavingChannel shown (bits
// 0xC0, not waiting) and up to 150 pumps of 100 ms; bit 0x40 answered.
// Then the first game mode set up (MPGameModeClass::FirstMode, its
// MPModeIndex the session's, its slot +0x20), scenario 0 chosen, the
// lobby's nodes deleted, the option texts and rows cleared; a node for
// the player (the wide nick, the side and colour of the profile: the
// file's when bit 1 of the Westwood Online options is clear, else
// HeldProfile; random start and team, +0x77 1), the session's words
// +0x164 -1 and +0x168 -2, ObserverRow 7, ObserverMode the dialog's byte
// +0x13 and the observer choices shown; an observer's node gets country
// -3 and ObserverRow 0. The node added to the lobby, its row the own
// one, the wide nick the network text; the chat object asked to create
// the channel (slot +0x1C). 0x800401F8 shows TXT_BAD_CHANKEY, another
// failure TXT_CANTCREATE_CHAN (NetShare's box, kind 0, the online pump):
// false. Success shows GUI:CreatingChannel (bit 4, then waiting for it);
// the player found in Users (false when not) gives the node's address
// (an IPXAddressClass of his address's bytes); outside a match the
// lobby's top dialog closed over (when one is up), the cooperative setup
// art loaded, the host's setup dialog (0xC2, WOL::Host_Setup_Proc)
// opened and shown, the game mode told (slots +0x9C, +0x20, +0x18 and
// UnfixAlliances): true. In each failure, after a message, bit 0x80 is
// answered (the waiting dialog closed when nothing else is awaited) and
// the focus goes to the top dialog's input (0x540). Named by behavior.
bool Create_Game();

// Not game functions: the fields Create_Game writes that the headers do
// not declare yet. MERGE (NEEDS SessionClass +0x164 unknown_164, +0x168
// unknown_168, +0x308 WOLLimitResolution (YRpp names) in
// session/sessionclass.h): read through `requires` guards; until the
// header declares them they live in stand-ins, which the tests read and
// set through these.
bool & Session_Limit_Resolution();
int & Session_Word_164();
int & Session_Word_168();

} // namespace WOL

namespace WOL {

// (?) The match game started from the match server's start command
// (MatchStartText): GamePhase 0, the network started (NetShare::
// Init_Network), the text (its first 0x100 bytes) cut at ':' and then
// at ','; the first and the tenth field are the two players. Either
// missing (WOL:MatchBadParameters, line 0x70AF) or neither the nick (the
// same label, line 0x70B9): MatchState 3 for 20 seconds, false. The first
// player hosts: the opponent (the second) shown (Show_Match_Opponent),
// WOL:MatchCreatingGame, GameStartSent cleared, MatchState 6 for 30
// seconds; the game made (Create_Game): WOL:MatchWaitingForJoin with the
// opponent, true; else WOL:MatchErrorCreatingGame, MatchState 2 for 30
// seconds, false. The second player joins: the opponent (the first)
// shown, WOL:MatchAttemptingToFindGame, MatchState 7 for 30 seconds; up
// to 30 times the game channels listed (pending lists fetched first, the
// events reset, type 0x29 asked of the chat object, slot +0x18, and kept
// in ChannelListRequests; a failed ask sets the abort event) and the
// channel "<host>'s_game" looked for without regard to case, with the
// online pump and 100 ms between tries. Found: joined (Join_Game, not
// observing): WOL:MatchJoinedGame, MatchState 9 for 90 seconds, true;
// not joined: WOL:MatchErrorJoiningGame, false (the state unchanged).
// Any list that fails: WOL:MatchGameChannelNotFound (line 0x70D9),
// MatchState 3 for 20 seconds; no channel after 30 tries: the same label
// (line 0x70F3), MatchState 2 for 30 seconds; false. Each state change
// clears MatchResult and stamps MatchStateTime. Errors in colour
// 0x20C0FF, the rest in the chat colour. Named by behavior.
bool Start_Match_Game();

} // namespace WOL
