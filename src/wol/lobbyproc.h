#pragma once

// The chat lobby dialog's procedure and the functions only it reaches
// (wave 25a, WOL pass, fork A), all outside the ledger and read from the
// disassembly (no markers): the lobby procedure itself (0x78AC10, declared
// in wol/lobbyscreen.h), the online options dialog's procedure, the
// options written to RA2MD.INI and the two list tooltips with the user
// text they share.

#include "platform/systemcall.h"
#include "core/basicstructures.h"
#include "runtime/wstring.h"

#include <cstdint>

namespace WOL {

struct TUser;

// (?) The online options dialog's procedure (0x78EBC0, a __stdcall
// DLGPROC outside the ledger; the lobby's button 0x61F runs dialog 0x2BC
// with it). UI::StandardWndProc first, its answer when not 0. WM_DESTROY
// sets Game::IsActive (quirk kept); WM_PAINT the owner-draw paint and
// pending fade-out, the window validated; WM_DRAWITEM 1. WM_COMMAND: OK
// (1) the nine boxes read into the Options* copies (each cleared first,
// but OptionsShowAll, quirk kept: a box that is not there keeps it), the
// block OptionsBlock freed and the dialog closed with 1; Cancel (2) the
// block freed, the dialog closed with 2; the lobby music box 0x5F8
// clicked (notification 0 or 1) starts the lobby music (a stopped theme,
// or INTRO playing: stopped and queued -2) or, unchecked, queues -3;
// 0x63A the sound controls (Game::IsActive cleared, the sound options art
// loaded around SoundControlsDialog::Run, the dialog shown again). 0x497
// checks the boxes of the options set; 0x4ED hides the dialog. Everything
// else 0. Named by behavior.
std::intptr_t OPENYR_CALLBACK Online_Options_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The online options written (0x77DFD0, in the ledger since wave 26): AllowPage,
// AllowFind, LangFilter, LobMusic, ShowAll, DisplayAsian, DisplayLatin
// (integers) and DisplayBuddies, DisplayClan (booleans) under [WOnline] of
// CCINIClass::INI_RA2MD, the file written through a RawFileClass of
// RA2MD.INI, then the observer mode saved (NetShare::SaveObserverMode).
// The twin of Read_Options (0x77DED0). Named by behavior.
void Save_Options();

// (?) The options dialog's answers, kept until the lobby takes them on OK
// (each a BM_GETCHECK answer): 0xB76474 AllowPage, 0xB766B8 AllowFind,
// 0xB76958 LangFilter, 0xB76910 LobbyMusic, 0xB77798 ShowAll, 0xB768F8
// DisplayAsian, 0xB76AC0 DisplayLatin, 0xB73680 DisplayBuddies, 0xB77790
// DisplayClan. Named by behavior.
extern int OptionsAllowPage;      // 0xB76474
extern int OptionsAllowFind;      // 0xB766B8
extern int OptionsLangFilter;     // 0xB76958
extern int OptionsLobbyMusic;     // 0xB76910
extern int OptionsShowAll;        // 0xB77798
extern int OptionsDisplayAsian;   // 0xB768F8
extern int OptionsDisplayLatin;   // 0xB76AC0
extern int OptionsDisplayBuddies; // 0xB73680
extern int OptionsDisplayClan;    // 0xB77790

// (?) A block the options dialog frees as it closes (0xB77E98, operator
// delete 0x7C8B3D, then null): nothing in the executable allocates it, so
// it is always null. Named by behavior.
extern void * OptionsBlock; // 0xB77E98

// (?) The game list's selection the join button (0x62D) last looked at
// (0x84A23C, -1 in the image) and the one the game list (0x6EE) last took
// (0x84A240, -1 in the image). Named by behavior.
extern int JoinButtonGameIndex; // 0x84A23C
extern int GameListIndex;       // 0x84A240

// (?) The name of the game the game list last selected (0xB77E78, the 24
// bytes up to 0xB77E90; strcpy of the channel's name): a new name is a
// first click for Can_Join_Game. Named by behavior.
extern char SelectedGameName[24]; // 0xB77E78

// (?) The tooltip of a user (0x780A90, a __fastcall: the result in ECX,
// `user` in EDX; outside the ledger): his name, " : ", then his rank
// ("TXT_RANK" " " and the rung of his ActiveLadders record, the name
// lower-cased as the key) or TXT_UNRANKED; then ": " and his clan's name
// (squadname, else squadabbrev) when he has one; then, when the lower-case
// name is in Locales and the chat object is up with locales known, " : "
// and the name of his locale (Locale_Name) unless it is 0. Named by
// behavior.
WideWstring User_Tooltip_Text(TUser const * user);

// (?) The tooltip of the lobby's user list (control 0x53E) for `item`
// (0x781090, a __fastcall: the result in ECX, `list` in EDX, `item` on
// the stack; outside the ledger): -1 (the list itself) or an item whose
// data is not an index of Users gives STT:LobbyListUsers; else the user
// text of that user. Named by behavior.
WideWstring User_List_Tooltip(void * list, int item);

// (?) The tooltip of the lobby's game list (control 0x6EE) for `item`
// (0x780E30, a __fastcall like the user list's; outside the ledger): -1
// or an item whose data is not an index of Channels gives
// STT:LobbyListGames; else the user text of the host (the channel's name
// up to its first apostrophe, as a user record's 10-byte name), ", ", the
// latency (MSG:PingInfo with the channel's latency, or TXT_UNKNOWN_PING
// for -1) and, when the channel's exInfo names a map that has a
// description (Read_Comma_Fields, Map_Description), ", " and the
// description. Named by behavior.
WideWstring Game_List_Tooltip(void * list, int item);

} // namespace WOL
