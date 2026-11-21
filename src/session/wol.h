#pragma once

#include "core/basicstructures.h"
#include "runtime/dictionary.h"
#include "runtime/wstring.h"

// Westwood Online (internet game) state the dialog code asks about (wave
// 14a, dialog pass). Names by behavior unless said: YRpp declares little
// of it.
namespace WOL {

// A player's ladder record (YRpp WOLAPIInterfaces.h: WOL::TLadder, 0x6C
// bytes), as the online service reports it.
struct TLadder
{
	unsigned SKU = 0;            // +0x00
	unsigned team_no = 0;        // +0x04
	unsigned wins = 0;           // +0x08
	unsigned losses = 0;         // +0x0C
	unsigned points = 0;         // +0x10
	unsigned kills = 0;          // +0x14
	unsigned rank = 0;           // +0x18
	unsigned rung = 0;           // +0x1C
	unsigned disconnects = 0;    // +0x20
	unsigned team_rung = 0;      // +0x24
	unsigned provisional = 0;    // +0x28
	unsigned last_game_date = 0; // +0x2C
	unsigned win_streak = 0;     // +0x30
	unsigned reserved1 = 0;      // +0x34
	unsigned reserved2 = 0;      // +0x38
	TLadder * next = nullptr;    // +0x3C
	char login_name[40] = {};    // +0x40
	int Locale = 0;              // +0x68  an ELocale
};

// (YRpp: Game::Network::Tournament, 0xB779C4) The kind of tournament the
// internet game is (MERGE: YRpp's Game::Network, game/globals.h); 2
// makes FindLadder read TournamentLadders. Zero until the internet code
// (not converted) sets it.
extern int Tournament; // 0xB779C4

// (?) The ladder records the internet code keeps, keyed by the lower-case
// login name: Ladders (0xB77D80) normally, TournamentLadders (0xB768C0)
// while Tournament is 2. Empty (128 buckets, NetShare::HashName) until the
// internet code (not converted) fills them. Named by behavior.
extern Dictionary<Wstring, TLadder> Ladders;           // 0xB77D80
extern Dictionary<Wstring, TLadder> TournamentLadders; // 0xB768C0

// (?) A copy of the ladder record of the player called `name`, in a new
// block the caller deletes: the name narrowed (WideToCharRing) and
// lower-cased (Wstring::ToLower) is looked up in Ladders (TournamentLadders
// while Tournament is 2); a zeroed record when there is none. A
// __fastcall in the executable (`name` in ECX). Named by behavior; the
// sidebar's Init_IO calls it for each human player of an internet game.
TLadder * FindLadder(WideChar const * name);

// (?) A word of flags of the internet game being set up (0xB76B30): bit
// 0x100 locks the teams (the team combos and control 0x794 are hidden).
// Zero until the internet code (not converted) sets it.
extern unsigned GameFlags; // 0xB76B30

// (?) Whether the game is an internet one (SessionClass GameMode 4) with
// GameFlags bit 0x100 set. Named by behavior.
bool IsTeamLockedGame();

// (?) The online code's pump (0x77F900, 2051 bytes, not converted): up to
// 100 window messages dispatched, the connection's timers and the online
// objects serviced; its answer's low byte is always clear (false). The
// online dialogs' controls call it as their ShouldStop (slot 4, the jump
// 0x77D200). A pending seam (wave 20a). Named by behavior.
bool Pump();

// (?) The tournament kind of the internet game being set up (0xB76B24);
// the game's start copies it into Tournament (2 when the teams are
// locked). Zero until the internet code (not converted) sets it. Named by
// behavior.
extern int GameTournament; // 0xB76B24

// (?) Whether the game is an internet one (SessionClass GameMode 4) that
// is a tournament (GameTournament not 0) or has its teams locked
// (GameFlags bit 0x100). Named by behavior.
bool IsTournamentGame();

// (?) The login name of the last player who paged this one (narrow; the
// internet code, not converted, copies it from the page at 0x7A9200); the
// chat line's reply command answers to it. The size is not known: 64
// bytes assumed, the room of an online name. Named by behavior.
extern char LastPagerName[64]; // 0xB77E30

// (?) The address translation ("mangler") servers the online server list
// names ("Got mangler server from servserv", 0x7A41C0): up to 64 host
// names of 128 characters and their ports, both cleared by the session's
// constructor (0x6970A0) and by the list's first MGL entry. Named by
// behavior.
extern char ManglerHosts[64][128]; // 0xB73E44
extern int ManglerPorts[64];       // 0xB76338

// A player as the online service knows him (YRpp WOLAPIInterfaces.h:
// WOL::TUser), as the chat object's requests take it. Only the name is
// filled by the converted code.
struct TUser
{
	unsigned flags = 0;      // +0x00
	int group = 0;           // +0x04
	unsigned reserved = 0;   // +0x08
	unsigned reserved2 = 0;  // +0x0C
	unsigned reserved3 = 0;  // +0x10
	unsigned squadID = 0;    // +0x14
	unsigned ipaddr = 0;     // +0x18
	unsigned squad_icon = 0; // +0x1C
	TUser * next = nullptr;  // +0x20
	char name[10] = {};      // +0x24
	char squadname[41] = {}; // +0x2E
	char squadabbrev[10] = {}; // +0x57
	int Locale = 0;          // +0x64  an ELocale
	int team = 0;            // +0x68
};

struct TServer;
struct TChannel;

// The online chat object (WOLAPI's IChat, a COM interface the WOLAPI
// library implements, not the executable; YRpp WOLAPIInterfaces.h). The
// slots up to RequestUnicodePage are declared, in their order, for the
// converted code calls slots 3, 24 and 62; the methods are __stdcall in
// the executable (HRESULTs: long here). All pure: the library's code, not
// the executable's (tests/w19n_fakechat.h fills them for the tests).
struct IChat
{
	virtual long QueryInterface(void const * interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long AddRef() = 0;                                    // +0x04
	virtual unsigned long Release() = 0;                                   // +0x08
	virtual long PumpMessages() = 0;                                       // +0x0C
	virtual long RequestServerList(unsigned long SKU, unsigned long current_version, char * loginname,
		char * password, int timeout) = 0;                                 // +0x10
	virtual long RequestConnection(TServer * Server, int timeout, int domangle) = 0; // +0x14
	virtual long RequestChannelList(int channelType, int autoping) = 0;    // +0x18
	virtual long RequestChannelCreate(TChannel * Channel) = 0;             // +0x1C
	virtual long RequestChannelJoin(TChannel * Channel) = 0;               // +0x20
	virtual long RequestChannelLeave() = 0;                                // +0x24
	virtual long RequestUserList() = 0;                                    // +0x28
	virtual long RequestPublicMessage(char * message) = 0;                 // +0x2C
	virtual long RequestPrivateMessage(TUser * users, char * message) = 0; // +0x30
	virtual long RequestLogout() = 0;                                      // +0x34
	virtual long RequestPrivateGameOptions(TUser * users, char * options) = 0; // +0x38
	virtual long RequestPublicGameOptions(char * options) = 0;             // +0x3C
	virtual long RequestPublicAction(char * action) = 0;                   // +0x40
	virtual long RequestPrivateAction(TUser * users, char * action) = 0;   // +0x44
	virtual long RequestGameStart(TUser * users) = 0;                      // +0x48
	virtual long RequestChannelTopic(char * topic) = 0;                    // +0x4C
	virtual long GetVersion(unsigned long * version) = 0;                  // +0x50
	virtual long RequestUserKick(TUser * User) = 0;                        // +0x54
	virtual long RequestUserIP(TUser * User) = 0;                          // +0x58
	virtual long GetGametypeInfo(unsigned gtype, int icon_size, unsigned char ** bitmap, int * bmp_bytes,
		char ** name, char ** URL) = 0;                                    // +0x5C
	virtual long RequestFind(TUser * User) = 0;                            // +0x60
	virtual long RequestPage(TUser * User, char * message) = 0;            // +0x64
	virtual long SetFindPage(int findOn, int pageOn) = 0;                  // +0x68
	virtual long SetSquelch(TUser * User, int squelch) = 0;                // +0x6C
	virtual long GetSquelch(TUser * User) = 0;                             // +0x70
	virtual long SetChannelFilter(int channelType) = 0;                    // +0x74
	virtual long RequestGameEnd() = 0;                                     // +0x78
	virtual long SetLangFilter(int onoff) = 0;                             // +0x7C
	virtual long RequestChannelBan(char * name, int ban) = 0;              // +0x80
	virtual long GetGametypeList(char ** list) = 0;                        // +0x84
	virtual long GetHelpURL(char ** URL) = 0;                              // +0x88
	virtual long SetProductSKU(unsigned long SKU) = 0;                     // +0x8C
	virtual long GetNick(int num, char ** nick, char ** pass) = 0;         // +0x90
	virtual long SetNick(int num, char * nick, char * pass, int domangle) = 0; // +0x94
	virtual long GetLobbyCount(int * count) = 0;                           // +0x98
	virtual long RequestRawMessage(char * ircmsg) = 0;                     // +0x9C
	virtual long GetAttributeValue(char * attrib, char ** value) = 0;      // +0xA0
	virtual long SetAttributeValue(char * attrib, char * value) = 0;       // +0xA4
	virtual long SetChannelExInfo(char * info) = 0;                        // +0xA8
	virtual long StopAutoping() = 0;                                       // +0xAC
	virtual long RequestSquadInfo(unsigned long id) = 0;                   // +0xB0
	virtual long RequestSetTeam(int team) = 0;                             // +0xB4
	virtual long RequestSetLocale(int Locale) = 0;                         // +0xB8  an ELocale
	virtual long RequestUserLocale(TUser * users) = 0;                     // +0xBC
	virtual long RequestUserTeam(TUser * users) = 0;                       // +0xC0
	virtual long GetNickLocale(int nicknum, int * Locale) = 0;             // +0xC4
	virtual long SetNickLocale(int nicknum, int Locale) = 0;               // +0xC8
	virtual long GetLocaleString(char ** loc_string, int Locale) = 0;      // +0xCC
	virtual long GetLocaleCount(int * num) = 0;                            // +0xD0
	virtual long SetClientVersion(unsigned long version) = 0;              // +0xD4
	virtual long SetCodepageFilter(int filter) = 0;                        // +0xD8
	virtual long RequestBuddyList() = 0;                                   // +0xDC
	virtual long RequestBuddyAdd(TUser * newbuddy) = 0;                    // +0xE0
	virtual long RequestBuddyDelete(TUser * buddy) = 0;                    // +0xE4
	virtual long RequestPublicUnicodeMessage(WideChar * message) = 0;      // +0xE8
	virtual long RequestPrivateUnicodeMessage(TUser * users, WideChar * message) = 0; // +0xEC
	virtual long RequestPublicUnicodeAction(WideChar * action) = 0;        // +0xF0
	virtual long RequestPrivateUnicodeAction(TUser * users, WideChar * action) = 0; // +0xF4
	virtual long RequestUnicodePage(TUser * User, WideChar * message) = 0; // +0xF8
};

// The online utility object (WOLAPI's INetUtil, as IChat). Only the slots
// up to PumpMessages are declared.
struct INetUtil
{
	virtual long QueryInterface(void const * interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long AddRef() = 0;                                    // +0x04
	virtual unsigned long Release() = 0;                                   // +0x08
	virtual long RequestGameresSend(char const * host, int port, unsigned char * data, int length) = 0; // +0x0C
	virtual long RequestLadderSearch(char const * host, int port, char const * key, unsigned long sku, int team,
		int cond, int sort, int number, int leading) = 0;                  // +0x10
	virtual long RequestLadderList(char const * host, int port, char const * keys, unsigned long sku, int team,
		int cond, int sort) = 0;                                           // +0x14
	virtual long RequestPing(char const * host, int timeout, int * handle) = 0; // +0x18
	virtual long PumpMessages() = 0;                                       // +0x1C
};

// (?) The online objects (0xAC116C, 0xAC1170): null until the internet
// code (not converted) makes them. Named by behavior.
extern IChat * Chat;       // 0xAC116C
extern INetUtil * NetUtil; // 0xAC1170

// (?) Bytes the internet code (not converted) sets: PumpHeld (0xB77DC2)
// stops Game::CallBack's once-a-second pumping of both objects, ChatHeld
// (the int at 0xB77DCC) only the chat object's. Named by behavior.
extern bool PumpHeld; // 0xB77DC2
extern int ChatHeld;  // 0xB77DCC

// (?) The pings of the abort box (wave 19b): how many it asked the
// NetUtil object for (RequestPing, at most five; 0xB77780) and a count
// the online code (not converted) keeps of their answers (0xB77CE0); the
// box's procedure (0x64AE50) reads them, NetQueue::Wait_For_Players
// clears both when a wait with connections ends well. Named by behavior.
extern int PingsAsked;    // 0xB77780
extern int PingsAnswered; // 0xB77CE0

// Wave 19b, for Game::SendStatisticsPacket (0x6C6F50) and the kept
// results (game/gametime.h): what the internet code (not converted) sets
// when a game starts (0x7A7B60) and when it reads the servers list
// (0x7A41C0). Zero / empty until it does.
// YRpp's names (Unsorted.h; MERGE: YRpp keeps them with the game's
// globals): the game's number on the service, the time it started (the C
// runtime's time) and the product number of the game (0x2300).
extern unsigned WOLGameID;              // 0xB779D4
extern int PlanetWestwoodStartTime;     // 0xB77788
extern int GameStockKeepingUnit;        // 0xB73814
// (?) The product number the results carry (the constant at 0x84A234
// copied); a world domination game played from this program with the flag
// clear carries GameStockKeepingUnit instead. Named by behavior.
extern int ResultsSKU;                  // 0xB77D6C
// (?) This player's name on the service (narrow), and the name of the
// game's first player (its host) (+0x24 of the channel's first entry).
// Sizes not known: 16 bytes each, up to the next global the code uses.
// Named by behavior.
extern char PlayerName[16];             // 0xB77830
extern char HostName[16];               // 0xB779E0
// (?) The game results servers: the address and port the results go to
// (and are sent again to, Send_First_Results), and a second pair the
// results go to when SendStatisticsPacket's flag is set (no converted
// caller sets it). Sizes not known: 128 bytes each, up to the next global
// the code uses. Named by behavior.
extern char GameresHost[128];           // 0xB77930
extern int GameresPort;                 // 0xB76184
extern char AltGameresHost[128];        // 0xB77CE8
extern int AltGameresPort;              // 0xB75F5C

// (?) The clock in seconds (the C runtime's time) when Game::CallBack
// last pumped the online objects (0x89E9B0, zero in the image). Named by
// behavior.
extern int LastPumpTime; // 0x89E9B0

// (?) The name of the last player the online command looked for (narrow;
// 0xB76E28): the online code (not converted) answers the find with it.
// The size is not known: 64 bytes assumed, as LastPagerName. Named by
// behavior.
extern char FindName[64]; // 0xB76E28

// (?) The chat line's online command (TXT_ONLINE_COMMAND, compared case
// sensitively; the string table line 0x2E58 of wonline.cpp): 0 when
// `text` does not start with it. Otherwise the name behind it and its
// spaces (at most 10 characters, up to the next space) is looked for:
// narrowed into a player's name and FindName, the chat object asked to
// find him (RequestFind). With no name, TXT_NO_NAME (0x2E6C, used as a
// format with no arguments) goes to the top dialog's chat lists (controls
// 0x53F and 0x5B5, colour -1: NetShare::Print_To_Chat_Output and
// Print_To_Chat_Output_5B5, which format it again) and,
// with the in-game frame up, to the message list (colour 0, style 0x16).
// 1 either way. A __fastcall (`text` in ECX). Named by behavior.
int Online_Command(WideChar const * text);

// (?) The chat line's page command (TXT_PAGE_COMMAND, case insensitively;
// line 0x2E8E): 0 when `text` does not start with it (or the copy it
// works on cannot be made). The name behind it and its spaces is read up
// to the next space, at most 11 characters; then the spaces before the
// message. 1 for a name of 11 characters or none (nothing sent). An
// observer (SessionClass MultiplayerObserver) whose name is one of the
// game's nodes (_wcsicmp) is told TXT_OBSERVER_CANT_PAGE (line 0x2ECA) on
// the message list: 2. Otherwise a message, when there is one, is paged
// to the name (RequestUnicodePage): 1. A __fastcall. Named by behavior.
int Page_Command(WideChar const * text);

// (?) The chat line's reply command: TXT_REPLY_COMMAND (case
// insensitively, line 0x2EDE) or TXT_REPLY_COMMAND_SHORT (case sensitively,
// line 0x2EDF); 0 for neither. The message starts behind the long command
// when `text` starts with it case sensitively, else behind the short one
// (quirk: a long command in other letter cases is cut at the short one's
// length); then its spaces. An observer whose last pager (LastPagerName)
// is one of the game's nodes is told TXT_OBSERVER_CANT_PAGE (line 0x2F2A):
// 2. With no pager, TXT_NO_ONE_WHOM_TO_REPLY (0x2F12) goes where the
// online command's TXT_NO_NAME goes: 2. Otherwise a message, when there is
// one, is paged to the pager: 1. A __fastcall. Named by behavior.
int Reply_Command(WideChar const * text);

// Not game functions: what the online code shares. Wonline_Text is the
// string table's text of `label` as wonline.cpp asks for it (its file name
// 0x84A430 and `line`; 0x734E60); Chat_List_Message puts `text` on the
// message list as the online code does (no name, colour 0, the gadgets'
// colour scheme, style 0x16, MessageDelay * 900 frames chopped).
WideChar const * Wonline_Text(char const * label, int line);
void Chat_List_Message(WideChar const * text);

// (?) The two squads of a clan (tournament) game: house names joined by
// commas, built by the internet code when the game starts (0x794BA0, not
// converted) and emptied with the session's options (0x5C46E0).
// SessionClass::Ally_Tournament_Squads reads them. Sizes not known: up to
// the next global the code uses (0xB77A88, 0xB765F0). Named by behavior.
extern char Squad1[0x84];               // 0xB77A04
extern char Squad2[0x88];               // 0xB76568

} // namespace WOL
