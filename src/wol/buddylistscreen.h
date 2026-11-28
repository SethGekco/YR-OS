#pragma once

// The buddy list screen (wave 24w): WOL::Main's game kind 5 runs it; from
// it the player hosts a game for the buddies or joins a buddy (in a game
// channel, or in a quick lobby for the lobby screen).

namespace WOL {

// (?) The buddy list screen (0x79F140; 0 back to the menus, 1 a game
// starts, 2 a skirmish). ChatMuted and GamePhase cleared, the network set
// up (NetShare::Init_Network). An earlier channel list request waited for
// (Get_Channel_List): failed, the session's unknown_10 0 and 0. The events
// reset (Reset_Events) and the channel list of type 0 asked: refused,
// EventAbort set; then waited for: either failing, unknown_10 0 and 0.
// The game channel left while a join is pending (as the lobby code:
// logged, the chat object told, WOL:LeavingChannel shown with the wait,
// up to 150 waits of 100 ms with the pump, bit 0x40 dropped, the top
// dialog's field 0x540 focused), BuddyChannels cleared (inline, as
// Clear_Table). Then the dialog, again after each other way: the buddy
// list art loaded, a SimpleWonlineDialogControl made, the events reset,
// the dialog 0x116 begun (the procedure 0x79E520, a seam) and focused;
// until the control is done the events waited for (100 ms at a time, the
// pump between while the control is not done): EventAbort or EventError
// (5) close the waiting dialog (AwaitedAnswers 0) and focus the top
// dialog's field, end the dialog, unknown_10 0, TXT_YOURE_DISCON (line
// 0x6C7B, or 0x6C84 for EventError) in NetShare's box, the art unloaded
// and 0; else the dialog frame refreshed. The dialog ended and the art
// unloaded, its answer: 0x5C0 and 0x686 0 (with unknown_10 4 the low byte
// of unknown_84A210 cleared). 0x62B the host: the events reset, the game
// created (Create_Game; failed: logged), then JoinLobbyNow 0 and the
// events waited for (20 ms, the pump between while JoinLobbyNow stays
// 0): EventAbort and EventExit logged and JoinLobbyNow 1; 15 (a
// skirmish) "Skirmish from Buddy List" logged, GameStartSent cleared,
// ErrorText emptied, ChatMuted cleared, 2; EventStartGame logged,
// GameStartSent cleared, the chat object told to leave the channel
// (slot +0x24), ErrorText emptied, ChatMuted set, JoinLobbyNow 0, 1;
// JoinLobbyNow set ends the wait ("Stop Buddy Host", JoinLobbyNow 0).
// After the wait (or the failed creation) the waiting dialog closed as
// above, the events reset, ErrorText shown in the box when not empty,
// every dialog closed (CloseDialog of the top until it answers false),
// ChatMuted cleared and the dialog again. 0x62D a buddy joined: nothing
// (the dialog again) without a selected buddy (g_b76e24), without its
// BuddyChannels record or its BuddyStates entry. State 4 (a chat
// channel): unknown_10 4, the quick lobby named as the buddy's channel
// looked for in LobbyChannels: found, LobbyNumber the number after
// "Lob_41_" in the name (atoi) and the low byte of unknown_84A210
// cleared; 0 either way. State 5 (a game channel): the game of the
// buddy's channel name looked for in Channels; not there, the channel
// list of type 0x29 asked as above (any failure "Get Channel List
// failed" logged and EventError set) and looked in again; not found
// "Find Channel by name failed" logged and the dialog again. Found, the
// game joined (Join_Game, as an observer when ObserverMode is set):
// failed, logged, the dialog again; then JoinLobbyNow 0 and up to 501
// answers waited for (20 ms, the pump between while JoinLobbyNow stays
// 0): EventAbort, EventExit, EventError and EventChannelJoinFail logged
// and JoinLobbyNow 1; EventStartGame logged, GameStartSent cleared, the
// chat object told (slot +0x24), ErrorText emptied, ChatMuted set,
// JoinLobbyNow 0, 1. The count spent ("Timeout ...") or JoinLobbyNow set:
// JoinLobbyNow 0, "Exit from BuddyList Guest" logged, the dialog again.
// Other states and answers: the dialog again. Named by behavior.
int Buddy_List_Screen();

} // namespace WOL
