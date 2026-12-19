#pragma once

#include "platform/systemcall.h"
#include <cstdint>

class Wstring;

// The buddy list screen (wave 24w): WOL::Main's game kind 5 runs it; from
// it the player hosts a game for the buddies or joins a buddy (in a game
// channel, or in a quick lobby for the lobby screen).

namespace WOL {

struct TChannel;
template<class T>
struct List;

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
// the dialog 0x116 begun (Buddy_List_Proc, 0x79E520) and focused;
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

// (?) The buddy list dialog's procedure (0x79E520, a __stdcall DLGPROC
// outside the ledger, read from the disassembly; Buddy_List_Screen begins
// dialog 0x116 with it and a SimpleWonlineDialogControl as its value).
// WM_INITDIALOG keeps the control (the init data's +4) as DWL_USER;
// UI::StandardWndProc first, its answer when not 0. WM_DESTROY both timers
// (0 and 0x704) killed and the observer choice saved
// (NetShare::SaveObserverMode); WM_PAINT the owner-draw paint and pending
// fade-out, the window validated (1); WM_ERASEBKGND and WM_DRAWITEM 1.
// 0x497 sets the dialog up: the observer choices shown, the list's six
// columns (message 0x4A6 with BuddyColumns and the widths 0xB765F0 and
// 0xB73E3C), the refresh button's pictures (wouref.pcx, wodref.pcx),
// Buddies and BuddyFinds emptied, BuddyStates and BuddyChannels cleared,
// the buddy list asked for (RequestBuddyList), outside quick match kinds 1
// to 3 the buddy search stepped (Find_Next_Buddy), LadderQueries refilled
// from Buddies and sent (Send_Ladder_Queries), timer 0 set to a second.
// WM_TIMER 0: at most every 30 seconds (FindStepTime) the game channels
// asked for again (Request_Channel_List 0x29; refused, EventError set) and
// the buddies looked for again (BuddyFinds refilled, the next one asked
// for unless the last ask is less than 5 seconds old); timer 0x704 killed
// and the refresh button enabled again. WM_COMMAND, nothing once the
// control is done: the line box's EN_CHANGE enables 0x702 only for a
// line; 0x5C2 runs the page reply dialog (0x11E, Page_Reply_Proc) modally
// with the pump; 0x62B, 0x62D and 0x686 end the control with their id;
// the list (0x689): a selection keeps the buddy's name in
// InitialValues::g_b76e24, enables remove (0x703) for a name, join (0x62D)
// when Can_Join_Selected_Buddy and page (0x5C2) for a state outside 0 to
// 2 in BuddyStates, and shows his ladder; a double click clicks join when
// he can be joined, else page for such a state; 0x702 runs the add dialog
// (0x115, Add_Buddy_Proc) and refreshes the list; 0x703 removes the chosen
// buddy (Remove_Buddy, LB_DELETESTRING, the selection emptied) and
// refreshes the list; 0x704 disables itself, asks for the game channels
// and looks for the buddies again as the timer does, and sets timer 0x704
// to three seconds; 0x75F and 0x760 set Game::ObserverMode from 0x760's
// check (0x75F the opposite) and show the observer choices (with no
// dialog). Everything else 0. Named by behavior.
std::intptr_t OPENYR_CALLBACK Buddy_List_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The add-a-buddy dialog's procedure (0x79DFE0, a __stdcall DLGPROC
// outside the ledger, read from the disassembly; Buddy_List_Proc runs
// dialog 0x115 with it). WM_INITDIALOG keeps the control as DWL_USER;
// UI::StandardWndProc first. WM_PAINT, WM_ERASEBKGND and WM_DRAWITEM as
// the buddy list's (1). 0x497: the name box (0x540) limited to 9
// characters, sent 0x4D1 with 1 and emptied, add (0x702) disabled. 0x4DA
// posts BM_CLICK to add. WM_COMMAND: the name box (any notification but
// 0) enables add for a name Can_Add_Buddy takes; 0x686 ends the control
// with 0x686; 0x702 takes the name (the box emptied) and, when
// Can_Add_Buddy takes it twice (quirk kept), tells the server
// (RequestBuddyAdd with a zeroed user, the name strncpy'd, 9 at most);
// when it takes it a third time the name is appended to Buddies,
// BuddyFinds and LadderQueries and the buddy search's next ask made
// (Find_Next_Buddy's tail in line; see FIX AddBuddyFindNameBound), then
// the ladder queries sent (Send_Ladder_Queries); either way the box
// repainted and the control ended with 0x702. Everything else 0. Named
// by behavior.
std::intptr_t OPENYR_CALLBACK Add_Buddy_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// ---- Wave 25b: the buddy list's out-of-line pieces no caller reaches
// (wol/buddyfinds.cpp; the procedures above make the same steps in line).

// (?) The page reply dialog (0x11E, Page_Reply_Proc) opened, registered,
// sent 0x4A9 (0, 1), shown and run modally with the pump (0x79BE70; as
// Buddy_List_Proc's page button). Named by behavior.
void Run_Page_Reply_Dialog();

// (?) Whether the selected buddy (InitialValues::g_b76e24) can be paged
// (0x79BED0): a name whose BuddyStates value is below 0 or above 2.
// Named by behavior.
bool Can_Page_Selected_Buddy();

// (?) The buddy list's buttons enabled for the selected buddy (0x79BF50, a
// __fastcall, `dialog` in ECX): remove (0x703) for a name, join (0x62D)
// when Can_Join_Selected_Buddy, page (0x5C2) as Can_Page_Selected_Buddy
// (in line). Named by behavior.
void Enable_Buddy_Buttons(void * dialog);

// (?) The buddy search's next ask (0x79C3A0; Find_Next_Buddy's tail): none
// while the last one (BuddyFindName) is less than 5 seconds old, else
// that name released; then the first of BuddyFinds taken out into
// BuddyFindName and asked for (RequestFind with a zeroed user, the name
// strcpy'd; see FIX NextBuddyFindNameBound). Named by behavior.
void Ask_Next_Buddy_Find();

// (?) `name` appended to Buddies, BuddyFinds and LadderQueries when
// Can_Add_Buddy takes it, then the search's next ask made (0x79C650, a
// __fastcall on the name; Ask_Next_Buddy_Find's body in line). Named by
// behavior.
void Add_Buddy_Name(Wstring const & name);

// (?) A buddy added (0x79C8D0, a __fastcall on the name): when
// Can_Add_Buddy takes `name` the server is told (RequestBuddyAdd, the name
// strncpy'd, 9 at most); when it takes it again the name is appended as
// Add_Buddy_Name does; then the ladder queries sent (Send_Ladder_Queries),
// also when the second test fails. Named by behavior.
void Add_Buddy(Wstring const & name);

// (?) The buddy search started again (0x79D4E0): Buddies and BuddyFinds
// emptied, BuddyStates and BuddyChannels cleared, the buddy list asked for
// (RequestBuddyList); outside the quick match kinds 1 to 3 (the session's
// unknown_0C) FindStepTime set and the game channels asked for
// (Request_Channel_List 0x29; refused: EventError set), BuddyFinds
// refilled from Buddies and the next find asked (Ask_Next_Buddy_Find);
// last the buddies' ladders queued (Queue_Buddy_Ladders). Named by
// behavior.
void Restart_Buddy_Search();


// (?) The first channel of `list` named `name` (Game_stricmp on the
// channel's name, +0x34) copied into `*out`: true; false with `*out`
// zeroed (all 0x10C bytes) when none is (0x79F0A0, a __fastcall: `name` in
// ECX, `list` in EDX; a function of the gap run after Buddy_List_Proc's
// jump table, no caller). `*out` is zeroed first and holds each channel
// compared in turn. Named by behavior.
bool Find_Channel_Named(Wstring const & name, List<TChannel> const & list, TChannel * out);

} // namespace WOL
